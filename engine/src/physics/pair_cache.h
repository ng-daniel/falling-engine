#pragma once

#include "falling/entities/entity_index.h"
#include "physics/physics_structures.h"
#include <cstdint>
#include <span>
#include <vector>

namespace falling {

/**
 * @brief Persistent list of collider pairs whose fat AABBs overlap, kept across ticks.
 *
 * A pair can only change when one of its colliders changes its fat AABB or is removed.
 * Those colliders are invalidated, and Update replaces every stored pair involving one of
 * them with the pairs found for them this tick (BVH::UpdatePairs), keeping the contact
 * cache (warm start impulses) of pairs that are found again. Pairs between colliders that
 * did not change are kept as is.
 */
class PairCache {
public:
    /**
     * @brief Marks a collider whose pairs may have changed (moved, inserted or removed).
     */
    void Invalidate(EntityIndex id);

    /**
     * @brief Replaces every pair involving an invalidated collider with found, which
     * must hold every overlap involving an invalidated collider, each exactly once, with a < b.
     * A found pair that was already cached keeps its contact cache, a new one starts empty.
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
    std::vector<uint8_t> dirty;     // indexed by EntityIndex, grown on demand
    std::vector<EntityIndex> dirtyIds;  // which dirty flags to reset, so Update never scans all of dirty
    std::vector<ColliderPair> merged; // Update scratch: sorted found pairs with carried-over contact caches

    bool IsDirty(EntityIndex id) const { return id < dirty.size() && dirty[id]; }
};

} // namespace falling
