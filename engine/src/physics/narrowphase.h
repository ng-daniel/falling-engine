#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <variant>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

namespace falling {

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

// a box face clipped by another box face's 4 sides has at most 8 corners
constexpr int MAX_MANIFOLD_POINTS = 8;

struct ContactPoint {
    glm::vec3 point = glm::vec3(0.0f); // midway through the overlap
    float penetration = 0.0f;          // overlap depth along the manifold normal, > 0
};

/**
 * @brief The contact between shapes A and B: up to 8 points sharing one normal.
 */
struct ContactManifold {
    glm::vec3 normal = glm::vec3(0.0f); // unit, points from A to B
    std::array<ContactPoint, MAX_MANIFOLD_POINTS> points{};
    uint8_t count = 0;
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
     * @brief The contact manifold of a and b, or nullopt if they do not overlap.
     * Shapes that only touch do not overlap.
     */
    std::optional<ContactManifold> Collide(const ColliderShape& a, const ColliderShape& b);

    struct RayHit {
        float t = 0.0f;                     // distance along the ray to the hit
        glm::vec3 normal = glm::vec3(0.0f); // unit, points out of the shape
    };

    /**
     * @brief The first hit of the ray origin + t * direction, t in [0, maxT], on the shape.
     * @param shape the collider shape to test against
     * @param origin the start of the ray
     * @param direction the ray direction, does not need to be unit
     * @param maxT the maximum distance along the ray to consider
     */
    std::optional<RayHit> RayCast(const ColliderShape& shape, const glm::vec3& origin, const glm::vec3& direction, float maxT);
}

} // namespace falling
