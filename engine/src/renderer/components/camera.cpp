#include "falling/renderer/components/camera.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace falling {

glm::mat4 Camera::GetProjection(float aspectRatio) const {
    return glm::perspective(glm::radians(fovDegrees), aspectRatio, nearPlane, farPlane);
}

glm::mat4 Camera::GetView(const Transform& transform) {
    // inverse of the camera's world transform
    // undo position and rotation in that order
    const glm::mat4 inverseRotation = glm::mat4_cast(glm::conjugate(transform.GetWorldRotation()));
    return glm::translate(inverseRotation, -transform.GetWorldPosition());
}

} // namespace falling
