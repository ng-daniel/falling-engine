#pragma once

#include <optional>
#include <variant>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

/// Collider shapes in world space, with the collider's pose already applied.
/// The narrowphase works on these alone and never touches the ECS.

struct SphereShape {
    glm::vec3 center = glm::vec3(0.0f);
    float radius = 0.0f;
};

struct BoxShape {
    glm::vec3 center = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f); // local box axes -> world
    glm::vec3 halfExtents = glm::vec3(0.0f);
};

using ColliderShape = std::variant<SphereShape, BoxShape>;

/**
 * @brief A contact found between shapes A and B.
 */
struct ContactResult {
    glm::vec3 normal = glm::vec3(0.0f); // unit, points from A to B
    glm::vec3 point = glm::vec3(0.0f);
    float penetration = 0.0f;           // overlap depth along the normal, > 0
};

/**
 * @brief Collision tests between pairs of shapes.
 *
 * Collide picks the test for the two shapes' types with std::visit. Every ordered pair of
 * shape types has its own overload, so a shape type added to ColliderShape does not compile
 * until each of its pairs has a test.
 */
namespace Narrowphase {
    /**
     * @brief The contact between a and b, or nullopt if they do not overlap.
     * Shapes that only touch do not overlap.
     */
    std::optional<ContactResult> Collide(const ColliderShape& a, const ColliderShape& b);
}
