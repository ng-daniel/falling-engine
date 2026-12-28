#pragma once

#include "falling/entities/components/component.h"
#include <glm/vec3.hpp>

namespace falling {

/**
 * @brief Box Collider, rotated with its entity's collider pose.
 * Without a Rigidbody on the same entity, the collider cannot move,
 * fixed at the entity's world transform when the component was added.
 *
 * Extents are not scaled by the Transform, same as SphereCollider::radius.
 * An entity can hold only one collider.
 */
struct BoxCollider : public Component {
    std::string GetType() const override { return "BoxCollider"; }

    glm::vec3 halfExtents = glm::vec3(0.5f); // half the size of the box along each axis
    glm::vec3 relativeOrigin = glm::vec3(0.0f);
};

} // namespace falling
