#pragma once

#include "engine/ecs/ecs_manager.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/physics/physics_structures.h"
#include "engine/physics/bvh.h"

class PhysicsManager {
public:
    PhysicsManager(EcsManager& ecsManager);
    ~PhysicsManager();

    void AddCollider(ECS_RID rid, ColliderType type);
    void RemoveCollider(ECS_RID rid, ColliderType type);
    void Update(float dt);

private:
    EcsManager& ecsManager;
    BVH bvh;

    float accumulatedTime = 0.0f; // sits between 0 and PHYS_DT, since it resets after PHYS_DT

    /**
     * @brief Updates the physics simulation for a single tick of length PHYS_DT
     */
    void Tick();

    AABB ComputeSphereAABB(ECS_RID rid, SphereCollider* sphere);
};