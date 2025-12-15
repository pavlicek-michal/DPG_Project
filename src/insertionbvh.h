/** @file
    Header file for CInsertionBVH class.
    @author Michal Pavlicek
    Class: CInsertionBVH
*/

#ifndef __CINSERTIONBVH_H__
#define __CINSERTIONBVH_H__

using namespace std;

#include <limits>
#include <queue>
#include <set>
#include <vector>

#include "environ.h"
#include "tdbvh.h"

__BEGIN_GOLEM_HEADER

/** Insertion-based optimized BVH based on the tdbvh.h implementing the paper
  "Fast Insertion-Based Optimization of Bounding Volume Hierarchies".
  */
class CInsertionBVH : public CTDBVH {
  // --- VARIABLES ---
protected:
  // getting the global.env file
  CEnvironment *_environment;

private:
  float mCostTraversal =
      3.0f;  ///< cost of traversing one interior node in SAH cost model
  float mCostIntersection =
      2.0f;  ///< cost of intersecting one primitive in SAH cost
  float mKFactor =
      0.01f;  ///< factor for selecting top k percent nodes to optimize

  int mPatienceTotal = 10;  ///< how many times does the tree cost have to be
                            ///< constant before stopping the algorithm
  int mPatienceRandom =
      5;  ///< how many times constant before randomly choosing nodes

  float mImprovementThreshold = 0.0001f;  ///< minimum improvement to reset
                                          ///< patience counter

  float mTotalSAHCost = 0.0f;  ///< incremental counter of SAH

  // --- ENUMS ---
  /// Helper for deciding whether to select nodes by cost or randomly
  enum SelectionType { eCost = 0, eRandom };

  // --- STRUCTS ---
private:
  /// Helper struct for holding removed nodes for reinsertion
  struct ToBeReinserted {
    SBVHinterior *mParent;
    SBVHinterior *mNode;
    SBVHnode *mLeft;
    SBVHnode *mRight;
  };

  /// Comparator for min-heap of nodes based on mcomb score
  struct ScoreCompare {
    bool operator()(const CTDBVH::SBVHinterior *a,
                    const CTDBVH::SBVHinterior *b)
    {
      return a->mcomb > b->mcomb;
    }
  };

  /// Helper struct for branch-and-bound search queue
  struct BranchBoundNode {
    SBVHnode *mNode;     ///< current node being considered
    float mInducedCost;  ///< induced cost of inserting at this node

    /** Comparison operator for priority queue (min-heap)
     * @param other The other node to compare
     * @return true if this node has higher induced cost than other
     */
    bool operator>(const BranchBoundNode &other) const
    {
      return mInducedCost > other.mInducedCost;
    }
  };

  std::vector<BranchBoundNode>
      mSearchQueue;  ///< reusable search queue for branch-and-bound

  // --- STATS ---

  struct TreeStats {
    int mInnerNodes = 0;
    int mLeafNodes = 0;
    int mMaxDepth = 0;
    long long mSumDepth = 0;
  };
  TreeStats stats;

  void CountStats(SBVHnode *node, int depth, TreeStats &stats);

  // --- METHODS ---
public:
  // --- OVERRIDDEN PUBLIC FUNCTIONS ---
  virtual void BuildUp(const CObjectList &objlist) override;
  virtual EASDS_ID GetID() const override { return ID_BVHInsertionOpt; }

private:
  /** The orchestrating function of the algorithm.
   *  Drives the calling of subtasks. Implements the insertion-based
   *  optimization of a BVH.
   */
  void OptimizeBVH();

  /** Recursively traverses the tree to calculate the total SAH cost.
   * @param node The node to start calculation from (usually root)
   * @return The total cost
   */
  float CalculateSAHCost(SBVHnode *node);

  /** Helper for getting SA of a node (leaf or internal)
   * @param node The node to get SA for
   * @return Surface Area of the node
   */
  inline float GetNodeSA(SBVHnode *node)
  {
    if (!node) {
      return 0.0f;
    }

    if (node->GetType() == LEAF) {
      return node->obj->GetBox().SA2();
    }
    else {
      SBVHinterior *innerNode = (SBVHinterior *)node;
      return innerNode->bbox.SA2();
    }
  }

  /** Helper for getting AABB of a node (leaf or internal)
   * @param node The node to get AABB for
   * @return Axis-Aligned Bounding Box of the node
   */
  inline SBBox GetNodeAABB(SBVHnode *node)
  {
    if (!node) {
      return SBBox();
    }

    if (node->GetType() == LEAF) {
      return node->obj->GetBox();
    }
    else {
      SBVHinterior *innerNode = (SBVHinterior *)node;
      return innerNode->bbox;
    }
  }

  // --- STEP 1: SELECTING NODES TO REMOVE ---

  /** Recursively calculates the mcomb (defined in the paper) score for each
   * interior node and stores the largest ones in a min-heap.
   * @param[out] minHeap The min-heap to store the best nodes for optimization
   * @param[in] node The current node
   * @param[in] numUpdatedObjects Number of nodes to select for optimization
   * (calculate from this->K)
   */
  void FindLargestNodes(
      std::priority_queue<SBVHinterior *, std::vector<SBVHinterior *>,
                          ScoreCompare> &minHeap,
      SBVHnode *node, size_t numUpdatedObjects);

  /** Returns the nodes that have the biggest potential to be inserted
   * somewhere else.
   * @param root The root of the BVH
   * @return Vector of interior nodes to optimize
   */
  std::vector<CTDBVH::SBVHinterior *> SelectNodesToOptimize(SBVHinterior *root);

  /** Returns random nodes to be inserted
   * somewhere else.
   * @param root The root of the BVH
   * @return Vector of interior nodes to optimize
   */
  std::vector<CTDBVH::SBVHinterior *> SelectRandomNodesToOptimize(
      SBVHinterior *root);

  // Helper for recursive random selection
  void _SelectRandomNodesToOptimize(std::vector<CTDBVH::SBVHinterior *> &result,
                                    SBVHinterior *currNode, size_t &currIndex,
                                    std::set<size_t> &randomIndices);

  // Helper to count internal nodes
  int CountInternalNodes(SBVHnode *node)
  {
    if (!node || node->GetType() == LEAF)
      return 0;
    SBVHinterior *inner = (SBVHinterior *)node;
    return 1 + CountInternalNodes(inner->left) +
           CountInternalNodes(inner->right);
  }

  // --- STEP 2: REMOVAL OF NODES ---

  /** Removes the given node from the BVH, updating pointers accordingly.
   * @param node The node to remove
   * @return Struct holding the removed node, its children and parent
   */
  CInsertionBVH::ToBeReinserted RemoveNodes(SBVHinterior *node);

  // --- STEP 3: REINSERTING NODES ---

  /** Finds the best spot in the BVH to insert the given orphan node using
   * branch and bound. Uses priority queue mSearchQueue.
   * @param orphanNode The node to be reinserted
   * @return Pointer to best spot to insert the node at
   */
  CInsertionBVH::SBVHnode *BranchAndBound(SBVHnode *orphanNode);

  /** Inserts the given node at the given spot in the BVH, updating pointers
   * and AABBs accordingly.
   * @param spot The spot to insert the node at
   * @param node The node to insert
   * @param parent The parent of the node being inserted
   */
  void InsertNode(SBVHnode *spot, SBVHnode *node, SBVHinterior *parent);

  /** Refits AABBs from the given node up to the root.
   * @param node The node to start refitting from
   */
  void RefitAABBs(SBVHinterior *node);
};

__END_GOLEM_HEADER

#endif  // __CINSERTIONBVH_H__