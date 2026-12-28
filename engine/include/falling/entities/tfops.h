#pragma once

#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"

namespace falling {

class TFOps {
public:
    static void UpdateWorldMatrices(EntityManager& entities);

    /// WORLD SPACE OPS
    ///
    /// Uses parent's cached world matrix to make changes
    /// to the world transform
    /// ----------------------------------------------

    static void SetWorldPosition(EntityManager& entities, Transform& transform, glm::vec3 newVal);
    static void ChangeWorldPosition(EntityManager& entities, Transform& transform, glm::vec3 diff);

    static void SetWorldRotation(EntityManager& entities, Transform& transform, glm::quat newVal);
    static void ChangeWorldRotation(EntityManager& entities, Transform& transform, glm::quat diff);

    static void SetWorldScale(EntityManager& entities, Transform& transform, glm::vec3 newVal);
    static void ChangeWorldScale(EntityManager& entities, Transform& transform, glm::vec3 diff);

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
