#pragma once

#include "falling/assets/asset_manager.h"
#include "falling/entities/entity.h"
#include "falling/entities/entity_manager.h"

namespace falling {

/**
 * @brief Miscelaneous utilities for the ECS and scene system
 * 
 */
class EntityExtras {
public:
    static Entity BuildEntityFromModel(AssetManager& assetManager, EntityManager& entityManager, UUID modelId);
};

} // namespace falling
