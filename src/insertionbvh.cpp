// ===================================================================
//
// insertionbvh.cpp
//      Implementation of insertion-based BVH optimization
//
// ===================================================================
#include "insertionbvh.h"

#include <limits>

#include "configg.h"
#include "tdbvh.h"
#include "world.h"

__BEGIN_GOLEM_SOURCE

void CInsertionBVH::BuildUp(const CObjectList& objlist) {
	// calls the original BuildUp function from CTDBVH
	CTDBVH::BuildUp(objlist);

	STATUS << "CTDBVH base build finished. Optimization should start here eventually." << endl;

	STATUS << "Starting SAH cost calculation." << endl;

	float initialCost = CalculateSAHCost(this->root);
	STATUS << "Initial SAH cost: " << initialCost << endl;

	// print nodes before
	int nodeCount = CountNodes((SBVHinterior*)this->root);
	STATUS << "Node count before optimization: " << nodeCount << endl;

	OptimizeBVH(this->root);

	// print nodes after
	nodeCount = CountNodes((SBVHinterior*)this->root);
	STATUS << "Node count after optimization: " << nodeCount << endl;

	// cost after
	float finalCost = CalculateSAHCost(this->root);
	STATUS << "Final SAH cost: " << finalCost << endl;

	exit(0);
}

int CInsertionBVH::CountNodes(SBVHinterior* root) {
	if (!root) {
		return 0;
	}

	int count = 1;	// count this node

	// count left child
	if (root->left && root->left->GetType() != LEAF) {
		count += CountNodes((SBVHinterior*)root->left);
	}

	// count right child
	if (root->right && root->right->GetType() != LEAF) {
		count += CountNodes((SBVHinterior*)root->right);
	}

	return count;
}

void CInsertionBVH::OptimizeBVH(SBVHnode* root) {
	int max_passes = 100;
	for (int i = 0; i < max_passes; ++i) {
		SBVHinterior* to_optimize = SelectNodeToOptimize((SBVHinterior*)root);

		// to_optimize cant be root or root's child
		if (to_optimize == nullptr || to_optimize->parent == nullptr ||
			to_optimize->parent->parent == nullptr) {
			STATUS << "No valid node to optimize." << endl;
			// TODO: do something
			return;
		}

		ToBeReinserted tbr = RemoveNodes(to_optimize);

		// Find where to reinsert
		// TODO: Maybe the order can be the other way
		SBVHnode* best_spot = FindBestSpot(tbr.left);
		InsertNode(tbr.left, tbr.node, best_spot);

		best_spot = FindBestSpot(tbr.right);
		InsertNode(tbr.right, tbr.parent, best_spot);

		// print running pass x
		STATUS << "Completed optimization pass " << (i + 1) << "." << endl;
	}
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

	_FindBestSpot(this->root, orphan_aabb, 0.0f, best_spot, best_cost);

	return best_spot;
}

void CInsertionBVH::_FindBestSpot(SBVHnode* current_node, SBBox& orphan_box, float induced_cost,
								  SBVHnode*& best_spot, float& best_cost) {
	if (!current_node) return;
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
			_FindBestSpot(inner_node->left, orphan_box, next_induced_cost, best_spot, best_cost);
			_FindBestSpot(inner_node->right, orphan_box, next_induced_cost, best_spot, best_cost);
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

void CInsertionBVH::FindMaxCombRecursive(SBVHnode* node, SBVHinterior*& max_node_yet,
										 float& max_score_yet, unsigned int depth) {
	if (!node || node->type == 0) {
		return;
	}

	SBVHinterior* inner_node = (SBVHinterior*)node;

	if (depth >= 2 && inner_node->mcomb > max_score_yet) {
		max_score_yet = inner_node->mcomb;
		max_node_yet = inner_node;
	}

	FindMaxCombRecursive(inner_node->left, max_node_yet, max_score_yet, depth + 1);
	FindMaxCombRecursive(inner_node->right, max_node_yet, max_score_yet, depth + 1);
}

CTDBVH::SBVHinterior* CInsertionBVH::SelectNodeToOptimize(SBVHinterior* root) {
	STATUS << "Selecting nodes to optimize..." << endl;

	calculateMComb(root);

	float max_mcomb = -1.0f;
	SBVHinterior* max_node = nullptr;
	FindMaxCombRecursive(this->root, max_node, max_mcomb, 0);

	if (max_node) {
		STATUS << "  -> Found node with max Mcomb: " << max_mcomb << endl;
	} else {
		STATUS << "  -> WARNING: No node was selected." << endl;
	}

	return max_node;
}

__END_GOLEM_SOURCE