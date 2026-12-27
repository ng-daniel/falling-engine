#pragma once

#include "engine/ecs/ecs_manager.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/physics/components/box_collider.h"
#include "engine/physics/bvh.h"
#include "engine/physics/pair_cache.h"
#include "engine/physics/contact_solver.h"
#include "engine/physics/narrowphase.h"
#include <optional>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>
#include "engine/debug/profiler.h"

namespace falling {

struct PhysicsConfig {
    glm::vec3 gravity = glm::vec3(0.0f, -PHYS_GRAVITY, 0.0f); // acceleration in m/s^2
    ContactSolverSettings solver = {}; // bounciness, friction, ...
};

/**
 * @brief Manages rigidbody updates and collisions.
 *
 * Rigidbodies are independent of the scene hierarchy
 * 
 * On addition, pose is initialized from the entity's world transform
 * SyncFromTransforms applies any transform updates
 * Ticks modify Rigidbody data
 * SyncToTransforms writes the poses back to the Transforms once per frame
 *
 * Collider additions/deletions in the BVH are handled through ECS lifecycle hooks.
 * An entity can only have one collider (one BVH leaf per ECS_RID)
 * ColliderTypes records
 * which component owns the leaf, and a second collider added to the same entity is ignored
 *
 * Broadphase pairs persist across ticks in pairCache; each tick only the colliders whose
 * fat AABB changed (the BVH move buffer) are queried
 */
class PhysicsManager {
public:
    explicit PhysicsManager(EcsManager& ecsManager, Profiler& profiler, const PhysicsConfig& config = {});
    ~PhysicsManager();

    void Update(float dt);

    // read-only diagnostics
    const BVH& GetBVH() const { return bvh; }

private:
    struct Pose {
        glm::vec3 position = glm::vec3(0.0f);
        glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        glm::vec3 scale = glm::vec3(1.0f); // world scale, applied to collider sizes and offsets
    };

    EcsManager& ecsManager;
    Profiler& profiler;
    BVH bvh;
    PairCache pairCache;
    PhysicsConfig config;

    // broadphase scratch arrays, temporary for each tick
    std::vector<ColliderPair> foundPairs;
    std::vector<ECS_RID> movedIds;
    std::vector<ContactConstraint> contactConstraints; // rebuilt by the narrowphase every tick

    // indexed by ECS_RID, grown on demand: which collider component owns the entity's BVH leaf
    std::vector<ColliderType> colliderTypes;

    float accumulatedTime = 0.0f; // sits between 0 and PHYS_DT, since it resets after PHYS_DT

    /**
     * @brief Updates the physics simulation for a single tick of length PHYS_DT
     * 1. Physics, applying forces and moving rigidbodies
     * 2. Broadphase collision detection
     */
    void Tick();

    /**
     * @brief Writes every rigidbody's world pose into its Transform as a local pose
     */
    void SyncToTransforms();

    /**
     * @brief Adopts Transform edits made outside physics since the last sync,
     * reading the Transform's cached world pose (valid since the main loop syncs world matrices after scripts)
     *
     * Call before physics step, since the scripts that ran last frame may have
     * modified scene transforms between physics ticks.
     */
    void SyncFromTransforms();

    /**
     * @brief Queries the colliders whose fat AABB changed since the last tick against the
     * BVH and updates pairCache, which then holds every pair of overlapping fat AABBs
     */
    void Broadphase();

    /**
     * @brief Inserts the entity's collider into the BVH and records its type, unless the
     * entity already owns a collider, in which case the new one is rejected and logged
     */
    void AddCollider(ECS_RID rid, ColliderType type, const AABB& aabb);

    /**
     * @brief Removes the entity's BVH leaf if it is owned by a collider of this type,
     * a rejected duplicate collider owns nothing and removes nothing
     */
    void RemoveCollider(ECS_RID rid, ColliderType type);

    /**
     * @brief Sets the entity's rigidbody inertia from its collider's shape,
     * a unit sphere if it has no collider. Does nothing without a rigidbody.
     */
    void UpdateInertia(ECS_RID rid);

    ColliderType GetColliderType(ECS_RID rid) const {
        return rid < colliderTypes.size() ? colliderTypes[rid] : ColliderType::NoCollider;
    }

    Pose ComputeHierarchyWorldPose(ECS_RID rid);
    Pose GetColliderPose(ECS_RID rid);
    /**
     * @brief GetColliderPose for a caller that already looked up the entity's rigidbody (nullptr if none)
     */
    Pose GetColliderPose(ECS_RID rid, const Rigidbody* rb);

    /**
     * @brief The entity's collider as a world-space shape, nullopt if it owns no collider
     * @param rb the entity's rigidbody, nullptr if it has none
     */
    std::optional<ColliderShape> BuildShape(ECS_RID rid, const Rigidbody* rb);
    static AABB ComputeSphereAABB(const Pose& pose, const SphereCollider& sphere);
    static AABB ComputeBoxAABB(const Pose& pose, const BoxCollider& box);

    // collider sizes and offsets under the pose's scale, shared by the AABB, the shape and the inertia

    /**
     * @brief World center of a collider: its offset is scaled, then rotated.
     */
    static glm::vec3 ColliderCenter(const Pose& pose, const glm::vec3& relativeOrigin);
    static glm::vec3 ScaledHalfExtents(const Pose& pose, const BoxCollider& box);
    /**
     * @brief A sphere stays a sphere under non-uniform scale, sized by the largest scale axis.
     */
    static float ScaledRadius(const Pose& pose, const SphereCollider& sphere);
};

} // namespace falling
