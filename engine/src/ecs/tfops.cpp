#include "engine/ecs/tfops.h"

void TFOps::SetLocalPosition(Transform& transform, glm::vec3 newVal) {
    transform.localPosition = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalPosition(Transform& transform, glm::vec3 diff) {
    SetLocalPosition(transform, transform.GetPosition() + diff);
}

void TFOps::SetLocalRotation(Transform& transform, glm::quat newVal) {
    transform.localRotation = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalRotation(Transform& transform, glm::quat diff) {
    SetLocalRotation(transform, transform.GetRotation() * diff);
}

void TFOps::SetLocalScale(Transform& transform, glm::vec3 newVal) {
    transform.localScale = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalScale(Transform& transform, glm::vec3 diff) {
    SetLocalScale(transform, transform.GetScale() + diff);
}
