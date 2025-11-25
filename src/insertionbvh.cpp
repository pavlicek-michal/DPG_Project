// ===================================================================
//
// insertionbvh.cpp
//      Implementation of insertion-based BVH optimization
//
// ===================================================================
#include "insertionbvh.h"

#include <limits>
#include <queue>
#include <vector>

#include "configg.h"
#include "tdbvh.h"
#include "world.h"

__BEGIN_GOLEM_SOURCE

void CInsertionBVH::BuildUp(const CObjectList& objlist) {
	// calls the original BuildUp function from CTDBVH
	CTDBVH::BuildUp(objlist);

	STATUS << "CTDBVH base build finished. Optimization should start here eventually." << endl;

	STATUS << "Starting SAH cost calculation." << endl;

	OptimizeBVH(this->root);

	// cost after
	float finalCost = CalculateSAHCost(this->root);
	STATUS << "Final SAH cost: " << finalCost << endl;
}

void CInsertionBVH::OptimizeBVH(SBVHnode* root) {
	float best_cost = CalculateSAHCost(root), curr_cost;
	unsigned int unimproved_count = 0;
	STATUS << "Initial SAH cost: " << best_cost << endl;

	SelectionType selection_type = COST;
	while (unimproved_count < this->patience_total) {
		std::vector<CTDBVH::SBVHinterior*> to_optimize =
			selection_type == COST ? SelectNodesToOptimize((SBVHinterior*)root)
								   : SelectRandomNodesToOptimize((SBVHinterior*)root);

		if (to_optimize.empty()) {
			STATUS << "No more nodes to optimize. Stopping." << endl;
			break;
		}
		for (SBVHinterior* node : to_optimize) {
			// node might have been removed already
			if (!node) {
				continue;
			}
			// to_optimize cant be root or root's child
			if (node->parent == nullptr) {
				continue;
			}
			if (node->parent->parent == nullptr) {
				continue;
			}

			ToBeReinserted tbr = RemoveNodes(node);

			// first insert the bigger SA node
			if (GetNodeSA(tbr.right) > GetNodeSA(tbr.left)) {
				std::swap(tbr.left, tbr.right);
			}

			// Find where to reinsert
			SBVHnode* best_spot = FindBestSpot(tbr.left);
			InsertNode(tbr.left, tbr.node, best_spot);

			best_spot = FindBestSpot(tbr.right);
			InsertNode(tbr.right, tbr.parent, best_spot);
		}

		curr_cost = CalculateSAHCost(root);
		if (curr_cost < best_cost) {
			best_cost = curr_cost;
			unimproved_count = 0;
			selection_type = COST;
		} else {
			unimproved_count++;
			if (unimproved_count >= this->patience_random) {
				selection_type = RANDOM;
				STATUS << "Switching to RANDOM selection after " << unimproved_count
					   << " unimproved iterations and the current cost is " << curr_cost << endl;
			}
		}
	}

	// TreeCompaction(this->root);
}

void CInsertionBVH::CollectTriangles(SBVHnode* node, std::vector<CObject3D*>& list) {
	if (!node) return;

	if (node->GetType() == LEAF) {
		list.push_back(node->obj);
		return;
	}

	SBVHinterior* inner_node = (SBVHinterior*)node;
	CollectTriangles(inner_node->left, list);
	CollectTriangles(inner_node->right, list);
}

void CInsertionBVH::DeleteSubtree(SBVHnode* node) {
	if (!node) return;

	if (node->type != 0) {
		SBVHinterior* inner = (SBVHinterior*)node;
		DeleteSubtree(inner->left);
		DeleteSubtree(inner->right);
	}

	delete node;
}

CInsertionBVH::CompactionCost CInsertionBVH::TreeCompaction(SBVHnode* node) {
	if (!node) return {0, 0.0f};

	// if leaf, we just return
	if (node->GetType() == LEAF) {
		float sa = node->obj->GetBox().SA2();

		return {1, sa * this->c_I * 1.0f};
	}

	SBVHinterior* inner_node = (SBVHinterior*)node;

	// post-order first check children
	CompactionCost leftStats = TreeCompaction(inner_node->left);
	CompactionCost rightStats = TreeCompaction(inner_node->right);

	// calculate costs
	float costKeep, costCollapse;
	unsigned int numTriangles = leftStats.num_triangles + rightStats.num_triangles;
	float sa = inner_node->bbox.SA2();

	costKeep = (this->c_T * sa) + leftStats.cost + rightStats.cost;
	costCollapse = this->c_I * sa * numTriangles;

	if (costCollapse < costKeep) {
		std::vector<CObject3D*> triangles;

		CollectTriangles(inner_node, triangles);

		CObjectList* objects = new CObjectList();
		for (auto triangle : triangles) {
			objects->push_back(triangle);
		}

		node->type = LEAF;	// inner_node is invalid now
		DeleteSubtree(inner_node->left);
		DeleteSubtree(inner_node->right);
		inner_node->left = nullptr;
		inner_node->right = nullptr;
		node->obj = (CObject3D*)objects;

		return {numTriangles, costCollapse};
	}

	return {numTriangles, costKeep};
}

void CInsertionBVH::InsertNode(SBVHnode* node, SBVHinterior* parent, SBVHnode* spot) {
	SBVHinterior* grandparent = (SBVHinterior*)spot->parent;

	// check whether spot isnt root
	if (grandparent) {
		if (grandparent->left == spot) {
			grandparent->left = parent;
		} else {
			grandparent->right = parent;
		}
	} else {
		// set the parent as new root
		this->root = parent;
		parent->parent = nullptr;
	}

	// repoint all pointers
	parent->parent = grandparent;
	spot->parent = parent;

	parent->left = spot;
	parent->right = node;

	node->parent = parent;

	// refit all AABBs up to root
	RefitAABBs(parent);
}

void CInsertionBVH::RefitAABBs(SBVHinterior* node) {
	// check if we are past the root
	while (node != nullptr) {
		// recalculate new AABB from both children
		node->bbox = GetNodeAABB(node->left);
		node->bbox.Include(GetNodeAABB(node->right));

		// move up
		node = (SBVHinterior*)node->parent;
	}
}

CInsertionBVH::SBVHnode* CInsertionBVH::FindBestSpot(SBVHnode* orphan_node) {
	if (!orphan_node) return nullptr;

	// setup parameters for search
	SBBox orphan_aabb = GetNodeAABB(orphan_node);
	SBVHnode* best_spot = nullptr;
	float best_cost = std::numeric_limits<float>::infinity();

	_FindBestSpot(this->root, orphan_aabb, 0.0f, best_spot, best_cost, 1);

	return best_spot;
}

void CInsertionBVH::_FindBestSpot(SBVHnode* current_node, SBBox& orphan_box, float induced_cost,
								  SBVHnode*& best_spot, float& best_cost, int current_depth) {
	if (!current_node) return;
	if (current_depth > 90) {
		return;
	}

	SBBox curr_box = GetNodeAABB(current_node);

	// --- CALCULATE DIRECT COST C_D ---
	// first combine boxes of orphan box and current node
	SBBox combined_box = curr_box;
	combined_box.Include(orphan_box);

	float direct_cost = combined_box.SA2();

	// --- GET TOTAL COST C_T = C_D + C_I ---
	float total_cost = direct_cost + induced_cost;

	if (total_cost < best_cost) {
		best_cost = total_cost;
		best_spot = current_node;
	}

	if (current_node->GetType() != LEAF) {
		SBVHinterior* inner_node = (SBVHinterior*)current_node;

		// --- INDUCED COST C_I ---
		float next_induced_cost = induced_cost + combined_box.SA2() - curr_box.SA2();

		// --- BRANCH AND BOUND CHECK ---
		if (next_induced_cost + orphan_box.SA2() < best_cost) {
			_FindBestSpot(inner_node->left, orphan_box, next_induced_cost, best_spot, best_cost,
						  current_depth + 1);
			_FindBestSpot(inner_node->right, orphan_box, next_induced_cost, best_spot, best_cost,
						  current_depth + 1);
		}
	}
}

CInsertionBVH::ToBeReinserted CInsertionBVH::RemoveNodes(SBVHinterior* node) {
	ToBeReinserted removed;

	// update pointers
	SBVHinterior* parent = (SBVHinterior*)node->parent;

	SBVHinterior* grandparent = (SBVHinterior*)parent->parent;

	SBVHnode* sibling = (parent->left == node) ? parent->right : parent->left;

	if (grandparent->left == node->parent) {
		grandparent->left = sibling;
	} else {
		grandparent->right = sibling;
	}

	// update sibling parent
	if (sibling) {
		sibling->parent = grandparent;
	}

	// create the return struct
	removed.parent = parent;
	removed.node = node;
	removed.left = node->left;
	removed.right = node->right;

	return removed;
}

float CInsertionBVH::CalculateSAHCost(SBVHnode* node) {
	if (!node) {
		return 0.0f;
	}

	if (node->GetType() == LEAF) {
		return 0.0f;
	}

	// we know its interior node
	SBVHinterior* inner_node = (SBVHinterior*)node;

	float sa = inner_node->bbox.SA2();

	sa += CalculateSAHCost(inner_node->left);
	sa += CalculateSAHCost(inner_node->right);

	return sa;
}

float CInsertionBVH::GetNodeSA(SBVHnode* node) {
	if (!node) {
		return 0.0f;
	}

	if (node->GetType() == LEAF) {
		return node->obj->GetBox().SA2();
	} else {
		SBVHinterior* inner_node = (SBVHinterior*)node;
		return inner_node->bbox.SA2();
	}
}

SBBox CInsertionBVH::GetNodeAABB(SBVHnode* node) {
	if (!node) {
		return SBBox();
	}

	if (node->GetType() == LEAF) {
		return node->obj->GetBox();
	} else {
		SBVHinterior* inner_node = (SBVHinterior*)node;
		return inner_node->bbox;
	}
}

void CInsertionBVH::calculateMComb(SBVHnode* node) {
	if (!node || node->type == 0) return;

	SBVHinterior* inner_node = (SBVHinterior*)node;

	calculateMComb(inner_node->left);
	calculateMComb(inner_node->right);

	float sa = inner_node->bbox.SA2();
	float sa_left = GetNodeSA(inner_node->left);
	float sa_right = GetNodeSA(inner_node->right);

	float mcomb, msum, marea, mmin;

	marea = sa;

	float sa_sum = sa_left + sa_right;
	msum = sa_sum > 0.0f ? sa / (0.5f * (sa_sum)) : 1.0f;

	float sa_min = std::min(sa_left, sa_right);
	mmin = sa_min > 0.0f ? sa / std::min(sa_left, sa_right) : 1.0f;

	mcomb = msum * marea * mmin;

	inner_node->mcomb = mcomb;
}

void CInsertionBVH::FindTopOnePercent(
	SBVHnode* node,
	std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>, ScoreCompare>& min_heap,
	size_t numUpdatedObjects) {
	if (!node || node->type == 0) return;

	SBVHinterior* inner = (SBVHinterior*)node;

	FindTopOnePercent(inner->left, min_heap, numUpdatedObjects);
	FindTopOnePercent(inner->right, min_heap, numUpdatedObjects);

	calculateMComb(node);

	if (min_heap.size() < numUpdatedObjects) {
		min_heap.push(inner);
	} else if (inner->mcomb > min_heap.top()->mcomb) {
		min_heap.pop();
		min_heap.push(inner);
	}
}

std::vector<CTDBVH::SBVHinterior*> CInsertionBVH::SelectNodesToOptimize(SBVHinterior* root) {
	size_t numUpdatedObjects = this->countObjects * this->k;
	if (numUpdatedObjects < 10) numUpdatedObjects = 10;

	std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>, ScoreCompare> min_heap;

	FindTopOnePercent(root, min_heap, numUpdatedObjects);

	std::vector<SBVHinterior*> result;
	result.reserve(numUpdatedObjects);

	while (!min_heap.empty()) {
		result.push_back(min_heap.top());
		min_heap.pop();
	}

	// The heap pops smallest first, so we reverse to get Descending Order (Best First)
	std::reverse(result.begin(), result.end());

	return result;
}

std::vector<CTDBVH::SBVHinterior*> CInsertionBVH::SelectRandomNodesToOptimize(SBVHinterior* root) {
	// k% of randomly selected nodes
	int num_internal = countInternalNodes(root);
	size_t num_randomly_selected = num_internal * this->k;

	// generate num_randomly_selected numbers
	std::set<size_t> random_indices;

	while (random_indices.size() < num_randomly_selected) {
		size_t rand_index = rand() % num_internal;
		random_indices.insert(rand_index);
	}

	std::vector<CTDBVH::SBVHinterior*> result;
	result.reserve(num_randomly_selected);
	size_t curr_index = 0;
	_SelectRandomNodesToOptimize(root, curr_index, random_indices, result);
	return result;
}

void CInsertionBVH::_SelectRandomNodesToOptimize(SBVHinterior* curr_node, size_t& curr_index,
												 std::set<size_t>& random_indices,
												 std::vector<CTDBVH::SBVHinterior*>& result) {
	// check if this node was randomly selected
	if (random_indices.find(curr_index) != random_indices.end()) {
		result.push_back(curr_node);
	}

	if (curr_node->left->GetType() != LEAF) {
		_SelectRandomNodesToOptimize((SBVHinterior*)curr_node->left, ++curr_index, random_indices,
									 result);
	}
	if (curr_node->right->GetType() != LEAF) {
		_SelectRandomNodesToOptimize((SBVHinterior*)curr_node->right, ++curr_index, random_indices,
									 result);
	}
}

__END_GOLEM_SOURCE