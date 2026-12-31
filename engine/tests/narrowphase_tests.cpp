#include "physics/narrowphase.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>

using namespace falling;

namespace {
    bool Near(float left, float right) {
        return std::abs(left - right) < 0.0001f;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
        assert(Near(actual.x, expected.x));
        assert(Near(actual.y, expected.y));
        assert(Near(actual.z, expected.z));
    }

    ColliderShape Sphere(glm::vec3 center, float radius) {
        return SphereShape{ center, radius };
    }

    ColliderShape Box(glm::vec3 center, glm::vec3 halfExtents, glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f)) {
        return BoxShape{ center, rotation, halfExtents };
    }

    void AssertDistinctPoints(const ContactManifold& manifold) {
        for (uint8_t i = 0; i < manifold.count; ++i) {
            for (uint8_t j = i + 1; j < manifold.count; ++j) {
                const glm::vec3 d = manifold.points[i].point - manifold.points[j].point;
                assert(glm::dot(d, d) > 0.01f);
            }
        }
    }

    // whether the manifold has a point within tolerance of expected
    bool HasPoint(const ContactManifold& manifold, const glm::vec3& expected, float tolerance = 0.0001f) {
        for (uint8_t i = 0; i < manifold.count; ++i) {
            const glm::vec3 d = glm::abs(manifold.points[i].point - expected);
            if (d.x < tolerance && d.y < tolerance && d.z < tolerance) {
                return true;
            }
        }
        return false;
    }

    // unit box at the origin
    ColliderShape UnitBox() {
        return Box(glm::vec3(0.0f), glm::vec3(1.0f));
    }

    /// RAYCASTS
    /// ----------------------------------------

    void TestRayHitsSphere() {
        const std::optional<Narrowphase::RayHit> hit = Narrowphase::RayCast(
            Sphere(glm::vec3(5.0f, 0.0f, 0.0f), 1.0f), glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f
        );
        assert(hit.has_value());
        assert(Near(hit->t, 4.0f));
        AssertVector(hit->normal, glm::vec3(-1.0f, 0.0f, 0.0f));
    }

    void TestRayMissesSphere() {
        const ColliderShape sphere = Sphere(glm::vec3(5.0f, 0.0f, 0.0f), 1.0f);
        // beside it
        assert(!Narrowphase::RayCast(sphere, glm::vec3(0.0f, 2.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f));
        // pointing away
        assert(!Narrowphase::RayCast(sphere, glm::vec3(0.0f), glm::vec3(-1.0f, 0.0f, 0.0f), 100.0f));
        // stops short
        assert(!Narrowphase::RayCast(sphere, glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 3.9f));
        // starts inside
        assert(!Narrowphase::RayCast(sphere, glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f));
    }

    void TestRayHitsBoxFace() {
        const std::optional<Narrowphase::RayHit> hit = Narrowphase::RayCast(
            Box(glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(1.0f, 2.0f, 1.0f)),
            glm::vec3(0.5f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 100.0f
        );
        assert(hit.has_value());
        assert(Near(hit->t, 3.0f));
        AssertVector(hit->normal, glm::vec3(0.0f, -1.0f, 0.0f));
    }

    void TestRayHitsRotatedBox() {
        // turned 45 degrees about Y, the edge between two faces points at the ray along X
        const glm::quat turn = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const ColliderShape box = Box(glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(1.0f), turn);

        // just off the edge, so the ray enters through one face
        const std::optional<Narrowphase::RayHit> hit = Narrowphase::RayCast(
            box, glm::vec3(0.0f, 0.0f, 0.1f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f
        );
        assert(hit.has_value());
        // on the +z side of the edge the face is the line x - z = 5 - sqrt(2), with normal (-1, 0, 1) / sqrt(2)
        assert(Near(hit->t, 5.0f - std::sqrt(2.0f) + 0.1f));
        const float s = std::sqrt(0.5f);
        AssertVector(hit->normal, glm::vec3(-s, 0.0f, s));
    }

    void TestRayMissesBox() {
        const ColliderShape box = UnitBox();
        // parallel to the X slab, outside it
        assert(!Narrowphase::RayCast(box, glm::vec3(-5.0f, 2.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f));
        // pointing away
        assert(!Narrowphase::RayCast(box, glm::vec3(-5.0f, 0.0f, 0.0f), glm::vec3(-1.0f, 0.0f, 0.0f), 100.0f));
        // stops short
        assert(!Narrowphase::RayCast(box, glm::vec3(-5.0f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 3.9f));
        // starts inside
        assert(!Narrowphase::RayCast(box, glm::vec3(0.5f, 0.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f), 100.0f));
    }

    void TestSpheresOverlapping() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 1.0f),
            Sphere(glm::vec3(1.5f, 0.0f, 0.0f), 1.0f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(1.0f, 0.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.5f));
        assert(contact->count == 1);
        // midway through the overlap [0.5, 1.0]
        AssertVector(contact->points[0].point, glm::vec3(0.75f, 0.0f, 0.0f));
    }

    void TestSpheresTouchingDoNotCollide() {
        assert(!Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 1.0f),
            Sphere(glm::vec3(0.0f, 2.0f, 0.0f), 1.0f)
        ));
    }

    void TestSpheresSeparated() {
        assert(!Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 1.0f),
            Sphere(glm::vec3(5.0f, 5.0f, 5.0f), 1.0f)
        ));
    }

    void TestSpheresCoincidentCentersPushAlongY() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(3.0f), 1.0f),
            Sphere(glm::vec3(3.0f), 0.5f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 1.5f));
    }

    void TestSwappingSpheresFlipsNormal() {
        const ColliderShape a = Sphere(glm::vec3(0.0f), 1.0f);
        const ColliderShape b = Sphere(glm::vec3(0.0f, 0.0f, 1.2f), 0.5f);
        const std::optional<ContactManifold> ab = Narrowphase::Collide(a, b);
        const std::optional<ContactManifold> ba = Narrowphase::Collide(b, a);
        assert(ab.has_value() && ba.has_value());
        AssertVector(ab->normal, -ba->normal);
        assert(Near(ab->points[0].penetration, ba->points[0].penetration));
        AssertVector(ab->points[0].point, ba->points[0].point); // the overlap's midpoint does not depend on order
    }

    void TestSpheresDifferentRadiiContactPoint() {
        // overlap along +y spans [1.5, 2.0], so its midpoint is at 1.75
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 2.0f),
            Sphere(glm::vec3(0.0f, 2.0f, 0.0f), 0.5f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.5f));
        AssertVector(contact->points[0].point, glm::vec3(0.0f, 1.75f, 0.0f));
    }

    void TestSphereBoxFace() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 1.5f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f)); // sphere -> box
        assert(Near(contact->points[0].penetration, 0.5f));
        assert(contact->count == 1);
        // overlap spans from the sphere's bottom at 0.5 to the box's top at 1
        AssertVector(contact->points[0].point, glm::vec3(0.0f, 0.75f, 0.0f));
    }

    void TestBoxSphereOrderFlipsNormal() {
        const ColliderShape sphere = Sphere(glm::vec3(0.0f, 1.5f, 0.0f), 1.0f);
        const std::optional<ContactManifold> sphereBox = Narrowphase::Collide(sphere, UnitBox());
        const std::optional<ContactManifold> boxSphere = Narrowphase::Collide(UnitBox(), sphere);
        assert(sphereBox.has_value() && boxSphere.has_value());
        AssertVector(boxSphere->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        AssertVector(boxSphere->normal, -sphereBox->normal);
        assert(Near(boxSphere->points[0].penetration, sphereBox->points[0].penetration));
        AssertVector(boxSphere->points[0].point, sphereBox->points[0].point);
    }

    void TestSphereBoxEdge() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(1.5f, 1.5f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, -glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)));
        assert(Near(contact->points[0].penetration, 1.0f - std::sqrt(0.5f)));
    }

    void TestSphereBoxCorner() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(1.4f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, -glm::normalize(glm::vec3(1.0f)));
        assert(Near(contact->points[0].penetration, 1.0f - std::sqrt(3.0f * 0.16f)));
    }

    void TestSphereBoxRoundedCornerMiss() {
        // the sphere's bounds overlap the box, but the edge is ~1.13 away
        assert(!Narrowphase::Collide(Sphere(glm::vec3(1.8f, 1.8f, 0.0f), 1.0f), UnitBox()));
    }

    void TestSphereBoxTouchingDoNotCollide() {
        assert(!Narrowphase::Collide(Sphere(glm::vec3(0.0f, 2.0f, 0.0f), 1.0f), UnitBox()));
    }

    void TestSphereBoxCenterInside() {
        // nearest face is the top, 0.2 above the center
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 0.8f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 1.2f));
        AssertVector(contact->points[0].point, glm::vec3(0.0f, 0.4f, 0.0f));
    }

    void TestSphereBoxCenterOnSurface() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 1.0f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 1.0f));
    }

    void TestSphereRotatedBox() {
        // a unit box turned 45 degrees about Z has its top edge at y = sqrt(2)
        const glm::quat eighthTurnZ = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f));
        const float top = std::sqrt(2.0f);
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, top + 0.5f, 0.0f), 1.0f),
            Box(glm::vec3(0.0f), glm::vec3(1.0f), eighthTurnZ));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.5f));
        AssertVector(contact->points[0].point, glm::vec3(0.0f, top - 0.25f, 0.0f));
    }

    void TestSphereOffsetRotatedBox() {
        // turned a quarter about Y, the box's local z (half extent 0.5) faces world +x
        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Sphere(glm::vec3(6.25f, 0.0f, 0.0f), 1.0f),
            Box(glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(2.0f, 1.0f, 0.5f), quarterTurnY));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(-1.0f, 0.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.25f));
        AssertVector(contact->points[0].point, glm::vec3(5.375f, 0.0f, 0.0f));
    }

    void TestBoxesFaceAxisAligned() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            UnitBox(), Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(contact.has_value());
        // parallel edges are skipped, so nothing turns NaN
        AssertVector(contact->normal, glm::vec3(1.0f, 0.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.5f));
        // overlap spans x in [0.5, 1]
        assert(Near(contact->points[0].point.x, 0.75f));
    }

    void TestSwappingBoxesFlipsNormal() {
        const ColliderShape b = Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(1.0f));
        const std::optional<ContactManifold> ab = Narrowphase::Collide(UnitBox(), b);
        const std::optional<ContactManifold> ba = Narrowphase::Collide(b, UnitBox());
        assert(ab.has_value() && ba.has_value());
        AssertVector(ba->normal, glm::vec3(-1.0f, 0.0f, 0.0f));
        assert(Near(ab->points[0].penetration, ba->points[0].penetration));
    }

    void TestBoxesLeastOverlapAxisWins() {
        // overlap is 0.2 along x and 0.5 along y
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            UnitBox(), Box(glm::vec3(1.8f, 1.5f, 0.0f), glm::vec3(1.0f)));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(1.0f, 0.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.2f));
    }

    void TestBoxesTouchingDoNotCollide() {
        assert(!Narrowphase::Collide(UnitBox(), Box(glm::vec3(2.0f, 0.0f, 0.0f), glm::vec3(1.0f))));
    }

    void TestBoxesSeparated() {
        assert(!Narrowphase::Collide(UnitBox(), Box(glm::vec3(2.5f, 0.0f, 0.0f), glm::vec3(1.0f))));
    }

    void TestTurnedBoxRestingOnBox() {
        const glm::quat eighthTurnY = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            UnitBox(), Box(glm::vec3(0.0f, 1.9f, 0.0f), glm::vec3(1.0f), eighthTurnY));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.1f));
    }

    // A turned 45 degrees about Z has its top edge along z at y = sqrt(2),
    // B turned 45 degrees about X has its bottom edge along x, sqrt(2) below its center
    ColliderShape EdgeUpBox() {
        const glm::quat eighthTurnZ = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f));
        return Box(glm::vec3(0.0f), glm::vec3(1.0f), eighthTurnZ);
    }

    ColliderShape EdgeDownBox(float centerY) {
        const glm::quat eighthTurnX = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));
        return Box(glm::vec3(0.0f, centerY, 0.0f), glm::vec3(1.0f), eighthTurnX);
    }

    void TestBoxesCrossedEdges() {
        // only the edge axis z cross x = y sees the 0.1 overlap, face axes overlap by ~0.78
        const float edgeGap = 2.0f * std::sqrt(2.0f);
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            EdgeUpBox(), EdgeDownBox(edgeGap - 0.1f));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.1f));
        // one point where the edges cross: A's edge along its z, B's along its x
        assert(contact->count == 1);
        AssertVector(contact->points[0].point, glm::vec3(0.0f, std::sqrt(2.0f) - 0.05f, 0.0f));
    }

    void TestBoxesSeparatedOnlyByEdgeAxis() {
        // every face axis still overlaps (by ~0.64), only the edge axis separates
        const float edgeGap = 2.0f * std::sqrt(2.0f);
        assert(!Narrowphase::Collide(EdgeUpBox(), EdgeDownBox(edgeGap + 0.1f)));
    }

    // a unit box sunk 0.1 into a wider floor: A's top face is the reference, B's bottom the incident
    ColliderShape Floor() {
        return Box(glm::vec3(0.0f), glm::vec3(5.0f, 1.0f, 5.0f));
    }

    void TestBoxFlatOnBiggerBox() {
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Floor(), Box(glm::vec3(0.0f, 1.9f, 0.0f), glm::vec3(1.0f)));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(contact->count == 4);
        for (uint8_t i = 0; i < contact->count; ++i) {
            assert(Near(contact->points[i].penetration, 0.1f));
        }
        assert(HasPoint(*contact, glm::vec3(1.0f, 0.95f, 1.0f)));
        assert(HasPoint(*contact, glm::vec3(-1.0f, 0.95f, 1.0f)));
        assert(HasPoint(*contact, glm::vec3(-1.0f, 0.95f, -1.0f)));
        assert(HasPoint(*contact, glm::vec3(1.0f, 0.95f, -1.0f)));
    }

    ColliderShape OverhangingBox(float centerX) {
        return Box(glm::vec3(centerX, 1.9f, 0.0f), glm::vec3(1.0f));
    }

    void TestBoxOverhangingEdge() {
        // B spans x in [3.5, 5.5], the floor ends at x = 5
        const std::optional<ContactManifold> contact = Narrowphase::Collide(Floor(), OverhangingBox(4.5f));
        assert(contact.has_value());
        assert(contact->count == 4);
        AssertDistinctPoints(*contact);
        assert(HasPoint(*contact, glm::vec3(3.5f, 0.95f, 1.0f)));
        assert(HasPoint(*contact, glm::vec3(3.5f, 0.95f, -1.0f)));
        assert(HasPoint(*contact, glm::vec3(5.0f, 0.95f, 1.0f)));
        assert(HasPoint(*contact, glm::vec3(5.0f, 0.95f, -1.0f)));
    }

    void TestIncidentFaceBiggerThanReference() {
        // A is the small box on top, so its bottom face is the reference and the floor's
        // top face, which covers it entirely, is clipped down to the reference face's corners
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Box(glm::vec3(0.0f, 1.9f, 0.0f), glm::vec3(1.0f)), Floor());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(contact->count == 4);
        AssertDistinctPoints(*contact);
        for (uint8_t i = 0; i < contact->count; ++i) {
            const ContactPoint& point = contact->points[i];
            assert(Near(point.penetration, 0.1f));
            assert(Near(point.point.y, 0.95f));
            assert(Near(std::abs(point.point.x), 1.0f));
            assert(Near(std::abs(point.point.z), 1.0f));
        }
    }

    void TestTurnedBoxKeepsAllEightPoints() {
        // B's bottom face turned 45 degrees and clipped by A's top face is an octagon
        const glm::quat eighthTurnY = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            UnitBox(), Box(glm::vec3(0.0f, 1.9f, 0.0f), glm::vec3(1.0f), eighthTurnY));
        assert(contact.has_value());
        assert(contact->count == 8);
        AssertDistinctPoints(*contact);
        for (uint8_t i = 0; i < contact->count; ++i) {
            const ContactPoint& point = contact->points[i];
            assert(Near(point.point.y, 0.95f));
            // every octagon vertex lies on a side of A's top face
            assert(Near(std::abs(point.point.x), 1.0f) || Near(std::abs(point.point.z), 1.0f));
            assert(std::abs(point.point.x) <= 1.0001f && std::abs(point.point.z) <= 1.0001f);
        }
    }

    void TestTiltedBoxOnBFace() {
        // A stands on its edge (along z at y = sqrt(2)) under a floor, so B's bottom face is
        // the reference and only A's top edge reaches past it: 2 points
        const float top = std::sqrt(2.0f);
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            EdgeUpBox(), Box(glm::vec3(0.0f, top + 0.9f, 0.0f), glm::vec3(5.0f, 1.0f, 5.0f)));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(contact->count == 2);
        assert(HasPoint(*contact, glm::vec3(0.0f, top - 0.05f, 1.0f)));
        assert(HasPoint(*contact, glm::vec3(0.0f, top - 0.05f, -1.0f)));
        assert(Near(contact->points[0].penetration, 0.1f));
    }

    void TestBoxesOffsetRotatedUnequalExtents() {
        // turned a quarter about Y, A's local z (half extent 0.5) faces world +x
        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const std::optional<ContactManifold> contact = Narrowphase::Collide(
            Box(glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(2.0f, 1.0f, 0.5f), quarterTurnY),
            Box(glm::vec3(6.25f, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(1.0f, 0.0f, 0.0f));
        assert(Near(contact->points[0].penetration, 0.25f));
        assert(Near(contact->points[0].point.x, 5.375f));
    }
}

int main() {
    TestSpheresOverlapping();
    TestSpheresTouchingDoNotCollide();
    TestSpheresSeparated();
    TestSpheresCoincidentCentersPushAlongY();
    TestSwappingSpheresFlipsNormal();
    TestSpheresDifferentRadiiContactPoint();
    TestSphereBoxFace();
    TestBoxSphereOrderFlipsNormal();
    TestSphereBoxEdge();
    TestSphereBoxCorner();
    TestSphereBoxRoundedCornerMiss();
    TestSphereBoxTouchingDoNotCollide();
    TestSphereBoxCenterInside();
    TestSphereBoxCenterOnSurface();
    TestSphereRotatedBox();
    TestSphereOffsetRotatedBox();
    TestBoxesFaceAxisAligned();
    TestSwappingBoxesFlipsNormal();
    TestBoxesLeastOverlapAxisWins();
    TestBoxesTouchingDoNotCollide();
    TestBoxesSeparated();
    TestTurnedBoxRestingOnBox();
    TestBoxesCrossedEdges();
    TestBoxesSeparatedOnlyByEdgeAxis();
    TestBoxesOffsetRotatedUnequalExtents();
    TestBoxFlatOnBiggerBox();
    TestBoxOverhangingEdge();
    TestIncidentFaceBiggerThanReference();
    TestTurnedBoxKeepsAllEightPoints();
    TestTiltedBoxOnBFace();
    TestRayHitsSphere();
    TestRayMissesSphere();
    TestRayHitsBoxFace();
    TestRayHitsRotatedBox();
    TestRayMissesBox();
    std::printf("narrowphase_tests: all passed\n");
    return 0;
}
