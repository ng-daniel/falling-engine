#include "engine/physics/physics_manager.h"
#include "engine/physics/components/rigidbody.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/ecs/tfops.h"

PhysicsManager::PhysicsManager(EcsManager& ecsManager)
    : ecsManager(ecsManager) {
}

PhysicsManager::~PhysicsManager() {
}

AABB PhysicsManager::ComputeSphereAABB(ECS_RID rid, SphereCollider* sphere) {
    Transform* transform = ecsManager.GetComponent<Transform>(rid);
    AABB outAABB = {
        transform->GetWorldPosition() - glm::vec3(sphere->radius),
        transform->GetWorldPosition() + glm::vec3(sphere->radius)
    };
    return BVH::ComputeFatAABB(outAABB);
}

void PhysicsManager::AddCollider(ECS_RID rid, ColliderType type) {
    if (type == SPHERE) {
        SphereCollider* sphere = ecsManager.AddComponent<SphereCollider>(rid);
        AABB aabb = ComputeSphereAABB(rid, sphere);
        bvh.Insert(rid, aabb);
    }
}

void PhysicsManager::RemoveCollider(ECS_RID rid, ColliderType type) {
    if (type == SPHERE) {
        bvh.Remove(rid);
        ecsManager.RemoveComponent<SphereCollider>(rid);
    }
}

void PhysicsManager::Update(float dt) {
    accumulatedTime += dt;
    // while loop to account for frames exceeding 2 * PHYS_DT
    while (accumulatedTime >= PHYS_DT) {
        Tick();
        accumulatedTime -= PHYS_DT;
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
        
        // compute and apply position change based on velocity and time step
        glm::vec3 dp = rb.velocity * PHYS_DT;
        TFOps::ChangeLocalPosition(
            *ecsManager.GetComponent<Transform>(entityId),
            dp
        );
    }
}