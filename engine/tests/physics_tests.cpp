#include "physics/physics_system.h"
#include "physics/physics_structures.h"
#include "falling/physics/components/box_collider.h"
#include "falling/physics/components/rigidbody.h"
#include "falling/physics/components/sphere_collider.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <span>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>

using namespace falling;

namespace {
    bool Near(float left, float right) {
        return std::abs(left - right) < 0.0001f;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
        assert(Near(actual.x, expected.x));
        assert(Near(actual.y, expected.y));
        assert(Near(actual.z, expected.z));
    }

    // q and -q describe the same rotation, so compare their absolute dot.
    void AssertSameRotation(const glm::quat& actual, const glm::quat& expected) {
        assert(Near(std::abs(glm::dot(actual, expected)), 1.0f));
    }

    Entity CreatePlacedEntity(EntityManager& entities, glm::vec3 position, glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f)) {
        Entity entity = entities.CreateEntity();
        Transform* transform = entities.GetComponent<Transform>(entity);
        TFOps::SetLocalPosition(*transform, position);
        TFOps::SetLocalRotation(*transform, rotation);
        return entity;
    }

    // scene root -> parent (at parentPosition/parentRotation) -> body
    struct Scene {
        Entity root;
        Entity parent;
        Entity body;
    };

    Scene BuildScene(EntityManager& entities, glm::vec3 parentPosition, glm::quat parentRotation) {
        Scene scene{ entities.CreateEntity(), entities.CreateEntity(), entities.CreateEntity() };
        entities.Parent(scene.root, scene.parent);
        entities.Parent(scene.parent, scene.body);

        Transform* parentTransform = entities.GetComponent<Transform>(scene.parent);
        TFOps::SetLocalPosition(*parentTransform, parentPosition);
        TFOps::SetLocalRotation(*parentTransform, parentRotation);
        return scene;
    }

    /// RAYCASTS
    /// ----------------------------------------

    // a rigidbody sphere at (5, 0, 0) and a static box at (10, 0, 0) on the +X axis
    struct RayScene {
        Entity sphere;
        Entity box;
    };

    RayScene BuildRayScene(EntityManager& entities) {
        RayScene scene{
            CreatePlacedEntity(entities, glm::vec3(5.0f, 0.0f, 0.0f)),
            CreatePlacedEntity(entities, glm::vec3(10.0f, 0.0f, 0.0f))
        };
        // Give the size as the initial value. The collider hook puts the collider into the BVH
        // during AddComponent. A change of the size after that is not in the BVH until the next tick.
        entities.AddComponent<Rigidbody>(scene.sphere);
        SphereCollider sphere;
        sphere.radius = 1.0f;
        entities.AddComponent<SphereCollider>(scene.sphere, sphere);
        BoxCollider box;
        box.halfExtents = glm::vec3(1.0f);
        entities.AddComponent<BoxCollider>(scene.box, box);
        return scene;
    }

    void TestRaycastReturnsNearest() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const RayScene scene = BuildRayScene(entities);

        // direction need not be unit
        const std::optional<RaycastHit> hit = physics.Raycast(glm::vec3(0.0f), glm::vec3(2.0f, 0.0f, 0.0f), 100.0f);
        assert(hit.has_value());
        assert(hit->entity == scene.sphere);
        assert(Near(hit->distance, 4.0f));
        AssertVector(hit->point, glm::vec3(4.0f, 0.0f, 0.0f));
        AssertVector(hit->normal, glm::vec3(-1.0f, 0.0f, 0.0f));
    }

    void TestRaycastHitsStaticBox() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const RayScene scene = BuildRayScene(entities);

        const std::optional<RaycastHit> hit = physics.Raycast(glm::vec3(10.0f, 5.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), 100.0f);
        assert(hit.has_value());
        assert(hit->entity == scene.box);
        assert(Near(hit->distance, 4.0f));
        AssertVector(hit->normal, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    void TestRaycastMisses() {
        EntityManager entities;
        PhysicsManager physics(entities);
        BuildRayScene(entities);

        // stops short of the sphere
        assert(!physics.Raycast(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 3.9f));
        // zero direction, zero distance
        assert(!physics.Raycast(glm::vec3(0.0f), glm::vec3(0.0f), 100.0f));
        assert(!physics.Raycast(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 0.0f));
    }

    void TestRaycastRejectsCandidateOffTheRay() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // inside the bounds of the diagonal segment below, but 3.5 away from the line x = z
        const Entity sphere = CreatePlacedEntity(entities, glm::vec3(6.0f, 0.0f, 1.0f));
        entities.AddComponent<SphereCollider>(sphere)->radius = 0.5f;

        assert(!physics.Raycast(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 1.0f), 10.0f));
    }

    // Three static spheres with radius 0.5 on the +X axis, at x = 9, 6 and 3.
    // The test makes them in order from far to near, thus the order of creation is not the order of distance.
    struct RayLine {
        Entity far;
        Entity middle;
        Entity near;
    };

    RayLine BuildRayLine(EntityManager& entities) {
        RayLine line{
            CreatePlacedEntity(entities, glm::vec3(9.0f, 0.0f, 0.0f)),
            CreatePlacedEntity(entities, glm::vec3(6.0f, 0.0f, 0.0f)),
            CreatePlacedEntity(entities, glm::vec3(3.0f, 0.0f, 0.0f))
        };
        SphereCollider sphere;
        sphere.radius = 0.5f;
        entities.AddComponent<SphereCollider>(line.far, sphere);
        entities.AddComponent<SphereCollider>(line.middle, sphere);
        entities.AddComponent<SphereCollider>(line.near, sphere);
        return line;
    }

    void TestRaycastAllSortsByDistance() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const RayLine line = BuildRayLine(entities);

        std::vector<RaycastHit> hits;
        physics.RaycastAll(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f, hits);
        assert(hits.size() == 3);
        assert(hits[0].entity == line.near);
        assert(hits[1].entity == line.middle);
        assert(hits[2].entity == line.far);
        assert(Near(hits[0].distance, 2.5f));
        assert(Near(hits[1].distance, 5.5f));
        assert(Near(hits[2].distance, 8.5f));
        AssertVector(hits[1].point, glm::vec3(5.5f, 0.0f, 0.0f));
        AssertVector(hits[1].normal, glm::vec3(-1.0f, 0.0f, 0.0f));
    }

    void TestRaycastAllStopsAtMaxDistance() {
        EntityManager entities;
        PhysicsManager physics(entities);
        BuildRayLine(entities);

        // The far sphere starts at x = 8.5, thus it is out of range.
        std::vector<RaycastHit> hits;
        physics.RaycastAll(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 8.0f, hits);
        assert(hits.size() == 2);
    }

    void TestRaycastAllClearsOut() {
        EntityManager entities;
        PhysicsManager physics(entities);
        BuildRayLine(entities);

        // The ray goes along +Y, thus it hits no sphere.
        std::vector<RaycastHit> hits(1);
        physics.RaycastAll(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 100.0f, hits);
        assert(hits.empty());

        // Incorrect input also clears out.
        hits.resize(1);
        physics.RaycastAll(glm::vec3(0.0f), glm::vec3(0.0f), 100.0f, hits);
        assert(hits.empty());
        hits.resize(1);
        physics.RaycastAll(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 0.0f, hits);
        assert(hits.empty());
    }

    void TestRaycastAllAgreesWithRaycast() {
        EntityManager entities;
        PhysicsManager physics(entities);
        BuildRayLine(entities);

        const glm::vec3 origin(0.0f, 0.2f, 0.0f);
        const glm::vec3 direction(1.0f, 0.0f, 0.0f);
        std::vector<RaycastHit> hits;
        physics.RaycastAll(origin, direction, 100.0f, hits);
        const std::optional<RaycastHit> nearest = physics.Raycast(origin, direction, 100.0f);
        assert(!hits.empty() && nearest.has_value());
        assert(hits[0].entity == nearest->entity);
        assert(Near(hits[0].distance, nearest->distance));
        AssertVector(hits[0].point, nearest->point);
        AssertVector(hits[0].normal, nearest->normal);
    }

    /// OVERLAP QUERIES
    /// ----------------------------------------

    bool Contains(const std::vector<Entity>& entities, Entity entity) {
        return std::find(entities.begin(), entities.end(), entity) != entities.end();
    }

    // These helpers give the size as the initial value, thus the BVH gets the correct AABB.
    Entity CreateSphereCollider(EntityManager& entities, glm::vec3 position, float radius) {
        const Entity entity = CreatePlacedEntity(entities, position);
        SphereCollider sphere;
        sphere.radius = radius;
        entities.AddComponent<SphereCollider>(entity, sphere);
        return entity;
    }

    Entity CreateBoxCollider(EntityManager& entities, glm::vec3 position, glm::vec3 halfExtents,
                             glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f)) {
        const Entity entity = CreatePlacedEntity(entities, position, rotation);
        BoxCollider box;
        box.halfExtents = halfExtents;
        entities.AddComponent<BoxCollider>(entity, box);
        return entity;
    }

    void TestOverlapSphereFindsOverlaps() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const Entity sphere = CreateSphereCollider(entities, glm::vec3(2.5f, 0.0f, 0.0f), 1.0f);
        const Entity far = CreateSphereCollider(entities, glm::vec3(10.0f, 0.0f, 0.0f), 1.0f);
        // A box with a rigidbody. Its bottom face is at y = 1.5.
        const Entity box = CreatePlacedEntity(entities, glm::vec3(0.0f, 2.5f, 0.0f));
        entities.AddComponent<Rigidbody>(box);
        BoxCollider boxCollider;
        boxCollider.halfExtents = glm::vec3(1.0f);
        entities.AddComponent<BoxCollider>(box, boxCollider);

        std::vector<Entity> found;
        physics.OverlapSphere(glm::vec3(0.0f), 2.0f, found);
        assert(found.size() == 2);
        assert(Contains(found, sphere));
        assert(Contains(found, box));
        assert(!Contains(found, far));
    }

    void TestOverlapSphereTouchIsNotOverlap() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // The distance between the centers is equal to the sum of the radii.
        CreateSphereCollider(entities, glm::vec3(3.0f, 0.0f, 0.0f), 1.0f);

        std::vector<Entity> found;
        physics.OverlapSphere(glm::vec3(0.0f), 2.0f, found);
        assert(found.empty());
    }

    void TestOverlapSphereContainment() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const Entity small = CreateSphereCollider(entities, glm::vec3(20.5f, 0.0f, 0.0f), 0.2f);
        const Entity large = CreateBoxCollider(entities, glm::vec3(0.0f), glm::vec3(5.0f));

        std::vector<Entity> found;
        // The small sphere is fully inside the query sphere.
        physics.OverlapSphere(glm::vec3(20.0f, 0.0f, 0.0f), 2.0f, found);
        assert(found.size() == 1 && found[0] == small);

        // The query sphere is fully inside the large box.
        physics.OverlapSphere(glm::vec3(0.0f), 0.5f, found);
        assert(found.size() == 1 && found[0] == large);
    }

    void TestOverlapSphereRotatedBox() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // Turned 45 degrees about Y, thus its corners are on the X and Z axes, at a distance of sqrt(2).
        const glm::quat turn = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const Entity box = CreateBoxCollider(entities, glm::vec3(0.0f), glm::vec3(1.0f), turn);

        std::vector<Entity> found;
        // Inside the AABB of the box, but 0.414 from the nearest face.
        physics.OverlapSphere(glm::vec3(1.0f, 0.0f, 1.0f), 0.2f, found);
        assert(found.empty());

        // Near the corner at (sqrt(2), 0, 0).
        physics.OverlapSphere(glm::vec3(1.5f, 0.0f, 0.0f), 0.2f, found);
        assert(found.size() == 1 && found[0] == box);
    }

    void TestOverlapSphereClearsOut() {
        EntityManager entities;
        PhysicsManager physics(entities);
        CreateSphereCollider(entities, glm::vec3(0.0f), 1.0f);

        // The query finds nothing.
        std::vector<Entity> found(1);
        physics.OverlapSphere(glm::vec3(50.0f), 1.0f, found);
        assert(found.empty());

        // An incorrect radius also clears out.
        found.resize(1);
        physics.OverlapSphere(glm::vec3(0.0f), 0.0f, found);
        assert(found.empty());
    }

    void TestOverlapBoxFindsOverlaps() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // The query box has half extents (2, 1, 1) at the origin.
        const Entity sphere = CreateSphereCollider(entities, glm::vec3(2.5f, 0.0f, 0.0f), 1.0f);
        const Entity box = CreateBoxCollider(entities, glm::vec3(0.0f, 1.5f, 0.0f), glm::vec3(1.0f));
        const Entity far = CreateSphereCollider(entities, glm::vec3(10.0f, 0.0f, 0.0f), 1.0f);

        std::vector<Entity> found;
        physics.OverlapBox(glm::vec3(0.0f), glm::vec3(2.0f, 1.0f, 1.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), found);
        assert(found.size() == 2);
        assert(Contains(found, sphere));
        assert(Contains(found, box));
        assert(!Contains(found, far));
    }

    void TestOverlapBoxTouchIsNotOverlap() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // The face at x = 2 touches the face of the query box at x = 2.
        CreateBoxCollider(entities, glm::vec3(3.0f, 0.0f, 0.0f), glm::vec3(1.0f));

        std::vector<Entity> found;
        physics.OverlapBox(glm::vec3(0.0f), glm::vec3(2.0f, 1.0f, 1.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), found);
        assert(found.empty());
    }

    void TestOverlapBoxContainment() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const Entity small = CreateSphereCollider(entities, glm::vec3(20.2f, 0.0f, 0.0f), 0.2f);
        const Entity large = CreateBoxCollider(entities, glm::vec3(0.0f), glm::vec3(5.0f));
        const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);

        std::vector<Entity> found;
        // The small sphere is fully inside the query box.
        physics.OverlapBox(glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(1.0f), identity, found);
        assert(found.size() == 1 && found[0] == small);

        // The query box is fully inside the large box.
        physics.OverlapBox(glm::vec3(0.0f), glm::vec3(0.5f), identity, found);
        assert(found.size() == 1 && found[0] == large);
    }

    void TestOverlapBoxRotatedQuery() {
        EntityManager entities;
        PhysicsManager physics(entities);
        // Inside the AABB of the rotated query box, but 0.414 from its nearest face.
        const Entity outside = CreateSphereCollider(entities, glm::vec3(1.0f, 0.0f, 1.0f), 0.2f);
        // Near the query box corner at (sqrt(2), 0, 0).
        const Entity corner = CreateSphereCollider(entities, glm::vec3(1.5f, 0.0f, 0.0f), 0.2f);

        // Turned 45 degrees about Y, thus its corners are on the X and Z axes, at a distance of sqrt(2).
        const glm::quat turn = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        std::vector<Entity> found;
        physics.OverlapBox(glm::vec3(0.0f), glm::vec3(1.0f), turn, found);
        assert(found.size() == 1 && found[0] == corner);
        assert(!Contains(found, outside));
    }

    void TestOverlapBoxClearsOut() {
        EntityManager entities;
        PhysicsManager physics(entities);
        CreateSphereCollider(entities, glm::vec3(0.0f), 1.0f);
        const glm::quat identity(1.0f, 0.0f, 0.0f, 0.0f);

        // The query finds nothing.
        std::vector<Entity> found(1);
        physics.OverlapBox(glm::vec3(50.0f), glm::vec3(1.0f), identity, found);
        assert(found.empty());

        // An incorrect half extent also clears out.
        found.resize(1);
        physics.OverlapBox(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 1.0f), identity, found);
        assert(found.empty());
    }

    /// COLLISION EVENTS
    /// ----------------------------------------

    // A sphere with a rigidbody and no gravity, thus it stays in place until a contact pushes it.
    Entity CreateFloatingSphere(EntityManager& entities, glm::vec3 position, float radius) {
        const Entity entity = CreateSphereCollider(entities, position, radius);
        Rigidbody body;
        body.hasGravity = false;
        entities.AddComponent<Rigidbody>(entity, body);
        return entity;
    }

    // Checks that the event is for the two entities, in any order, and that the normal points from a to b.
    void AssertSpherePairEvent(const CollisionEvent& event, Entity first, glm::vec3 firstCenter,
                               Entity second, glm::vec3 secondCenter) {
        const bool inOrder = event.a == first && event.b == second;
        const bool swapped = event.a == second && event.b == first;
        assert(inOrder || swapped);
        const glm::vec3 fromAToB = inOrder ? secondCenter - firstCenter : firstCenter - secondCenter;
        AssertVector(event.normal, glm::normalize(fromAToB));
        assert(event.penetration > 0.0f);
    }

    void TestCollisionEventForContact() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        const glm::vec3 floorCenter(0.0f);
        const glm::vec3 bodyCenter(1.0f, 0.0f, 0.0f);
        const Entity floor = CreateSphereCollider(entities, floorCenter, 1.0f);
        const Entity body = CreateFloatingSphere(entities, bodyCenter, 1.0f);
        CreateSphereCollider(entities, glm::vec3(10.0f, 0.0f, 0.0f), 1.0f); // no contact

        physics.Update(PHYS_DT);
        const std::span<const CollisionEvent> events = physics.GetCollisionEvents();
        assert(events.size() == 1);
        AssertSpherePairEvent(events[0], floor, floorCenter, body, bodyCenter);
        assert(Near(events[0].penetration, 1.0f));
    }

    void TestNoCollisionEventsWithoutTick() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        CreateSphereCollider(entities, glm::vec3(0.0f), 1.0f);
        CreateFloatingSphere(entities, glm::vec3(1.0f, 0.0f, 0.0f), 1.0f);

        physics.Update(PHYS_DT);
        assert(physics.GetCollisionEvents().size() == 1);

        // Update clears the events from the last frame, also if no tick runs.
        physics.Update(PHYS_DT * 0.5f);
        assert(physics.GetCollisionEvents().empty());
    }

    void TestNoCollisionEventsForStaticPair() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        CreateSphereCollider(entities, glm::vec3(0.0f), 1.0f);
        CreateBoxCollider(entities, glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(1.0f));

        physics.Update(PHYS_DT);
        assert(physics.GetCollisionEvents().empty());
    }

    void TestCollisionEventForEachTick() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        const Entity floor = CreateSphereCollider(entities, glm::vec3(0.0f), 1.0f);
        const Entity body = CreateFloatingSphere(entities, glm::vec3(1.0f, 0.0f, 0.0f), 1.0f);

        // 2 ticks in one frame: the pair stays in contact, thus it gives one event in each tick.
        physics.Update(PHYS_DT * 2.0f);
        const std::span<const CollisionEvent> events = physics.GetCollisionEvents();
        assert(events.size() == 2);
        for (const CollisionEvent& event : events) {
            assert((event.a == floor && event.b == body) || (event.a == body && event.b == floor));
        }
    }

    /// MOVED COLLIDERS
    /// ----------------------------------------

    bool RayHitsBelow(PhysicsManager& physics, float x, Entity expected) {
        const std::optional<RaycastHit> hit = physics.Raycast(glm::vec3(x, 5.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), 20.0f);
        return hit && hit->entity == expected;
    }

    void TestQuerySeesMoveWithoutTick() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const Entity box = entities.CreateEntity();
        entities.AddComponent<BoxCollider>(box);
        const Entity body = entities.CreateEntity();
        entities.AddComponent<Rigidbody>(body);
        entities.AddComponent<BoxCollider>(body);

        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(box), glm::vec3(10.0f, 0.0f, 0.0f));
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(body), glm::vec3(20.0f, 0.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities);
        physics.Update(0.0f);
        assert(RayHitsBelow(physics, 10.0f, box));
        assert(RayHitsBelow(physics, 20.0f, body));
    }

    void TestSyncTransforms() {
        EntityManager entities;
        PhysicsManager physics(entities);
        const Entity parent = entities.CreateEntity();
        const Entity child = entities.CreateEntity();
        entities.Parent(parent, child);
        entities.AddComponent<BoxCollider>(child);
        const Entity body = entities.CreateEntity();
        entities.AddComponent<Rigidbody>(body)->hasGravity = false;
        entities.AddComponent<BoxCollider>(body);

        // a move of the parent also moves the collider of the child
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(parent), glm::vec3(10.0f, 0.0f, 0.0f));
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(body), glm::vec3(20.0f, 0.0f, 0.0f));
        physics.SyncTransforms();
        assert(RayHitsBelow(physics, 10.0f, child));
        assert(RayHitsBelow(physics, 20.0f, body));
        assert(!physics.Raycast(glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), 20.0f));

        // the next tick keeps the new position
        physics.Update(PHYS_DT);
        AssertVector(entities.GetComponent<Transform>(body)->GetLocalPosition(), glm::vec3(20.0f, 0.0f, 0.0f));
    }

    void TestMovedBodyCollidesInFirstTick() {
        EntityManager entities;
        PhysicsManager physics(entities);
        entities.AddComponent<BoxCollider>(entities.CreateEntity());
        const Entity body = CreatePlacedEntity(entities, glm::vec3(10.0f, 0.0f, 0.0f));
        entities.AddComponent<Rigidbody>(body)->hasGravity = false;
        entities.AddComponent<BoxCollider>(body);
        TFOps::UpdateWorldMatrices(entities);
        physics.Update(PHYS_DT);
        assert(physics.GetCollisionEvents().empty());

        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(body), glm::vec3(0.5f, 0.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities);
        physics.Update(PHYS_DT);
        assert(physics.GetCollisionEvents().size() == 1);
    }

    void TestPoseSeededFromHierarchy() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Scene scene = BuildScene(entities, glm::vec3(10.0f, 0.0f, 0.0f), quarterTurnY);
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(scene.body), glm::vec3(1.0f, 0.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities); // the main loop syncs world matrices after scripts

        // seeding reads the cached world pose
        Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
        AssertVector(rb->position, glm::vec3(10.0f, 0.0f, -1.0f));
        AssertSameRotation(rb->rotation, quarterTurnY);
    }

    void TestGravityIntegration() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        Entity body = entities.CreateEntity();
        entities.AddComponent<Rigidbody>(body);

        constexpr int ticks = 10;
        for (int i = 0; i < ticks; ++i) {
            physics.Update(PHYS_DT);
        }

        // semi-implicit euler: y_n = -g * dt^2 * n(n+1)/2
        const float expectedY = -PHYS_GRAVITY * PHYS_DT * PHYS_DT * ticks * (ticks + 1) / 2.0f;
        const Rigidbody* rb = entities.GetComponent<Rigidbody>(body);
        AssertVector(rb->position, glm::vec3(0.0f, expectedY, 0.0f));
        AssertVector(rb->velocity, glm::vec3(0.0f, -PHYS_GRAVITY * PHYS_DT * ticks, 0.0f));
    }

    void TestNoSyncWithoutTick() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        Entity body = entities.CreateEntity();
        Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
        rb->position = glm::vec3(4.0f, 0.0f, 0.0f);

        physics.Update(PHYS_DT * 0.5f);
        AssertVector(entities.GetComponent<Transform>(body)->GetLocalPosition(), glm::vec3(0.0f));
    }

    void TestSyncUnderOffsetParent() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Scene scene = BuildScene(entities, glm::vec3(5.0f, 0.0f, 0.0f), quarterTurnY);
        TFOps::UpdateWorldMatrices(entities); // cache the parent's world matrix

        Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
        rb->hasGravity = false;
        const glm::quat bodyRotation = glm::angleAxis(0.3f, glm::vec3(1.0f, 0.0f, 0.0f));
        rb->position = glm::vec3(7.0f, 3.0f, 0.0f);
        rb->rotation = bodyRotation;

        physics.Update(PHYS_DT);
        TFOps::UpdateWorldMatrices(entities);

        const Transform* body = entities.GetComponent<Transform>(scene.body);
        AssertVector(body->GetWorldPosition(), glm::vec3(7.0f, 3.0f, 0.0f));
        AssertSameRotation(body->GetWorldRotation(), bodyRotation);
    }

    void TestSyncUnderSceneRoot() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        Entity root = entities.CreateEntity();
        Entity body = entities.CreateEntity();
        entities.Parent(root, body);
        TFOps::UpdateWorldMatrices(entities);

        Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
        rb->hasGravity = false;
        rb->velocity = glm::vec3(PHYS_HZ, 0.0f, 0.0f); // 1 unit per tick

        physics.Update(PHYS_DT);
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(entities.GetComponent<Transform>(body)->GetWorldPosition(), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    void TestPhysicsPoseWriteSurvivesSync() {
        EntityManager entities;
        PhysicsSystem physics(entities);
        Entity root = entities.CreateEntity();
        Entity body = entities.CreateEntity();
        entities.Parent(root, body);
        TFOps::UpdateWorldMatrices(entities);

        Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
        rb->hasGravity = false;

        // physics-side pose writes (e.g. from the collision resolver) must not be
        // undone by the pull sync when the Transform was not edited
        rb->position = glm::vec3(3.0f, 4.0f, 5.0f);
        physics.Update(PHYS_DT * 0.5f); // pull only, no tick
        AssertVector(rb->position, glm::vec3(3.0f, 4.0f, 5.0f));

        physics.Update(PHYS_DT * 0.5f); // tick + push
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(rb->position, glm::vec3(3.0f, 4.0f, 5.0f));
        AssertVector(entities.GetComponent<Transform>(body)->GetWorldPosition(), glm::vec3(3.0f, 4.0f, 5.0f));
    }

    void TestTransformEditAdopted() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Scene scene = BuildScene(entities, glm::vec3(5.0f, 0.0f, 0.0f), quarterTurnY);
        TFOps::UpdateWorldMatrices(entities);

        Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
        rb->hasGravity = false;

        // a script moves the body through its Transform, in parent space
        Transform* body = entities.GetComponent<Transform>(scene.body);
        TFOps::SetLocalPosition(*body, glm::vec3(1.0f, 2.0f, 0.0f));
        TFOps::SetLocalRotation(*body, glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities); // the main loop syncs world matrices after scripts

        physics.Update(PHYS_DT * 0.5f); // pull only, no tick
        AssertVector(rb->position, glm::vec3(5.0f, 2.0f, -1.0f));
        AssertSameRotation(rb->rotation, quarterTurnY);
    }

    void TestNoDriftOverManyFrames() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        const glm::quat parentRotation = glm::angleAxis(0.7f, glm::normalize(glm::vec3(1.0f, 2.0f, 3.0f)));
        Scene scene = BuildScene(entities, glm::vec3(5.0f, -2.0f, 1.0f), parentRotation);
        TFOps::UpdateWorldMatrices(entities);

        Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
        rb->hasGravity = false;
        const glm::vec3 position = glm::vec3(1.25f, 2.5f, -3.75f);
        const glm::quat rotation = glm::angleAxis(1.1f, glm::normalize(glm::vec3(-1.0f, 0.5f, 2.0f)));
        rb->position = position;
        rb->rotation = rotation;

        // a resting body must keep its exact pose through repeated push/pull syncs
        for (int frame = 0; frame < 1000; ++frame) {
            physics.Update(PHYS_DT);
            TFOps::UpdateWorldMatrices(entities);
        }
        assert(rb->position == position);
        assert(rb->rotation == rotation);
    }

    /// BODIES RESTING, SLIDING AND ROLLING ON COLLIDERS
    /// ----------------------------------------------

    /**
     * @brief A sphere dropped on a static box comes to rest on its top face.
     * The pair is ordered by runtime id, so creating the sphere first makes it A.
     */
    void TestSphereRestsOnBox(bool sphereFirst) {
        EntityManager entities;
        PhysicsSystem physics(entities);

        Entity sphereEntity;
        Entity floorEntity;
        if (sphereFirst) {
            sphereEntity = CreatePlacedEntity(entities, glm::vec3(0.0f, 4.0f, 0.0f));
            floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        }
        else {
            floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
            sphereEntity = CreatePlacedEntity(entities, glm::vec3(0.0f, 4.0f, 0.0f));
        }

        BoxCollider floor;
        floor.halfExtents = glm::vec3(5.0f, 1.0f, 5.0f); // top face at y = 1
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        SphereCollider sphere;
        sphere.radius = 0.5f;
        entities.AddComponent<Rigidbody>(sphereEntity);
        entities.AddComponent<SphereCollider>(sphereEntity, sphere);

        for (int i = 0; i < 3 * PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        // the solver leaves about PHYS_PENETRATION_SLOP of overlap at rest
        const Rigidbody* rb = entities.GetComponent<Rigidbody>(sphereEntity);
        assert(std::abs(rb->position.y - 1.5f) < 0.05f);
        assert(std::abs(rb->velocity.y) < 0.1f);
        assert(Near(rb->position.x, 0.0f) && Near(rb->position.z, 0.0f));
        // the normal passes through the sphere's center, so contacts never turn it
        AssertVector(rb->angularVelocity, glm::vec3(0.0f));
    }

    /**
     * @brief A box dropped on a static box comes to rest on its top face.
     * The pair is ordered by runtime id, so creating the falling box first makes it A.
     */
    void TestBoxRestsOnBox(bool fallingFirst) {
        EntityManager entities;
        PhysicsSystem physics(entities);

        Entity fallingEntity;
        Entity floorEntity;
        if (fallingFirst) {
            fallingEntity = CreatePlacedEntity(entities, glm::vec3(0.0f, 4.0f, 0.0f));
            floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        }
        else {
            floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
            fallingEntity = CreatePlacedEntity(entities, glm::vec3(0.0f, 4.0f, 0.0f));
        }

        BoxCollider floor;
        floor.halfExtents = glm::vec3(5.0f, 1.0f, 5.0f); // top face at y = 1
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        entities.AddComponent<Rigidbody>(fallingEntity);
        entities.AddComponent<BoxCollider>(fallingEntity, box);

        for (int i = 0; i < 3 * PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        // the solver leaves about PHYS_PENETRATION_SLOP of overlap at rest
        const Rigidbody* rb = entities.GetComponent<Rigidbody>(fallingEntity);
        assert(std::abs(rb->position.y - 1.5f) < 0.05f);
        assert(std::abs(rb->velocity.y) < 0.1f);
        // the bounces push the 4 corners very slightly unevenly (they are solved one after
        // another), and friction turns the resulting tiny spin into sub-millimetre drift
        assert(std::abs(rb->position.x) < 0.01f && std::abs(rb->position.z) < 0.01f);
        // landing flat on 4 symmetric points does not turn it
        assert(std::abs(rb->rotation.w) > 0.9999f);
        assert(glm::length(rb->angularVelocity) < 0.01f);
    }

    // whether one of the body's axes points (up or down) along world y
    bool HasVerticalAxis(const Rigidbody& rb) {
        const glm::mat3 axes = glm::mat3_cast(rb.rotation);
        for (int i = 0; i < 3; ++i) {
            if (std::abs(axes[i].y) > 0.999f) {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief A half-extent-0.5 box over the floor (5, 1, 5) at the origin, simulated for seconds.
     * @return the box's rigidbody state at the end
     */
    Rigidbody DropBoxOnFloor(glm::vec3 position, glm::quat rotation, float seconds,
                             glm::vec3 velocity = glm::vec3(0.0f), glm::vec3 angularVelocity = glm::vec3(0.0f)) {
        EntityManager entities;
        PhysicsSystem physics(entities);

        Entity floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        BoxCollider floor;
        floor.halfExtents = glm::vec3(5.0f, 1.0f, 5.0f); // top face at y = 1, edges at x, z = +-5
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        Entity boxEntity = CreatePlacedEntity(entities, position, rotation);
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        entities.AddComponent<Rigidbody>(boxEntity);
        entities.AddComponent<BoxCollider>(boxEntity, box);
        Rigidbody* rb = entities.GetComponent<Rigidbody>(boxEntity);
        rb->velocity = velocity;
        rb->angularVelocity = angularVelocity;

        for (int i = 0; i < static_cast<int>(seconds * PHYS_HZ); ++i) {
            physics.Update(PHYS_DT);
        }
        return *entities.GetComponent<Rigidbody>(boxEntity);
    }

    // a box dropped tilted lands on an edge and tumbles onto a face
    void TestTiltedBoxSettlesFlat() {
        const glm::quat tilt = glm::angleAxis(glm::radians(20.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        const Rigidbody rb = DropBoxOnFloor(glm::vec3(0.0f, 3.0f, 0.0f), tilt, 5.0f);
        assert(HasVerticalAxis(rb));
        assert(std::abs(rb.position.y - 1.5f) < 0.05f);
        // landing on a corner with bounce and friction can tumble it over, it must stay on the floor
        assert(std::abs(rb.position.x) < 4.0f && std::abs(rb.position.z) < 4.0f);
        assert(glm::length(rb.angularVelocity) < 0.1f);
    }

    // a box whose center is over the floor stays on the edge, past it the box topples off
    void TestBoxOnLedge() {
        const glm::quat upright(1.0f, 0.0f, 0.0f, 0.0f);
        const Rigidbody supported = DropBoxOnFloor(glm::vec3(4.8f, 1.6f, 0.0f), upright, 3.0f);
        assert(std::abs(supported.position.y - 1.5f) < 0.05f);
        assert(HasVerticalAxis(supported));
        assert(supported.position.x < 5.0f);

        const Rigidbody overhanging = DropBoxOnFloor(glm::vec3(5.3f, 1.6f, 0.0f), upright, 3.0f);
        assert(overhanging.position.y < 0.5f); // fell past the floor's top
        assert(glm::length(overhanging.angularVelocity) > 0.1f || !HasVerticalAxis(overhanging));
    }

    // each box rests on the one below through a 4 point manifold
    void TestBoxStackSettles() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        Entity floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        BoxCollider floor;
        floor.halfExtents = glm::vec3(5.0f, 1.0f, 5.0f); // top face at y = 1
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        std::array<Entity, 3> boxes;
        for (int i = 0; i < 3; ++i) {
            boxes[i] = CreatePlacedEntity(entities, glm::vec3(0.0f, 2.0f + 1.5f * i, 0.0f));
            entities.AddComponent<Rigidbody>(boxes[i]);
            entities.AddComponent<BoxCollider>(boxes[i], box);
        }

        for (int i = 0; i < 4 * PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        // resting at 1.5, 2.5 and 3.5, less about PHYS_PENETRATION_SLOP per contact below
        for (int i = 0; i < 3; ++i) {
            const Rigidbody* rb = entities.GetComponent<Rigidbody>(boxes[i]);
            assert(std::abs(rb->position.y - (1.5f + i)) < 0.05f * (i + 1));
            assert(std::abs(rb->velocity.y) < 0.1f);
            // friction holds the stack nearly still. the top box lands about 0.02 off center and,
            // with friction not warm started, still creeps ~0.0002 m/s
            assert(std::abs(rb->position.x) < 0.05f && std::abs(rb->position.z) < 0.05f);
            assert(glm::length(glm::vec2(rb->velocity.x, rb->velocity.z)) < 0.01f);
            assert(HasVerticalAxis(*rb));
        }
    }

    // a box launched along the floor slides v^2 / (2 * friction * g) and stops
    void TestSlidingBoxStops() {
        const float speed = 3.0f;
        const Rigidbody rb = DropBoxOnFloor(glm::vec3(-2.0f, 1.5f, 0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 3.0f,
                                            glm::vec3(speed, 0.0f, 0.0f));
        const float expected = speed * speed / (2.0f * PHYS_FRICTION * PHYS_GRAVITY);
        const float travelled = rb.position.x + 2.0f;
        assert(std::abs(travelled - expected) < 0.15f * expected);
        assert(glm::length(rb.velocity) < 0.01f);
        assert(HasVerticalAxis(rb));
    }

    // gravity and the solver settings come from the config: with gravity along -z and no
    // friction, a box pressed against a wall slides along it without slowing down
    void TestPhysicsConfigIsUsed() {
        PhysicsConfig config;
        config.gravity = glm::vec3(0.0f, 0.0f, -4.0f);
        config.solver.friction = 0.0f;
        config.solver.restitution = 0.0f;

        EntityManager entities;
        PhysicsSystem physics(entities, config);

        const Entity faller = CreatePlacedEntity(entities, glm::vec3(0.0f, 50.0f, 0.0f));
        entities.AddComponent<Rigidbody>(faller);

        const Entity wall = CreatePlacedEntity(entities, glm::vec3(0.0f));
        BoxCollider wallBox;
        wallBox.halfExtents = glm::vec3(20.0f, 20.0f, 1.0f); // front face at z = 1
        entities.AddComponent<BoxCollider>(wall, wallBox);

        const Entity slider = CreatePlacedEntity(entities, glm::vec3(0.0f, 0.0f, 1.5f));
        Rigidbody sliderBody;
        sliderBody.velocity = glm::vec3(3.0f, 0.0f, 0.0f);
        entities.AddComponent<Rigidbody>(slider, sliderBody);
        entities.AddComponent<BoxCollider>(slider, BoxCollider{});

        for (int i = 0; i < PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        const glm::vec3 fallerVelocity = entities.GetComponent<Rigidbody>(faller)->velocity;
        assert(std::abs(fallerVelocity.z + 4.0f) < 0.01f);
        assert(Near(fallerVelocity.x, 0.0f) && Near(fallerVelocity.y, 0.0f));

        const Rigidbody* rb = entities.GetComponent<Rigidbody>(slider);
        assert(std::abs(rb->velocity.x - 3.0f) < 0.01f);
        assert(std::abs(rb->position.z - 1.5f) < 0.05f);
    }

    // friction at the 4 corners stops a box spinning in place on its face
    void TestSpinningBoxStops() {
        const Rigidbody rb = DropBoxOnFloor(glm::vec3(0.0f, 1.5f, 0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), 2.0f,
                                            glm::vec3(0.0f), glm::vec3(0.0f, 5.0f, 0.0f));
        assert(glm::length(rb.angularVelocity) < 0.01f);
        assert(std::abs(rb.position.x) < 0.05f && std::abs(rb.position.z) < 0.05f);
    }

    // a sphere launched along the floor skids, then rolls without slipping at 5/7 of its speed
    void TestSlidingSphereRolls() {
        EntityManager entities;
        PhysicsSystem physics(entities);

        Entity floorEntity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        BoxCollider floor;
        floor.halfExtents = glm::vec3(5.0f, 1.0f, 5.0f);
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        const float radius = 0.5f;
        Entity sphereEntity = CreatePlacedEntity(entities, glm::vec3(-4.0f, 1.0f + radius, 0.0f));
        SphereCollider sphere;
        sphere.radius = radius;
        entities.AddComponent<Rigidbody>(sphereEntity);
        entities.AddComponent<SphereCollider>(sphereEntity, sphere);
        entities.GetComponent<Rigidbody>(sphereEntity)->velocity = glm::vec3(2.0f, 0.0f, 0.0f);

        for (int i = 0; i < 2 * PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        // rolling: the bottom point, velocity + angularVelocity x (0, -r, 0), stands still
        const Rigidbody* rb = entities.GetComponent<Rigidbody>(sphereEntity);
        assert(std::abs(rb->velocity.x + rb->angularVelocity.z * radius) < 0.05f);
        assert(std::abs(rb->velocity.x - 2.0f * 5.0f / 7.0f) < 0.05f * 2.0f);
        assert(rb->position.x < 5.0f); // still on the floor
    }
}

int main() {
    TestPoseSeededFromHierarchy();
    TestGravityIntegration();
    TestNoSyncWithoutTick();
    TestSyncUnderOffsetParent();
    TestSyncUnderSceneRoot();
    TestPhysicsPoseWriteSurvivesSync();
    TestTransformEditAdopted();
    TestNoDriftOverManyFrames();
    TestSphereRestsOnBox(false);
    TestSphereRestsOnBox(true);
    TestBoxRestsOnBox(false);
    TestBoxRestsOnBox(true);
    TestBoxStackSettles();
    TestTiltedBoxSettlesFlat();
    TestBoxOnLedge();
    TestSlidingBoxStops();
    TestPhysicsConfigIsUsed();
    TestSpinningBoxStops();
    TestSlidingSphereRolls();
    TestRaycastReturnsNearest();
    TestRaycastHitsStaticBox();
    TestRaycastMisses();
    TestRaycastRejectsCandidateOffTheRay();
    TestRaycastAllSortsByDistance();
    TestRaycastAllStopsAtMaxDistance();
    TestRaycastAllClearsOut();
    TestRaycastAllAgreesWithRaycast();
    TestOverlapSphereFindsOverlaps();
    TestOverlapSphereTouchIsNotOverlap();
    TestOverlapSphereContainment();
    TestOverlapSphereRotatedBox();
    TestOverlapSphereClearsOut();
    TestOverlapBoxFindsOverlaps();
    TestOverlapBoxTouchIsNotOverlap();
    TestOverlapBoxContainment();
    TestOverlapBoxRotatedQuery();
    TestOverlapBoxClearsOut();
    TestCollisionEventForContact();
    TestNoCollisionEventsWithoutTick();
    TestNoCollisionEventsForStaticPair();
    TestCollisionEventForEachTick();
    TestQuerySeesMoveWithoutTick();
    TestSyncTransforms();
    TestMovedBodyCollidesInFirstTick();
    std::printf("physics_tests: all passed\n");
    return 0;
}
