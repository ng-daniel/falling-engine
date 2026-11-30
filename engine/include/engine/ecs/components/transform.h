#pragma once

#include "engine/ecs/ecs_manager.h"
#include "engine/ecs/ecs_runtime_id.h"
#include "engine/utils/uuid.h"
#include <glm/ext/vector_float3.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include "engine/utils/transform_utils.h"
#include "engine/ecs/components/component.h"

/**
 * @brief The transform component
 */
struct Transform : public Component {
private:
    glm::vec3 localPosition = glm::vec3(0.0f);
    glm::quat localRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 localScale = glm::vec3(1.0f);

    glm::vec3 worldPosition = glm::vec3(0.0f);
    glm::quat worldRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 worldScale = glm::vec3(1.0f);

    glm::mat4 matrix = glm::mat4(1.0f);
    glm::mat4 worldmatrix = glm::mat4(1.0f);
    bool dirty = true; // has matrix been changed and worldmatrix not updated?
public:
    const glm::mat4 GetMatrix() const { return FromTRS(localPosition, localRotation, localScale); }
    const glm::mat4 GetWorldMatrix() const { return FromTRS(worldPosition, worldRotation, worldScale); }

    std::string GetType() const override { return "Transform"; }
    
    // hierarchy references
    UUID parentEntityId = 0;
    UUID firstChildEntityId = 0;
    UUID nextSiblingEntityId = 0;
    UUID prevSiblingEntityId = 0;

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

    glm::vec3 GetPosition() const;
    glm::quat GetRotation() const;
    glm::vec3 GetScale() const;
    TransformDecomposition GetDecomposition() const;

    static glm::mat4 FromTRS(const glm::vec3& position, const glm::quat& rotation, const glm::vec3& scale);
    static glm::mat4 ComposeTransforms(const glm::mat4 &parentTransform, const glm::mat4 &childTransform);

    glm::mat4 ComputeWorldMatrix(ECS_RID entityRuntimeIdx);
};

class TransformSerializer : public ComponentSerializer {
public:
    static void Serialize(JsonArchive& archive, const Transform& transform);
    static void Deserialize(JsonArchive& archive, Transform& transform);
};
