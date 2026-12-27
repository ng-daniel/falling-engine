#pragma once

#include "engine/ecs/ecs_runtime_id.h"
#include "engine/utils/uuid.h"
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include "engine/utils/transform_utils.h"
#include "engine/ecs/components/component.h"

namespace falling {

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

    // glm::mat4 matrix = glm::mat4(1.0f);
    glm::mat4 worldmatrix = glm::mat4(1.0f);
    bool dirty = true; // has matrix been changed and worldmatrix not updated?
public:
    const glm::mat4 GetMatrix() const { return FromTRS(localPosition, localRotation, localScale); }
    const glm::mat4 GetCachedWorldMatrix() const { return worldmatrix; }
    void UpdateWorldMatrix(const glm::mat4& newWorldMatrix) {
        worldmatrix = newWorldMatrix;
        TransformDecomposition decomposition = TransformUtils::Decompose(newWorldMatrix);
        worldPosition = decomposition.translation;
        worldRotation = decomposition.rotation;
        worldScale = decomposition.scale;
        dirty = false;
    }
    void SetDirty() { dirty = true; }

    std::string GetType() const override { return "Transform"; }
    
    // hierarchy references
    UUID parentEntityId = INVALID_UUID;
    UUID firstChildEntityId = INVALID_UUID;
    UUID nextSiblingEntityId = INVALID_UUID;
    UUID prevSiblingEntityId = INVALID_UUID;

    // runtime-only copies of hierarchy links for traversal without hash lookups
    // maintained by ecsmanager hierarchy ops
    ECS_RID parentRid = INVALID_ECS_RID;
    ECS_RID firstChildRid = INVALID_ECS_RID;
    ECS_RID nextSiblingRid = INVALID_ECS_RID;

    // the static set/change functions live in TFOps
    friend class TFOps;

    glm::vec3 GetLocalPosition() const;
    glm::quat GetLocalRotation() const;
    glm::vec3 GetLocalScale() const;

    glm::vec3 GetWorldPosition() const;
    glm::quat GetWorldRotation() const;
    glm::vec3 GetWorldScale() const;

    static glm::mat4 FromTRS(const glm::vec3& position, const glm::quat& rotation, const glm::vec3& scale);
    static glm::mat4 ComposeTransforms(const glm::mat4 &parentTransform, const glm::mat4 &childTransform);
};

class TransformSerializer : public ComponentSerializer {
public:
    static void Serialize(JsonArchive& archive, const Transform& transform);
    static void Deserialize(JsonArchive& archive, Transform& transform);
};

} // namespace falling
