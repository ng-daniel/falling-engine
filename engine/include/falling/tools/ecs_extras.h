#pragma once

#include "falling/assets/asset_manager.h"
#include "falling/ecs/ecs_structures.h"
#include "falling/ecs/ecs_manager.h"

namespace falling {

/**
 * @brief Miscelaneous utilities for the ECS and scene system
 * 
 */
class ECSExtras {
public:
    static Entity BuildEntityFromModel(AssetManager& assetManager, EcsManager& ecsManager, UUID modelId);
};

} // namespace falling
