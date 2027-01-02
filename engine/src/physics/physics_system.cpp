#include "physics/physics_system.h"
#include "falling/debug/logger.h"
#include "falling/physics/components/rigidbody.h"
#include "physics/physics_structures.h"
#include "physics/narrowphase.h"
#include "falling/physics/components/sphere_collider.h"
#include "falling/physics/components/box_collider.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/tfops.h"
#include "falling/utils/transform_utils.h"
#include "falling/debug/profiler.h"
#include <algorithm>
#include <glm/ext/vector_float3.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>

namespace falling {

PhysicsSystem::PhysicsSystem(EntityManager& entityManager, const PhysicsConfig& config)
    : entityManager(entityManager), config(config) {
    ComponentRegistry& registry = entityManager.GetComponentRegistry();

    registry.RegisterLifecycle<Rigidbody>(
        [this](Entity entity, Rigidbody* rb) {
            const EntityIndex rid = entity.index;
            const Pose pose = ComputeHierarchyWorldPose(rid);
            rb->position = pose.position;
            rb->rotation = pose.rotation;
            rb->scale = pose.scale;
            if (const Transform* transform = this->entityManager.GetComponentUnchecked<Transform>(rid)) {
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
            const EntityIndex rid = entity.index;
            AddCollider(rid, ColliderType::Sphere, ComputeSphereAABB(GetColliderPose(rid), *sphere));
        },
        [this](Entity entity, SphereCollider*) {
            RemoveCollider(entity.index, ColliderType::Sphere);
        }
    );

    registry.RegisterLifecycle<BoxCollider>(
        [this](Entity entity, BoxCollider* box) {
            const EntityIndex rid = entity.index;
            AddCollider(rid, ColliderType::Box, ComputeBoxAABB(GetColliderPose(rid), *box));
        },
        [this](Entity entity, BoxCollider*) {
            RemoveCollider(entity.index, ColliderType::Box);
        }
    );
}

PhysicsSystem::~PhysicsSystem() {
    // unregister create/destroy hooks
    ComponentRegistry& registry = entityManager.GetComponentRegistry();
    registry.RegisterLifecycle<Rigidbody>({}, {});
    registry.RegisterLifecycle<SphereCollider>({}, {});
    registry.RegisterLifecycle<BoxCollider>({}, {});
}

void PhysicsSystem::AddCollider(EntityIndex rid, ColliderType type, const AABB& aabb) {
    if (rid >= colliderTypes.size()) {
        colliderTypes.resize(static_cast<size_t>(rid) + 1, ColliderType::NoCollider);
    }
    if (colliderTypes[rid] != ColliderType::NoCollider) {
        Logger::Error("PhysicsSystem::AddCollider", "Entity already has a collider, the new collider is ignored.");
        return;
    }
    colliderTypes[rid] = type;
    bvh.Insert(rid, aabb);
    UpdateInertia(rid);
}

void PhysicsSystem::RemoveCollider(EntityIndex rid, ColliderType type) {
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
void PhysicsSystem::UpdateInertia(EntityIndex rid) {
    Rigidbody* rb = entityManager.GetComponentUnchecked<Rigidbody>(rid);
    if (!rb) {
        return;
    }

    const Pose pose = GetColliderPose(rid, rb);
    glm::vec3 inertiaPerMass(0.4f); // unit sphere
    switch (GetColliderType(rid)) {
        case ColliderType::Sphere: {
            const float radius = ScaledRadius(pose, *entityManager.GetComponentUnchecked<SphereCollider>(rid));
            inertiaPerMass = glm::vec3(0.4f * radius * radius);
            break;
        }
        case ColliderType::Box: {
            const glm::vec3 h = ScaledHalfExtents(pose, *entityManager.GetComponentUnchecked<BoxCollider>(rid));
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
PhysicsSystem::Pose PhysicsSystem::ComputeHierarchyWorldPose(EntityIndex rid) {
    const TransformDecomposition world = TransformUtils::Decompose(
        entityManager.ComputeWorldMatrix(rid)
    );
    return Pose{ world.translation, world.rotation, world.scale };
}

/**
 * @brief A collider follows its entity's rigidbody if it has one, otherwise it is
 * static at the entity's current world pose.
 */
PhysicsSystem::Pose PhysicsSystem::GetColliderPose(EntityIndex rid) {
    return GetColliderPose(rid, entityManager.GetComponentUnchecked<Rigidbody>(rid));
}

PhysicsSystem::Pose PhysicsSystem::GetColliderPose(EntityIndex rid, const Rigidbody* rb) {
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
std::optional<ColliderShape> PhysicsSystem::BuildShape(EntityIndex rid, const Rigidbody* rb) {
    switch (GetColliderType(rid)) {
        case ColliderType::Sphere: {
            const SphereCollider* sphere = entityManager.GetComponentUnchecked<SphereCollider>(rid);
            const Pose pose = GetColliderPose(rid, rb);
            return SphereShape{
                ColliderCenter(pose, sphere->relativeOrigin),
                ScaledRadius(pose, *sphere)
            };
        }
        case ColliderType::Box: {
            const BoxCollider* box = entityManager.GetComponentUnchecked<BoxCollider>(rid);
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

glm::vec3 PhysicsSystem::ColliderCenter(const Pose& pose, const glm::vec3& relativeOrigin) {
    return pose.position + pose.rotation * (pose.scale * relativeOrigin);
}

glm::vec3 PhysicsSystem::ScaledHalfExtents(const Pose& pose, const BoxCollider& box) {
    return box.halfExtents * glm::abs(pose.scale);
}

float PhysicsSystem::ScaledRadius(const Pose& pose, const SphereCollider& sphere) {
    const glm::vec3 scale = glm::abs(pose.scale);
    return sphere.radius * glm::max(scale.x, glm::max(scale.y, scale.z));
}

AABB PhysicsSystem::ComputeSphereAABB(const Pose& pose, const SphereCollider& sphere) {
    const glm::vec3 center = ColliderCenter(pose, sphere.relativeOrigin);
    const float radius = ScaledRadius(pose, sphere);
    return {
        center - glm::vec3(radius),
        center + glm::vec3(radius)
    };
}

AABB PhysicsSystem::ComputeBoxAABB(const Pose& pose, const BoxCollider& box) {
    return ComputeBoxShapeAABB(BoxShape{
        ColliderCenter(pose, box.relativeOrigin),
        pose.rotation,
        ScaledHalfExtents(pose, box)
    });
}

/**
 * @brief On each world axis i, the half size of the AABB is the sum over j of |R[j][i]| * h[j].
 * Column R[j] is the local axis j of the box in world space.
 */
AABB PhysicsSystem::ComputeBoxShapeAABB(const BoxShape& box) {
    const glm::mat3 rotation = glm::mat3_cast(box.rotation);
    glm::vec3 extent(0.0f);
    for (int j = 0; j < 3; ++j) {
        extent += glm::abs(rotation[j]) * box.halfExtents[j];
    }
    return { box.center - extent, box.center + extent };
}

void PhysicsSystem::Update(float dt) {
    collisionEvents.clear();
    SyncFromTransforms();
    RefreshBVH();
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

void PhysicsSystem::Tick() {
    EntityComponentView view = entityManager.GetEntityComponentView<Rigidbody>();
    
    /// RESOLVE FORCES
    /// -------------------------

    {
        ProfileScope scope("Initial Physics Delta");
        for (auto [entity, rb] : view) {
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
        ProfileScope scope("Broadphase Collision Detection");
        Broadphase();
    }

    /// NARROWPHASE COLLISION DETECTION
    /// -----------------------------------

    {
        ProfileScope scope("Narrowphase Collision Detection");    
        contactConstraints.clear();
        const std::span<ColliderPair> pairs = pairCache.PairsMutable();
        for (uint32_t i = 0; i < pairs.size(); i++) {
            ColliderPair& pair = pairs[i];

            // last tick's points warm start the matching points of this tick,
            // the cache is reset here and refilled below and by ContactSolver::StoreImpulses
            const ContactCache previous = pair.cache;
            pair.cache = ContactCache{};

            Rigidbody* rbA = entityManager.GetComponentUnchecked<Rigidbody>(pair.a);
            Rigidbody* rbB = entityManager.GetComponentUnchecked<Rigidbody>(pair.b);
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

            // Record the contact for the scripts. Use the point with the largest penetration.
            const ContactPoint* deepest = &manifold->points[0];
            for (uint8_t p = 1; p < manifold->count; ++p) {
                if (manifold->points[p].penetration > deepest->penetration) {
                    deepest = &manifold->points[p];
                }
            }
            collisionEvents.push_back({
                entityManager.GetEntity(pair.a),
                entityManager.GetEntity(pair.b),
                deepest->point,
                manifold->normal,
                deepest->penetration,
            });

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
        ProfileScope scope("Contact Solver");
        ContactSolver::PreStep(contactConstraints, config.solver, PHYS_DT);
        ContactSolver::WarmStart(contactConstraints);
        ContactSolver::Solve(contactConstraints, config.solver.iterations, config.solver.friction);
        ContactSolver::StoreImpulses(contactConstraints, pairCache.PairsMutable());
    }

    /// UPDATE POSITIONS
    /// -----------------------------------

    {
        ProfileScope scope("Update Positions");
        for (auto [entity, rb] : entityManager.GetEntityComponentView<Rigidbody>()) {
            Rigidbody::Integrate(rb, PHYS_DT);
        }
    }
    
    RefreshBVH();
}

/**
 * @brief Static colliders use the current pose of their entity. The others use the pose of their rigidbody.
 */
void PhysicsSystem::RefreshBVH() {
    ProfileScope scope("BVH Refresh");
    for (auto [entity, sphere] : entityManager.GetEntityComponentView<SphereCollider>()) {
        if (GetColliderType(entity.index) != ColliderType::Sphere) {
            continue; // rejected duplicate collider
        }
        const Rigidbody* rb = entityManager.GetComponentUnchecked<Rigidbody>(entity.index);
        const glm::vec3 displacement = rb ? rb->velocity * PHYS_DT : glm::vec3(0.0f);
        AABB aabb = ComputeSphereAABB(GetColliderPose(entity.index), sphere);
        bvh.Move(entity.index, aabb, displacement);
    }
    for (auto [entity, box] : entityManager.GetEntityComponentView<BoxCollider>()) {
        if (GetColliderType(entity.index) != ColliderType::Box) {
            continue; // rejected duplicate collider
        }
        const Rigidbody* rb = entityManager.GetComponentUnchecked<Rigidbody>(entity.index);
        const glm::vec3 displacement = rb ? rb->velocity * PHYS_DT : glm::vec3(0.0f);
        AABB aabb = ComputeBoxAABB(GetColliderPose(entity.index), box);
        bvh.Move(entity.index, aabb, displacement);
    }
}

void PhysicsSystem::SyncTransforms() {
    TFOps::UpdateWorldMatrices(entityManager);
    SyncFromTransforms();
    RefreshBVH();
}

/**
 * @brief The candidates are the colliders with a fat AABB that touches the AABB of the ray segment.
 * A candidate can be off the ray. The exact ray test removes these candidates.
 */
bool PhysicsSystem::GatherRayCandidates(const glm::vec3& origin, const glm::vec3& dir, float maxDistance, std::vector<EntityIndex>& candidates) {
    const glm::vec3 end = origin + dir * maxDistance;
    candidates.clear();
    bvh.Query(AABB{ glm::min(origin, end), glm::max(origin, end) }, candidates);
    return !candidates.empty();
}

std::optional<Narrowphase::RayHit> PhysicsSystem::RayCastCollider(EntityIndex index, const glm::vec3& origin, const glm::vec3& dir, float maxT) {
    const std::optional<ColliderShape> shape = BuildShape(index, entityManager.GetComponentUnchecked<Rigidbody>(index));
    if (!shape) {
        return std::nullopt;
    }
    return Narrowphase::RayCast(*shape, origin, dir, maxT);
}

/**
 * @brief Each ray test finds only a hit that is nearer than the nearest hit before it.
 */
std::optional<RaycastHit> PhysicsSystem::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) {
    const float length = glm::length(direction);
    if (maxDistance <= 0.0f || length < 1e-6f) {
        return std::nullopt;
    }
    const glm::vec3 dir = direction / length;
    if (!GatherRayCandidates(origin, dir, maxDistance, queryCandidates)) {
        return std::nullopt;
    }

    float best = maxDistance;
    std::optional<Narrowphase::RayHit> bestHit;
    EntityIndex bestIndex = INVALID_ENTITY_INDEX;
    for (const EntityIndex index : queryCandidates) {
        if (const std::optional<Narrowphase::RayHit> hit = RayCastCollider(index, origin, dir, best)) {
            best = hit->t;
            bestHit = hit;
            bestIndex = index;
        }
    }
    if (!bestHit) {
        return std::nullopt;
    }
    return RaycastHit{
        entityManager.GetEntity(bestIndex),
        origin + dir * bestHit->t,
        bestHit->normal,
        bestHit->t
    };
}

void PhysicsSystem::RaycastAll(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, std::vector<RaycastHit>& out) {
    out.clear();
    const float length = glm::length(direction);
    if (maxDistance <= 0.0f || length < 1e-6f) {
        return;
    }
    const glm::vec3 dir = direction / length;
    if (!GatherRayCandidates(origin, dir, maxDistance, queryCandidates)) {
        return;
    }

    // Each hit counts, thus the ray test always uses the full maxDistance.
    for (const EntityIndex index : queryCandidates) {
        if (const std::optional<Narrowphase::RayHit> hit = RayCastCollider(index, origin, dir, maxDistance)) {
            out.push_back(RaycastHit{
                entityManager.GetEntity(index),
                origin + dir * hit->t,
                hit->normal,
                hit->t
            });
        }
    }
    std::sort(out.begin(), out.end(), [](const RaycastHit& a, const RaycastHit& b) {
        return a.distance < b.distance;
    });
}

void PhysicsSystem::OverlapSphere(const glm::vec3& center, float radius, std::vector<Entity>& out) {
    out.clear();
    if (radius <= 0.0f) {
        return;
    }
    OverlapShape(SphereShape{ center, radius }, AABB{ center - glm::vec3(radius), center + glm::vec3(radius) }, out);
}

void PhysicsSystem::OverlapBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::quat& rotation, std::vector<Entity>& out) {
    out.clear();
    if (halfExtents.x <= 0.0f || halfExtents.y <= 0.0f || halfExtents.z <= 0.0f) {
        return;
    }
    const BoxShape query{ center, rotation, halfExtents };
    OverlapShape(query, ComputeBoxShapeAABB(query), out);
}

/**
 * @brief The BVH finds the colliders with a fat AABB that touches bounds.
 * Then Narrowphase::Collide removes the colliders that do not overlap the query shape.
 */
void PhysicsSystem::OverlapShape(const ColliderShape& query, const AABB& bounds, std::vector<Entity>& out) {
    out.clear();
    queryCandidates.clear();
    bvh.Query(bounds, queryCandidates);
    for (const EntityIndex index : queryCandidates) {
        const std::optional<ColliderShape> shape = BuildShape(index, entityManager.GetComponentUnchecked<Rigidbody>(index));
        if (shape && Narrowphase::Collide(query, *shape)) {
            out.push_back(entityManager.GetEntity(index));
        }
    }
}

void PhysicsSystem::Broadphase() {
    bvh.UpdatePairs(foundPairs, movedIds);
    for (const EntityIndex id : movedIds) {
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
void PhysicsSystem::SyncToTransforms() {
    EntityComponentView view = entityManager.GetEntityComponentView<Rigidbody>();
    for (auto [entity, rb] : view) {
        Transform& transform = *entityManager.GetComponentUnchecked<Transform>(entity.index);

        TFOps::SetWorldPosition(entityManager, transform, rb.position);
        TFOps::SetWorldRotation(entityManager, transform, rb.rotation);
        rb.prevLocalPosition = transform.GetLocalPosition();
        rb.prevLocalRotation = transform.GetLocalRotation();
    }
}

void PhysicsSystem::SyncFromTransforms() {
    EntityComponentView view = entityManager.GetEntityComponentView<Rigidbody>();
    for (auto [entity, rb] : view) {
        const Transform& transform = *entityManager.GetComponentUnchecked<Transform>(entity.index);

        // a scale edit resizes the collider, and with it the inertia. like position, the cached
        // world scale is only read after an edit, since it is valid once the main loop has synced it
        const glm::vec3 localScale = transform.GetLocalScale();
        if (localScale != rb.prevLocalScale) {
            rb.scale = transform.GetWorldScale();
            rb.prevLocalScale = localScale;
            UpdateInertia(entity.index);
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
