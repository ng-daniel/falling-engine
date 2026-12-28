#pragma once

#include "falling/entities/entity.h"
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include "falling/utils/transform_utils.h"
#include "falling/entities/components/component.h"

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
    
    // hierarchy links, Entity{} when there is none
    // maintained by EntityManager hierarchy ops
    Entity parent;
    Entity firstChild;
    Entity nextSibling;
    Entity prevSibling;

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

} // namespace falling
