#include "engine/physics/physics_manager.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/ecs_manager.h"
#include "engine/ecs/tfops.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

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

    // scene root -> parent (at parentPosition/parentRotation) -> body
    struct Scene {
        Entity root;
        Entity parent;
        Entity body;
    };

    Scene BuildScene(EcsManager& ecs, glm::vec3 parentPosition, glm::quat parentRotation) {
        Scene scene{ *ecs.CreateEntity(), *ecs.CreateEntity(), *ecs.CreateEntity() };
        ecs.SetScene(*ecs.GetEntity(scene.root.entityId));
        ecs.Parent(*ecs.GetEntity(scene.root.entityId), *ecs.GetEntity(scene.parent.entityId));
        ecs.Parent(*ecs.GetEntity(scene.parent.entityId), *ecs.GetEntity(scene.body.entityId));

        Transform* parentTransform = ecs.GetComponent<Transform>(scene.parent);
        TFOps::SetLocalPosition(*parentTransform, parentPosition);
        TFOps::SetLocalRotation(*parentTransform, parentRotation);
        return scene;
    }

    void TestPoseSeededFromHierarchy() {
        EcsManager ecs;
        PhysicsManager physics(ecs);

        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Scene scene = BuildScene(ecs, glm::vec3(10.0f, 0.0f, 0.0f), quarterTurnY);
        TFOps::SetLocalPosition(*ecs.GetComponent<Transform>(scene.body), glm::vec3(1.0f, 0.0f, 0.0f));

        // world matrices were never synced: seeding must walk the hierarchy itself
        Rigidbody* rb = ecs.AddComponent<Rigidbody>(scene.body);
        AssertVector(rb->position, glm::vec3(10.0f, 0.0f, -1.0f));
        AssertSameRotation(rb->rotation, quarterTurnY);
    }

    void TestGravityIntegration() {
        EcsManager ecs;
        PhysicsManager physics(ecs);
        Entity body = *ecs.CreateEntity();
        ecs.AddComponent<Rigidbody>(body);

        constexpr int ticks = 10;
        for (int i = 0; i < ticks; ++i) {
            physics.Update(PHYS_DT);
        }

        // semi-implicit euler: y_n = -g * dt^2 * n(n+1)/2
        const float expectedY = -PHYS_GRAVITY * PHYS_DT * PHYS_DT * ticks * (ticks + 1) / 2.0f;
        const Rigidbody* rb = ecs.GetComponent<Rigidbody>(body);
        AssertVector(rb->position, glm::vec3(0.0f, expectedY, 0.0f));
        AssertVector(rb->velocity, glm::vec3(0.0f, -PHYS_GRAVITY * PHYS_DT * ticks, 0.0f));
    }

    void TestNoSyncWithoutTick() {
        EcsManager ecs;
        PhysicsManager physics(ecs);
        Entity body = *ecs.CreateEntity();
        Rigidbody* rb = ecs.AddComponent<Rigidbody>(body);
        Rigidbody::SetPosition(*rb, glm::vec3(4.0f, 0.0f, 0.0f));

        physics.Update(PHYS_DT * 0.5f);
        AssertVector(ecs.GetComponent<Transform>(body)->GetLocalPosition(), glm::vec3(0.0f));
    }

    void TestSyncUnderOffsetParent() {
        EcsManager ecs;
        PhysicsManager physics(ecs);

        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        Scene scene = BuildScene(ecs, glm::vec3(5.0f, 0.0f, 0.0f), quarterTurnY);
        TFOps::UpdateWorldMatrices(ecs); // cache the parent's world matrix

        Rigidbody* rb = ecs.AddComponent<Rigidbody>(scene.body);
        rb->hasGravity = false;
        const glm::quat bodyRotation = glm::angleAxis(0.3f, glm::vec3(1.0f, 0.0f, 0.0f));
        Rigidbody::SetPosition(*rb, glm::vec3(7.0f, 3.0f, 0.0f));
        Rigidbody::SetRotation(*rb, bodyRotation);

        physics.Update(PHYS_DT);
        TFOps::UpdateWorldMatrices(ecs);

        const Transform* body = ecs.GetComponent<Transform>(scene.body);
        AssertVector(body->GetWorldPosition(), glm::vec3(7.0f, 3.0f, 0.0f));
        AssertSameRotation(body->GetWorldRotation(), bodyRotation);
    }

    void TestSyncUnderSceneRoot() {
        EcsManager ecs;
        PhysicsManager physics(ecs);
        Entity root = *ecs.CreateEntity();
        Entity body = *ecs.CreateEntity();
        ecs.SetScene(*ecs.GetEntity(root.entityId));
        ecs.Parent(*ecs.GetEntity(root.entityId), *ecs.GetEntity(body.entityId));
        TFOps::UpdateWorldMatrices(ecs);

        Rigidbody* rb = ecs.AddComponent<Rigidbody>(body);
        rb->hasGravity = false;
        rb->velocity = glm::vec3(PHYS_HZ, 0.0f, 0.0f); // 1 unit per tick

        physics.Update(PHYS_DT);
        TFOps::UpdateWorldMatrices(ecs);
        AssertVector(ecs.GetComponent<Transform>(body)->GetWorldPosition(), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    void TestColliderBVHLifecycle() {
        EcsManager ecs;
        PhysicsManager physics(ecs);
        assert(physics.GetBVH().Height() == -1);

        SphereCollider sphere;
        sphere.radius = 0.5f;

        Entity first = *ecs.CreateEntity();
        ecs.AddComponent<SphereCollider>(first, sphere);
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == 0);

        ecs.DestroyEntity(first);
        ecs.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);

        // the runtime id is reused; a stale BVH entry would reject this insert
        Entity second = *ecs.CreateEntity();
        assert(second.entityRuntimeIdx == first.entityRuntimeIdx);
        ecs.AddComponent<SphereCollider>(second, sphere);
        ecs.AddComponent<Rigidbody>(second);
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == 0);

        ecs.RemoveComponent<SphereCollider>(second);
        ecs.FlushRemovals();
        assert(physics.GetBVH().Validate());
        assert(physics.GetBVH().Height() == -1);
    }
}

int main() {
    TestPoseSeededFromHierarchy();
    TestGravityIntegration();
    TestNoSyncWithoutTick();
    TestSyncUnderOffsetParent();
    TestSyncUnderSceneRoot();
    TestColliderBVHLifecycle();
    std::printf("physics_tests: all passed\n");
    return 0;
}
