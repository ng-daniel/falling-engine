#pragma once

#include "engine/ecs/ecs_runtime_id.h"
#include "engine/physics/physics_structures.h"
#include <cstdint>
#include <span>
#include <vector>

/**
 * @brief Persistent list of collider pairs whose fat AABBs overlap, kept across ticks.
 *
 * A pair can only change when one of its colliders changes its fat AABB or is removed.
 * Those colliders are invalidated, and Update drops every stored pair involving one of
 * them, then appends the pairs found for them this tick (BVH::UpdatePairs). Pairs between
 * colliders that did not change are kept as is.
 */
class PairCache {
public:
    /**
     * @brief Marks a collider whose pairs may have changed (moved, inserted or removed).
     */
    void Invalidate(ECS_RID id);

    /**
     * @brief Drops every pair involving an invalidated collider and appends found, which
     * must hold every overlap involving an invalidated collider, each exactly once.
     * Clears the invalidated set.
     */
    void Update(std::span<const ColliderPair> found);

    std::span<const ColliderPair> Pairs() const { return pairs; }

    /**
     * @brief Writable view of the pairs, for reading and storing accumulated impulses.
     * Indices stay valid until the next Update.
     */
    std::span<ColliderPair> PairsMutable() { return pairs; }

private:
    std::vector<ColliderPair> pairs;
    std::vector<uint8_t> dirty;     // indexed by ECS_RID, grown on demand
    std::vector<ECS_RID> dirtyIds;  // which dirty flags to reset, so Update never scans all of dirty

    bool IsDirty(ECS_RID id) const { return id < dirty.size() && dirty[id]; }
};
