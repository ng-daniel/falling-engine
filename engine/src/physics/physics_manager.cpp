#include "engine/physics/physics_manager.h"
#include "engine/debug/logger.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/transform_utils.h"
#include "engine/debug/profiler.h"

PhysicsManager::PhysicsManager(EcsManager& ecsManager, Profiler& profiler)
    : ecsManager(ecsManager), profiler(profiler) {
    ECSComponentRegistry& registry = ecsManager.GetComponentRegistry();

    registry.RegisterLifecycle<Rigidbody>(
        [this](Entity entity, Rigidbody* rb) {
            const ECS_RID rid = entity.entityRuntimeIdx;
            const Pose pose = ComputeHierarchyWorldPose(rid);
            rb->position = pose.position;
            rb->rotation = pose.rotation;
            if (const Transform* transform = this->ecsManager.GetComponent<Transform>(rid)) {
                rb->prevLocalPosition = transform->GetLocalPosition();
                rb->prevLocalRotation = transform->GetLocalRotation();
            }
        },
        {}
    );

    registry.RegisterLifecycle<SphereCollider>(
        [this](Entity entity, SphereCollider* sphere) {
            const ECS_RID rid = entity.entityRuntimeIdx;
            bvh.Insert(rid, ComputeSphereAABB(GetColliderPose(rid), *sphere));
        },
        [this](Entity entity, SphereCollider*) {
            bvh.Remove(entity.entityRuntimeIdx);
        }
    );
}

PhysicsManager::~PhysicsManager() {
    // unregister create/destroy hooks
    ECSComponentRegistry& registry = ecsManager.GetComponentRegistry();
    registry.RegisterLifecycle<Rigidbody>({}, {});
    registry.RegisterLifecycle<SphereCollider>({}, {});
}

/**
 * @brief Computes the world pose from the scene hierarchy.
 */
PhysicsManager::Pose PhysicsManager::ComputeHierarchyWorldPose(ECS_RID rid) {
    Transform* tf = ecsManager.GetComponent<Transform>(rid);
    const TransformDecomposition world = TransformUtils::Decompose(
        ecsManager.ComputeWorldMatrix(rid)
    );
    return Pose{ world.translation, world.rotation };
}

/**
 * @brief A collider follows its entity's rigidbody if it has one, otherwise it is
 * static at the entity's current world pose.
 */
PhysicsManager::Pose PhysicsManager::GetColliderPose(ECS_RID rid) {
    if (const Rigidbody* rb = ecsManager.GetComponent<Rigidbody>(rid)) {
        return Pose{ rb->position, rb->rotation };
    }
    return ComputeHierarchyWorldPose(rid);
}

AABB PhysicsManager::ComputeSphereAABB(const Pose& pose, const SphereCollider& sphere) {
    const glm::vec3 center = pose.position + pose.rotation * sphere.relativeOrigin;
    return {
        center - glm::vec3(sphere.radius),
        center + glm::vec3(sphere.radius)
    };
}

void PhysicsManager::Update(float dt) {
    SyncFromTransforms();
    bool ticked = false;
    // while loop to account for frames exceeding 2 * PHYS_DT
    accumulatedTime = std::min(accumulatedTime + dt, PHYS_MAX_STEPS * PHYS_DT);
    while (accumulatedTime >= PHYS_DT) {
        Tick();
        accumulatedTime -= PHYS_DT;
        ticked = true;
    }
    if (ticked) {
        SyncToTransforms();
    }
}

void PhysicsManager::Tick() {
    EntityComponentView view = ecsManager.GetEntityComponentView<Rigidbody>();
    
    /// INITIAL PHYSICS DELTA
    /// -------------------------

    {
        ProfileScope scope(profiler, "Initial Physics Delta");
        for (auto [entityId, rb] : view) {
            // apply final gravity force to the rigidbody
            if (rb.hasGravity) {
                Rigidbody::AddForce(rb, {0.0f, -PHYS_GRAVITY * rb.mass, 0.0f});
            }
            Rigidbody::ResolveForces(rb, PHYS_DT);
            rb.position += rb.velocity * PHYS_DT;
        }
    }

    {
        ProfileScope scope(profiler, "Secondary Physics Delta");    
        for (auto [entityId, sphere] : ecsManager.GetEntityComponentView<SphereCollider>()) {
            const Rigidbody* rb = ecsManager.GetComponent<Rigidbody>(entityId);
            const glm::vec3 displacement = rb ? rb->velocity * PHYS_DT : glm::vec3(0.0f);
            AABB aabb = ComputeSphereAABB(GetColliderPose(entityId), sphere);
            bvh.Move(entityId, aabb, displacement);
        }
    }

    /// BROADPHASE COLLISION DETECTION
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Broadphase Collision Detection");
        broadphasePairs.clear();
        bvh.lastQueryVisitedNodeCount = 0;
        for (auto [entityId, rb] : ecsManager.GetEntityComponentView<Rigidbody>()) {
            AABB bounds = ComputeSphereAABB(GetColliderPose(entityId), *ecsManager.GetComponent<SphereCollider>(entityId));
            bvh.QueryPairs(entityId, bounds, broadphasePairs);
        }
        if (broadphasePairs.size() > 0 ) {
            Logger::Info("PHYSICSMANAGER::Tick", "Broadphase pairs count: " + std::to_string(broadphasePairs.size()));
            Logger::Info("PHYSICSMANAGER::Tick", "Broadphase nodes visited: " + std::to_string(bvh.lastQueryVisitedNodeCount));
        }
    }
}

/**
 * @brief Converts each rigidbody's world pose into its parent's space using the
 * parent's cached world matrix. Parents are not driven by physics, so that cache
 * is current as of the last world matrix sync.
 *
 * WARNING stacking rigidbodies and stuff in the hierarchy has undefined behavior
 * dont do it you freak
 */
void PhysicsManager::SyncToTransforms() {
    EntityComponentView view = ecsManager.GetEntityComponentView<Rigidbody>();
    for (auto [entityId, rb] : view) {
        Transform& transform = *ecsManager.GetComponent<Transform>(entityId);

        TFOps::SetWorldPosition(ecsManager, transform, rb.position);
        TFOps::SetWorldRotation(ecsManager, transform, rb.rotation);
        rb.prevLocalPosition = transform.GetLocalPosition();
        rb.prevLocalRotation = transform.GetLocalRotation();
    }
}

void PhysicsManager::SyncFromTransforms() {
    EntityComponentView view = ecsManager.GetEntityComponentView<Rigidbody>();
    for (auto [entityId, rb] : view) {
        const Transform& transform = *ecsManager.GetComponent<Transform>(entityId);

        const glm::vec3 localPosition = transform.GetLocalPosition();
        const glm::quat localRotation = transform.GetLocalRotation();
        if (localPosition == rb.prevLocalPosition &&
            localRotation == rb.prevLocalRotation) {
            continue;
        }

        rb.position = transform.GetWorldPosition();
        rb.rotation = transform.GetWorldRotation();
        rb.prevLocalPosition = localPosition;
        rb.prevLocalRotation = localRotation;
    }
}