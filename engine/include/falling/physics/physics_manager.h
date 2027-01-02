#pragma once

#include "falling/entities/entity.h"
#include "falling/physics/physics_config.h"
#include <memory>
#include <optional>
#include <span>
#include <vector>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

namespace falling {

class EntityManager;
class PhysicsSystem;

struct RaycastHit {
    Entity entity;                               // owner of the hit collider
    glm::vec3 point = glm::vec3(0.0f);   // world space
    glm::vec3 normal = glm::vec3(0.0f);  // unit, points out of the hit collider
    float distance = 0.0f;                      // from the ray origin to point
};

// used in physics system
struct CollisionEvent {
    Entity a;
    Entity b;
    glm::vec3 point = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f);
    float penetration = 0.0f;
};

// used in collision detection callbacks
struct Collision {
    Entity other;
    glm::vec3 point = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f); // current -> other
    float penetration = 0.0f;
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
     * @brief Syncs all physics state with the scene hierarchy transforms.
     * Includes rigidbodies, and BVH tree nodes.  
     * 
     */
    void SyncTransforms();

    /**
     * @brief The closest collider that the ray hits within maxDistance. direction need not be unit.
     * A ray ignores any collider it starts inside. Rigidbodies are at their pose from the last tick.
     * It does not see entities that moved after the last Update, see SyncTransforms.
     */
    std::optional<RaycastHit> Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance);

    /**
     * @brief Like Raycast, but writes all hits into out, the nearest first.
     * One hit for each collider, where the ray enters it. Clears out first.
     */
    void RaycastAll(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, std::vector<RaycastHit>& out);

    /**
     * @brief Writes each collider that overlaps the sphere into out, in no specific order.
     * A touch is not an overlap. Clears out first.
     */
    void OverlapSphere(const glm::vec3& center, float radius, std::vector<Entity>& out);

    /**
     * @brief Like OverlapSphere, for a box. rotation must be a unit quaternion.
     */
    void OverlapBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::quat& rotation, std::vector<Entity>& out);

    /**
     * @brief The contacts of the last Update: one event for each colliding pair in each tick.
     * Empty if no tick ran. Valid until the next Update.
     */
    std::span<const CollisionEvent> GetCollisionEvents() const;

private:
    std::unique_ptr<PhysicsSystem> system;
};

} // namespace falling
