#pragma once

#include "engine/ecs/ecs_manager.h"
#include "engine/ecs/ecs_runtime_id.h"
#include "engine/scripting/components/script_data.h"
#include "engine/scripting/script_manager.h"
#include "engine/tools/ecs_extras.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/random.h"

#include "engine/physics/components/rigidbody.h"
#include "engine/physics/components/sphere_collider.h"
#include "engine/physics/components/box_collider.h"

#include "rotator.h"

#include <glm/detail/qualifier.hpp>
#include <glm/ext/vector_float3.hpp>
#include <string>

struct Initializer : falling::ScriptData { 
    falling::UUID modelUUID;
    falling::UUID floorUUID;
    
    float distance;
    int xSize;
    int ySize;
    int zSize;

    float halfXSize;
    float halfYSize;
    float halfZSize;

    int numToSpawn = 0;
    int totalCount;

    bool useBoxColliders = false; // spawned models get a BoxCollider instead of a SphereCollider

    bool firstUpdate = true;
    
    std::string GetType() const override { return "Initializer"; }
    
    static void OnCreate(falling::ScriptContext& context, falling::Entity entity, falling::ScriptData& scriptData) {}

    // static void AddSpawnCollider(falling::ScriptContext& context, const Initializer& initializer, falling::Entity& entity) {
    //     if (initializer.useBoxColliders) {
    //         falling::BoxCollider box;
    //         // box.halfExtents = glm::vec3(0.2f, 0.5f, 0.5f);
    //         box.halfExtents = glm::vec3(1.0f);
    //         context.ecs.AddComponent<falling::BoxCollider>(entity, box);
    //     }
    //     else {
    //         context.ecs.AddComponent<falling::SphereCollider>(entity, falling::SphereCollider{});
    //     }
    // }

    static void OnUpdate(falling::ScriptContext& context, falling::Entity entity, falling::ScriptData& scriptData) {
        Initializer& initializer = static_cast<Initializer&>(scriptData);
        
        if (initializer.firstUpdate) {
            initializer.firstUpdate = false;
            falling::Entity * floor = falling::ECSExtras::BuildEntityFromModel(
                context.assets,
                context.ecs,
                initializer.floorUUID
            );
            falling::Transform * floorTransform = context.ecs.GetComponent<falling::Transform>(floor->entityRuntimeIdx);
            falling::TFOps::SetWorldPosition(
                context.ecs,
                *floorTransform,
                glm::vec3(0.0f, -20.0f, -0.0f)
            );
            falling::TFOps::SetWorldScale(
                context.ecs,
                *floorTransform,
                glm::vec3(100.0f, 1.0f, 100.0f)
            );
            falling::BoxCollider floorBox;
            floorBox.halfExtents = {1.0f, 1.0f, 1.0f};
            context.ecs.AddComponent<falling::BoxCollider>(*floor, floorBox);
        }
        
        while (initializer.numToSpawn < initializer.totalCount) {
            
            falling::Entity * modelRootEntity = falling::ECSExtras::BuildEntityFromModel(
                context.assets,
                context.ecs,
                initializer.modelUUID
            );

            // shift all meshes rooted at the model root entity down 1 unit
            falling::Transform * modelRootTransform = context.ecs.GetComponent<falling::Transform>(*modelRootEntity);
            falling::ECS_RID firstChild = modelRootTransform->firstChildRid;
            falling::ECS_RID child = firstChild;
            bool firstIteration = true;
            while (child != firstChild || firstIteration) {
                falling::Transform * childTransform = context.ecs.GetComponent<falling::Transform>(child);
                falling::TFOps::ChangeWorldPosition(
                    context.ecs,
                    *childTransform,
                    glm::vec3(0.0f, -1.0f, 0.0f)
                );
                child = childTransform->nextSiblingRid;
                firstIteration = false;
            }

            falling::Entity * root = context.ecs.GetEntity(context.ecs.GetScene());
            context.ecs.Parent(*root, *modelRootEntity);
            
            int x = initializer.numToSpawn % initializer.xSize;
            int y = (initializer.numToSpawn / initializer.xSize) % initializer.ySize;
            int z = initializer.numToSpawn / (initializer.xSize * initializer.ySize);
            falling::TFOps::ChangeWorldPosition(
                context.ecs,
                *modelRootTransform,
                glm::vec3(
                    static_cast<float>((x - initializer.halfXSize) * initializer.distance),
                    static_cast<float>((y - initializer.halfYSize) * initializer.distance),
                    static_cast<float>((z - initializer.halfZSize) * initializer.distance)
                )
            );

            // const bool hasGravity = true;
            // if (hasGravity) {
            //     falling::Rigidbody * rb = context.ecs.AddComponent<falling::Rigidbody>(*modelRootEntity);
            //     AddSpawnCollider(context, initializer, *modelRootEntity);

            //     // apply an impulse in a random upwards direction
            //     // glm::vec3 impulse = glm::vec3(
            //     //     falling::Random::RandFloat(-1.0f, 1.0f),
            //     //     falling::Random::RandFloat(0.5f, 1.0f),
            //     //     falling::Random::RandFloat(-1.0f, 1.0f)
            //     // );
            //     // falling::Rigidbody::AddImpulse(*rb, impulse * 10.0f);
            // }
            // else {
            //     AddSpawnCollider(context, initializer, *modelRootEntity);
            //     Rotator * rotator = context.scripts.AddScript<Rotator>(*modelRootEntity);
            //     Rotator::SetSpeed(*rotator, falling::Random::RandFloat(10.0f, 20.0f));
            //     Rotator::SetHoverOscillationSpeed(*rotator, 1.0f);
            //     Rotator::SetHoverOscillationAmplitude(*rotator, 0.5f);
            //     Rotator::SetRotationAxis(*rotator, glm::vec3(0.0f, 1.0f, 0.0f));
            //     Rotator::SetInitialTimer(*rotator, float(x + z + y) / 2.0f);
            // }

            falling::Rigidbody * rb = context.ecs.AddComponent<falling::Rigidbody>(*modelRootEntity);
            falling::BoxCollider col;
            col.halfExtents = {0.45f, 1.0f, 0.1f};
            col.relativeOrigin = {0.0f, 0.0f, 0.0f};
            context.ecs.AddComponent<falling::BoxCollider>(modelRootEntity->entityRuntimeIdx, col);
            
            initializer.numToSpawn++;
        }
    }

    static void Initialize(
        falling::ScriptData& scriptData,
        int x, int y, int z, float dist,
        falling::UUID modelUUID,
        falling::UUID floorUUID,
        bool useBoxColliders = false
    ) {
        Initializer& initializer = static_cast<Initializer&>(scriptData);
        initializer.modelUUID = modelUUID;
        initializer.floorUUID = floorUUID;
        initializer.useBoxColliders = useBoxColliders;

        initializer.distance = dist;
        initializer.xSize = x;
        initializer.ySize = y;
        initializer.zSize = z;

        initializer.halfXSize = initializer.xSize / 2.0f;
        initializer.halfYSize = initializer.ySize / 2.0f;
        initializer.halfZSize = initializer.zSize / 2.0f;

        initializer.numToSpawn = 0;
        initializer.totalCount = initializer.xSize * initializer.ySize * initializer.zSize;
    }
};
