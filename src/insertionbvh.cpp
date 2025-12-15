/** @file
    Implementation of insertion-based BVH optimization.
    @author Michal Pavlicek
    Class: CInsertionBVH
*/

#include "insertionbvh.h"

#include <iomanip>

#include "configg.h"
#include "environ.h"
#include "tdbvh.h"
#include "world.h"

__BEGIN_GOLEM_SOURCE

// Main build function including insertion-based optimization
void
CInsertionBVH::BuildUp(const CObjectList &objlist)
{
  STATUS << std::fixed << std::setprecision(0);

  _environment = &(world->_environment);

  _environment->GetFloat("InsertionOptimization.costTraversal", mCostTraversal);
  _environment->GetFloat("InsertionOptimization.costIntersection",
                         mCostIntersection);
  _environment->GetFloat("InsertionOptimization.kFactor", mKFactor);
  _environment->GetInt("InsertionOptimization.patienceTotal", mPatienceTotal);
  _environment->GetInt("InsertionOptimization.patienceRandom", mPatienceRandom);
  _environment->GetFloat("InsertionOptimization.improvementThreshold",
                         mImprovementThreshold);

  // calls the original BuildUp function from CTDBVH
  CTDBVH::gEnableLogging = false;
  CTDBVH::BuildUp(objlist);

  STATUS << "CTDBVH base build finished. Insertion-based optimization "
            "starting..."
         << endl;

  mTotalSAHCost = CalculateSAHCost(this->root);

  OptimizeBVH();

  STATUS << "SAH.Final= " << CalculateSAHCost(this->root) << endl;

  STATUS << std::setprecision(3);

  CountStats(this->root, 0, stats);
  size_t memBytes = (stats.mInnerNodes * sizeof(SBVHinterior)) +
                    (stats.mLeafNodes * sizeof(SBVHnode));
  float avgDepth =
      (stats.mLeafNodes > 0) ? (float)stats.mSumDepth / stats.mLeafNodes : 0.0f;

  STATUS << "\n================ REPORT STATISTICS ================" << endl;
  STATUS << "N_I= " << stats.mInnerNodes << endl;
  STATUS << "N_L= " << stats.mLeafNodes << endl;
  STATUS << "D_MAX= " << stats.mMaxDepth << endl;
  STATUS << "D_AVG= " << avgDepth << endl;
  STATUS << "M= " << memBytes / (1024.0f * 1024.0f) << " MB" << endl;
  STATUS << "===================================================" << endl;
}

// Main Insertion-based optimization function orchestrating the other methods
void
CInsertionBVH::OptimizeBVH()
{
  float bestSAHFound = mTotalSAHCost;
  unsigned int unimprovedIterationsCount = 0;
  SelectionType selectionType = eCost;

  int currentIteration = 0;

  cout << "OPTIMIZATION.iter=" << currentIteration
       << " OPTIMIZATION.SAH=" << mTotalSAHCost << endl;

  while (unimprovedIterationsCount < this->mPatienceTotal) {
    std::vector<CTDBVH::SBVHinterior *> candidates =
        selectionType == eCost
            ? SelectNodesToOptimize((SBVHinterior *)this->root)
            : SelectRandomNodesToOptimize((SBVHinterior *)this->root);

    for (SBVHinterior *node : candidates) {
      // node might have been removed already
      if (!node) {
        continue;
      }
      // optimized node cant be root
      if (node->parent == nullptr) {
        continue;
      }

      // remove and get the children, node and parent
      ToBeReinserted tbr = RemoveNodes(node);

      // first insert the bigger SA node
      if (GetNodeSA(tbr.mRight) > GetNodeSA(tbr.mLeft)) {
        std::swap(tbr.mLeft, tbr.mRight);
      }

      // find best spot for left child reinsertion
      SBVHnode *bestSpot = BranchAndBound(tbr.mLeft);
      InsertNode(bestSpot, tbr.mLeft, tbr.mNode);

      // find best spot for right child reinsertion
      bestSpot = BranchAndBound(tbr.mRight);
      InsertNode(bestSpot, tbr.mRight, tbr.mParent);
    }

    // mTotalSAHCost = CalculateSAHCost(this->root);
    currentIteration++;
    cout << "GRAPH_DATA " << currentIteration << " " << mTotalSAHCost << endl;

    mTotalSAHCost = CalculateSAHCost(this->root);

    float improvement = bestSAHFound - mTotalSAHCost;
    float threshold =
        bestSAHFound *
        mImprovementThreshold;  // ensures that bigger changes are happening
                                // and that the optimization is not stuck

    // Termination logic
    if (improvement > threshold) {
      bestSAHFound = mTotalSAHCost;
      unimprovedIterationsCount = 0;
      selectionType = eCost;
    }
    else {
      unimprovedIterationsCount++;
      if (unimprovedIterationsCount >= this->mPatienceRandom) {
        selectionType = eRandom;
      }
    }
  }
}

// Recursively calculates the total SAH cost of the BVH
float
CInsertionBVH::CalculateSAHCost(SBVHnode *node)
{
  if (!node) {
    return 0.0f;
  }

  if (node->GetType() == LEAF) {
    return 0.0f;
    // return area * primitives * mCostIntersection; // we only care about inner
  }

  SBVHinterior *innerNode = (SBVHinterior *)node;

  float cost = innerNode->bbox.SA2() * mCostTraversal;

  return cost + CalculateSAHCost(innerNode->left) +
         CalculateSAHCost(innerNode->right);
}

// Finds a number of nodes (determined by this->K) with largest mComb value
void
CInsertionBVH::FindLargestNodes(
    std::priority_queue<SBVHinterior *, std::vector<SBVHinterior *>,
                        ScoreCompare> &minHeap,
    SBVHnode *node, size_t numUpdatedObjects)
{
  if (!node || node->type == LEAF)
    return;

  SBVHinterior *innerNode = (SBVHinterior *)node;

  FindLargestNodes(minHeap, innerNode->left, numUpdatedObjects);
  FindLargestNodes(minHeap, innerNode->right, numUpdatedObjects);

  // calculations copied from the paper
  float sa = innerNode->bbox.SA2();
  float saLeft = GetNodeSA(innerNode->left);
  float saRight = GetNodeSA(innerNode->right);

  float mcomb, msum, marea, mmin;

  marea = sa;

  float saSum = saLeft + saRight;
  msum = saSum > 0.0f ? 2 * sa / saSum : 1.0f;

  float saMin = std::min(saLeft, saRight);
  mmin = saMin > 0.0f ? sa / saMin : 1.0f;

  mcomb = msum * marea * mmin;

  innerNode->mcomb = mcomb;

  // only keep num of nodes in the heap as needed
  if (minHeap.size() < numUpdatedObjects) {
    minHeap.push(innerNode);
  }
  else if (innerNode->mcomb > minHeap.top()->mcomb) {
    minHeap.pop();
    minHeap.push(innerNode);
  }
}

// Main function for selecting which nodes to optimize
std::vector<CTDBVH::SBVHinterior *>
CInsertionBVH::SelectNodesToOptimize(SBVHinterior *root)
{
  size_t numUpdatedObjects = this->countObjects * this->mKFactor;
  if (numUpdatedObjects < 10)
    numUpdatedObjects = 10 > this->countObjects ? this->countObjects : 10;

  std::priority_queue<SBVHinterior *, std::vector<SBVHinterior *>, ScoreCompare>
      minHeap;

  FindLargestNodes(minHeap, root, numUpdatedObjects);

  std::vector<SBVHinterior *> result;
  result.reserve(numUpdatedObjects);

  while (!minHeap.empty()) {
    result.push_back(minHeap.top());
    minHeap.pop();
  }

  // heap pops smallest first, reverse to get descending order (Worst First)
  std::reverse(result.begin(), result.end());

  return result;
}

// Function that chooses random nodes to optimize. Is used when PATIENCE_RANDOM
// number of iterations is reached
std::vector<CTDBVH::SBVHinterior *>
CInsertionBVH::SelectRandomNodesToOptimize(SBVHinterior *root)
{
  // k% of randomly selected nodes
  int numInternal = CountInternalNodes(root);
  size_t numRandomlySelected = numInternal * this->mKFactor;

  // generate numRandomlySelected numbers
  std::set<size_t> randomIndices;

  while (randomIndices.size() < numRandomlySelected) {
    size_t rand_Index = rand() % numInternal;
    randomIndices.insert(rand_Index);
  }

  std::vector<CTDBVH::SBVHinterior *> result;
  result.reserve(numRandomlySelected);
  size_t currIndex = 0;
  _SelectRandomNodesToOptimize(result, root, currIndex, randomIndices);
  return result;
}

// helper recursive for random selection
void
CInsertionBVH::_SelectRandomNodesToOptimize(
    std::vector<CTDBVH::SBVHinterior *> &result, SBVHinterior *currNode,
    size_t &currIndex, std::set<size_t> &randomIndices)
{
  // check if this node was randomly selected
  if (randomIndices.find(currIndex) != randomIndices.end()) {
    result.push_back(currNode);
  }

  if (currNode->left->GetType() != LEAF) {
    _SelectRandomNodesToOptimize(result, (SBVHinterior *)currNode->left,
                                 ++currIndex, randomIndices);
  }
  if (currNode->right->GetType() != LEAF) {
    _SelectRandomNodesToOptimize(result, (SBVHinterior *)currNode->right,
                                 ++currIndex, randomIndices);
  }
}

// Removes a node from the BVH and returns its children and parent for
// reinsertion
CInsertionBVH::ToBeReinserted
CInsertionBVH::RemoveNodes(SBVHinterior *node)
{
  ToBeReinserted removed;

  // update pointers
  SBVHinterior *parent = (SBVHinterior *)node->parent;

  SBVHinterior *grandparent = (SBVHinterior *)parent->parent;

  SBVHnode *sibling = (parent->left == node) ? parent->right : parent->left;

  if (grandparent) {
    if (grandparent->left == node->parent) {
      grandparent->left = sibling;
    }
    else {
      grandparent->right = sibling;
    }

    // update sibling parent
    if (sibling) {
      sibling->parent = grandparent;
    }

    // refit AABBs up to root
    RefitAABBs(grandparent);
  }
  else {
    // sibling becomes new root
    this->root = sibling;
    if (sibling) {
      sibling->parent = nullptr;
    }
  }

  // create the return struct
  removed.mParent = parent;
  removed.mNode = node;
  removed.mLeft = node->left;
  removed.mRight = node->right;

  return removed;
}

// branch and bound for finding the best insertion spot for a given node
CInsertionBVH::SBVHnode *
CInsertionBVH::BranchAndBound(SBVHnode *orphanNode)
{
  if (!orphanNode || !this->root)
    return nullptr;

  SBBox orphanBox = GetNodeAABB(orphanNode);
  float orphanSA = orphanBox.SA2();

  SBVHnode *bestSpot = nullptr;
  float bestCost = std::numeric_limits<float>::infinity();

  mSearchQueue.clear();

  // Comparator for min-heap
  auto cmp = [](const BranchBoundNode &a, const BranchBoundNode &b) {
    return a.mInducedCost > b.mInducedCost;
  };

  // Push root
  mSearchQueue.push_back({(SBVHnode *)this->root, 0.0f});

  while (!mSearchQueue.empty()) {
    std::pop_heap(mSearchQueue.begin(), mSearchQueue.end(), cmp);
    BranchBoundNode current = mSearchQueue.back();
    mSearchQueue.pop_back();

    if (current.mInducedCost + orphanSA >= bestCost) {
      break;  // the queue is full of same or worse costs
    }

    // calculations from the paper
    SBBox currBox = GetNodeAABB(current.mNode);
    SBBox combinedBox = currBox;
    combinedBox.Include(orphanBox);
    float combinedSA = combinedBox.SA2();
    float totalCost = current.mInducedCost + combinedSA;

    if (totalCost < bestCost) {
      bestCost = totalCost;
      bestSpot = current.mNode;
    }

    if (current.mNode->GetType() != LEAF) {
      SBVHinterior *innerNode = (SBVHinterior *)current.mNode;

      // calculations from the paper
      float mInducedCost =
          current.mInducedCost + combinedBox.SA2() - currBox.SA2();

      if (mInducedCost + orphanSA < bestCost) {
        mSearchQueue.push_back({innerNode->left, mInducedCost});
        std::push_heap(mSearchQueue.begin(), mSearchQueue.end(), cmp);
        mSearchQueue.push_back({innerNode->right, mInducedCost});
        std::push_heap(mSearchQueue.begin(), mSearchQueue.end(), cmp);
      }
    }
  }

  return bestSpot;
}

// Inserts a node at the given spot and refits AABBs up to root
void
CInsertionBVH::InsertNode(SBVHnode *spot, SBVHnode *node, SBVHinterior *parent)
{
  SBVHinterior *grandparent = (SBVHinterior *)spot->parent;

  // check whether spot isnt root
  if (grandparent) {
    if (grandparent->left == spot) {
      grandparent->left = parent;
    }
    else {
      grandparent->right = parent;
    }
  }
  else {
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

// Updates AABBs from the given node up to the root
void
CInsertionBVH::RefitAABBs(SBVHinterior *node)
{
  // check if we are past the root
  while (node != nullptr) {
    SBBox oldBBox = node->bbox;
    float oldSA = oldBBox.SA2();

    // recalculate new AABB from both children
    node->bbox = GetNodeAABB(node->left);
    node->bbox.Include(GetNodeAABB(node->right));
    float newSA = node->bbox.SA2();

    this->mTotalSAHCost += (newSA - oldSA) * mCostTraversal;

    // move up
    node = (SBVHinterior *)node->parent;
  }
}

void
CInsertionBVH::CountStats(SBVHnode *node, int depth, TreeStats &stats)
{
  if (!node)
    return;

  if (depth > stats.mMaxDepth)
    stats.mMaxDepth = depth;

  if (node->type == LEAF) {
    stats.mLeafNodes++;
    stats.mSumDepth += depth;
  }
  else {
    stats.mInnerNodes++;
    CountStats(((CTDBVH::SBVHinterior *)node)->left, depth + 1, stats);
    CountStats(((CTDBVH::SBVHinterior *)node)->right, depth + 1, stats);
  }
}

__END_GOLEM_SOURCE