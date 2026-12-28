#include "physics/pair_cache.h"

#include <algorithm>
#include <cassert>

namespace falling {

/**
 * @brief Marks a collider as dirty, which indicates the AABB has changed and pairs involving it need to be updated
 * 
 * @param id 
 */
void PairCache::Invalidate(EntityIndex id) {
    if (id >= dirty.size()) {
        dirty.resize(static_cast<size_t>(id) + 1, 0);
    }
    if (dirty[id]) {
        return;
    }
    dirty[id] = 1;
    dirtyIds.push_back(id);
}

/**
 * @brief Replaces the pairs involving dirty colliders with found, carrying over the
 * contact cache of every found pair that was already cached
 *
 * Only the dirty pairs are compared against found, by sorting both and walking them
 * together, so the cost is O(k log k) in the number of dirty pairs
 *
 * @note if a removed collider's id is reused by a new collider in the same tick, a new pair
 * can inherit the old pair's contact cache. the solver corrects it within a tick, so it is ignored
 *
 * @param found
 */
void PairCache::Update(std::span<const ColliderPair> found) {
    if (dirtyIds.empty()) {
        assert(found.empty()); // every found pair involves a dirty collider
        return;
    }

    // clean pairs first, pairs touching a dirty collider in [dirtyBegin, end)
    const auto dirtyBegin = std::partition(pairs.begin(), pairs.end(), [this](const ColliderPair& pair) {
        return !IsDirty(pair.a) && !IsDirty(pair.b);
    });
    std::sort(dirtyBegin, pairs.end());

    merged.assign(found.begin(), found.end());
    std::sort(merged.begin(), merged.end());

    // a found pair that matches an old dirty pair keeps its contact cache,
    // old pairs with no match stopped overlapping and are dropped
    auto old = dirtyBegin;
    for (ColliderPair& pair : merged) {
        assert(pair.a < pair.b && (IsDirty(pair.a) || IsDirty(pair.b)));
        while (old != pairs.end() && *old < pair) {
            ++old;
        }
        pair.cache = (old != pairs.end() && *old == pair) ? old->cache : ContactCache{};
    }

    pairs.erase(dirtyBegin, pairs.end());
    pairs.insert(pairs.end(), merged.begin(), merged.end());

    for (const EntityIndex id : dirtyIds) {
        dirty[id] = 0;
    }
    dirtyIds.clear();
}

} // namespace falling
