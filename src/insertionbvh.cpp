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

#define DEBUG_OUTPUT

__BEGIN_GOLEM_SOURCE

// TODO: TEMP REMOVE
int CInsertionBVH::CountInternalNodes(SBVHnode* node) {
	if (!node) return 0;

	// Base case: If it's a leaf, it contributes 0 to the internal count
	if (node->GetType() == LEAF) {
		return 0;
	}

	SBVHinterior* inner = (SBVHinterior*)node;

	// Recursive step: 1 (this node) + left subtree + right subtree
	return 1 + CountInternalNodes(inner->left) + CountInternalNodes(inner->right);
}

int CInsertionBVH::CountLeafNodes(SBVHnode* node) {
	if (!node) return 0;

	// Base case: If it's a leaf, count it
	if (node->GetType() == LEAF) {
		return 1;
	}

	SBVHinterior* inner = (SBVHinterior*)node;

	// Recursive step: Sum of leaves in children
	return CountLeafNodes(inner->left) + CountLeafNodes(inner->right);
}

int CInsertionBVH::GetTreeHeight(SBVHnode* node) {
	if (!node) return 0;

	// Base case: A leaf has a height of 1 (or 0 depending on your definition)
	// Using 1 here means a single root node has height 1.
	if (node->GetType() == LEAF) {
		return 1;
	}

	SBVHinterior* inner = (SBVHinterior*)node;

	// Recursive step: 1 + the taller of the two children
	return 1 + std::max(GetTreeHeight(inner->left), GetTreeHeight(inner->right));
}

void CInsertionBVH::BuildUp(const CObjectList& objlist) {
	// calls the original BuildUp function from CTDBVH
	CTDBVH::BuildUp(objlist);

	STATUS << "CTDBVH base build finished. Optimization should start here eventually." << endl;

	STATUS << "Starting SAH cost calculation." << endl;

	OptimizeBVH();

	// cost after
	float finalCost = CalculateSAHCost(this->root);
	STATUS << "Final SAH cost: " << finalCost << endl;
}

void CInsertionBVH::OptimizeBVH() {
	float best_cost = CalculateSAHCost(this->root), curr_cost;
	unsigned int unimproved_count = 0;
	STATUS << "Initial SAH cost: " << best_cost << endl;

	SelectionType selection_type = COST;
	while (unimproved_count < this->patience_total) {
		// --- PROFILING START: SELECTION ---
		auto t_select_start = std::chrono::high_resolution_clock::now();

		std::vector<CTDBVH::SBVHinterior*> to_optimize =
			selection_type == COST ? SelectNodesToOptimize((SBVHinterior*)this->root)
								   : SelectRandomNodesToOptimize((SBVHinterior*)this->root);

		auto t_select_end = std::chrono::high_resolution_clock::now();
		// ----------------------------------

		if (to_optimize.empty()) {
			STATUS << "No more nodes to optimize. Stopping." << endl;
			break;
		}

		// --- PROFILING ACCUMULATORS ---
		double total_remove_ms = 0.0;
		double total_find_ms = 0.0;
		double total_insert_ms = 0.0;
		// ------------------------------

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

			// --- PROFILING: REMOVE ---
			auto t_rem_start = std::chrono::high_resolution_clock::now();
			ToBeReinserted tbr = RemoveNodes(node);
			total_remove_ms += std::chrono::duration<double, std::milli>(
								   std::chrono::high_resolution_clock::now() - t_rem_start)
								   .count();
			// -------------------------

			// first insert the bigger SA node
			if (GetNodeSA(tbr.right) > GetNodeSA(tbr.left)) {
				std::swap(tbr.left, tbr.right);
			}

			// --- CHILD 1 ---

			// Profiling: Find Spot
			auto t_find1_start = std::chrono::high_resolution_clock::now();
			SBVHnode* best_spot = FindBestSpot(tbr.left);
			total_find_ms += std::chrono::duration<double, std::milli>(
								 std::chrono::high_resolution_clock::now() - t_find1_start)
								 .count();

			// Profiling: Insert
			auto t_ins1_start = std::chrono::high_resolution_clock::now();
			InsertNode(tbr.left, tbr.node, best_spot);
			total_insert_ms += std::chrono::duration<double, std::milli>(
								   std::chrono::high_resolution_clock::now() - t_ins1_start)
								   .count();

			// --- CHILD 2 ---

			// Profiling: Find Spot
			auto t_find2_start = std::chrono::high_resolution_clock::now();
			best_spot = FindBestSpot(tbr.right);
			total_find_ms += std::chrono::duration<double, std::milli>(
								 std::chrono::high_resolution_clock::now() - t_find2_start)
								 .count();

			// Profiling: Insert
			auto t_ins2_start = std::chrono::high_resolution_clock::now();
			InsertNode(tbr.right, tbr.parent,
					   best_spot);	// Note: Assuming tbr.parent is the correct node holder here
									// based on your logic
			total_insert_ms += std::chrono::duration<double, std::milli>(
								   std::chrono::high_resolution_clock::now() - t_ins2_start)
								   .count();
		}

		// --- PROFILING START: COST CALC ---
		auto t_cost_start = std::chrono::high_resolution_clock::now();

		curr_cost = CalculateSAHCost(this->root);

		auto t_cost_end = std::chrono::high_resolution_clock::now();
		// ----------------------------------

		// --- PROFILING REPORT ---
		double select_ms =
			std::chrono::duration<double, std::milli>(t_select_end - t_select_start).count();
		double cost_calc_ms =
			std::chrono::duration<double, std::milli>(t_cost_end - t_cost_start).count();

#ifdef DEBUG_OUTPUT
		STATUS << "\n\nTree height: " << GetTreeHeight(this->root)
			   << " | Internal Nodes: " << CountInternalNodes(this->root)
			   << " | Leaf Nodes: " << CountLeafNodes(this->root) << endl
			   << endl;
		STATUS << "Batch Profile [ms] >> "
			   << "Select: " << select_ms << " | "
			   << "Remove: " << total_remove_ms << " | "
			   << "FindSpot (B&B): " << total_find_ms << " | "
			   << "Insert: " << total_insert_ms << " | "
			   << "CostCalc: " << cost_calc_ms << endl;
#endif
		// ------------------------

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
	if (induced_cost + orphan_box.SA2() >= best_cost) return;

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

	// refit AABBs up to root
	RefitAABBs(grandparent);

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
	mmin = sa_min > 0.0f ? sa / sa_min : 1.0f;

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

	if (min_heap.size() < numUpdatedObjects) {
		min_heap.push(inner);
	} else if (inner->mcomb > min_heap.top()->mcomb) {
		min_heap.pop();
		min_heap.push(inner);
	}
}

std::vector<CTDBVH::SBVHinterior*> CInsertionBVH::SelectNodesToOptimize(SBVHinterior* root) {
	// --- TIMER START: Phase 1 (Calculate Metrics) ---
	auto t1_start = std::chrono::high_resolution_clock::now();

	// precalculate mcomb
	calculateMComb(root);

	auto t1_end = std::chrono::high_resolution_clock::now();
	// ------------------------------------------------

	size_t numUpdatedObjects = this->countObjects * this->k;
	if (numUpdatedObjects < 10) numUpdatedObjects = 10;

	std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>, ScoreCompare> min_heap;

	// --- TIMER START: Phase 2 (Heap Traversal & Maintenance) ---
	auto t2_start = std::chrono::high_resolution_clock::now();

	FindTopOnePercent(root, min_heap, numUpdatedObjects);

	auto t2_end = std::chrono::high_resolution_clock::now();
	// ----------------------------------------------------------

	std::vector<SBVHinterior*> result;
	result.reserve(numUpdatedObjects);

	// --- TIMER START: Phase 3 (Extraction & Reversal) ---
	auto t3_start = std::chrono::high_resolution_clock::now();

	while (!min_heap.empty()) {
		result.push_back(min_heap.top());
		min_heap.pop();
	}

	// The heap pops smallest first, so we reverse to get Descending Order (Best First)
	std::reverse(result.begin(), result.end());

	auto t3_end = std::chrono::high_resolution_clock::now();
	// ----------------------------------------------------

	// --- PRINT PROFILING DATA ---
	double ms_math = std::chrono::duration<double, std::milli>(t1_end - t1_start).count();
	double ms_heap = std::chrono::duration<double, std::milli>(t2_end - t2_start).count();
	double ms_extract = std::chrono::duration<double, std::milli>(t3_end - t3_start).count();
	double ms_total = ms_math + ms_heap + ms_extract;

#ifdef DEBUG_OUTPUT
	STATUS << "\n\nTree height: " << GetTreeHeight(this->root)
		   << " | Internal Nodes: " << CountInternalNodes(this->root)
		   << " | Leaf Nodes: " << CountLeafNodes(this->root) << endl
		   << endl;
	STATUS << "Select Profile [ms] >> "
		   << "Math(Comb): " << ms_math << " | "
		   << "Heap(Fill): " << ms_heap << " | "
		   << "Extract: " << ms_extract << " || "
		   << "TOTAL: " << ms_total << endl;
#endif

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