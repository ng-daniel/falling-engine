#pragma once

#include "engine/ecs/components/transform.h"
#include "engine/ecs/ecs_manager.h"

class TFOps {
public:
    static void UpdateWorldMatrices(EcsManager& ecs);

    static void SetWorldPosition(Transform& transform, glm::vec3 newVal);
    static void ChangeWorldPosition(Transform& transform, glm::vec3 diff);

    static void SetWorldRotation(Transform& transform, glm::quat newVal);
    static void ChangeWorldRotation(Transform& transform, glm::quat diff);

    static void SetWorldScale(Transform& transform, glm::vec3 newVal);
    static void ChangeWorldScale(Transform& transform, glm::vec3 diff);

    static void SetLocalPosition(Transform& transform, glm::vec3 newVal);
    static void ChangeLocalPosition(Transform& transform, glm::vec3 diff);

    static void SetLocalRotation(Transform& transform, glm::quat newVal);
    static void ChangeLocalRotation(Transform& transform, glm::quat diff);

    static void SetLocalScale(Transform& transform, glm::vec3 newVal);
    static void ChangeLocalScale(Transform& transform, glm::vec3 diff);
};
