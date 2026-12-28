#pragma once

#include "falling/entities/components/component.h"
#include <glm/vec3.hpp>

namespace falling {

/**
 * @brief Without a Rigidbody on the same entity, the collider cannot move,
 * fixed at the entity's world transform when the component was added.
 */
struct SphereCollider : public Component {
    std::string GetType() const override { return "SphereCollider"; }

    float radius = 1.0f;
    glm::vec3 relativeOrigin = glm::vec3(0.0f);
};

} // namespace falling
