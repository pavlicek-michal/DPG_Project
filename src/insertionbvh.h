// ===================================================================
//
// insertionbvh.h
//      CInsertionBVH - Optimized BVH based on the tdbvh.h
//                      implementing the paper "Fast Insertion-Based
//                      Optimization of Bounding Volume Hierarchies"
//      Author: Michal Pavlíček pavlim63@student.cvut.cz
//      Date: 1st November 2025
//
// ===================================================================

#ifndef __CINSERTIONBVH_H__
#define __CINSERTIONBVH_H__

using namespace std;

#include "tdbvh.h"

__BEGIN_GOLEM_HEADER

class CInsertionBVH : public CTDBVH {
	// --- PRIVATE STRUCTS ---
	struct ToBeReinserted {
		SBVHinterior* parent;
		SBVHinterior* node;
		SBVHnode* left;
		SBVHnode* right;
	};

	// --- PRIVATE FUNCTIONS ---
	// will probably be used at some point
	void OptimizeBVH(SBVHnode* root);

	float CalculateSAHCost(SBVHnode* node);

	float GetNodeSA(SBVHnode* node);
	SBBox GetNodeAABB(SBVHnode* node);

	void calculateMComb(SBVHnode* node);

	CInsertionBVH::ToBeReinserted RemoveNodes(SBVHinterior* node);

	void FindMaxCombRecursive(SBVHnode* node, SBVHinterior*& max_node_yet, float& max_score_yet,
							  unsigned int depth);

	CTDBVH::SBVHinterior* SelectNodeToOptimize(SBVHinterior* root);

	int CountNodes(SBVHinterior* root);

	// -------- INSERTION LOGIC --------
	// main function to find best spot for reinsertion
	CInsertionBVH::SBVHnode* FindBestSpot(SBVHnode* orphan_node);
	// recursive for finding the best spot
	void _FindBestSpot(SBVHnode* current_node, SBBox& orphan_box, float induced_cost,
					   SBVHnode*& best_spot, float& best_cost);

	// Reinsertion
	void InsertNode(SBVHnode* node, SBVHinterior* parent, SBVHnode* spot);

	void RefitAABBs(SBVHinterior* node);

   public:
	// --- OVERRIDDEN PUBLIC FUNCTIONS ---

	// Needs to be overridden so as to add the optimization step at the end
	virtual void BuildUp(const CObjectList& objlist) override;

	/**
	 * @brief ID of the Insertion-Based BVH ASDS
	 */
	virtual EASDS_ID GetID() const override { return ID_BVHInsertionOpt; }
};

__END_GOLEM_HEADER

#endif	// __CINSERTIONBVH_H__