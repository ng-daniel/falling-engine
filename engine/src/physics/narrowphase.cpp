#include "engine/physics/narrowphase.h"

#include <glm/geometric.hpp>

namespace {
    /**
     * @brief Overlap of the two spheres along the line between their centers.
     * Coincident centers have no direction between them, so the normal falls back to +Y.
     */
    std::optional<ContactResult> CollidePair(const SphereShape& a, const SphereShape& b) {
        const glm::vec3 d = b.center - a.center;
        const float d2 = glm::dot(d, d);
        const float totalRadii = a.radius + b.radius;
        if (d2 >= totalRadii * totalRadii) {
            return std::nullopt;
        }

        const float distance = glm::sqrt(d2);
        ContactResult contact;
        contact.penetration = totalRadii - distance;
        contact.normal = distance > 0.0f ? d / distance : glm::vec3(0.0f, 1.0f, 0.0f);
        // midway through the overlap
        contact.point = a.center + contact.normal * (a.radius - contact.penetration * 0.5f);
        return contact;
    }

    // not implemented yet: these pairs never collide
    std::optional<ContactResult> CollidePair(const SphereShape&, const BoxShape&) {
        return std::nullopt;
    }

    std::optional<ContactResult> CollidePair(const BoxShape&, const SphereShape&) {
        return std::nullopt;
    }

    std::optional<ContactResult> CollidePair(const BoxShape&, const BoxShape&) {
        return std::nullopt;
    }
}

std::optional<ContactResult> Narrowphase::Collide(const ColliderShape& a, const ColliderShape& b) {
    return std::visit(
        [](const auto& shapeA, const auto& shapeB) {
            return CollidePair(shapeA, shapeB);
        },
        a, b
    );
}
