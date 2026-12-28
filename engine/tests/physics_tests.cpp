// #include "physics/physics_manager.h"
// #include "physics/physics_structures.h"
// #include "falling/physics/components/rigidbody.h"
// #include "falling/physics/components/sphere_collider.h"
// #include "falling/entities/components/transform.h"
// #include "falling/entities/entity_manager.h"
// #include "falling/entities/tfops.h"

// #include <cassert>
// #include <cmath>
// #include <cstdio>

// #include <glm/gtc/constants.hpp>
// #include <glm/gtc/quaternion.hpp>

// namespace {
//     bool Near(float left, float right) {
//         return std::abs(left - right) < 0.0001f;
//     }

//     void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
//         assert(Near(actual.x, expected.x));
//         assert(Near(actual.y, expected.y));
//         assert(Near(actual.z, expected.z));
//     }

//     // q and -q describe the same rotation, so compare their absolute dot.
//     void AssertSameRotation(const glm::quat& actual, const glm::quat& expected) {
//         assert(Near(std::abs(glm::dot(actual, expected)), 1.0f));
//     }

//     // scene root -> parent (at parentPosition/parentRotation) -> body
//     struct Scene {
//         Entity root;
//         Entity parent;
//         Entity body;
//     };

//     Scene BuildScene(EntityManager& entities, glm::vec3 parentPosition, glm::quat parentRotation) {
//         Scene scene{ *entities.CreateEntity(), *entities.CreateEntity(), *entities.CreateEntity() };
//         entities.SetScene(*entities.GetEntity(scene.root.entityId));
//         entities.Parent(*entities.GetEntity(scene.root.entityId), *entities.GetEntity(scene.parent.entityId));
//         entities.Parent(*entities.GetEntity(scene.parent.entityId), *entities.GetEntity(scene.body.entityId));

//         Transform* parentTransform = entities.GetComponent<Transform>(scene.parent);
//         TFOps::SetLocalPosition(*parentTransform, parentPosition);
//         TFOps::SetLocalRotation(*parentTransform, parentRotation);
//         return scene;
//     }

//     void TestPoseSeededFromHierarchy() {
//         EntityManager entities;
//         PhysicsManager physics(entities);

//         const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
//         Scene scene = BuildScene(entities, glm::vec3(10.0f, 0.0f, 0.0f), quarterTurnY);
//         TFOps::SetLocalPosition(*entities.GetComponent<Transform>(scene.body), glm::vec3(1.0f, 0.0f, 0.0f));
//         TFOps::UpdateWorldMatrices(entities); // the main loop syncs world matrices after scripts

//         // seeding reads the cached world pose
//         Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
//         AssertVector(rb->position, glm::vec3(10.0f, 0.0f, -1.0f));
//         AssertSameRotation(rb->rotation, quarterTurnY);
//     }

//     void TestGravityIntegration() {
//         EntityManager entities;
//         PhysicsManager physics(entities);
//         Entity body = *entities.CreateEntity();
//         entities.AddComponent<Rigidbody>(body);

//         constexpr int ticks = 10;
//         for (int i = 0; i < ticks; ++i) {
//             physics.Update(PHYS_DT);
//         }

//         // semi-implicit euler: y_n = -g * dt^2 * n(n+1)/2
//         const float expectedY = -PHYS_GRAVITY * PHYS_DT * PHYS_DT * ticks * (ticks + 1) / 2.0f;
//         const Rigidbody* rb = entities.GetComponent<Rigidbody>(body);
//         AssertVector(rb->position, glm::vec3(0.0f, expectedY, 0.0f));
//         AssertVector(rb->velocity, glm::vec3(0.0f, -PHYS_GRAVITY * PHYS_DT * ticks, 0.0f));
//     }

//     void TestNoSyncWithoutTick() {
//         EntityManager entities;
//         PhysicsManager physics(entities);
//         Entity body = *entities.CreateEntity();
//         Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
//         rb->position = glm::vec3(4.0f, 0.0f, 0.0f);

//         physics.Update(PHYS_DT * 0.5f);
//         AssertVector(entities.GetComponent<Transform>(body)->GetLocalPosition(), glm::vec3(0.0f));
//     }

//     void TestSyncUnderOffsetParent() {
//         EntityManager entities;
//         PhysicsManager physics(entities);

//         const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
//         Scene scene = BuildScene(entities, glm::vec3(5.0f, 0.0f, 0.0f), quarterTurnY);
//         TFOps::UpdateWorldMatrices(entities); // cache the parent's world matrix

//         Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
//         rb->hasGravity = false;
//         const glm::quat bodyRotation = glm::angleAxis(0.3f, glm::vec3(1.0f, 0.0f, 0.0f));
//         rb->position = glm::vec3(7.0f, 3.0f, 0.0f);
//         rb->rotation = bodyRotation;

//         physics.Update(PHYS_DT);
//         TFOps::UpdateWorldMatrices(entities);

//         const Transform* body = entities.GetComponent<Transform>(scene.body);
//         AssertVector(body->GetWorldPosition(), glm::vec3(7.0f, 3.0f, 0.0f));
//         AssertSameRotation(body->GetWorldRotation(), bodyRotation);
//     }

//     void TestSyncUnderSceneRoot() {
//         EntityManager entities;
//         PhysicsManager physics(entities);
//         Entity root = *entities.CreateEntity();
//         Entity body = *entities.CreateEntity();
//         entities.SetScene(*entities.GetEntity(root.entityId));
//         entities.Parent(*entities.GetEntity(root.entityId), *entities.GetEntity(body.entityId));
//         TFOps::UpdateWorldMatrices(entities);

//         Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
//         rb->hasGravity = false;
//         rb->velocity = glm::vec3(PHYS_HZ, 0.0f, 0.0f); // 1 unit per tick

//         physics.Update(PHYS_DT);
//         TFOps::UpdateWorldMatrices(entities);
//         AssertVector(entities.GetComponent<Transform>(body)->GetWorldPosition(), glm::vec3(1.0f, 0.0f, 0.0f));
//     }

//     void TestPhysicsPoseWriteSurvivesSync() {
//         EntityManager entities;
//         PhysicsManager physics(entities);
//         Entity root = *entities.CreateEntity();
//         Entity body = *entities.CreateEntity();
//         entities.SetScene(*entities.GetEntity(root.entityId));
//         entities.Parent(*entities.GetEntity(root.entityId), *entities.GetEntity(body.entityId));
//         TFOps::UpdateWorldMatrices(entities);

//         Rigidbody* rb = entities.AddComponent<Rigidbody>(body);
//         rb->hasGravity = false;

//         // physics-side pose writes (e.g. from the collision resolver) must not be
//         // undone by the pull sync when the Transform was not edited
//         rb->position = glm::vec3(3.0f, 4.0f, 5.0f);
//         physics.Update(PHYS_DT * 0.5f); // pull only, no tick
//         AssertVector(rb->position, glm::vec3(3.0f, 4.0f, 5.0f));

//         physics.Update(PHYS_DT * 0.5f); // tick + push
//         TFOps::UpdateWorldMatrices(entities);
//         AssertVector(rb->position, glm::vec3(3.0f, 4.0f, 5.0f));
//         AssertVector(entities.GetComponent<Transform>(body)->GetWorldPosition(), glm::vec3(3.0f, 4.0f, 5.0f));
//     }

//     void TestTransformEditAdopted() {
//         EntityManager entities;
//         PhysicsManager physics(entities);

//         const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
//         Scene scene = BuildScene(entities, glm::vec3(5.0f, 0.0f, 0.0f), quarterTurnY);
//         TFOps::UpdateWorldMatrices(entities);

//         Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
//         rb->hasGravity = false;

//         // a script moves the body through its Transform, in parent space
//         Transform* body = entities.GetComponent<Transform>(scene.body);
//         TFOps::SetLocalPosition(*body, glm::vec3(1.0f, 2.0f, 0.0f));
//         TFOps::SetLocalRotation(*body, glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
//         TFOps::UpdateWorldMatrices(entities); // the main loop syncs world matrices after scripts

//         physics.Update(PHYS_DT * 0.5f); // pull only, no tick
//         AssertVector(rb->position, glm::vec3(5.0f, 2.0f, -1.0f));
//         AssertSameRotation(rb->rotation, quarterTurnY);
//     }

//     void TestNoDriftOverManyFrames() {
//         EntityManager entities;
//         PhysicsManager physics(entities);

//         const glm::quat parentRotation = glm::angleAxis(0.7f, glm::normalize(glm::vec3(1.0f, 2.0f, 3.0f)));
//         Scene scene = BuildScene(entities, glm::vec3(5.0f, -2.0f, 1.0f), parentRotation);
//         TFOps::UpdateWorldMatrices(entities);

//         Rigidbody* rb = entities.AddComponent<Rigidbody>(scene.body);
//         rb->hasGravity = false;
//         const glm::vec3 position = glm::vec3(1.25f, 2.5f, -3.75f);
//         const glm::quat rotation = glm::angleAxis(1.1f, glm::normalize(glm::vec3(-1.0f, 0.5f, 2.0f)));
//         rb->position = position;
//         rb->rotation = rotation;

//         // a resting body must keep its exact pose through repeated push/pull syncs
//         for (int frame = 0; frame < 1000; ++frame) {
//             physics.Update(PHYS_DT);
//             TFOps::UpdateWorldMatrices(entities);
//         }
//         assert(rb->position == position);
//         assert(rb->rotation == rotation);
//     }

//     void TestColliderBVHLifecycle() {
//         EntityManager entities;
//         PhysicsManager physics(entities);
//         assert(physics.GetBVH().Height() == -1);

//         SphereCollider sphere;
//         sphere.radius = 0.5f;

//         Entity first = *entities.CreateEntity();
//         entities.AddComponent<SphereCollider>(first, sphere);
//         assert(physics.GetBVH().Validate());
//         assert(physics.GetBVH().Height() == 0);

//         entities.DestroyEntity(first);
//         entities.FlushRemovals();
//         assert(physics.GetBVH().Validate());
//         assert(physics.GetBVH().Height() == -1);

//         // the runtime id is reused; a stale BVH entry would reject this insert
//         Entity second = *entities.CreateEntity();
//         assert(second.entityRuntimeIdx == first.entityRuntimeIdx);
//         entities.AddComponent<SphereCollider>(second, sphere);
//         entities.AddComponent<Rigidbody>(second);
//         assert(physics.GetBVH().Validate());
//         assert(physics.GetBVH().Height() == 0);

//         entities.RemoveComponent<SphereCollider>(second);
//         entities.FlushRemovals();
//         assert(physics.GetBVH().Validate());
//         assert(physics.GetBVH().Height() == -1);
//     }
// }

// int main() {
//     TestPoseSeededFromHierarchy();
//     TestGravityIntegration();
//     TestNoSyncWithoutTick();
//     TestSyncUnderOffsetParent();
//     TestSyncUnderSceneRoot();
//     TestPhysicsPoseWriteSurvivesSync();
//     TestTransformEditAdopted();
//     TestNoDriftOverManyFrames();
//     TestColliderBVHLifecycle();
//     std::printf("physics_tests: all passed\n");
//     return 0;
// }

int main() {
    
}