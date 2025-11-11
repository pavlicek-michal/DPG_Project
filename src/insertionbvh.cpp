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

	OptimizeBVH(this->root);

	exit(0);
}

void CInsertionBVH::OptimizeBVH(SBVHnode* root) {
	SBVHinterior* to_optimize = SelectNodeToOptimize((SBVHinterior*)root);
}

void CInsertionBVH::RemoveNodes(SBVHinterior* node) {}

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
										 float& max_score_yet) {
	if (!node || node->type == 0) {
		return;
	}

	SBVHinterior* inner_node = (SBVHinterior*)node;

	if (inner_node->mcomb > max_score_yet) {
		max_score_yet = inner_node->mcomb;
		max_node_yet = inner_node;
	}

	FindMaxCombRecursive(inner_node->left, max_node_yet, max_score_yet);
	FindMaxCombRecursive(inner_node->right, max_node_yet, max_score_yet);
}

CTDBVH::SBVHinterior* CInsertionBVH::SelectNodeToOptimize(SBVHinterior* root) {
	STATUS << "Selecting nodes to optimize..." << endl;

	calculateMComb(root);

	float max_mcomb = -1.0f;
	SBVHinterior* max_node = nullptr;
	FindMaxCombRecursive(this->root, max_node, max_mcomb);

	if (max_node) {
		STATUS << "  -> Found node with max Mcomb: " << max_mcomb << endl;
	} else {
		STATUS << "  -> WARNING: No node was selected." << endl;
	}

	return max_node;
}

__END_GOLEM_SOURCE