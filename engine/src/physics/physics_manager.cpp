#include "engine/physics/physics_manager.h"
#include "engine/debug/logger.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/transform_utils.h"
#include "engine/debug/profiler.h"
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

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
            pairCache.Invalidate(entity.entityRuntimeIdx);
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
    
    /// RESOLVE FORCES
    /// -------------------------

    {
        ProfileScope scope(profiler, "Initial Physics Delta");
        for (auto [entityId, rb] : view) {
            // apply final gravity force to the rigidbody
            if (rb.hasGravity) {
                Rigidbody::AddForce(rb, {0.0f, -PHYS_GRAVITY * rb.mass, 0.0f});
            }
            Rigidbody::ResolveForces(rb, PHYS_DT);
        }
    }

    /// BROADPHASE COLLISION DETECTION
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Broadphase Collision Detection");
        Broadphase();
    }

    /// NARROWPHASE COLLISION DETECTION
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Narrowphase Collision Detection");    
        contactConstraints.clear();
        const std::span<ColliderPair> pairs = pairCache.PairsMutable();
        for (uint32_t i = 0; i < pairs.size(); i++) {
            ColliderPair& pair = pairs[i];

            // save previous impulse for ContactConstraints
            // reset cache pair's impulse for this tick
            const float warmImpulse = pair.impulse;
            pair.impulse = 0.0f;

            Rigidbody* rbA = ecsManager.GetComponent<Rigidbody>(pair.a);
            Rigidbody* rbB = ecsManager.GetComponent<Rigidbody>(pair.b);
            if (!rbA && !rbB) {
                continue;
            }
            SphereCollider* sphereA = ecsManager.GetComponent<SphereCollider>(pair.a);
            SphereCollider* sphereB = ecsManager.GetComponent<SphereCollider>(pair.b);
            if (!sphereA || !sphereB) {
                continue;
            }

            // detect collisions via sphere centers and radii
            
            const Pose poseA = GetColliderPose(pair.a);
            const Pose poseB = GetColliderPose(pair.b);
            glm::vec3 centerA = poseA.position + poseA.rotation * sphereA->relativeOrigin;
            glm::vec3 centerB = poseB.position + poseB.rotation * sphereB->relativeOrigin;
            glm::vec3 d = centerB - centerA;
            float d2 = glm::dot(d, d);
            float totalRadii = sphereA->radius + sphereB->radius;
            if (d2 >= totalRadii * totalRadii) {
                continue; // no collision detected
            }

            // at this point there is definitely a contact between
            // objects A and B
            // so every contact constraint that exists represents 2 objects with
            // overlapping colliders

            float distance = glm::sqrt(d2);
            float penetration = totalRadii - distance;

            glm::vec3 normal = distance > 0.0f ? d / distance : glm::vec3(0.0f, 1.0f, 0.0f);
            glm::vec3 midpoint = centerA + normal * (sphereA->radius - penetration * 0.5f);

            ContactConstraint constraint;
            constraint.rbA = rbA;
            constraint.rbB = rbB;
            constraint.pairIndex = i;
            constraint.contactPoint = midpoint;
            constraint.contactNormal = normal;
            constraint.penetrationDepth = penetration;
            constraint.accumulatedImpulse = warmImpulse;
            contactConstraints.push_back(constraint);
        }
    }

    /// CONTACT SOLVER
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Contact Solver");
        ContactSolver::PreStep(contactConstraints, solverSettings, PHYS_DT);
        ContactSolver::WarmStart(contactConstraints);
        ContactSolver::Solve(contactConstraints, solverSettings.iterations);
        ContactSolver::StoreImpulses(contactConstraints, pairCache.PairsMutable());
    }

    /// UPDATE POSITIONS
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Update Positions");
        for (auto [entityId, rb] : ecsManager.GetEntityComponentView<Rigidbody>()) {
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
}

void PhysicsManager::Broadphase() {
    bvh.UpdatePairs(foundPairs, movedIds);
    for (const ECS_RID id : movedIds) {
        pairCache.Invalidate(id);
    }
    pairCache.Update(foundPairs);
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