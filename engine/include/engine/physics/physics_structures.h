#pragma once

#include "engine/ecs/ecs_runtime_id.h"
#include <compare>
#include <glm/ext/vector_float3.hpp>
#include <glm/vec3.hpp>

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const float PHYS_GRAVITY = 9.81f; // Gravity constant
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

    glm::vec3 impulse = glm::vec3(0.0f);

    auto operator<=>(const ColliderPair& other) const {
        if (a != other.a) return a <=> other.a;
        return b <=> other.b;
    }
    auto operator== (const ColliderPair& other) const {
        return a == other.a && b == other.b;
    }
};

struct ContactConstraint {
    ECS_RID a = INVALID_ECS_RID;
    ECS_RID b = INVALID_ECS_RID;
    int pairIndex = -1;

    glm::vec3 contactPoint = glm::vec3(0.0f);
    glm::vec3 contactNormal = glm::vec3(0.0f); // a -> b
    float penetrationDepth = 0;

    float effectiveMass = 0;
    glm::vec3 targetVelocity = glm::vec3(0.0f);
    float accumulatedImpulse = 0;
};