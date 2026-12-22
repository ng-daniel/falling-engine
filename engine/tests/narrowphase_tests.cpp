#include "engine/physics/narrowphase.h"

#include <cassert>
#include <cmath>
#include <cstdio>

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
}

int main() {
    TestSpheresOverlapping();
    TestSpheresTouchingDoNotCollide();
    TestSpheresSeparated();
    TestSpheresCoincidentCentersPushAlongY();
    TestSwappingSpheresFlipsNormal();
    TestSpheresDifferentRadiiContactPoint();
    std::printf("narrowphase_tests: all passed\n");
    return 0;
}
