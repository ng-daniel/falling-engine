#include "engine/physics/physics_manager.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/transform_utils.h"
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

PhysicsManager::PhysicsManager(EcsManager& ecsManager)
    : ecsManager(ecsManager) {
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
    const AABB tight = {
        center - glm::vec3(sphere.radius),
        center + glm::vec3(sphere.radius)
    };
    return BVH::ComputeFatAABB(tight);
}

void PhysicsManager::Update(float dt) {
    SyncFromTransforms();
    accumulatedTime += dt;
    bool ticked = false;
    // while loop to account for frames exceeding 2 * PHYS_DT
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
    for (auto [entityId, rb] : view) {
        // apply final gravity force to the rigidbody
        if (rb.hasGravity) {
            Rigidbody::AddForce(rb, {0.0f, -PHYS_GRAVITY * rb.mass, 0.0f});
        }
        Rigidbody::ResolveForces(rb, PHYS_DT);
        rb.position += rb.velocity * PHYS_DT;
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

        glm::vec3 localPosition = rb.position;
        glm::quat localRotation = rb.rotation;
        if (transform.parentRid != INVALID_ECS_RID) {
            const Transform& parent = *ecsManager.GetComponent<Transform>(transform.parentRid);
            const glm::mat4 inverseParent = glm::inverse(parent.GetCachedWorldMatrix());
            localPosition = glm::vec3(inverseParent * glm::vec4(rb.position, 1.0f));
            localRotation = glm::inverse(parent.GetWorldRotation()) * rb.rotation;
        }

        TFOps::SetLocalPosition(transform, localPosition);
        TFOps::SetLocalRotation(transform, localRotation);
        rb.prevLocalPosition = localPosition;
        rb.prevLocalRotation = localRotation;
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
