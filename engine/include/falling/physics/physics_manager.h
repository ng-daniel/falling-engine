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
     * @brief The closest collider hit by the ray origin + t * direction, t in [0, maxDistance].
     *
     * direction need not be unit. nullopt if nothing is hit, or if direction is zero or
     * maxDistance <= 0. A ray ignores any collider it starts inside.
     * It does not see entities that moved after the last Update, see SyncTransforms.
     */
    std::optional<RaycastHit> Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance);

    /**
     * @brief Finds all colliders that the ray origin + t * direction hits, for t in [0, maxDistance].
     *
     * Clears out, then writes one hit for each collider, at the point where the ray enters it.
     * Sorts the hits by distance, the nearest hit first.
     * The rules of Raycast also apply here:
     * - direction can have a length that is not 1.
     * - The ray does not hit a collider that contains the origin.
     * - out stays empty if direction is zero or maxDistance <= 0.
     */
    void RaycastAll(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, std::vector<RaycastHit>& out);

    /**
     * @brief Finds all colliders that overlap the sphere.
     *
     * Clears out, then writes one entity for each collider that overlaps the sphere.
     * The order of the entities is not specified.
     * A collider that only touches the surface of the sphere does not overlap it.
     * out stays empty if radius <= 0.
     */
    void OverlapSphere(const glm::vec3& center, float radius, std::vector<Entity>& out);

    /**
     * @brief Finds all colliders that overlap the box.
     *
     * Clears out, then writes one entity for each collider that overlaps the box.
     * The order of the entities is not specified.
     * A collider that only touches the surface of the box does not overlap it.
     * rotation must be a unit quaternion.
     * out stays empty if a half extent is <= 0.
     */
    void OverlapBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::quat& rotation, std::vector<Entity>& out);

    /**
     * @brief The contacts from all the physics ticks of the last Update, in tick order.
     *
     * Each tick gives one event for each pair of colliders in contact.
     * Thus a pair that stays in contact for 2 ticks gives 2 events.
     * The list is empty if no tick ran. Pairs of two static colliders give no events.
     * The span stays valid until the next Update.
     */
    std::span<const CollisionEvent> GetCollisionEvents() const;

private:
    std::unique_ptr<PhysicsSystem> system;
};

} // namespace falling
