#include "engine/ecs/ecs_runtime_id.h"
#include "engine/ecs/components/transform.h"
#include "engine/serialization/jsonarchive.h"
#include "engine/serialization/matrix_serializer.h"
#include "engine/serialization/uuid_serializer.h"

namespace falling {

// TODO: figure out what the heck Im gonna do for scene serialization
// void TransformSerializer::Serialize(JsonArchive& archive, const Transform& transform) {
//     MatrixSerializer::Serialize(archive, transform.GetMatrix());
//     UUIDSerializer::Serialize(archive, transform.parentEntityId, "parentEntityId");
//     UUIDSerializer::Serialize(archive, transform.firstChildEntityId, "firstChildEntityId");
//     UUIDSerializer::Serialize(archive, transform.nextSiblingEntityId, "nextSiblingEntityId");
//     UUIDSerializer::Serialize(archive, transform.prevSiblingEntityId, "prevSiblingEntityId");
// }

// void TransformSerializer::Deserialize(JsonArchive& archive, Transform& transform) {
//     MatrixSerializer::Deserialize(archive, transform.GetMatrix());
//     UUIDSerializer::Deserialize(archive, transform.parentEntityId, "parentEntityId");
//     UUIDSerializer::Deserialize(archive, transform.firstChildEntityId, "firstChildEntityId");
//     UUIDSerializer::Deserialize(archive, transform.nextSiblingEntityId, "nextSiblingEntityId");
//     UUIDSerializer::Deserialize(archive, transform.prevSiblingEntityId, "prevSiblingEntityId");
// }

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
