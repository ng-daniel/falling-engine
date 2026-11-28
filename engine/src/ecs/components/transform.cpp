#include "engine/ecs/ecs_runtime_id.h"
#include "engine/ecs/components/transform.h"
#include "engine/serialization/jsonarchive.h"
#include "engine/serialization/matrix_serializer.h"
#include "engine/serialization/uuid_serializer.h"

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

void Transform::SetPosition(Transform& transform, glm::vec3 newVal) {
    transform.localPosition = newVal;
    transform.dirty = true;
}

void Transform::ChangePosition(Transform& transform, glm::vec3 diff) {
    SetPosition(transform, transform.GetPosition() + diff);
}

void Transform::SetRotation(Transform& transform, glm::quat newVal) {
    transform.localRotation = newVal;
    transform.dirty = true;
}

void Transform::ChangeRotation(Transform& transform, glm::quat diff) {
    SetRotation(transform, transform.GetRotation() * diff);
}

void Transform::SetScale(Transform& transform, glm::vec3 newVal) {
    transform.localScale = newVal;
    transform.dirty = true;
}

void Transform::ChangeScale(Transform& transform, glm::vec3 diff) {
    SetScale(transform, transform.GetScale() + diff);
}

glm::vec3 Transform::GetPosition() const {
    return localPosition;
}

glm::quat Transform::GetRotation() const {
    return localRotation;
}

glm::vec3 Transform::GetScale() const {
    return localScale;
}

TransformDecomposition Transform::GetDecomposition() const {
    return TransformUtils::Decompose(matrix);
}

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