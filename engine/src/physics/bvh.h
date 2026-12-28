#pragma once

#include "falling/entities/entity_index.h"
#include "physics/physics_structures.h"
#include <glm/vec3.hpp>
#include <cstdint>
#include <optional>
#include <queue>
#include <unordered_map>
#include <vector>

namespace falling {

// my father: https://box2d.org/files/ErinCatto_DynamicBVH_Full.pdf

using BVHIndex = uint32_t;
constexpr BVHIndex INVALID_BVH_INDEX = BVHIndex(-1);

struct AABB {
    glm::vec3 min = glm::vec3(0.0f);
    glm::vec3 max = glm::vec3(0.0f);
};

struct BVHNodeHandle {
    BVHIndex index;
    uint32_t generation; // invalid checking
};

struct BVHNode {
    EntityIndex entityId = INVALID_ENTITY_INDEX;
    AABB bounds;

    BVHIndex parent = INVALID_BVH_INDEX;        // parent if active, free list prev if free
    BVHIndex leftChild = INVALID_BVH_INDEX;     // left child if active, N/A if free
    BVHIndex rightChild = INVALID_BVH_INDEX;    // right child if active, free list next if free

    uint32_t generation = 0;
    uint16_t height = 0;                        // leaf = 0, internal = 1 + max(child heights)
    bool isFree = true;
    bool moved = false;                         // leaf is in the move buffer (fat AABB changed since the last UpdatePairs)
};

class BVH {
public:
    BVH();
    ~BVH() {}

    /**
     * @brief Pads aabb by FAT_AABB_MARGIN on every side
     * also introduces displacement based padding to account for motion over the next tick
     */
    static AABB ComputeFatAABB(AABB aabb, glm::vec3 displacement = glm::vec3(0.0f)) {
        aabb.min -= glm::vec3(FAT_AABB_MARGIN);
        aabb.max += glm::vec3(FAT_AABB_MARGIN);
        const glm::vec3 d = DISPLACEMENT_MULTIPLIER * displacement;
        for (int i = 0; i < 3; ++i) {
            if (d[i] < 0.0f) {
                aabb.min[i] += d[i];
            }
            else {
                aabb.max[i] += d[i];
            }
        }
        return aabb;
    }

    void Insert(EntityIndex id, const AABB& tight);
    void Remove(EntityIndex id);
    void Move(EntityIndex id, const AABB& tight, glm::vec3 displacement = glm::vec3(0.0f));
    void Query(const AABB& bounds, std::vector<EntityIndex>& results);

    /**
     * @brief Queries every leaf whose fat AABB changed (inserted or reinserted) since the
     * last call against the tree, then empties the move buffer.
     *
     * @param outPairs every fat AABB overlap involving at least one moved leaf, each exactly once.
     * @param outMoved the ids of the moved leaves that are still in the tree.
     * Clear both these output arrays first, purely output no input
     * 
     * @note Pairs between two leaves that did not move are not reported,
     * since this means their fat AABBs have not changed ie. no possible new overlap pair
     */
    void UpdatePairs(std::vector<ColliderPair>& outPairs, std::vector<EntityIndex>& outMoved);

    // read-only diagnostics
    bool Validate() const;  // checks structural invariants, logs the first violation found
    int Height() const;     // height of the root, -1 if empty
    std::optional<AABB> GetFatAABB(EntityIndex id) const; // stored (fat) bounds, nullopt if id is not in the tree

    int lastQueryVisitedNodeCount = 0;

private:
    static constexpr uint32_t INITIAL_CAPACITY = 8192;
    static constexpr float FAT_AABB_MARGIN = 0.1f; // extra padding for fat AABB
    static constexpr float DISPLACEMENT_MULTIPLIER = 4.0f; // ticks of motion to pad ahead

    // node pool with an implicit free list, doubles when exhausted.
    // growth invalidates BVHNode references, so never hold one across AllocateNode
    std::vector<BVHNode> nodes = std::vector<BVHNode>(INITIAL_CAPACITY);
    std::unordered_map<EntityIndex, BVHNodeHandle> handles;

    std::vector<BVHIndex> stack; // temporary stack for tree traversal
                                 // used by query ops

    // leaves whose fat AABB changed since the last UpdatePairs. the generation makes an
    // entry stale once its leaf is freed, so Remove does not need to search the buffer
    std::vector<BVHNodeHandle> moveBuffer;
    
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
    std::priority_queue<InsQueueEntry, std::vector<InsQueueEntry>, CompareQueueEntries> queue;

    
    BVHIndex rootIndex = INVALID_BVH_INDEX;
    uint32_t nodeCount = 0;
    BVHIndex freeListHead = 0; // head of the free list for unused nodes
                               // on startup, all nodes are free
    void LinkFreeRange(BVHIndex begin, BVHIndex end); // links [begin, end) as the free list
    void Grow();
    BVHIndex AllocateNode(const AABB& bounds);
    void FreeNode(BVHIndex nodeIndex);

    void InsertLeaf(BVHIndex leaf);
    void MarkMoved(BVHIndex leaf);
    void RemoveLeaf(BVHIndex leaf);
    BVHIndex FindLeaf(EntityIndex id, const char* caller) const;

    bool IsLeaf(BVHIndex nodeIndex) const;

    /// TREE MAINTENANCE
    /// ------------------

    void Refit(BVHIndex nodeIndex);
    void Rotate(BVHIndex nodeIndex);
    void SwapAuntNephew(BVHIndex nodeIndex, BVHIndex uncle, BVHIndex nephew);
    void RefitAndOptimize(BVHIndex start);
};

} // namespace falling
