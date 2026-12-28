#include "falling/physics/components/rigidbody.h"
#include "falling/physics/physics_structures.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

using namespace falling;

namespace {
    bool Near(float left, float right, float tolerance = 0.0001f) {
        return std::abs(left - right) < tolerance;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected, float tolerance = 0.0001f) {
        assert(Near(actual.x, expected.x, tolerance));
        assert(Near(actual.y, expected.y, tolerance));
        assert(Near(actual.z, expected.z, tolerance));
    }

    void TestDefaultIsUnitSphere() {
        Rigidbody body;
        AssertVector(body.inertiaPerMass, glm::vec3(0.4f));
        // the default world inverse inertia matches what UpdateInvInertiaWorld computes
        const glm::mat3 initial = body.invInertiaWorld;
        Rigidbody::UpdateInvInertiaWorld(body);
        for (int i = 0; i < 3; ++i) {
            AssertVector(body.invInertiaWorld[i], initial[i]);
        }
    }

    void TestTorqueAboutPrincipalAxis() {
        Rigidbody body;
        Rigidbody::SetMass(body, 2.0f);
        Rigidbody::SetInertiaPerMass(body, glm::vec3(1.0f, 2.0f, 3.0f));

        // moment about z is mass * 3 = 6
        Rigidbody::AddTorque(body, glm::vec3(0.0f, 0.0f, 6.0f));
        Rigidbody::ResolveForces(body, PHYS_DT);
        AssertVector(body.angularVelocity, glm::vec3(0.0f, 0.0f, PHYS_DT));
        AssertVector(body.torqueAccumulation, glm::vec3(0.0f));
    }

    void TestInertiaRotatesWithBody() {
        Rigidbody body;
        Rigidbody::SetInertiaPerMass(body, glm::vec3(1.0f, 4.0f, 1.0f)); // heavy about local y

        // a quarter turn about z points local y along world -x
        body.rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f));
        Rigidbody::UpdateInvInertiaWorld(body);

        AssertVector(body.invInertiaWorld * glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.25f, 0.0f, 0.0f));
        AssertVector(body.invInertiaWorld * glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    void TestSetMassScalesInertia() {
        Rigidbody body;
        Rigidbody::SetMass(body, 4.0f);
        // 1 / (4 * 0.4)
        AssertVector(body.invInertiaWorld * glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.625f, 0.0f, 0.0f));
    }

    void TestZeroMomentLocksAxis() {
        Rigidbody body;
        Rigidbody::SetInertiaPerMass(body, glm::vec3(0.0f, 1.0f, 1.0f));
        Rigidbody::AddTorque(body, glm::vec3(5.0f, 0.0f, 0.0f));
        Rigidbody::ResolveForces(body, PHYS_DT);
        AssertVector(body.angularVelocity, glm::vec3(0.0f));
    }

    void TestImpulseAtOffsetPointSpins() {
        Rigidbody body; // mass 1, unit sphere: inverse inertia 2.5
        body.position = glm::vec3(3.0f, 0.0f, 0.0f);

        // r = +x, J = +z, r x J = -y
        Rigidbody::AddImpulseAtPoint(body, glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(4.0f, 0.0f, 0.0f));
        AssertVector(body.velocity, glm::vec3(0.0f, 0.0f, 1.0f));
        AssertVector(body.angularVelocity, glm::vec3(0.0f, -2.5f, 0.0f));
    }

    void TestImpulseThroughCenterDoesNotSpin() {
        Rigidbody body;
        body.position = glm::vec3(3.0f, 0.0f, 0.0f);
        Rigidbody::AddImpulseAtPoint(body, glm::vec3(0.0f, 0.0f, 1.0f), body.position);
        AssertVector(body.velocity, glm::vec3(0.0f, 0.0f, 1.0f));
        AssertVector(body.angularVelocity, glm::vec3(0.0f));
    }

    void TestIntegrateMoves() {
        Rigidbody body;
        body.velocity = glm::vec3(6.0f, 0.0f, 0.0f);
        Rigidbody::Integrate(body, 0.5f);
        AssertVector(body.position, glm::vec3(3.0f, 0.0f, 0.0f));
    }

    void TestConstantSpinStaysUnitAndAccurate() {
        Rigidbody body;
        const float speed = 1.0f;
        body.angularVelocity = glm::vec3(0.0f, speed, 0.0f);

        const int ticks = 1000;
        for (int i = 0; i < ticks; ++i) {
            Rigidbody::Integrate(body, PHYS_DT);
        }

        assert(Near(glm::length(body.rotation), 1.0f, 1e-5f));
        // first-order integration loses a little angle each tick, ~4e-4 rad over 1000 ticks
        const float angle = speed * PHYS_DT * ticks;
        const glm::vec3 expected = glm::angleAxis(angle, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::vec3(1.0f, 0.0f, 0.0f);
        AssertVector(body.rotation * glm::vec3(1.0f, 0.0f, 0.0f), expected, 2e-3f);
    }
}

int main() {
    TestDefaultIsUnitSphere();
    TestTorqueAboutPrincipalAxis();
    TestInertiaRotatesWithBody();
    TestSetMassScalesInertia();
    TestZeroMomentLocksAxis();
    TestImpulseAtOffsetPointSpins();
    TestImpulseThroughCenterDoesNotSpin();
    TestIntegrateMoves();
    TestConstantSpinStaysUnitAndAccurate();
    std::printf("rigidbody_tests: all passed\n");
    return 0;
}
