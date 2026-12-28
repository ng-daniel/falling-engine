#pragma once

#include "falling/ecs/components/transform.h"
#include "falling/ecs/ecs_manager.h"

namespace falling {

class TFOps {
public:
    static void UpdateWorldMatrices(EcsManager& ecs);

    /// WORLD SPACE OPS
    ///
    /// Uses parent's cached world matrix to make changes
    /// to the world transform
    /// ----------------------------------------------

    static void SetWorldPosition(EcsManager& ecs, Transform& transform, glm::vec3 newVal);
    static void ChangeWorldPosition(EcsManager& ecs, Transform& transform, glm::vec3 diff);

    static void SetWorldRotation(EcsManager& ecs, Transform& transform, glm::quat newVal);
    static void ChangeWorldRotation(EcsManager& ecs, Transform& transform, glm::quat diff);

    static void SetWorldScale(EcsManager& ecs, Transform& transform, glm::vec3 newVal);
    static void ChangeWorldScale(EcsManager& ecs, Transform& transform, glm::vec3 diff);

    /// LOCAL SPACE OPS
    /// ----------------------------------------------

    static void SetLocalPosition(Transform& transform, glm::vec3 newVal);
    static void ChangeLocalPosition(Transform& transform, glm::vec3 diff);

    static void SetLocalRotation(Transform& transform, glm::quat newVal);
    static void ChangeLocalRotation(Transform& transform, glm::quat diff);

    static void SetLocalScale(Transform& transform, glm::vec3 newVal);
    static void ChangeLocalScale(Transform& transform, glm::vec3 diff);
};

} // namespace falling
