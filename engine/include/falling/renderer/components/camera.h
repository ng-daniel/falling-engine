#pragma once

#include <string>

#include <glm/mat4x4.hpp>

#include "falling/entities/components/component.h"
#include "falling/entities/components/transform.h"

namespace falling {

struct Camera : public Component {
    float fovDegrees = 60.0f; // vertical field of view
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;

    std::string GetType() const override { return "Camera"; }
    glm::mat4 GetProjection(float aspectRatio) const;

    /**
     * @brief Construct view from attached entity's world transform
     * 
     * @param transform 
     * @return glm::mat4 
     */
    static glm::mat4 GetView(const Transform& transform);
};

} // namespace falling
