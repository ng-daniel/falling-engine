#include "engine/physics/physics_manager.h"
#include "engine/debug/logger.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/narrowphase.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/physics/components/box_collider.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/transform_utils.h"
#include "engine/debug/profiler.h"
#include <glm/ext/vector_float3.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>

namespace falling {

PhysicsManager::PhysicsManager(EcsManager& ecsManager, Profiler& profiler, const PhysicsConfig& config)
    : ecsManager(ecsManager), profiler(profiler), config(config) {
    ECSComponentRegistry& registry = ecsManager.GetComponentRegistry();

    registry.RegisterLifecycle<Rigidbody>(
        [this](Entity entity, Rigidbody* rb) {
            const ECS_RID rid = entity.entityRuntimeIdx;
            const Pose pose = ComputeHierarchyWorldPose(rid);
            rb->position = pose.position;
            rb->rotation = pose.rotation;
            rb->scale = pose.scale;
            if (const Transform* transform = this->ecsManager.GetComponent<Transform>(rid)) {
                rb->prevLocalPosition = transform->GetLocalPosition();
                rb->prevLocalRotation = transform->GetLocalRotation();
                rb->prevLocalScale = transform->GetLocalScale();
            }
            UpdateInertia(rid);
        },
        {}
    );

    registry.RegisterLifecycle<SphereCollider>(
        [this](Entity entity, SphereCollider* sphere) {
            const ECS_RID rid = entity.entityRuntimeIdx;
            AddCollider(rid, ColliderType::Sphere, ComputeSphereAABB(GetColliderPose(rid), *sphere));
        },
        [this](Entity entity, SphereCollider*) {
            RemoveCollider(entity.entityRuntimeIdx, ColliderType::Sphere);
        }
    );

    registry.RegisterLifecycle<BoxCollider>(
        [this](Entity entity, BoxCollider* box) {
            const ECS_RID rid = entity.entityRuntimeIdx;
            AddCollider(rid, ColliderType::Box, ComputeBoxAABB(GetColliderPose(rid), *box));
        },
        [this](Entity entity, BoxCollider*) {
            RemoveCollider(entity.entityRuntimeIdx, ColliderType::Box);
        }
    );
}

PhysicsManager::~PhysicsManager() {
    // unregister create/destroy hooks
    ECSComponentRegistry& registry = ecsManager.GetComponentRegistry();
    registry.RegisterLifecycle<Rigidbody>({}, {});
    registry.RegisterLifecycle<SphereCollider>({}, {});
    registry.RegisterLifecycle<BoxCollider>({}, {});
}

void PhysicsManager::AddCollider(ECS_RID rid, ColliderType type, const AABB& aabb) {
    if (rid >= colliderTypes.size()) {
        colliderTypes.resize(static_cast<size_t>(rid) + 1, ColliderType::NoCollider);
    }
    if (colliderTypes[rid] != ColliderType::NoCollider) {
        Logger::Error("PhysicsManager::AddCollider", "Entity already has a collider, the new collider is ignored.");
        return;
    }
    colliderTypes[rid] = type;
    bvh.Insert(rid, aabb);
    UpdateInertia(rid);
}

void PhysicsManager::RemoveCollider(ECS_RID rid, ColliderType type) {
    if (GetColliderType(rid) != type) {
        return; // a rejected duplicate, the leaf belongs to the entity's other collider
    }
    colliderTypes[rid] = ColliderType::NoCollider;
    bvh.Remove(rid);
    pairCache.Invalidate(rid);
    UpdateInertia(rid);
}

/**
 * @brief Solid sphere: 2/5 r^2 about every axis.
 * Solid box: 1/12 (w^2 + d^2) about each axis, which is 1/3 (h1^2 + h2^2) in half extents.
 */
void PhysicsManager::UpdateInertia(ECS_RID rid) {
    Rigidbody* rb = ecsManager.GetComponent<Rigidbody>(rid);
    if (!rb) {
        return;
    }

    const Pose pose = GetColliderPose(rid, rb);
    glm::vec3 inertiaPerMass(0.4f); // unit sphere
    switch (GetColliderType(rid)) {
        case ColliderType::Sphere: {
            const float radius = ScaledRadius(pose, *ecsManager.GetComponent<SphereCollider>(rid));
            inertiaPerMass = glm::vec3(0.4f * radius * radius);
            break;
        }
        case ColliderType::Box: {
            const glm::vec3 h = ScaledHalfExtents(pose, *ecsManager.GetComponent<BoxCollider>(rid));
            const glm::vec3 h2 = h * h;
            inertiaPerMass = glm::vec3(h2.y + h2.z, h2.x + h2.z, h2.x + h2.y) / 3.0f;
            break;
        }
        case ColliderType::NoCollider:
            break;
    }
    Rigidbody::SetInertiaPerMass(*rb, inertiaPerMass);
}

/**
 * @brief Computes the world pose from the scene hierarchy.
 */
PhysicsManager::Pose PhysicsManager::ComputeHierarchyWorldPose(ECS_RID rid) {
    Transform* tf = ecsManager.GetComponent<Transform>(rid);
    const TransformDecomposition world = TransformUtils::Decompose(
        ecsManager.ComputeWorldMatrix(rid)
    );
    return Pose{ world.translation, world.rotation, world.scale };
}

/**
 * @brief A collider follows its entity's rigidbody if it has one, otherwise it is
 * static at the entity's current world pose.
 */
PhysicsManager::Pose PhysicsManager::GetColliderPose(ECS_RID rid) {
    return GetColliderPose(rid, ecsManager.GetComponent<Rigidbody>(rid));
}

PhysicsManager::Pose PhysicsManager::GetColliderPose(ECS_RID rid, const Rigidbody* rb) {
    if (rb) {
        return Pose{
            rb->position,
            rb->rotation,
            rb->scale
        };
    }
    return ComputeHierarchyWorldPose(rid);
}

/**
 * @brief Creates a narrowphase-specific ColliderShape object based on
 * the collider type attached to the RID, and the position + rotation of
 * the rigidbody 
 * 
 * @param rid 
 * @param rb 
 * @return std::optional<ColliderShape> 
 */
std::optional<ColliderShape> PhysicsManager::BuildShape(ECS_RID rid, const Rigidbody* rb) {
    switch (GetColliderType(rid)) {
        case ColliderType::Sphere: {
            const SphereCollider* sphere = ecsManager.GetComponent<SphereCollider>(rid);
            const Pose pose = GetColliderPose(rid, rb);
            return SphereShape{
                ColliderCenter(pose, sphere->relativeOrigin),
                ScaledRadius(pose, *sphere)
            };
        }
        case ColliderType::Box: {
            const BoxCollider* box = ecsManager.GetComponent<BoxCollider>(rid);
            const Pose pose = GetColliderPose(rid, rb);
            return BoxShape{
                ColliderCenter(pose, box->relativeOrigin),
                pose.rotation,
                ScaledHalfExtents(pose, *box)
            };
        }
        case ColliderType::NoCollider: {
            break;
        }
    }
    return std::nullopt;
}

glm::vec3 PhysicsManager::ColliderCenter(const Pose& pose, const glm::vec3& relativeOrigin) {
    return pose.position + pose.rotation * (pose.scale * relativeOrigin);
}

glm::vec3 PhysicsManager::ScaledHalfExtents(const Pose& pose, const BoxCollider& box) {
    return box.halfExtents * glm::abs(pose.scale);
}

float PhysicsManager::ScaledRadius(const Pose& pose, const SphereCollider& sphere) {
    const glm::vec3 scale = glm::abs(pose.scale);
    return sphere.radius * glm::max(scale.x, glm::max(scale.y, scale.z));
}

AABB PhysicsManager::ComputeSphereAABB(const Pose& pose, const SphereCollider& sphere) {
    const glm::vec3 center = ColliderCenter(pose, sphere.relativeOrigin);
    const float radius = ScaledRadius(pose, sphere);
    return {
        center - glm::vec3(radius),
        center + glm::vec3(radius)
    };
}

/**
 * @brief World AABB of an oriented box: each world axis gets the box's half extents
 * projected onto it, sum over j of |R[j][i]| * h[j], where column R[j] is local axis j in world space.
 */
AABB PhysicsManager::ComputeBoxAABB(const Pose& pose, const BoxCollider& box) {
    const glm::vec3 center = ColliderCenter(pose, box.relativeOrigin);
    const glm::vec3 halfExtents = ScaledHalfExtents(pose, box);
    const glm::mat3 rotation = glm::mat3_cast(pose.rotation);
    glm::vec3 extent(0.0f);
    for (int j = 0; j < 3; ++j) {
        extent += glm::abs(rotation[j]) * halfExtents[j];
    }
    return { center - extent, center + extent };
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
                Rigidbody::AddForce(rb, config.gravity * rb.mass);
            }
            // rotation changed last tick (or by a transform edit), refresh once for this tick
            Rigidbody::UpdateInvInertiaWorld(rb);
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

            // last tick's points warm start the matching points of this tick,
            // the cache is reset here and refilled below and by ContactSolver::StoreImpulses
            const ContactCache previous = pair.cache;
            pair.cache = ContactCache{};

            Rigidbody* rbA = ecsManager.GetComponent<Rigidbody>(pair.a);
            Rigidbody* rbB = ecsManager.GetComponent<Rigidbody>(pair.b);
            if (!rbA && !rbB) {
                continue;
            }
            
            const std::optional<ColliderShape> shapeA = BuildShape(pair.a, rbA);
            const std::optional<ColliderShape> shapeB = BuildShape(pair.b, rbB);
            if (!shapeA || !shapeB) {
                continue;
            }

            const std::optional<ContactManifold> manifold = Narrowphase::Collide(*shapeA, *shapeB);
            if (!manifold) {
                continue; // no collision detected
            }

            const std::array<float, MAX_MANIFOLD_POINTS> warmImpulses = previous.MatchImpulses(*manifold);
            pair.cache.count = manifold->count;

            // one contact constraint per manifold point
            for (uint8_t p = 0; p < manifold->count; ++p) {
                const ContactPoint& point = manifold->points[p];
                pair.cache.points[p] = point.point;

                ContactConstraint constraint;
                constraint.rbA = rbA;
                constraint.rbB = rbB;
                constraint.pairIndex = i;
                constraint.pointIndex = p;
                constraint.contactPoint = point.point;
                constraint.normal.direction = manifold->normal;
                constraint.penetrationDepth = point.penetration;
                constraint.normal.accumulatedImpulse = warmImpulses[p];
                contactConstraints.push_back(constraint);
            }
        }
    }

    /// CONTACT SOLVER
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Contact Solver");
        ContactSolver::PreStep(contactConstraints, config.solver, PHYS_DT);
        ContactSolver::WarmStart(contactConstraints);
        ContactSolver::Solve(contactConstraints, config.solver.iterations, config.solver.friction);
        ContactSolver::StoreImpulses(contactConstraints, pairCache.PairsMutable());
    }

    /// UPDATE POSITIONS
    /// -----------------------------------

    {
        ProfileScope scope(profiler, "Update Positions");
        for (auto [entityId, rb] : ecsManager.GetEntityComponentView<Rigidbody>()) {
            Rigidbody::Integrate(rb, PHYS_DT);
        }
    }
    
    {
        ProfileScope scope(profiler, "Secondary Physics Delta");    
        for (auto [entityId, sphere] : ecsManager.GetEntityComponentView<SphereCollider>()) {
            if (GetColliderType(entityId) != ColliderType::Sphere) {
                continue; // rejected duplicate collider
            }
            const Rigidbody* rb = ecsManager.GetComponent<Rigidbody>(entityId);
            const glm::vec3 displacement = rb ? rb->velocity * PHYS_DT : glm::vec3(0.0f);
            AABB aabb = ComputeSphereAABB(GetColliderPose(entityId), sphere);
            bvh.Move(entityId, aabb, displacement);
        }
        for (auto [entityId, box] : ecsManager.GetEntityComponentView<BoxCollider>()) {
            if (GetColliderType(entityId) != ColliderType::Box) {
                continue; // rejected duplicate collider
            }
            const Rigidbody* rb = ecsManager.GetComponent<Rigidbody>(entityId);
            const glm::vec3 displacement = rb ? rb->velocity * PHYS_DT : glm::vec3(0.0f);
            AABB aabb = ComputeBoxAABB(GetColliderPose(entityId), box);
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

        // a scale edit resizes the collider, and with it the inertia. like position, the cached
        // world scale is only read after an edit, since it is valid once the main loop has synced it
        const glm::vec3 localScale = transform.GetLocalScale();
        if (localScale != rb.prevLocalScale) {
            rb.scale = transform.GetWorldScale();
            rb.prevLocalScale = localScale;
            UpdateInertia(entityId);
        }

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

} // namespace falling
