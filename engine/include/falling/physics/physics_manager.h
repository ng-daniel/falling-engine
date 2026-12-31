#pragma once

#include "falling/entities/entity.h"
#include "falling/physics/physics_config.h"
#include <memory>
#include <optional>
#include <glm/vec3.hpp>

namespace falling {

class EntityManager;
class PhysicsSystem;

struct RaycastHit {
    Entity entity;                      // owner of the hit collider
    glm::vec3 point = glm::vec3(0.0f);  // world space
    glm::vec3 normal = glm::vec3(0.0f); // unit, points out of the hit collider
    float distance = 0.0f;              // from the ray origin to point
};

/**
 * @brief Small wrapper public API for the physics simulation and its queries.
 * Forwards to the internal PhysicsSystem.
 */
class PhysicsManager {
public:
    explicit PhysicsManager(EntityManager& entityManager, const PhysicsConfig& config = {});
    ~PhysicsManager();
    PhysicsManager(const PhysicsManager&) = delete;
    PhysicsManager& operator=(const PhysicsManager&) = delete;

    /**
     * @brief Advances the simulation by dt, in fixed ticks of PHYS_DT.
     */
    void Update(float dt);

    /**
     * @brief The closest collider hit by the ray origin + t * direction, t in [0, maxDistance].
     *
     * direction need not be unit. nullopt if nothing is hit, or if direction is zero or
     * maxDistance <= 0. A ray ignores any collider it starts inside.
     * Rigidbody colliders are where the last physics tick left them.
     */
    std::optional<RaycastHit> Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance);

private:
    std::unique_ptr<PhysicsSystem> system;
};

} // namespace falling
