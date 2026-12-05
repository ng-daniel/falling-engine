#include "engine/physics/bvh.h"
#include "engine/debug/logger.h"
#include "engine/ecs/ecs_runtime_id.h"
#include <algorithm>
#include <cstdint>
#include <glm/common.hpp>
#include <queue>
#include <stack>
#include <vector>

BVH::BVH() {
    LinkFreeRange(0, static_cast<BVHIndex>(nodes.size()));
}

bool BVH::IsLeaf(BVHIndex nodeIndex) const {
    const BVHNode& node = nodes[nodeIndex];
    return node.leftChild == INVALID_BVH_INDEX && 
        node.rightChild == INVALID_BVH_INDEX;
}

/**
 * @brief Hooks up parent child pointers in the implicit free list for nodes
 * [begin, end) and makes begin the head. Only valid when the free list is empty
 * (construction or growth).
 */
void BVH::LinkFreeRange(BVHIndex begin, BVHIndex end) {
    for (BVHIndex i = begin; i < end; ++i) {
        nodes[i].parent = i > begin ? i - 1 : INVALID_BVH_INDEX;
        nodes[i].leftChild = INVALID_BVH_INDEX;
        nodes[i].rightChild = i + 1 < end ? i + 1 : INVALID_BVH_INDEX;
    }
    freeListHead = begin;
}

/**
 * @brief Doubles the node pool. Called when the free list is exhausted.
 */
void BVH::Grow() {
    const BVHIndex oldSize = static_cast<BVHIndex>(nodes.size());
    nodes.resize(static_cast<size_t>(oldSize) * 2);
    LinkFreeRange(oldSize, static_cast<BVHIndex>(nodes.size()));
}

/**
 * @brief Allocates a node from the implicit free list
 * Does NOT do any insertion stuff, that is handled separately in Insert()
 * 
 * @param bounds 
 * @return BVHIndex 
 */
BVHIndex BVH::AllocateNode(const AABB& bounds) {
    if (freeListHead == INVALID_BVH_INDEX) {
        Grow();
    }
    BVHIndex nodeIndex = freeListHead;
    BVHNode& node = nodes[nodeIndex];

    freeListHead = node.rightChild; // move head to next free node
    if (freeListHead != INVALID_BVH_INDEX) {
        nodes[freeListHead].parent = INVALID_BVH_INDEX;        
    }

    node.bounds = bounds;
    node.parent = INVALID_BVH_INDEX;
    node.leftChild = INVALID_BVH_INDEX;
    node.rightChild = INVALID_BVH_INDEX;
    node.height = 0;
    node.isFree = false;
    
    nodeCount++;

    return nodeIndex;
}

/**
 * @brief Frees a node and adds it back to the front of the implicit free list
 * Add to the front so we don't just keep shifting the head backwards
 * this keeps most free nodes towards the low-index part of the array,
 * even if it starts to get fragmented
 *
 * also increments generation version so we can identify outdated
 * BVHNode handle references
 * 
 * @param nodeIndex 
 * @return BVHIndex 
 */
void BVH::FreeNode(BVHIndex nodeIndex) {
    if (nodeIndex == INVALID_BVH_INDEX) {
        return;
    }
    BVHNode& node = nodes[nodeIndex];
    if (node.isFree) {
        return;
    }

    node.parent = INVALID_BVH_INDEX;
    node.leftChild = INVALID_BVH_INDEX;
    node.rightChild = freeListHead;

    if (freeListHead != INVALID_BVH_INDEX) {
        nodes[freeListHead].parent = nodeIndex;
    }
    freeListHead = nodeIndex;
    
    node.entityId = INVALID_ECS_RID;
    node.isFree = true;
    node.generation++;

    nodeCount--;
    
    return;
}


/// SURFACE AREA OPS
/// ---------------------------

AABB Union(const AABB& a, const AABB& b) {
    return AABB{
        glm::min(a.min, b.min),
        glm::max(a.max, b.max)
    };
}

float SA(const AABB& bounds) {
    glm::vec3 dim = bounds.max - bounds.min; // width, height, depth
    return 2.0f * (dim.x * dim.y + dim.y * dim.z + dim.z * dim.x);
}

namespace {

    /// COST FUNCTIONS
    /// --------------------------

    /**
    * @brief Computes inhereted cost
    * 
    * @param request The AABB we want to insert
    * @param node The node we want to add to the accumulated inherited cost
    * @param prevInherited The previously computed inherited cost, which
    * consists of every ancestor above node
    * @return float 
    */
    float InheritedCost(const AABB& request, const AABB& node, float prevInherited) {
        return SA(Union(node, request)) - SA(node) + prevInherited;
    }

    /**
    * @brief Compute exact surface area cost for inserting new AABB into the BVH at the given node
    * 
    * @param request
    * @param node 
    * @param inheritedCost
    * @return float 
    */
    float DirectCost(const AABB& request, const AABB& node) {
        return SA(Union(request, node));
    }

    /**
    * @brief Cost = Cost of creating a new internal node and
    * updating all the nodes, starting from current node's parent
    * 
    * @param request 
    * @param node 
    * @param prevInherited the inherited cost of node's ancestors,
    * since insertting at this point makes "node" a child of the new internal node
    * @return float 
    */
    float Cost(const AABB& request, const AABB& node, const float prevInherited) {
        return DirectCost(request, node) + prevInherited;
    }

    /**
    * @brief Computes lower bound for the cost within the subtree
    * rooted at node.
    *
    * Any cost in the subtree at node cannot be lower than
    * if there was an existing AABB leaf exactly the dimensions 
    * of our request. 
    * 
    * @param request
    * @param inheritedCost 
    * @return float 
    */
    float GetCostLower(const AABB& request, float inheritedCost) {
        return SA(request) + inheritedCost;
    }

    /// INSERTION PRIORITY QUEUE STRUCTS
    /// ----------------------------------------

    struct InsQueueEntry {
        BVHIndex index;
        float inheritedCost;
        float cost;
    };
    struct CompareQueueEntries {
        bool operator()(const InsQueueEntry& q1, const InsQueueEntry& q2) {
            // defines a min heap, return true if q1 should bubble down
            return q1.cost > q2.cost;
        }
    };

}

/**
 * @brief 3 steps:
 * 1. Find the best option for a sibling to insert into.
 * 2. Modify the tree to insert the sibling.
 * 3. Refit Ancestor AABBs.
 * 
 * @param id 
 * @param request 
 */
void BVH::Insert(ECS_RID id, const AABB& req) {
    if (handles.contains(id)) {
        Logger::Error("BVH::Insert", "ECS runtime ID already exists in the tree/handle mapping.");
        return;
    }

    // request is the tight AABB, convert to fat aabb before insertion
    AABB request = BVH::ComputeFatAABB(req);
    
    // empty tree case
    if (rootIndex == INVALID_BVH_INDEX) {
        rootIndex = AllocateNode(request);
        if (rootIndex == INVALID_BVH_INDEX) {
            Logger::Error("BVH::Insert", "Allocate node failed.");
            return;
        }
        handles.emplace(id, BVHNodeHandle{
            rootIndex,
            nodes[rootIndex].generation
        });
        nodes[rootIndex].entityId = id;    
        return;
    }
    
    /// PHASE 1: FIND BEST INSERTION SPOT
    /// ------------------------------------------------------

    float bestCost = std::numeric_limits<float>::max();
    BVHIndex bestIndex = INVALID_BVH_INDEX;
    
    std::priority_queue<InsQueueEntry, std::vector<InsQueueEntry>, CompareQueueEntries> queue;

    InsQueueEntry rootEntry = {
        rootIndex,
        0.0f,
        Cost(request, nodes[rootIndex].bounds, 0.0f)
    };
    queue.push(rootEntry);

    while (!queue.empty()) {
        InsQueueEntry curr = queue.top();
        queue.pop();

        if (curr.cost < bestCost) {
            bestCost = curr.cost;
            bestIndex = curr.index;
        } 
        
        // determine if it's worth it to explore this node's subtree

        AABB& currentBounds = nodes[curr.index].bounds;
        float newInheritedCost = InheritedCost(
            request,
            currentBounds,
            curr.inheritedCost
        );
        float subtreeLowerBound = GetCostLower(
            request,
            newInheritedCost
        );
        if (!IsLeaf(curr.index) && subtreeLowerBound < bestCost) {    
            
            // enqueue children if worthy

            BVHIndex leftIndex = nodes[curr.index].leftChild;
            InsQueueEntry leftChild = {
                leftIndex,
                newInheritedCost,
                Cost(request, nodes[leftIndex].bounds, newInheritedCost)
            };
            
            BVHIndex rightIndex = nodes[curr.index].rightChild;
            InsQueueEntry rightChild = {
                rightIndex,
                newInheritedCost,
                Cost(request, nodes[rightIndex].bounds, newInheritedCost)
            };

            queue.push(leftChild);
            queue.push(rightChild);
        }
    }

    /// PHASE 2: MODIFY TREE TO ADD NODE
    /// -----------------------------------------

    AABB parentBounds = Union(request, nodes[bestIndex].bounds);
    
    BVHIndex newParentIndex = AllocateNode(parentBounds);
    if (newParentIndex == INVALID_BVH_INDEX) {
        Logger::Error("BVH::Insert", "Allocation failed.");
        return;
    }
    BVHIndex requestIndex = AllocateNode(request);
    if (requestIndex == INVALID_BVH_INDEX) {
        Logger::Error("BVH::Insert", "Allocation failed.");
        FreeNode(newParentIndex);
        return;
    }

    // take node references only after both allocations, since AllocateNode may grow the pool
    BVHNode& newParentNode = nodes[newParentIndex];
    BVHNode& siblingNode = nodes[bestIndex];
    BVHNode& requestNode = nodes[requestIndex];

    BVHIndex oldParentIndex = siblingNode.parent;
    
    newParentNode.parent = siblingNode.parent;
    newParentNode.leftChild = bestIndex;
    newParentNode.rightChild = requestIndex;
    siblingNode.parent = newParentIndex;
    requestNode.parent = newParentIndex;
    
    if (oldParentIndex == INVALID_BVH_INDEX) {
        rootIndex = newParentIndex;
    }
    else {
        BVHNode& oldParentNode = nodes[oldParentIndex];
        if (oldParentNode.leftChild == bestIndex) {
            oldParentNode.leftChild = newParentIndex;
        }
        else if (oldParentNode.rightChild == bestIndex) {
            oldParentNode.rightChild = newParentIndex;
        }
        else {
            Logger::Error("BVH::Insert", "Invalid BVH tree.");
        }
    }

    /// PHASE 3: REFIT AND ROTATE ANCESTORS
    /// -----------------------------------------

    RefitAndOptimize(newParentIndex);

    // mini phase 4: ecs mapping
    
    handles.emplace(id, BVHNodeHandle{
        requestIndex,
        requestNode.generation
    });
    nodes[requestIndex].entityId = id;    

    // done!
    return;
}

/// REMOVAL
/// -----------------------------------------

/**
 * @brief Removes the leaf for id by freeing its parent and replacing it's position
 * with the sibling that wasn't removed. Also refits and rotates ancestors to maintain
 * an optimized tree.
 *
 * @param id
 */
void BVH::Remove(ECS_RID id) {
    auto it = handles.find(id);
    if (it == handles.end()) {
        Logger::Error("BVH::Remove", "ECS runtime ID not found in the tree/handle mapping.");
        return;
    }

    const BVHNodeHandle handle = it->second;
    handles.erase(it);

    const BVHIndex leafIndex = handle.index;
    if (leafIndex >= nodes.size() ||
        nodes[leafIndex].isFree ||
        nodes[leafIndex].generation != handle.generation ||
        !IsLeaf(leafIndex)) {
        Logger::Error("BVH::Remove", "Stale or invalid BVH handle.");
        return;
    }

    if (leafIndex == rootIndex) {
        FreeNode(leafIndex);
        rootIndex = INVALID_BVH_INDEX;
        return;
    }

    const BVHIndex parentIndex = nodes[leafIndex].parent;
    const BVHIndex grandparentIndex = nodes[parentIndex].parent;
    const BVHIndex siblingIndex = nodes[parentIndex].leftChild == leafIndex
        ? nodes[parentIndex].rightChild
        : nodes[parentIndex].leftChild;

    // sibling takes the parent's place
    nodes[siblingIndex].parent = grandparentIndex;
    if (grandparentIndex == INVALID_BVH_INDEX) {
        rootIndex = siblingIndex;
    }
    else {
        BVHNode& grandparent = nodes[grandparentIndex];
        if (grandparent.leftChild == parentIndex) {
            grandparent.leftChild = siblingIndex;
        }
        else {
            grandparent.rightChild = siblingIndex;
        }
    }

    FreeNode(parentIndex);
    FreeNode(leafIndex);

    RefitAndOptimize(grandparentIndex);
}


/// REFIT + ROTATIONS
/// -----------------------------------------

/**
 * @brief Recomputes an internal node's bounds and height from its children.
 */
void BVH::Refit(BVHIndex nodeIndex) {
    BVHNode& node = nodes[nodeIndex];
    const BVHNode& left = nodes[node.leftChild];
    const BVHNode& right = nodes[node.rightChild];
    node.bounds = Union(left.bounds, right.bounds);
    node.height = static_cast<uint16_t>(1 + std::max(left.height, right.height));
}

/**
 * @brief Swaps aunt (a child of nodeIndex) with nephew (a grandchild of
 * nodeIndex under the other child). No allocation: leaf indices, and
 * therefore handles, are preserved.
 *
 * Only the nephew's old parent changes bounds. nodeIndex covers the same
 * leaves before and after, so only its height needs updating.
 */
void BVH::SwapAuntNephew(BVHIndex nodeIndex, BVHIndex aunt, BVHIndex nephew) {
    BVHNode& node = nodes[nodeIndex];
    const BVHIndex pivotIndex = nodes[nephew].parent;
    BVHNode& pivot = nodes[pivotIndex];

    if (node.leftChild == aunt) {
        node.leftChild = nephew;
    }
    else {
        node.rightChild = nephew;
    }
    nodes[nephew].parent = nodeIndex;

    if (pivot.leftChild == nephew) {
        pivot.leftChild = aunt;
    }
    else {
        pivot.rightChild = aunt;
    }
    nodes[aunt].parent = pivotIndex;

    Refit(pivotIndex);
    node.height = static_cast<uint16_t>(
        1 + std::max(nodes[node.leftChild].height, nodes[node.rightChild].height)
    );
}

/**
 * @brief Applies the single child<->grandchild swap that most reduces
 * surface area, if any reduces it at all.
 * Checks all pairs of child + opposite grandchild pairs, aka aunt/nephew pairs
 */
void BVH::Rotate(BVHIndex nodeIndex) {
    if (IsLeaf(nodeIndex) || nodes[nodeIndex].height < 2) {
        return;
    }

    const BVHIndex b = nodes[nodeIndex].leftChild;
    const BVHIndex c = nodes[nodeIndex].rightChild;

    float bestGain = 0.0f;
    BVHIndex bestaunt = INVALID_BVH_INDEX;
    BVHIndex bestNephew = INVALID_BVH_INDEX;

    auto consider = [&](BVHIndex aunt, BVHIndex nephew, float gain) {
        if (gain > bestGain) {
            bestGain = gain;
            bestaunt = aunt;
            bestNephew = nephew;
        }
    };

    if (!IsLeaf(c)) {
        const BVHIndex f = nodes[c].leftChild;
        const BVHIndex g = nodes[c].rightChild;
        const float areaC = SA(nodes[c].bounds);
        consider(b, f, areaC - SA(Union(nodes[b].bounds, nodes[g].bounds)));
        consider(b, g, areaC - SA(Union(nodes[b].bounds, nodes[f].bounds)));
    }
    if (!IsLeaf(b)) {
        const BVHIndex d = nodes[b].leftChild;
        const BVHIndex e = nodes[b].rightChild;
        const float areaB = SA(nodes[b].bounds);
        consider(c, d, areaB - SA(Union(nodes[c].bounds, nodes[e].bounds)));
        consider(c, e, areaB - SA(Union(nodes[c].bounds, nodes[d].bounds)));
    }

    if (bestaunt != INVALID_BVH_INDEX) {
        SwapAuntNephew(nodeIndex, bestaunt, bestNephew);
    }
}

/**
 * @brief Walks from start to the root, refitting each ancestor and
 * performing at most one rotation per node.
 */
void BVH::RefitAndOptimize(BVHIndex start) {
    BVHIndex current = start;
    while (current != INVALID_BVH_INDEX) {
        Refit(current);
        Rotate(current);
        current = nodes[current].parent;
    }
}


/// DIAGNOSTICS
/// -----------------------------------------

int BVH::Height() const {
    return rootIndex == INVALID_BVH_INDEX ? -1 : nodes[rootIndex].height;
}

namespace {
    bool BoundsEqual(const AABB& a, const AABB& b) {
        return a.min == b.min && a.max == b.max;
    }
}

/**
 * @brief Determines if the curret BVH tree is valid
 * 
 * @return true 
 * @return false 
 */
bool BVH::Validate() const {
    if (rootIndex == INVALID_BVH_INDEX) {
        if (nodeCount != 0 || !handles.empty()) {
            Logger::Error("BVH::Validate", "Empty tree has live nodes or handles.");
            return false;
        }
        return true;
    }
    if (nodes[rootIndex].parent != INVALID_BVH_INDEX) {
        Logger::Error("BVH::Validate", "Root has a parent.");
        return false;
    }

    uint32_t reachable = 0;
    uint32_t leafCount = 0;
    std::vector<BVHIndex> stack;
    stack.push_back(rootIndex);

    while (!stack.empty()) {
        const BVHIndex index = stack.back();
        stack.pop_back();

        if (index >= nodes.size() || nodes[index].isFree) {
            Logger::Error("BVH::Validate", "Reachable node is free or out of range.");
            return false;
        }
        ++reachable;
        if (reachable > nodeCount) {
            Logger::Error("BVH::Validate", "More reachable nodes than allocated (cycle?).");
            return false;
        }

        const BVHNode& node = nodes[index];
        const bool hasLeft = node.leftChild != INVALID_BVH_INDEX;
        const bool hasRight = node.rightChild != INVALID_BVH_INDEX;

        if (!hasLeft && !hasRight) {
            ++leafCount;
            if (node.height != 0) {
                Logger::Error("BVH::Validate", "Leaf has non-zero height.");
                return false;
            }
            auto it = handles.find(node.entityId);
            if (node.entityId == INVALID_ECS_RID || it == handles.end() ||
                it->second.index != index || it->second.generation != node.generation) {
                Logger::Error("BVH::Validate", "Leaf does not match its handle.");
                return false;
            }
            continue;
        }
        if (hasLeft != hasRight) {
            Logger::Error("BVH::Validate", "Internal node has exactly one child.");
            return false;
        }

        const BVHNode& left = nodes[node.leftChild];
        const BVHNode& right = nodes[node.rightChild];
        if (left.parent != index || right.parent != index) {
            Logger::Error("BVH::Validate", "Child parent pointer mismatch.");
            return false;
        }
        if (!BoundsEqual(node.bounds, Union(left.bounds, right.bounds))) {
            Logger::Error("BVH::Validate", "Internal bounds are not the union of children.");
            return false;
        }
        if (node.height != 1 + std::max(left.height, right.height)) {
            Logger::Error("BVH::Validate", "Internal node height is incorrect.");
            return false;
        }

        stack.push_back(node.leftChild);
        stack.push_back(node.rightChild);
    }

    if (reachable != nodeCount) {
        Logger::Error("BVH::Validate", "Reachable node count does not match nodeCount.");
        return false;
    }
    if (leafCount != handles.size()) {
        Logger::Error("BVH::Validate", "Leaf count does not match handle count.");
        return false;
    }
    return true;
}

namespace {
    /**
    * @brief Does outer completely encapsulate inner?
    */
    bool WithinBounds(const AABB& outer, const AABB& inner) {
        return outer.min.x <= inner.min.x && outer.min.y <= inner.min.y && outer.min.z <= inner.min.z &&
            outer.max.x >= inner.max.x && outer.max.y >= inner.max.y && outer.max.z >= inner.max.z;
    }

    /*
    * @brief Do a and b overlap?
    */
    bool Overlaps(const AABB& a, const AABB& b) {
        return a.min.x <= b.max.x && a.max.x >= b.min.x &&
            a.min.y <= b.max.y && a.max.y >= b.min.y &&
            a.min.z <= b.max.z && a.max.z >= b.min.z;
    }
}

void BVH::Move(ECS_RID id, const AABB& newBounds) {
    auto it = handles.find(id);
    if (it == handles.end()) {
        Logger::Error("BVH::Move", "Handle not found.");
        return;
    }
    BVHNodeHandle handle = it->second;
    BVHIndex nodeIndex = handle.index;
    BVHNode& node = nodes[nodeIndex];
    if (node.isFree) {
        Logger::Error("BVH::Move", "Node is free.");
        return;
    }
    if (handle.generation != node.generation) {
        Logger::Error("BVH::Move", "Generation mismatch.");
        return;
    }
    
    if (WithinBounds(node.bounds, newBounds)) {
        // new bounds are still within the fat AABB, no need to update
        return;
    }

    // otherwise update the node's bounds and refit the trees
    Remove(id);
    Insert(id, newBounds); // Insert pads to the fat AABB
}

/**
 * @brief Appends all leafs overlapping with bounds to results.
 * Does not delete anything existing within results.
 * 
 * @param bounds 
 * @param results 
 */
void BVH::Query(const AABB& bounds, std::vector<ECS_RID>& results) {
    if (rootIndex == INVALID_BVH_INDEX) {
        return;
    }

    std::vector<BVHIndex> stack;
    stack.push_back(rootIndex);

    while (!stack.empty()) {
        BVHIndex index = stack.back();
        stack.pop_back();
        const BVHNode& node = nodes[index];

        if (node.isFree) {
            continue;
        }

        if (!Overlaps(node.bounds, bounds)) {
            continue;
        }

        if (IsLeaf(index)) {
            results.push_back(node.entityId);
        } else {
            stack.push_back(node.leftChild);
            stack.push_back(node.rightChild);
        }
    }
}

/**
 * @brief Appends all leafs overlapping with bounds to results.
 * Does not delete anything existing within results.
 * 
 * @param bounds 
 * @param results 
 */
void BVH::QueryPairs(ECS_RID id, std::vector<std::tuple<ECS_RID, ECS_RID>>& results) {
    if (rootIndex == INVALID_BVH_INDEX) {
        return;
    }
    if (handles.find(id) == handles.end()) {
        return;
    }
    AABB bounds = nodes[handles[id].index].bounds;
    std::vector<BVHIndex> stack;
    stack.push_back(rootIndex);

    while (!stack.empty()) {
        BVHIndex index = stack.back();
        stack.pop_back();
        const BVHNode& node = nodes[index];

        if (node.isFree) {
            continue;
        }

        if (!Overlaps(node.bounds, bounds)) {
            continue;
        }

        if (IsLeaf(index)) {
            if (node.entityId <= id) {
                continue; // skip pairs where the other entity ID is less than or equal to the current ID
                          // avoids duplicate pairs and self-pairs
            }
            results.push_back({id, node.entityId});
        } else {
            stack.push_back(node.leftChild);
            stack.push_back(node.rightChild);
        }
    }
}