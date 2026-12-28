#include "physics/physics_manager.h"
#include "physics/physics_structures.h"
#include "falling/physics/components/box_collider.h"
#include "falling/physics/components/rigidbody.h"
#include "falling/physics/components/sphere_collider.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <optional>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

using namespace falling;

namespace {
    constexpr float FAT_MARGIN = 0.1f; // BVH::FAT_AABB_MARGIN

    bool Near(float left, float right) {
        return std::abs(left - right) < 0.0001f;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
        assert(Near(actual.x, expected.x));
        assert(Near(actual.y, expected.y));
        assert(Near(actual.z, expected.z));
    }

    // a static collider's stored fat AABB is its tight AABB padded by the margin
    void AssertTightAABB(const BVH& bvh, EntityIndex id, const glm::vec3& min, const glm::vec3& max) {
        const std::optional<AABB> fat = bvh.GetFatAABB(id);
        assert(fat.has_value());
        AssertVector(fat->min, min - glm::vec3(FAT_MARGIN));
        AssertVector(fat->max, max + glm::vec3(FAT_MARGIN));
    }

    Entity CreatePlacedEntity(EntityManager& entities, glm::vec3 position, glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f)) {
        Entity entity = entities.CreateEntity();
        Transform* transform = entities.GetComponent<Transform>(entity);
        TFOps::SetLocalPosition(*transform, position);
        TFOps::SetLocalRotation(*transform, rotation);
        return entity;
    }

    void TestBoxAABBAxisAligned() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(1.0f, 2.0f, 3.0f));
        BoxCollider box;
        box.halfExtents = glm::vec3(1.0f, 2.0f, 3.0f);
        entities.AddComponent<BoxCollider>(entity, box);

        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == 0);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(0.0f), glm::vec3(2.0f, 4.0f, 6.0f));
    }

    void TestBoxAABBRotated() {
        EntityManager entities;
        PhysicsManager physics(entities);

        // a unit cube turned 45 degrees about Y spans sqrt(2) along x and z
        const glm::quat eighthTurnY = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f), eighthTurnY);
        BoxCollider box;
        box.halfExtents = glm::vec3(1.0f);
        entities.AddComponent<BoxCollider>(entity, box);

        const float r = std::sqrt(2.0f);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(-r, -1.0f, -r), glm::vec3(r, 1.0f, r));
    }

    void TestBoxRelativeOriginRotates() {
        EntityManager entities;
        PhysicsManager physics(entities);

        // +x offset turned a quarter about Y lands on -z
        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f), quarterTurnY);
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        box.relativeOrigin = glm::vec3(2.0f, 0.0f, 0.0f);
        entities.AddComponent<BoxCollider>(entity, box);

        AssertTightAABB(physics.GetBVH(), entity.index,
            glm::vec3(-0.5f, -0.5f, -2.5f), glm::vec3(0.5f, 0.5f, -1.5f));
    }

    void TestBoxLifecycle() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity first = CreatePlacedEntity(entities, glm::vec3(0.0f));
        entities.AddComponent<BoxCollider>(first);
        assert(physics.GetBVH().Height() == 0);

        entities.DestroyEntity(first);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);

        // the runtime id is reused, a stale BVH entry would reject this insert
        Entity second = CreatePlacedEntity(entities, glm::vec3(0.0f));
        assert(second.index == first.index);
        entities.AddComponent<BoxCollider>(second);
        assert(physics.GetBVH().Height() == 0);

        entities.RemoveComponent<BoxCollider>(second);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);
    }

    void TestSphereLifecycle() {
        EntityManager entities;
        PhysicsManager physics(entities);
        SphereCollider sphere;
        sphere.radius = 0.5f;

        Entity first = entities.CreateEntity();
        entities.AddComponent<SphereCollider>(first, sphere);
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == 0);

        entities.DestroyEntity(first);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);

        // the runtime id is reused; a stale BVH entry would reject this insert
        Entity second = entities.CreateEntity();
        assert(second.index == first.index);
        entities.AddComponent<SphereCollider>(second, sphere);
        entities.AddComponent<Rigidbody>(second);
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == 0);

        entities.RemoveComponent<SphereCollider>(second);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);
    }

    void TestDestroyedParentRemovesChildCollider() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity parent = CreatePlacedEntity(entities, glm::vec3(0.0f));
        Entity child = CreatePlacedEntity(entities, glm::vec3(1.0f));
        entities.Parent(parent, child);
        entities.AddComponent<BoxCollider>(child);
        assert(physics.GetBVH().Height() == 0);

        entities.DestroyEntity(parent);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);
    }

    void TestSecondColliderRejected() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        SphereCollider sphere;
        sphere.radius = 1.0f;
        entities.AddComponent<SphereCollider>(entity, sphere);
        BoxCollider box;
        box.halfExtents = glm::vec3(5.0f);
        entities.AddComponent<BoxCollider>(entity, box); // rejected, the sphere owns the leaf

        assert(physics.GetBVH().Height() == 0);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(-1.0f), glm::vec3(1.0f));

        // a tick must not move the sphere's leaf to the box's bounds
        physics.Update(PHYS_DT);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(-1.0f), glm::vec3(1.0f));

        // removing the rejected box keeps the sphere's leaf
        entities.RemoveComponent<BoxCollider>(entity);
        entities.FlushRemovals();
        assert(physics.GetBVH().Height() == 0);

        entities.RemoveComponent<SphereCollider>(entity);
        entities.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);
    }

    void TestBoxFollowsRigidbody() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        entities.AddComponent<Rigidbody>(entity);
        entities.AddComponent<BoxCollider>(entity);
        const float startMinY = physics.GetBVH().GetFatAABB(entity.index)->min.y;

        for (int i = 0; i < 60; ++i) {
            physics.Update(PHYS_DT);
        }

        const Rigidbody* rb = entities.GetComponent<Rigidbody>(entity);
        const std::optional<AABB> fat = physics.GetBVH().GetFatAABB(entity.index);
        assert(rb->position.y < -1.0f);
        assert(fat->min.y < startMinY);
        // the fat AABB still holds the box at the rigidbody's pose
        assert(fat->min.y <= rb->position.y - 0.5f && fat->max.y >= rb->position.y + 0.5f);
        assert(physics.GetBVH().Validate());
    }

    Entity CreateScaledEntity(EntityManager& entities, glm::vec3 position, glm::vec3 scale) {
        Entity entity = CreatePlacedEntity(entities, position);
        TFOps::SetLocalScale(*entities.GetComponent<Transform>(entity), scale);
        return entity;
    }

    void TestScaledBoxAABB() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreateScaledEntity(entities, glm::vec3(0.0f), glm::vec3(2.0f, 3.0f, 4.0f));
        BoxCollider box;
        box.halfExtents = glm::vec3(1.0f);
        entities.AddComponent<BoxCollider>(entity, box);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(-2.0f, -3.0f, -4.0f), glm::vec3(2.0f, 3.0f, 4.0f));
    }

    // a sphere under non-uniform scale is sized by the largest axis
    void TestScaledSphereAABB() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreateScaledEntity(entities, glm::vec3(0.0f), glm::vec3(1.0f, 3.0f, 2.0f));
        SphereCollider sphere;
        sphere.radius = 1.0f;
        entities.AddComponent<SphereCollider>(entity, sphere);
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(-3.0f), glm::vec3(3.0f));
    }

    void TestScaledRelativeOrigin() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreateScaledEntity(entities, glm::vec3(0.0f), glm::vec3(2.0f));
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        box.relativeOrigin = glm::vec3(1.0f, 0.0f, 0.0f);
        entities.AddComponent<BoxCollider>(entity, box);
        // offset scaled to x = 2, half extents scaled to 1
        AssertTightAABB(physics.GetBVH(), entity.index, glm::vec3(1.0f, -1.0f, -1.0f), glm::vec3(3.0f, 1.0f, 1.0f));
    }

    // a unit box scaled (5, 1, 5) is the same floor as half extents (5, 1, 5)
    void TestBoxRestsOnScaledFloor() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity floorEntity = CreateScaledEntity(entities, glm::vec3(0.0f), glm::vec3(5.0f, 1.0f, 5.0f));
        BoxCollider floor;
        floor.halfExtents = glm::vec3(1.0f);
        entities.AddComponent<BoxCollider>(floorEntity, floor);

        Entity boxEntity = CreatePlacedEntity(entities, glm::vec3(3.0f, 4.0f, 0.0f)); // past the unscaled floor's edge
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        entities.AddComponent<Rigidbody>(boxEntity);
        entities.AddComponent<BoxCollider>(boxEntity, box);

        for (int i = 0; i < 3 * PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }
        const Rigidbody* rb = entities.GetComponent<Rigidbody>(boxEntity);
        assert(std::abs(rb->position.y - 1.5f) < 0.05f);
        assert(std::abs(rb->velocity.y) < 0.1f);
    }

    // inertia uses the scaled size: half extents 0.5 at scale 2 is a box of half extents 1
    void TestScaledBoxInertia() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreateScaledEntity(entities, glm::vec3(0.0f), glm::vec3(2.0f));
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        entities.AddComponent<Rigidbody>(entity);
        entities.AddComponent<BoxCollider>(entity, box);
        AssertVector(entities.GetComponent<Rigidbody>(entity)->inertiaPerMass, glm::vec3(2.0f / 3.0f));
    }

    // scaling a dynamic body's transform at runtime resizes its collider and inertia
    void TestRuntimeScaleChange() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        BoxCollider box;
        box.halfExtents = glm::vec3(0.5f);
        Rigidbody* rb = entities.AddComponent<Rigidbody>(entity);
        rb->hasGravity = false;
        entities.AddComponent<BoxCollider>(entity, box);
        AssertVector(rb->inertiaPerMass, glm::vec3(1.0f / 6.0f));

        // as the main loop does: a script edits the transform, then world matrices are synced
        TFOps::SetLocalScale(*entities.GetComponent<Transform>(entity), glm::vec3(2.0f));
        TFOps::UpdateWorldMatrices(entities);
        physics.Update(PHYS_DT);

        rb = entities.GetComponent<Rigidbody>(entity);
        AssertVector(rb->scale, glm::vec3(2.0f));
        AssertVector(rb->inertiaPerMass, glm::vec3(2.0f / 3.0f));
        const std::optional<AABB> fat = physics.GetBVH().GetFatAABB(entity.index);
        assert(fat.has_value());
        assert(fat->min.x <= -1.0f && fat->max.x >= 1.0f && fat->min.y <= -1.0f && fat->max.z >= 1.0f);
    }

    void TestInertiaFromBoxCollider() {
        EntityManager entities;
        PhysicsManager physics(entities);

        // rigidbody first, as the game's initializer adds them
        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        Rigidbody* rb = entities.AddComponent<Rigidbody>(entity);
        AssertVector(rb->inertiaPerMass, glm::vec3(0.4f)); // no collider yet

        BoxCollider box;
        box.halfExtents = glm::vec3(1.0f, 2.0f, 3.0f);
        entities.AddComponent<BoxCollider>(entity, box);
        rb = entities.GetComponent<Rigidbody>(entity);
        // 1/3 (hy^2 + hz^2, hx^2 + hz^2, hx^2 + hy^2)
        AssertVector(rb->inertiaPerMass, glm::vec3(13.0f, 10.0f, 5.0f) / 3.0f);

        // without its collider the body falls back to a unit sphere
        entities.RemoveComponent<BoxCollider>(entity);
        entities.FlushRemovals();
        rb = entities.GetComponent<Rigidbody>(entity);
        AssertVector(rb->inertiaPerMass, glm::vec3(0.4f));
    }

    void TestInertiaFromSphereColliderAddedFirst() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        SphereCollider sphere;
        sphere.radius = 2.0f;
        entities.AddComponent<SphereCollider>(entity, sphere);
        const Rigidbody* rb = entities.AddComponent<Rigidbody>(entity);
        AssertVector(rb->inertiaPerMass, glm::vec3(0.4f * 4.0f));
    }

    void TestSpinningBoxRotatesAndSyncs() {
        EntityManager entities;
        PhysicsManager physics(entities);

        Entity entity = CreatePlacedEntity(entities, glm::vec3(0.0f));
        Rigidbody* rb = entities.AddComponent<Rigidbody>(entity);
        rb->hasGravity = false;
        rb->angularVelocity = glm::vec3(0.0f, glm::half_pi<float>(), 0.0f); // a quarter turn per second
        BoxCollider box;
        box.halfExtents = glm::vec3(2.0f, 0.5f, 0.5f); // long along x
        entities.AddComponent<BoxCollider>(entity, box);

        for (int i = 0; i < PHYS_HZ; ++i) {
            physics.Update(PHYS_DT);
        }

        // after a quarter turn about y, local x points along world -z
        rb = entities.GetComponent<Rigidbody>(entity);
        const glm::vec3 longAxis = rb->rotation * glm::vec3(1.0f, 0.0f, 0.0f);
        assert(std::abs(longAxis.z + 1.0f) < 0.01f);

        // the fat AABB must now hold the box's long side along z
        const std::optional<AABB> fat = physics.GetBVH().GetFatAABB(entity.index);
        assert(fat->max.z >= 2.0f - 0.01f && fat->min.z <= -2.0f + 0.01f);
        assert(physics.GetBVH().Validate());

        // the rotation is written back to the transform (no parent, so local is world)
        const glm::quat local = entities.GetComponent<Transform>(entity)->GetLocalRotation();
        assert(std::abs(std::abs(glm::dot(local, rb->rotation)) - 1.0f) < 1e-5f);
    }
}

int main() {
    TestBoxAABBAxisAligned();
    TestBoxAABBRotated();
    TestBoxRelativeOriginRotates();
    TestBoxLifecycle();
    TestSphereLifecycle();
    TestDestroyedParentRemovesChildCollider();
    TestSecondColliderRejected();
    TestBoxFollowsRigidbody();
    TestScaledBoxAABB();
    TestScaledSphereAABB();
    TestScaledRelativeOrigin();
    TestBoxRestsOnScaledFloor();
    TestScaledBoxInertia();
    TestRuntimeScaleChange();
    TestInertiaFromBoxCollider();
    TestInertiaFromSphereColliderAddedFirst();
    TestSpinningBoxRotatesAndSyncs();
    std::printf("collider_tests: all passed\n");
    return 0;
}
