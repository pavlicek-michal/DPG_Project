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

    STATUS << "CTDBVH base build finished. Optimization should start here "
              "eventually."
           << endl;

    STATUS << "Starting SAH cost calculation." << endl;

    total_sah_cost = CalculateSAHCost(this->root);

    OptimizeBVH();

    // cost after
    STATUS << "Final SAH cost: " << CalculateSAHCost(this->root) << endl;
}

void CInsertionBVH::OptimizeBVH() {
    float best_cost = total_sah_cost;
    unsigned int unimproved_count = 0;
    STATUS << "Initial SAH cost: " << best_cost << endl;

    SelectionType selection_type = COST;
    while (unimproved_count < this->patience_total) {
        std::vector<CTDBVH::SBVHinterior*> to_optimize =
            selection_type == COST
                ? SelectNodesToOptimize((SBVHinterior*)this->root)
                : SelectRandomNodesToOptimize((SBVHinterior*)this->root);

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

            ToBeReinserted tbr = RemoveNodes(node);

            // first insert the bigger SA node
            if (GetNodeSA(tbr.right) > GetNodeSA(tbr.left)) {
                std::swap(tbr.left, tbr.right);
            }

            SBVHnode* best_spot = FindBestSpot(tbr.left);

            InsertNode(tbr.left, tbr.node, best_spot);

            best_spot = FindBestSpot(tbr.right);

            InsertNode(
                tbr.right, tbr.parent,
                best_spot);  // TODO: Note: Assuming tbr.parent is the correct
                             // node holder here based on your logic
        }

        if (total_sah_cost < best_cost) {
            best_cost = total_sah_cost;
            unimproved_count = 0;
            selection_type = COST;
        } else {
            unimproved_count++;
            if (unimproved_count >= this->patience_random) {
                selection_type = RANDOM;
            }
        }
    }

    cout << "SAH before compaction: " << best_cost << endl;
}

void CInsertionBVH::InsertNode(SBVHnode* node, SBVHinterior* parent,
                               SBVHnode* spot) {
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
        this->root = parent;  // TODO: check if correct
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
        SBBox old_bbox = node->bbox;
        float old_sa = old_bbox.SA2();

        // recalculate new AABB from both children
        node->bbox = GetNodeAABB(node->left);
        node->bbox.Include(GetNodeAABB(node->right));
        float new_sa = node->bbox.SA2();

        this->total_sah_cost += (new_sa - old_sa);

        // move up
        node = (SBVHinterior*)node->parent;
    }
}

CInsertionBVH::SBVHnode* CInsertionBVH::FindBestSpot(SBVHnode* orphan_node) {
    if (!orphan_node || !this->root) return nullptr;

    SBBox orphan_box = GetNodeAABB(orphan_node);
    float orphan_sa = orphan_box.SA2();

    SBVHnode* best_spot = nullptr;
    float best_cost = std::numeric_limits<float>::infinity();

    m_search_queue.clear();

    auto cmp = [](const BranchBoundNode& a, const BranchBoundNode& b) {
        return a.induced_cost > b.induced_cost;
    };

    // Push root
    m_search_queue.push_back({(SBVHnode*)this->root, 0.0f});

    while (!m_search_queue.empty()) {
        std::pop_heap(m_search_queue.begin(), m_search_queue.end(), cmp);
        BranchBoundNode current = m_search_queue.back();
        m_search_queue.pop_back();

        if (current.induced_cost + orphan_sa >= best_cost) {
            break;  // the queue is full of same or worse costs
        }

        SBBox curr_box = GetNodeAABB(current.node);
        SBBox combined_box = curr_box;
        combined_box.Include(orphan_box);
        float combined_sa = combined_box.SA2();

        float total_cost = current.induced_cost + combined_sa;

        if (total_cost < best_cost) {
            best_cost = total_cost;
            best_spot = current.node;
        }

        if (current.node->GetType() != LEAF) {
            SBVHinterior* inner_node = (SBVHinterior*)current.node;

            float next_induced_cost =
                current.induced_cost + combined_box.SA2() - curr_box.SA2();

            if (next_induced_cost + orphan_sa < best_cost) {
                m_search_queue.push_back({inner_node->left, next_induced_cost});
                std::push_heap(m_search_queue.begin(), m_search_queue.end(),
                               cmp);
                m_search_queue.push_back(
                    {inner_node->right, next_induced_cost});
                std::push_heap(m_search_queue.begin(), m_search_queue.end(),
                               cmp);
            }
        }
    }

    return best_spot;
}

CInsertionBVH::ToBeReinserted CInsertionBVH::RemoveNodes(SBVHinterior* node) {
    ToBeReinserted removed;

    // update pointers
    SBVHinterior* parent = (SBVHinterior*)node->parent;

    SBVHinterior* grandparent = (SBVHinterior*)parent->parent;

    SBVHnode* sibling = (parent->left == node) ? parent->right : parent->left;

    if (grandparent) {
        if (grandparent->left == node->parent) {
            grandparent->left = sibling;
        } else {
            grandparent->right = sibling;
        }

        // update sibling parent
        if (sibling) {
            sibling->parent = grandparent;
        }

        // refit AABBs up to root
        RefitAABBs(grandparent);
    } else {
        // sibling becomes new root
        this->root = sibling;
        if (sibling) {
            sibling->parent = nullptr;
        }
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

void CInsertionBVH::calculateMComb(
    SBVHnode* node,
    std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>,
                        ScoreCompare>& min_heap,
    size_t numUpdatedObjects) {
    if (!node || node->type == LEAF) return;

    SBVHinterior* inner_node = (SBVHinterior*)node;

    calculateMComb(inner_node->left, min_heap, numUpdatedObjects);
    calculateMComb(inner_node->right, min_heap, numUpdatedObjects);

    float sa = inner_node->bbox.SA2();
    float sa_left = GetNodeSA(inner_node->left);
    float sa_right = GetNodeSA(inner_node->right);

    float mcomb, msum, marea, mmin;

    marea = sa;

    float sa_sum = sa_left + sa_right;
    msum = sa_sum > 0.0f ? 2 * sa / sa_sum : 1.0f;

    float sa_min = std::min(sa_left, sa_right);
    mmin = sa_min > 0.0f ? sa / sa_min : 1.0f;

    mcomb = msum * marea * mmin;

    inner_node->mcomb = mcomb;

    if (min_heap.size() < numUpdatedObjects) {
        min_heap.push(inner_node);
    } else if (inner_node->mcomb > min_heap.top()->mcomb) {
        min_heap.pop();
        min_heap.push(inner_node);
    }
}

std::vector<CTDBVH::SBVHinterior*> CInsertionBVH::SelectNodesToOptimize(
    SBVHinterior* root) {
    size_t numUpdatedObjects = this->countObjects * this->k;
    if (numUpdatedObjects < 10) numUpdatedObjects = 10;

    std::priority_queue<SBVHinterior*, std::vector<SBVHinterior*>, ScoreCompare>
        min_heap;

    calculateMComb(root, min_heap, numUpdatedObjects);

    std::vector<SBVHinterior*> result;
    result.reserve(numUpdatedObjects);

    while (!min_heap.empty()) {
        result.push_back(min_heap.top());
        min_heap.pop();
    }

    // The heap pops smallest first, so we reverse to get Descending Order
    // (Best First)
    // TODO: are we sure?
    std::reverse(result.begin(), result.end());

    return result;
}

std::vector<CTDBVH::SBVHinterior*> CInsertionBVH::SelectRandomNodesToOptimize(
    SBVHinterior* root) {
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

void CInsertionBVH::_SelectRandomNodesToOptimize(
    SBVHinterior* curr_node, size_t& curr_index,
    std::set<size_t>& random_indices,
    std::vector<CTDBVH::SBVHinterior*>& result) {
    // check if this node was randomly selected
    if (random_indices.find(curr_index) != random_indices.end()) {
        result.push_back(curr_node);
    }

    if (curr_node->left->GetType() != LEAF) {
        _SelectRandomNodesToOptimize((SBVHinterior*)curr_node->left,
                                     ++curr_index, random_indices, result);
    }
    if (curr_node->right->GetType() != LEAF) {
        _SelectRandomNodesToOptimize((SBVHinterior*)curr_node->right,
                                     ++curr_index, random_indices, result);
    }
}

__END_GOLEM_SOURCE