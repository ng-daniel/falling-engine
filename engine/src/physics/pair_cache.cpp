#include "engine/physics/pair_cache.h"

#include <cassert>

/**
 * @brief Marks a collider as dirty, which indicates the AABB has changed and pairs involving it need to be updated
 * 
 * @param id 
 */
void PairCache::Invalidate(ECS_RID id) {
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
 * @brief Removes all pairs involving dirty indices
 * Adds newly found pairs to the list
 * 
 * @param found 
 */
void PairCache::Update(std::span<const ColliderPair> found) {
    if (!dirtyIds.empty()) {
        // remove pairs from the pair cache if either of the 2 are dirty
        std::erase_if(pairs, [this](const ColliderPair& pair) {
            return IsDirty(pair.a) || IsDirty(pair.b);
        });
    }
    for (const ECS_RID id : dirtyIds) {
        dirty[id] = 0;
    }

    dirtyIds.clear();
    for (const ColliderPair& pair : found) {
        pairs.push_back(pair);
    }
}
