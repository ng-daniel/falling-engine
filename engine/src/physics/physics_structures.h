#pragma once

#include "falling/entities/entity_index.h"
#include "physics/narrowphase.h"
#include <array>
#include <cstdint>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace falling {

struct Rigidbody;

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const int PHYS_MAX_STEPS = 4; // maximum physics steps per frame

const float PHYS_CONTACT_MATCH_DISTANCE = 0.05f; // a contact point moved less than this keeps its warm start impulse

enum class ColliderType : uint8_t {
    NoCollider,
    Sphere,
    Box
};

/**
 * @brief A pair's contact points from the last tick and their accumulated normal impulses,
 * for warm starting.
 *
 * Points are matched by distance: a new point takes the impulse of the nearest old point
 * within PHYS_CONTACT_MATCH_DISTANCE, each old point at most once. Resting contacts barely
 * move between ticks so they match, a point that moved farther (sliding) starts at 0.
 */
struct ContactCache {
    std::array<glm::vec3, MAX_MANIFOLD_POINTS> points{}; // world space
    std::array<float, MAX_MANIFOLD_POINTS> impulses{};
    uint8_t count = 0;

    /**
     * @brief The warm start impulse for each point of the new manifold.
     */
    std::array<float, MAX_MANIFOLD_POINTS> MatchImpulses(const ContactManifold& manifold) const {
        std::array<float, MAX_MANIFOLD_POINTS> matched{};
        std::array<bool, MAX_MANIFOLD_POINTS> used{};
        for (uint8_t i = 0; i < manifold.count; ++i) {
            int nearest = -1;
            float nearestDistance2 = PHYS_CONTACT_MATCH_DISTANCE * PHYS_CONTACT_MATCH_DISTANCE;
            for (uint8_t j = 0; j < count; ++j) {
                const glm::vec3 d = manifold.points[i].point - points[j];
                const float distance2 = glm::dot(d, d);
                if (!used[j] && distance2 <= nearestDistance2) {
                    nearest = j;
                    nearestDistance2 = distance2;
                }
            }
            if (nearest >= 0) {
                used[nearest] = true;
                matched[i] = impulses[nearest];
            }
        }
        return matched;
    }
};

/**
 * @brief Two colliders whose fat AABBs overlap, stored with a < b.
 */
struct ColliderPair {
    EntityIndex a = INVALID_ENTITY_INDEX;
    EntityIndex b = INVALID_ENTITY_INDEX;

    ContactCache cache; // last tick's contact points and impulses, for warm starting

    // ordering and equality compare the pair's identity (a, b) only, cache is ignored on purpose
    auto operator<=>(const ColliderPair& other) const {
        if (a != other.a) return a <=> other.a;
        return b <=> other.b;
    }
    bool operator==(const ColliderPair& other) const {
        return a == other.a && b == other.b;
    }
};

/**
 * @brief One direction a contact constrains, with everything the solver needs along it.
 * Everything but direction and accumulatedImpulse is set by ContactSolver::PreStep.
 */
struct ContactAxis {
    glm::vec3 direction = glm::vec3(0.0f); // unit
    glm::vec3 angularA = glm::vec3(0.0f);  // invInertiaWorldA * (rA x direction): A's spin change per unit impulse
    glm::vec3 angularB = glm::vec3(0.0f);  // invInertiaWorldB * (rB x direction): B's spin change per unit impulse
    float effectiveMass = 0.0f;
    float accumulatedImpulse = 0.0f;       // warm started from the last tick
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
    uint8_t pointIndex = 0;     // into the pair's ContactCache

    glm::vec3 contactPoint = glm::vec3(0.0f);
    float penetrationDepth = 0.0f;

    ContactAxis normal;   // direction a -> b, set by the narrowphase
    ContactAxis tangent1; // friction directions in the contact plane, set by ContactSolver::PreStep,
    ContactAxis tangent2; // impulses start at 0 every tick (not warm started)

    // set by ContactSolver::PreStep
    glm::vec3 rA = glm::vec3(0.0f); // contact point - A's center of mass
    glm::vec3 rB = glm::vec3(0.0f); // contact point - B's center of mass
    float targetVelocity = 0.0f;    // along the normal
};

} // namespace falling
