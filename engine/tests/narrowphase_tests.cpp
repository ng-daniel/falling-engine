#include "engine/physics/narrowphase.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>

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

    // unit box at the origin
    ColliderShape UnitBox() {
        return Box(glm::vec3(0.0f), glm::vec3(1.0f));
    }

    void TestSpheresOverlapping() {
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 1.0f),
            Sphere(glm::vec3(1.5f, 0.0f, 0.0f), 1.0f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(1.0f, 0.0f, 0.0f));
        assert(Near(contact->penetration, 0.5f));
        // midway through the overlap [0.5, 1.0]
        AssertVector(contact->point, glm::vec3(0.75f, 0.0f, 0.0f));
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
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(3.0f), 1.0f),
            Sphere(glm::vec3(3.0f), 0.5f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->penetration, 1.5f));
    }

    void TestSwappingSpheresFlipsNormal() {
        const ColliderShape a = Sphere(glm::vec3(0.0f), 1.0f);
        const ColliderShape b = Sphere(glm::vec3(0.0f, 0.0f, 1.2f), 0.5f);
        const std::optional<ContactResult> ab = Narrowphase::Collide(a, b);
        const std::optional<ContactResult> ba = Narrowphase::Collide(b, a);
        assert(ab.has_value() && ba.has_value());
        AssertVector(ab->normal, -ba->normal);
        assert(Near(ab->penetration, ba->penetration));
        AssertVector(ab->point, ba->point); // the overlap's midpoint does not depend on order
    }

    void TestSpheresDifferentRadiiContactPoint() {
        // overlap along +y spans [1.5, 2.0], so its midpoint is at 1.75
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f), 2.0f),
            Sphere(glm::vec3(0.0f, 2.0f, 0.0f), 0.5f)
        );
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        assert(Near(contact->penetration, 0.5f));
        AssertVector(contact->point, glm::vec3(0.0f, 1.75f, 0.0f));
    }

    void TestSphereBoxFace() {
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 1.5f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f)); // sphere -> box
        assert(Near(contact->penetration, 0.5f));
        // overlap spans from the sphere's bottom at 0.5 to the box's top at 1
        AssertVector(contact->point, glm::vec3(0.0f, 0.75f, 0.0f));
    }

    void TestBoxSphereOrderFlipsNormal() {
        const ColliderShape sphere = Sphere(glm::vec3(0.0f, 1.5f, 0.0f), 1.0f);
        const std::optional<ContactResult> sphereBox = Narrowphase::Collide(sphere, UnitBox());
        const std::optional<ContactResult> boxSphere = Narrowphase::Collide(UnitBox(), sphere);
        assert(sphereBox.has_value() && boxSphere.has_value());
        AssertVector(boxSphere->normal, glm::vec3(0.0f, 1.0f, 0.0f));
        AssertVector(boxSphere->normal, -sphereBox->normal);
        assert(Near(boxSphere->penetration, sphereBox->penetration));
        AssertVector(boxSphere->point, sphereBox->point);
    }

    void TestSphereBoxEdge() {
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(1.5f, 1.5f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, -glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)));
        assert(Near(contact->penetration, 1.0f - std::sqrt(0.5f)));
    }

    void TestSphereBoxCorner() {
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(1.4f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, -glm::normalize(glm::vec3(1.0f)));
        assert(Near(contact->penetration, 1.0f - std::sqrt(3.0f * 0.16f)));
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
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 0.8f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->penetration, 1.2f));
        AssertVector(contact->point, glm::vec3(0.0f, 0.4f, 0.0f));
    }

    void TestSphereBoxCenterOnSurface() {
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, 1.0f, 0.0f), 1.0f), UnitBox());
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->penetration, 1.0f));
    }

    void TestSphereRotatedBox() {
        // a unit box turned 45 degrees about Z has its top edge at y = sqrt(2)
        const glm::quat eighthTurnZ = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f));
        const float top = std::sqrt(2.0f);
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(0.0f, top + 0.5f, 0.0f), 1.0f),
            Box(glm::vec3(0.0f), glm::vec3(1.0f), eighthTurnZ));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(0.0f, -1.0f, 0.0f));
        assert(Near(contact->penetration, 0.5f));
        AssertVector(contact->point, glm::vec3(0.0f, top - 0.25f, 0.0f));
    }

    void TestSphereOffsetRotatedBox() {
        // turned a quarter about Y, the box's local z (half extent 0.5) faces world +x
        const glm::quat quarterTurnY = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        const std::optional<ContactResult> contact = Narrowphase::Collide(
            Sphere(glm::vec3(6.25f, 0.0f, 0.0f), 1.0f),
            Box(glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(2.0f, 1.0f, 0.5f), quarterTurnY));
        assert(contact.has_value());
        AssertVector(contact->normal, glm::vec3(-1.0f, 0.0f, 0.0f));
        assert(Near(contact->penetration, 0.25f));
        AssertVector(contact->point, glm::vec3(5.375f, 0.0f, 0.0f));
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
    std::printf("narrowphase_tests: all passed\n");
    return 0;
}
