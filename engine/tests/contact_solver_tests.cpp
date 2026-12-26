#include "engine/physics/contact_solver.h"
#include "engine/physics/components/rigidbody.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
    bool Near(float left, float right) {
        return std::abs(left - right) < 0.0001f;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
        assert(Near(actual.x, expected.x));
        assert(Near(actual.y, expected.y));
        assert(Near(actual.z, expected.z));
    }

    Rigidbody Body(float mass, glm::vec3 velocity) {
        Rigidbody body;
        Rigidbody::SetMass(body, mass);
        body.velocity = velocity;
        return body;
    }

    // contact along +x: A on the left, B on the right
    ContactConstraint Contact(Rigidbody* a, Rigidbody* b, float penetration = 0.0f) {
        ContactConstraint c;
        c.rbA = a;
        c.rbB = b;
        c.contactNormal = glm::vec3(1.0f, 0.0f, 0.0f);
        c.penetrationDepth = penetration;
        return c;
    }

    ContactSolverSettings WithRestitution(float restitution) {
        ContactSolverSettings settings;
        settings.restitution = restitution;
        return settings;
    }

    // the solver phases as PhysicsManager runs them, without the pair cache
    void Run(ContactConstraint& c, const ContactSolverSettings& settings) {
        std::span<ContactConstraint> constraints(&c, 1);
        ContactSolver::PreStep(constraints, settings, PHYS_DT);
        ContactSolver::WarmStart(constraints);
        ContactSolver::Solve(constraints, settings.iterations);
    }

    void TestEffectiveMass() {
        Rigidbody a = Body(1.0f, glm::vec3(0.0f));
        Rigidbody b = Body(3.0f, glm::vec3(0.0f));
        assert(Near(ContactSolver::ComputeEffectiveMass(Contact(&a, &b)), 0.75f));
        assert(Near(ContactSolver::ComputeEffectiveMass(Contact(&a, nullptr)), 1.0f));
        assert(Near(ContactSolver::ComputeEffectiveMass(Contact(nullptr, &b)), 3.0f));
    }

    // equal masses, fully elastic: the velocities swap
    void TestElasticSwap() {
        Rigidbody a = Body(1.0f, glm::vec3(2.0f, 0.0f, 0.0f));
        Rigidbody b = Body(1.0f, glm::vec3(-2.0f, 0.0f, 0.0f));
        ContactConstraint c = Contact(&a, &b);
        Run(c, WithRestitution(1.0f));
        AssertVector(a.velocity, glm::vec3(-2.0f, 0.0f, 0.0f));
        AssertVector(b.velocity, glm::vec3(2.0f, 0.0f, 0.0f));
    }

    // equal masses, no bounce: both end at the shared average velocity
    void TestInelastic() {
        Rigidbody a = Body(1.0f, glm::vec3(2.0f, 0.0f, 0.0f));
        Rigidbody b = Body(1.0f, glm::vec3(-2.0f, 0.0f, 0.0f));
        ContactConstraint c = Contact(&a, &b);
        Run(c, WithRestitution(0.0f));
        AssertVector(a.velocity, glm::vec3(0.0f));
        AssertVector(b.velocity, glm::vec3(0.0f));
    }

    // a dynamic body hitting a static one bounces with restitution, and only it moves
    void TestStaticTarget() {
        Rigidbody b = Body(1.0f, glm::vec3(-4.0f, 0.0f, 0.0f));
        ContactConstraint c = Contact(nullptr, &b);
        Run(c, WithRestitution(0.5f));
        AssertVector(b.velocity, glm::vec3(2.0f, 0.0f, 0.0f));
    }

    // an impact slower than the threshold does not bounce
    void TestBelowThreshold() {
        Rigidbody b = Body(1.0f, glm::vec3(-0.5f, 0.0f, 0.0f));
        ContactConstraint c = Contact(nullptr, &b);
        Run(c, WithRestitution(1.0f));
        AssertVector(b.velocity, glm::vec3(0.0f));
    }

    // bodies already moving apart get no impulse: contacts never pull
    void TestSeparating() {
        Rigidbody a = Body(1.0f, glm::vec3(-1.0f, 0.0f, 0.0f));
        Rigidbody b = Body(1.0f, glm::vec3(1.0f, 0.0f, 0.0f));
        ContactConstraint c = Contact(&a, &b);
        Run(c, ContactSolverSettings{});
        assert(c.accumulatedImpulse == 0.0f);
        AssertVector(a.velocity, glm::vec3(-1.0f, 0.0f, 0.0f));
        AssertVector(b.velocity, glm::vec3(1.0f, 0.0f, 0.0f));
    }

    // a resting penetrating body is pushed out at baumgarte / dt * (penetration - slop)
    void TestPushOut() {
        Rigidbody b = Body(1.0f, glm::vec3(0.0f));
        ContactConstraint c = Contact(nullptr, &b, 0.05f);
        const ContactSolverSettings settings;
        Run(c, settings);
        const float expected = settings.baumgarte / PHYS_DT * (0.05f - settings.slop);
        assert(Near(c.targetVelocity, expected));
        AssertVector(b.velocity, glm::vec3(expected, 0.0f, 0.0f));
    }

    // warm start applies last tick's impulse, and StoreImpulses writes the result to the right pair and point
    void TestWarmStartAndStore() {
        Rigidbody b = Body(2.0f, glm::vec3(0.0f));
        ContactConstraint c = Contact(nullptr, &b);
        c.accumulatedImpulse = 3.0f;
        c.pairIndex = 1;
        c.pointIndex = 2;
        ContactSolver::WarmStart(std::span<const ContactConstraint>(&c, 1));
        AssertVector(b.velocity, glm::vec3(1.5f, 0.0f, 0.0f));

        std::vector<ColliderPair> pairs{ { 0, 1 }, { 0, 2 } };
        ContactSolver::StoreImpulses(std::span<const ContactConstraint>(&c, 1), pairs);
        assert(pairs[0].cache.impulses[2] == 0.0f);
        assert(pairs[1].cache.impulses[0] == 0.0f);
        assert(pairs[1].cache.impulses[2] == 3.0f);
    }

    // a body resting on a static one under gravity: once warm started, the stored
    // impulse alone cancels gravity and the solver adds nothing
    void TestRestingContactConverges() {
        Rigidbody b = Body(1.0f, glm::vec3(0.0f));
        const glm::vec3 gravityStep(-PHYS_GRAVITY * PHYS_DT, 0.0f, 0.0f);
        float stored = 0.0f;
        for (int tick = 0; tick < 3; ++tick) {
            b.velocity += gravityStep;
            ContactConstraint c = Contact(nullptr, &b);
            c.accumulatedImpulse = stored;
            Run(c, ContactSolverSettings{});
            stored = c.accumulatedImpulse;
            AssertVector(b.velocity, glm::vec3(0.0f));
        }
        assert(Near(stored, PHYS_GRAVITY * PHYS_DT));
    }
}

int main() {
    TestEffectiveMass();
    TestElasticSwap();
    TestInelastic();
    TestStaticTarget();
    TestBelowThreshold();
    TestSeparating();
    TestPushOut();
    TestWarmStartAndStore();
    TestRestingContactConverges();
    std::printf("contact_solver_tests: all passed\n");
    return 0;
}
