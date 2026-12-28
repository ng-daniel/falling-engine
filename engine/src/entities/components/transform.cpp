#include "falling/entities/entity_index.h"
#include "falling/entities/components/transform.h"

namespace falling {

glm::vec3 Transform::GetLocalPosition() const {
    return localPosition;
}

glm::quat Transform::GetLocalRotation() const {
    return localRotation;
}

glm::vec3 Transform::GetLocalScale() const {
    return localScale;
}

glm::vec3 Transform::GetWorldPosition() const {
    return worldPosition;
}

glm::quat Transform::GetWorldRotation() const {
    return worldRotation;
}

glm::vec3 Transform::GetWorldScale() const {
    return worldScale;
}

// TransformDecomposition Transform::GetDecomposition() const {
//     // return TransformUtils::Decompose(matrix);
// }

glm::mat4 Transform::FromTRS(
    const glm::vec3& position,
    const glm::quat& rotation,
    const glm::vec3& scale
) {
    return TransformUtils::FromTRS(position, rotation, scale);
}

/**
 * @brief Produce the world transform into result based on the parent and child transforms.
 *
 * @param result
 * @param parent
 * @param child
 */
glm::mat4 Transform::ComposeTransforms(const glm::mat4 &parentTransform, const glm::mat4 &childTransform) {
    return parentTransform * childTransform;
}

} // namespace falling
