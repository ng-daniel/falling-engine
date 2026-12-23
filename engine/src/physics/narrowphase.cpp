#include "engine/physics/narrowphase.h"

#include <glm/common.hpp>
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

    /**
     * @brief Overlap of the sphere with the box's closest point, worked out in the box's
     * local frame where the box spans [-halfExtents, halfExtents].
     *
     * Outside the box, clamping the center onto the box finds the closest face, edge or
     * corner. Inside (or on the surface), the sphere is pushed out through the nearest face.
     */
    std::optional<ContactResult> CollidePair(const SphereShape& a, const BoxShape& b) {
        
        // transform sphere's coords to box's local coord system
        const glm::quat toLocal = glm::conjugate(b.rotation);
        const glm::vec3 center = toLocal * (a.center - b.center);
        
        // use clamping to find the closest pt on box to sphere's center
        glm::vec3 closest = glm::clamp(center, -b.halfExtents, b.halfExtents);

        glm::vec3 boxToSphere; // local normal, box -> sphere
        float penetration = 0.0f; // penetration depth along the normal
        
        // 2 cases: 
        // 1. sphere is outside box, check if distance > radius
        // 2. sphere is inside box, find the nearest box face and push out 
        // along that normal
        
        if (center != closest) {
            const glm::vec3 delta = center - closest;
            const float d2 = glm::dot(delta, delta); // squared distance
            if (d2 >= a.radius * a.radius) {
                return std::nullopt; // no collision
            }
            const float distance = glm::sqrt(d2);
            boxToSphere = delta / distance;
            penetration = a.radius - distance;
        }
        else {
            // determine which axis the nearest face is on (x(0), y(1), or z(2))
            // remember these axis are box-local coordinate system
            // nearest face: the axis with the least distance from the center to the surface
            
            // initialize with X axis
            int axis = 0;
            float faceDistance = b.halfExtents[0] - glm::abs(center[0]);
            // test Y and Z axes
            for (int i = 1; i < 3; i++) {
                const float distance = b.halfExtents[i] - glm::abs(center[i]);
                if (distance < faceDistance) {
                    axis = i;
                    faceDistance = distance;
                }
            }

            // compute which side orthogogonal to the axis is actually closest
            const float closestSide = center[axis] < 0.0f ? -1.0f : 1.0f; // 1 = pos side, -1 = neg side
            
            // set box->sphere normal to the vec pointing to + orthogonal to the closest side
            boxToSphere = glm::vec3(0.0f);
            boxToSphere[axis] = closestSide;

            // project the sphere's center onto the closest side
            closest[axis] = closestSide * b.halfExtents[axis];

            penetration = a.radius + faceDistance;
        }

        ContactResult contact;
        contact.normal = -(b.rotation * boxToSphere); // sphere -> box
        contact.penetration = penetration;
        // midway through the overlap, which spans from the box surface into the sphere
        const glm::vec3 pointLocal = closest - boxToSphere * (penetration * 0.5f);
        contact.point = b.center + b.rotation * pointLocal;
        return contact;
    }

    std::optional<ContactResult> CollidePair(const BoxShape& a, const SphereShape& b) {
        std::optional<ContactResult> contact = CollidePair(b, a);
        if (contact) {
            contact->normal = -contact->normal;
        }
        return contact;
    }

    // not implemented yet: these pairs never collide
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
