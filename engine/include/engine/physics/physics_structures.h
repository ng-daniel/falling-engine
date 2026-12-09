#pragma once

#include "engine/ecs/ecs_runtime_id.h"
#include <compare>

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const float PHYS_GRAVITY = 2.0f;// 9.81f; // Gravity constant
const int PHYS_MAX_STEPS = 4; // maximum physics steps per frame

enum ColliderType {
    SPHERE
};

/**
 * @brief Two colliders whose fat AABBs overlap, stored with a < b.
 */
struct ColliderPair {
    ECS_RID a = INVALID_ECS_RID;
    ECS_RID b = INVALID_ECS_RID;

    auto operator<=>(const ColliderPair&) const = default;
};
