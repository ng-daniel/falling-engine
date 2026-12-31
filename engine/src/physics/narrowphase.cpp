#include "physics/narrowphase.h"

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <utility>

namespace falling {

namespace {
    /**
     * @brief A manifold with a single point, for contacts that never have more than one.
     */
    ContactManifold SinglePointManifold(const glm::vec3& normal, const glm::vec3& point, float penetration) {
        ContactManifold manifold;
        manifold.normal = normal;
        manifold.points[0] = ContactPoint{ point, penetration };
        manifold.count = 1;
        return manifold;
    }

    /**
     * @brief Overlap of the two spheres along the line between their centers.
     * Coincident centers have no direction between them, so the normal falls back to +Y.
     */
    std::optional<ContactManifold> CollidePair(const SphereShape& a, const SphereShape& b) {
        const glm::vec3 d = b.center - a.center;
        const float d2 = glm::dot(d, d);
        const float totalRadii = a.radius + b.radius;
        if (d2 >= totalRadii * totalRadii) {
            return std::nullopt;
        }

        const float distance = glm::sqrt(d2);
        const float penetration = totalRadii - distance;
        const glm::vec3 normal = distance > 0.0f ? d / distance : glm::vec3(0.0f, 1.0f, 0.0f);
        // midway through the overlap
        const glm::vec3 point = a.center + normal * (a.radius - penetration * 0.5f);
        return SinglePointManifold(normal, point, penetration);
    }

    /**
     * @brief Overlap of the sphere with the box's closest point, worked out in the box's
     * local frame where the box spans [-halfExtents, halfExtents].
     *
     * Outside the box, clamping the center onto the box finds the closest face, edge or
     * corner. Inside (or on the surface), the sphere is pushed out through the nearest face.
     */
    std::optional<ContactManifold> CollidePair(const SphereShape& a, const BoxShape& b) {
        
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

        const glm::vec3 normal = -(b.rotation * boxToSphere); // sphere -> box
        // midway through the overlap, which spans from the box surface into the sphere
        const glm::vec3 pointLocal = closest - boxToSphere * (penetration * 0.5f);
        const glm::vec3 point = b.center + b.rotation * pointLocal;
        return SinglePointManifold(normal, point, penetration);
    }

    std::optional<ContactManifold> CollidePair(const BoxShape& a, const SphereShape& b) {
        std::optional<ContactManifold> manifold = CollidePair(b, a);
        if (manifold) {
            manifold->normal = -manifold->normal;
        }
        return manifold;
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

    // a quad clipped by 4 planes gains at most one vertex per plane, so every clipped
    // point fits in a manifold
    using ClipPolygon = std::array<glm::vec3, MAX_MANIFOLD_POINTS>;

    /**
     * @brief Sutherland-Hodgman: keeps the part of the polygon where dot(normal, p) <= offset.
     * @return the number of vertices written to out
     */
    int ClipAgainstPlane(const ClipPolygon& in, int count, const glm::vec3& normal, float offset, ClipPolygon& out) {
        int outCount = 0;
        for (int i = 0; i < count; ++i) {
            const glm::vec3& current = in[i];
            const glm::vec3& next = in[(i + 1) % count];
            const float currentDistance = glm::dot(normal, current) - offset;
            const float nextDistance = glm::dot(normal, next) - offset;

            if (currentDistance <= 0.0f) {
                out[outCount++] = current;
            }
            // strictly opposite sides, so a vertex on the plane does not add a duplicate crossing
            if ((currentDistance < 0.0f && nextDistance > 0.0f) || (currentDistance > 0.0f && nextDistance < 0.0f)) {
                const float t = currentDistance / (currentDistance - nextDistance);
                out[outCount++] = current + (next - current) * t;
            }
        }
        return outCount;
    }

    /**
     * @brief Contact points for a face axis: the incident face (the other box's face most
     * opposed to the reference face) clipped against the reference face's side planes,
     * keeping the points below the reference face.
     *
     * @param faceAxis 0-2 for A's face axes, 3-5 for B's
     * @param normal the contact normal, A -> B
     * @return the manifold, or nullopt if clipping left no point below the reference face
     */
    std::optional<ContactManifold> FaceContact(const BoxShape& a, const glm::mat3& axesA,
                                               const BoxShape& b, const glm::mat3& axesB,
                                               int faceAxis, const glm::vec3& normal) {
        const bool referenceIsA = faceAxis < 3;
        const BoxShape& ref = referenceIsA ? a : b;
        const BoxShape& inc = referenceIsA ? b : a;
        const glm::mat3& refAxes = referenceIsA ? axesA : axesB;
        const glm::mat3& incAxes = referenceIsA ? axesB : axesA;

        // reference face normal, out of the reference box toward the incident box
        const int k = faceAxis % 3;
        const glm::vec3 refNormal = referenceIsA ? normal : -normal;

        // the incident face is the one most opposed to the reference normal
        int m = 0;
        for (int i = 1; i < 3; ++i) {
            if (glm::abs(glm::dot(incAxes[i], refNormal)) > glm::abs(glm::dot(incAxes[m], refNormal))) {
                m = i;
            }
        }
        const float incSign = glm::dot(incAxes[m], refNormal) > 0.0f ? -1.0f : 1.0f;

        // incident face corners, in order around the face
        const int incU = (m + 1) % 3;
        const int incV = (m + 2) % 3;
        const glm::vec3 incCenter = inc.center + incAxes[m] * (incSign * inc.halfExtents[m]);
        const glm::vec3 du = incAxes[incU] * inc.halfExtents[incU];
        const glm::vec3 dv = incAxes[incV] * inc.halfExtents[incV];
        ClipPolygon polygon;
        polygon[0] = incCenter + du + dv;
        polygon[1] = incCenter - du + dv;
        polygon[2] = incCenter - du - dv;
        polygon[3] = incCenter + du - dv;
        int count = 4;

        // the reference face's 4 side planes
        const int refU = (k + 1) % 3;
        const int refV = (k + 2) % 3;
        const std::array<glm::vec3, 4> sideNormals{ refAxes[refU], refAxes[refV], -refAxes[refU], -refAxes[refV] };
        const std::array<float, 4> sideExtents{ ref.halfExtents[refU], ref.halfExtents[refV],
                                                ref.halfExtents[refU], ref.halfExtents[refV] };
        ClipPolygon clipped;
        for (int p = 0; p < 4 && count > 0; ++p) {
            const float offset = glm::dot(sideNormals[p], ref.center) + sideExtents[p];
            count = ClipAgainstPlane(polygon, count, sideNormals[p], offset, clipped);
            polygon = clipped;
        }

        // keep the points below the reference face, each moved to the middle of its overlap
        const glm::vec3 refFaceCenter = ref.center + refNormal * ref.halfExtents[k];
        ContactManifold manifold;
        manifold.normal = normal;
        for (int i = 0; i < count; ++i) {
            const float depth = -glm::dot(polygon[i] - refFaceCenter, refNormal);
            if (depth > 0.0f) {
                manifold.points[manifold.count++] = ContactPoint{ polygon[i] + refNormal * (depth * 0.5f), depth };
            }
        }
        if (manifold.count == 0) {
            return std::nullopt;
        }
        return manifold;
    }

    /**
     * @brief Contact point for an edge axis: the midpoint of the closest points on A's edge
     * along axis i reaching farthest toward B, and B's edge along axis j reaching farthest toward A.
     */
    glm::vec3 EdgeContactPoint(const BoxShape& a, const glm::mat3& axesA, int i,
                               const BoxShape& b, const glm::mat3& axesB, int j,
                               const glm::vec3& normal) {
        glm::vec3 edgeA = a.center;
        glm::vec3 edgeB = b.center;
        for (int k = 0; k < 3; ++k) {
            if (k != i) {
                const float side = glm::dot(axesA[k], normal) > 0.0f ? 1.0f : -1.0f;
                edgeA += axesA[k] * (side * a.halfExtents[k]);
            }
            if (k != j) {
                const float side = glm::dot(axesB[k], normal) > 0.0f ? -1.0f : 1.0f;
                edgeB += axesB[k] * (side * b.halfExtents[k]);
            }
        }

        // closest points of the lines edgeA + s * dirA and edgeB + t * dirB, the edge axis was
        // only chosen because the directions are not parallel
        const glm::vec3& dirA = axesA[i];
        const glm::vec3& dirB = axesB[j];
        const glm::vec3 r = edgeA - edgeB;
        const float cosAngle = glm::dot(dirA, dirB);
        const float c = glm::dot(dirA, r);
        const float f = glm::dot(dirB, r);
        const float denominator = 1.0f - cosAngle * cosAngle;
        const float s = glm::clamp((cosAngle * f - c) / denominator, -a.halfExtents[i], a.halfExtents[i]);
        const float t = glm::clamp(cosAngle * s + f, -b.halfExtents[j], b.halfExtents[j]);
        return ((edgeA + dirA * s) + (edgeB + dirB * t)) * 0.5f;
    }

    /**
     * @brief Separating axis test over the 15 candidate axes: the 3 face axes of each box
     * and the 9 cross products of their edges. Any axis without overlap separates the boxes,
     * otherwise the axis of least overlap gives the normal and penetration.
     *
     * A face axis gives up to 8 points from clipping the faces (FaceContact), an edge axis
     * gives one point between the two edges.
     */
    std::optional<ContactManifold> CollidePair(const BoxShape& a, const BoxShape& b) {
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
        int bestFaceAxis = -1; // 0-2 for A's face axes, 3-5 for B's

        /**
         * @brief Compares a found overlap with the current best overlap,
         * replacing it if is smaller than the current best overlap.
         * We want the smallest penetration axis so the solver has the
         * least distance to push the boxes out from.
         */
        const auto tryAxis = [&](const glm::vec3& axis, float overlap, int faceAxis) {
            if (bestFaceAxis < 0 || overlap < bestOverlap) {
                bestAxis = axis;
                bestOverlap = overlap;
                bestFaceAxis = faceAxis;
            }
        };

        ///
        /// AXIS TESTING (15 total)
        /// 1. Compute smallest face normals overlap (6 axes)
        /// 2. Compute smallest edge cross product overlap (9 axes)
        /// 3. Use the smallest of the two as the final contact overlap
        ///
        /// NOTE: in order to yield a collision, ALL 15 AXES must be overlapping!!!
        /// ---------------------

        // 3 face normals from box A
        for (int i = 0; i < 3; ++i) {
            const float overlap = overlapAlong(axesA[i]);
            if (overlap <= 0.0f) {
                return std::nullopt;
            }
            tryAxis(axesA[i], overlap, i);
        }

        // 3 face normals from box B
        for (int j = 0; j < 3; ++j) {
            const float overlap = overlapAlong(axesB[j]);
            if (overlap <= 0.0f) {
                return std::nullopt;
            }
            tryAxis(axesB[j], overlap, 3 + j);
        }

        const float faceOverlap = bestOverlap;
        
        glm::vec3 bestEdgeAxis(0.0f);
        float bestEdgeOverlap = 0.0f;
        bool foundEdge = false;
        int bestEdgeA = 0;
        int bestEdgeB = 0;
        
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
                    bestEdgeA = i;
                    bestEdgeB = j;
                }
            }
        }

        // the best edge replaces the best face only if it is clearly smaller
        const bool edgeWins = foundEdge &&
            bestEdgeOverlap < EDGE_AXIS_RELATIVE_TOLERANCE * faceOverlap - EDGE_AXIS_ABSOLUTE_TOLERANCE;
        if (edgeWins) {
            bestAxis = bestEdgeAxis;
            bestOverlap = bestEdgeOverlap;
        }
        const glm::vec3 normal = glm::dot(bestAxis, t) < 0.0f ? -bestAxis : bestAxis; // A -> B

        if (edgeWins) {
            const glm::vec3 point = EdgeContactPoint(a, axesA, bestEdgeA, b, axesB, bestEdgeB, normal);
            return SinglePointManifold(normal, point, bestOverlap);
        }

        std::optional<ContactManifold> manifold = FaceContact(a, axesA, b, axesB, bestFaceAxis, normal);
        if (manifold) {
            return manifold;
        }

        // clipping can come up empty from float noise on a barely overlapping face, fall back
        // to B's deepest corner into A, moved back to the middle of the overlap
        glm::vec3 support = b.center;
        for (int j = 0; j < 3; ++j) {
            const float side = glm::dot(axesB[j], normal) > 0.0f ? -1.0f : 1.0f;
            support += axesB[j] * (side * b.halfExtents[j]);
        }
        return SinglePointManifold(normal, support + normal * (bestOverlap * 0.5f), bestOverlap);
    }

    /**
     * @brief Solves |origin + t * direction - center| = radius for the smaller t.
     * With m = origin - center, b = m.d and c = m.m - r^2: t = -b - sqrt(b^2 - c).
     */
    std::optional<Narrowphase::RayHit> RayCastShape(const SphereShape& sphere, const glm::vec3& origin, const glm::vec3& direction, float maxT) {
        const glm::vec3 m = origin - sphere.center;
        const float c = glm::dot(m, m) - sphere.radius * sphere.radius;
        if (c <= 0.0f) {
            return std::nullopt; // starts inside
        }
        const float b = glm::dot(m, direction);
        if (b > 0.0f) {
            return std::nullopt; // starts outside, pointing away
        }
        const float discriminant = b * b - c;
        if (discriminant < 0.0f) {
            return std::nullopt; // passes beside the sphere
        }
        const float t = -b - glm::sqrt(discriminant);
        if (t > maxT) {
            return std::nullopt;
        }
        const glm::vec3 normal = (origin + direction * t - sphere.center) / sphere.radius;
        return Narrowphase::RayHit{ t, normal };
    }

    /**
     * @brief Slab method in the box's local space: the box is the overlap of three slabs
     * [-h, h], the ray is inside the box between the latest slab entry and the earliest exit.
     */
    std::optional<Narrowphase::RayHit> RayCastShape(const BoxShape& box, const glm::vec3& origin, const glm::vec3& direction, float maxT) {
        constexpr float PARALLEL_EPSILON = 1e-8f;
        const glm::quat toLocal = glm::conjugate(box.rotation);
        const glm::vec3 o = toLocal * (origin - box.center);
        const glm::vec3 d = toLocal * direction;

        float tEnter = 0.0f;
        float tExit = maxT;
        int enterAxis = -1; // stays -1 if the ray starts inside every slab
        for (int i = 0; i < 3; ++i) {
            const float h = box.halfExtents[i];
            if (glm::abs(d[i]) < PARALLEL_EPSILON) {
                if (o[i] < -h || o[i] > h) {
                    return std::nullopt; // parallel to the slab and outside it
                }
                continue;
            }
            float t1 = (-h - o[i]) / d[i];
            float t2 = (h - o[i]) / d[i];
            if (t1 > t2) {
                std::swap(t1, t2);
            }
            if (t1 > tEnter) {
                tEnter = t1;
                enterAxis = i;
            }
            tExit = glm::min(tExit, t2);
            if (tEnter > tExit) {
                return std::nullopt;
            }
        }
        if (enterAxis < 0) {
            return std::nullopt; // starts inside
        }

        glm::vec3 localNormal(0.0f);
        localNormal[enterAxis] = d[enterAxis] > 0.0f ? -1.0f : 1.0f;
        return Narrowphase::RayHit{ tEnter, box.rotation * localNormal };
    }
}

std::optional<Narrowphase::RayHit> Narrowphase::RayCast(const ColliderShape& shape, const glm::vec3& origin, const glm::vec3& direction, float maxT) {
    return std::visit(
        [&](const auto& s) {
            return RayCastShape(s, origin, direction, maxT);
        },
        shape
    );
}

std::optional<ContactManifold> Narrowphase::Collide(const ColliderShape& a, const ColliderShape& b) {
    return std::visit(
        [](const auto& shapeA, const auto& shapeB) {
            return CollidePair(shapeA, shapeB);
        },
        a, b
    );
}

} // namespace falling
