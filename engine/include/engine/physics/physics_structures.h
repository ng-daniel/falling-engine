#pragma once

#include "engine/ecs/ecs_runtime_id.h"
#include <cstdint>
#include <glm/vec3.hpp>

struct Rigidbody;

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const float PHYS_GRAVITY = 9.81f; // Gravity constant
const int PHYS_MAX_STEPS = 4; // maximum physics steps per frame

// contact solver defaults, see ContactSolverSettings
const int PHYS_SOLVER_ITERATIONS = 10;          // solver passes over the contacts per tick
const float PHYS_RESTITUTION = 0.5f;            // bounciness, 0 = no bounce, 1 = elastic
const float PHYS_RESTITUTION_THRESHOLD = 1.0f;  // speed in m/s, slow collisions never bounce
const float PHYS_BAUMGARTE = 0.2f;              // fraction of the penetration corrected per tick
const float PHYS_PENETRATION_SLOP = 0.01f;      // penetration left uncorrected, avoids jitter at rest
                                                // amt of "tolerance" for penetration values

enum class ColliderType : uint8_t {
    None,
    Sphere,
    Box
};

/**
 * @brief Two colliders whose fat AABBs overlap, stored with a < b.
 */
struct ColliderPair {
    ECS_RID a = INVALID_ECS_RID;
    ECS_RID b = INVALID_ECS_RID;

    float impulse = 0.0f; // accumulated normal impulse from the last tick, for warm starting

    // ordering and equality compare the pair's identity (a, b) only, impulse is ignored on purpose
    auto operator<=>(const ColliderPair& other) const {
        if (a != other.a) return a <=> other.a;
        return b <=> other.b;
    }
    bool operator==(const ColliderPair& other) const {
        return a == other.a && b == other.b;
    }
};

/**
 * @brief A contact between two colliders, rebuilt by the narrowphase every tick.
 *
 * The rigidbody pointers only live for one tick: no component is removed during a tick
 * (the ECS defers removals) and adding components does not move existing ones.
 */
struct ContactConstraint {
    Rigidbody* rbA = nullptr;   // nullptr = static
    Rigidbody* rbB = nullptr;   // nullptr = static
    uint32_t pairIndex = 0;     // into PairCache, valid until the next PairCache::Update

    glm::vec3 contactPoint = glm::vec3(0.0f);
    glm::vec3 contactNormal = glm::vec3(0.0f); // a -> b
    float penetrationDepth = 0.0f;

    float effectiveMass = 0.0f;
    float targetVelocity = 0.0f;
    float accumulatedImpulse = 0.0f; // warm start prev tick impulse
};