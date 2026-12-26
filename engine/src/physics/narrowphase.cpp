#include "engine/physics/narrowphase.h"

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/gtc/quaternion.hpp>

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

    // cross products of edges closer to parallel than this are skipped by the box test
    constexpr float PARALLEL_EDGE_EPSILON = 1e-6f;
    // an edge axis replaces the best face axis only if its overlap is clearly smaller,
    // so face-to-face contacts do not flip between near-equal axes from float noise
    constexpr float EDGE_AXIS_RELATIVE_TOLERANCE = 0.95f;
    constexpr float EDGE_AXIS_ABSOLUTE_TOLERANCE = 0.001f;

    /**
     * @brief How far a box reaches from its center along the unit axis.
     */
    float ProjectedHalfExtent(const glm::mat3& axes, const glm::vec3& halfExtents, const glm::vec3& axis) {
        return halfExtents.x * glm::abs(glm::dot(axes[0], axis))
             + halfExtents.y * glm::abs(glm::dot(axes[1], axis))
             + halfExtents.z * glm::abs(glm::dot(axes[2], axis));
    }

    /**
     * @brief Separating axis test over the 15 candidate axes: the 3 face axes of each box
     * and the 9 cross products of their edges. Any axis without overlap separates the boxes,
     * otherwise the axis of least overlap gives the normal and penetration.
     */
    std::optional<ContactResult> CollidePair(const BoxShape& a, const BoxShape& b) {
        // local coordinate axes of box A and B expressed in world space
        const glm::mat3 axesA = glm::mat3_cast(a.rotation);
        const glm::mat3 axesB = glm::mat3_cast(b.rotation);

        // B-A center displacement, precomputed for easier calculations
        const glm::vec3 t = b.center - a.center;

        /**
         * @brief Computes the sum of projected half extents minus the length of
         * projected displacement from A to B.
         * Positive value = overlapping, Negative value = non-overlapping
         */
        const auto overlapAlong = [&](const glm::vec3& axis) {
            return ProjectedHalfExtent(axesA, a.halfExtents, axis)
                 + ProjectedHalfExtent(axesB, b.halfExtents, axis)
                 - glm::abs(glm::dot(t, axis));
        };

        glm::vec3 bestAxis(0.0f);
        float bestOverlap = 0.0f;
        bool foundFace = false;

        /**
         * @brief Compares a found overlap with the current best overlap,
         * replacing it if is smaller than the current best overlap.
         * We want the smallest penetration axis so the solver has the
         * least distance to push the boxes out from.
         */
        const auto tryAxis = [&](const glm::vec3& axis, float overlap) {
            if (!foundFace || overlap < bestOverlap) {
                bestAxis = axis;
                bestOverlap = overlap;
                foundFace = true;
            }
        };

        ///
        /// AXIS TESTING (15 total)
        /// 1. Compute smallest face normals overlap (6 axes)
        /// 2. Compute smallest edge cross product overlap (9 axes)
        /// 3. Use the smallest of the two as the final ContactResult overlap
        ///
        /// NOTE: in order to yield a collision, ALL 15 AXES must be overlapping!!!
        /// ---------------------

        // 3 face normals from box A
        for (int i = 0; i < 3; ++i) {
            const float overlap = overlapAlong(axesA[i]);
            if (overlap <= 0.0f) {
                return std::nullopt;
            }
            tryAxis(axesA[i], overlap);
        }

        // 3 face normals from box B
        for (int j = 0; j < 3; ++j) {
            const float overlap = overlapAlong(axesB[j]);
            if (overlap <= 0.0f) {
                return std::nullopt;
            }
            tryAxis(axesB[j], overlap);
        }

        const float faceOverlap = bestOverlap;
        
        glm::vec3 bestEdgeAxis(0.0f);
        float bestEdgeOverlap = 0.0f;
        bool foundEdge = false;
        
        // loop over every edge axis pair (3 edge axes per box)
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                
                const glm::vec3 cross = glm::cross(axesA[i], axesB[j]);
                const float length2 = glm::dot(cross, cross);
                if (length2 < PARALLEL_EDGE_EPSILON) {
                    continue; // basically parallel edges, a face axis covers this direction
                }
                
                const glm::vec3 axis = cross / glm::sqrt(length2);
                const float overlap = overlapAlong(axis);
                if (overlap <= 0.0f) {
                    return std::nullopt; // no overlap, fail collision
                }
                
                if (!foundEdge || overlap < bestEdgeOverlap) {
                    bestEdgeAxis = axis;
                    bestEdgeOverlap = overlap;
                    foundEdge = true;
                }
            }
        }

        // if the best edge is smaller than the best face, set the edge as best overall 
        if (foundEdge &&
            bestEdgeOverlap < EDGE_AXIS_RELATIVE_TOLERANCE * faceOverlap - EDGE_AXIS_ABSOLUTE_TOLERANCE) {
            bestAxis = bestEdgeAxis;
            bestOverlap = bestEdgeOverlap;
        }

        ContactResult contact;
        contact.normal = glm::dot(bestAxis, t) < 0.0f ? -bestAxis : bestAxis; // A -> B
        contact.penetration = bestOverlap;

        // B's deepest corner into A, moved back to the middle of the overlap
        glm::vec3 support = b.center;
        for (int j = 0; j < 3; ++j) {
            const float side = glm::dot(axesB[j], contact.normal) > 0.0f ? -1.0f : 1.0f;
            support += axesB[j] * (side * b.halfExtents[j]);
        }
        contact.point = support + contact.normal * (contact.penetration * 0.5f); // not an exact contact point, but a good enough approximation
        return contact;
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
