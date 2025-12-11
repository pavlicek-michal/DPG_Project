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

#include <queue>
#include <set>
#include <vector>

#include "tdbvh.h"

__BEGIN_GOLEM_HEADER

class CInsertionBVH : public CTDBVH {
    static constexpr int c_T = 3;  // cost of traversal, same as in paper
    static constexpr int c_I = 2;  // cost of intersection, same as in paper
    static constexpr float k =
        0.01f;  // factor for selecting top k percent nodes to optimize
    // how many times does the tree have to be constant before stopping
    static constexpr int patience_total = 10;
    static constexpr int patience_random =
        5;  // how many times constant before randomly choosing nodes

    // --- PRIVATE STRUCTS --

    // data struct that stores removed nodes that will be reinserted elsewhere
    struct ToBeReinserted {
        SBVHinterior* parent;
        SBVHinterior* node;
        SBVHnode* left;
        SBVHnode* right;
    };

    // comparison struct for priority queue used when selecting nodes to
    // optimize
    struct ScoreCompare {
        bool operator()(const CTDBVH::SBVHinterior* a,
                        const CTDBVH::SBVHinterior* b) {
            return a->mcomb > b->mcomb;
        }
    };

    // Add this private member to your class to reuse memory
    struct BranchBoundNode {
        SBVHnode* node;
        float induced_cost;

        // Min-heap: The item with the LOWEST induced_cost should be on top
        bool operator>(const BranchBoundNode& other) const {
            return induced_cost > other.induced_cost;
        }
    };

    // --------------------------------- ///

    // --- PRIVATE FUNCTIONS ---

    // The main optimization function organizing the optimization passes
    void OptimizeBVH();

    // --- HELPER FUNCTIONS ---

    // recursively traverses the tree to calculate the total SAH cost
    float CalculateSAHCost(SBVHnode* node);
    // helper for getting SA of a node whether interior or leaf
    inline float GetNodeSA(SBVHnode* node) {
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
    // helper for getting AABB of a node whether interior or leaf
    inline SBBox GetNodeAABB(SBVHnode* node) {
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

    // --------------------------------- ///

    // --- STEP 1: SELECTING NODES TO REMOVE ---

    // Calculates the M_COMB metric for a specific node
    void calculateMComb(
        SBVHnode* node,
        std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>,
                            ScoreCompare>& min_heap,
        size_t numUpdatedObjects);

    enum SelectionType { COST, RANDOM };
    // Main selector function that returns a batch of nodes to optimize
    std::vector<CTDBVH::SBVHinterior*> SelectNodesToOptimize(
        SBVHinterior* root);

    std::vector<CTDBVH::SBVHinterior*> SelectRandomNodesToOptimize(
        SBVHinterior* root);

    void _SelectRandomNodesToOptimize(
        SBVHinterior* curr_node, size_t& curr_index,
        std::set<size_t>& random_indices,
        std::vector<CTDBVH::SBVHinterior*>& result);
    int countInternalNodes(SBVHnode* node) {
        if (!node || node->GetType() == LEAF) return 0;
        SBVHinterior* inner = (SBVHinterior*)node;
        return 1 + countInternalNodes(inner->left) +
               countInternalNodes(inner->right);
    }

    // Recursive helper to populate the Min-Heap with the worst nodes
    void FindTopOnePercent(
        SBVHnode* node,
        std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>,
                            ScoreCompare>& min_heap,
        size_t k);

    // --------------------------------- ///

    // --- STEP 2: REMOVAL OF NODES ---

    // Detaches a node and its parent from the tree, rewiring the grandparent
    CInsertionBVH::ToBeReinserted RemoveNodes(SBVHinterior* node);

    // --------------------------------- ///

    // --- STEP 3: REINSERTING NODES ---

    // Main function to find best spot for reinsertion (wrapper for the search)
    CInsertionBVH::SBVHnode* FindBestSpot(SBVHnode* orphan_node);

    // Recursive Branch-and-Bound search to find the optimal insertion location
    void _FindBestSpot(SBVHnode* current_node, SBBox& orphan_box,
                       float induced_cost, SBVHnode*& best_spot,
                       float& best_cost, int current_depth);

    // Physically inserts the node at the chosen spot and updates pointers
    void InsertNode(SBVHnode* node, SBVHinterior* parent, SBVHnode* spot);

    // Updates the bounding boxes of ancestors after insertion
    void RefitAABBs(SBVHinterior* node);

    // --------------------------------- ///

    // --- STEP 4: TREE COMPACTION ---
    typedef struct {
        unsigned int num_triangles;
        float cost;
    } CompactionCost;

    void DeleteSubtree(SBVHnode* node);
    void CollectTriangles(SBVHnode* node, std::vector<CObject3D*>& list);

    class DoubleTriangle : public CObject3D {
       public:
        std::vector<CObject3D*> primitives;
        SBBox box;

        DoubleTriangle() : CObject3D() {}

        bool NearestInt(CRay& ray, CHitPointInfo& info) const {
            bool hitAny = false;
            for (auto primitive : this->primitives) {
                if (primitive->NearestInt(ray, info)) {
                    hitAny = true;
                }
            }
            return hitAny;
        }

        void AddObject(CObject3D* obj) {
            primitives.push_back(obj);
            box.Include(obj->GetBox());
        }

        virtual SBBox GetBox() const override { return box; }

        void FindNormal(CHitPointInfo& info) const override {}
    };

    void TreeCompaction(SBVHnode* node);
    // --------------------------------- ///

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

#endif  // __CINSERTIONBVH_H__