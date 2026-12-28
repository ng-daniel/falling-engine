#include "falling/physics/contact_solver.h"
#include "falling/physics/components/rigidbody.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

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
        c.normal.direction = glm::vec3(1.0f, 0.0f, 0.0f);
        c.penetrationDepth = penetration;
        return c;
    }

    float EffectiveMass(const ContactConstraint& c) {
        return ContactSolver::ComputeEffectiveMass(c, c.normal);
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
        ContactSolver::Solve(constraints, settings.iterations, settings.friction);
    }

    void TestEffectiveMass() {
        Rigidbody a = Body(1.0f, glm::vec3(0.0f));
        Rigidbody b = Body(3.0f, glm::vec3(0.0f));
        assert(Near(EffectiveMass(Contact(&a, &b)), 0.75f));
        assert(Near(EffectiveMass(Contact(&a, nullptr)), 1.0f));
        assert(Near(EffectiveMass(Contact(nullptr, &b)), 3.0f));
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
        assert(c.normal.accumulatedImpulse == 0.0f);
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
        c.normal.accumulatedImpulse = 3.0f;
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
            c.normal.accumulatedImpulse = stored;
            Run(c, ContactSolverSettings{});
            stored = c.normal.accumulatedImpulse;
            AssertVector(b.velocity, glm::vec3(0.0f));
        }
        assert(Near(stored, PHYS_GRAVITY * PHYS_DT));
    }
}

namespace {
    void PreStep(ContactConstraint& c, const ContactSolverSettings& settings) {
        ContactSolver::PreStep(std::span<ContactConstraint>(&c, 1), settings, PHYS_DT);
    }

    // unit mass, default inertia 0.4: a push along +x one unit above the center also turns
    // the body, adding 1 / 0.4 = 2.5 to the inverse mass
    void TestEffectiveMassOffsetPoint() {
        Rigidbody b = Body(1.0f, glm::vec3(0.0f));
        ContactConstraint c = Contact(nullptr, &b);
        c.contactPoint = glm::vec3(0.0f, 1.0f, 0.0f);
        PreStep(c, ContactSolverSettings{});
        AssertVector(c.rB, glm::vec3(0.0f, 1.0f, 0.0f));
        AssertVector(c.normal.angularB, glm::vec3(0.0f, 0.0f, -2.5f));
        assert(Near(c.normal.effectiveMass, 1.0f / 3.5f));
    }

    // a body sliding into a static wall, hit above its center: it slows less than a
    // center hit and starts turning, until its contact point stops moving into the wall
    void TestOffCenterHitSpins() {
        Rigidbody b = Body(1.0f, glm::vec3(-2.0f, 0.0f, 0.0f));
        ContactConstraint c = Contact(nullptr, &b);
        c.contactPoint = glm::vec3(0.0f, 1.0f, 0.0f);
        Run(c, WithRestitution(0.0f));
        assert(Near(ContactSolver::RelativeVelocity(c, c.normal), 0.0f));
        const float impulse = 2.0f / 3.5f;
        assert(Near(c.normal.accumulatedImpulse, impulse));
        AssertVector(b.velocity, glm::vec3(-2.0f + impulse, 0.0f, 0.0f));
        AssertVector(b.angularVelocity, glm::vec3(0.0f, 0.0f, -2.5f * impulse));
    }

    // a body that is only spinning, with its contact point moving into the wall, is pushed
    void TestSpinAloneTriggersContact() {
        Rigidbody b = Body(1.0f, glm::vec3(0.0f));
        b.angularVelocity = glm::vec3(0.0f, 0.0f, 2.0f); // point (0, 1, 0) moves along -x
        ContactConstraint c = Contact(nullptr, &b);
        c.contactPoint = glm::vec3(0.0f, 1.0f, 0.0f);
        Run(c, WithRestitution(0.0f));
        assert(c.normal.accumulatedImpulse > 0.0f);
        assert(Near(ContactSolver::RelativeVelocity(c, c.normal), 0.0f));
        assert(b.velocity.x > 0.0f);
        assert(b.angularVelocity.z < 2.0f);
    }

    // two points the same distance either side of the center: their spins cancel
    void TestSymmetricPointsDoNotSpin() {
        Rigidbody b = Body(1.0f, glm::vec3(-2.0f, 0.0f, 0.0f));
        std::array<ContactConstraint, 2> constraints{ Contact(nullptr, &b), Contact(nullptr, &b) };
        constraints[0].contactPoint = glm::vec3(0.0f, 1.0f, 0.0f);
        constraints[1].contactPoint = glm::vec3(0.0f, -1.0f, 0.0f);
        const ContactSolverSettings settings = WithRestitution(0.0f);
        ContactSolver::PreStep(constraints, settings, PHYS_DT);
        ContactSolver::WarmStart(constraints);
        ContactSolver::Solve(constraints, settings.iterations, settings.friction);
        assert(std::abs(b.angularVelocity.z) < 0.01f);
        assert(std::abs(b.velocity.x) < 0.01f);
        assert(Near(b.angularVelocity.x, 0.0f) && Near(b.angularVelocity.y, 0.0f));
    }
}

namespace {
    // a body on a static floor below it: normal +y, contact at the body's center unless offset
    ContactConstraint FloorContact(Rigidbody* b, glm::vec3 offset = glm::vec3(0.0f)) {
        ContactConstraint c;
        c.rbB = b;
        c.normal.direction = glm::vec3(0.0f, 1.0f, 0.0f);
        c.contactPoint = b->position + offset;
        return c;
    }

    // one tick of gravity, the downward speed a resting body starts each tick with
    const float GRAVITY_STEP = PHYS_GRAVITY * PHYS_DT;

    void TestTangentsAreOrthonormal() {
        const std::array<glm::vec3, 6> normals{
            glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f),
            glm::vec3(-1.0f, 0.0f, 0.0f), glm::normalize(glm::vec3(1.0f, 1.0f, 1.0f)),
            glm::normalize(glm::vec3(-0.2f, 0.9f, 0.4f)) };
        for (const glm::vec3& n : normals) {
            glm::vec3 t1, t2;
            ContactSolver::ComputeTangents(n, t1, t2);
            assert(Near(glm::length(t1), 1.0f) && Near(glm::length(t2), 1.0f));
            assert(Near(glm::dot(n, t1), 0.0f) && Near(glm::dot(n, t2), 0.0f) && Near(glm::dot(t1, t2), 0.0f));
        }
    }

    // sliding with a resting load of m * g * dt: friction takes off friction * g * dt of speed
    void TestKineticFriction() {
        Rigidbody b = Body(1.0f, glm::vec3(2.0f, -GRAVITY_STEP, 0.0f));
        ContactConstraint c = FloorContact(&b);
        const ContactSolverSettings settings;
        Run(c, settings);
        assert(Near(c.normal.accumulatedImpulse, GRAVITY_STEP));
        AssertVector(b.velocity, glm::vec3(2.0f - settings.friction * GRAVITY_STEP, 0.0f, 0.0f));
    }

    // sliding slower than friction can stop in one tick: it grips and stops
    void TestStaticFriction() {
        Rigidbody b = Body(1.0f, glm::vec3(0.05f, -GRAVITY_STEP, 0.0f));
        ContactConstraint c = FloorContact(&b);
        Run(c, ContactSolverSettings{});
        AssertVector(b.velocity, glm::vec3(0.0f));
    }

    // the friction limit is a circle: diagonal sliding slows along its direction, not per axis
    void TestFrictionLimitIsCircular() {
        Rigidbody b = Body(1.0f, glm::vec3(2.0f, -GRAVITY_STEP, 2.0f));
        ContactConstraint c = FloorContact(&b);
        const ContactSolverSettings settings;
        Run(c, settings);
        const float slowed = 2.0f - settings.friction * GRAVITY_STEP / std::sqrt(2.0f);
        AssertVector(b.velocity, glm::vec3(slowed, 0.0f, slowed));
        const float frictionLength = glm::length(glm::vec2(c.tangent1.accumulatedImpulse, c.tangent2.accumulatedImpulse));
        assert(Near(frictionLength, settings.friction * c.normal.accumulatedImpulse));
    }

    // friction at the bottom of a sliding ball pushes back below its center, starting it rolling
    void TestFrictionBelowCenterSpins() {
        Rigidbody b = Body(1.0f, glm::vec3(2.0f, -GRAVITY_STEP, 0.0f));
        ContactConstraint c = FloorContact(&b, glm::vec3(0.0f, -1.0f, 0.0f));
        Run(c, ContactSolverSettings{});
        assert(b.velocity.x < 2.0f);
        assert(b.angularVelocity.z < 0.0f); // turning so its bottom moves along -x, its top along +x
        assert(Near(b.angularVelocity.x, 0.0f) && Near(b.angularVelocity.y, 0.0f));
    }

    // no normal impulse, no friction
    void TestNoLoadNoFriction() {
        Rigidbody b = Body(1.0f, glm::vec3(2.0f, 1.0f, 0.0f)); // leaving the floor
        ContactConstraint c = FloorContact(&b);
        Run(c, ContactSolverSettings{});
        assert(c.normal.accumulatedImpulse == 0.0f);
        assert(c.tangent1.accumulatedImpulse == 0.0f && c.tangent2.accumulatedImpulse == 0.0f);
        AssertVector(b.velocity, glm::vec3(2.0f, 1.0f, 0.0f));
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
    TestEffectiveMassOffsetPoint();
    TestOffCenterHitSpins();
    TestSpinAloneTriggersContact();
    TestSymmetricPointsDoNotSpin();
    TestTangentsAreOrthonormal();
    TestKineticFriction();
    TestStaticFriction();
    TestFrictionLimitIsCircular();
    TestFrictionBelowCenterSpins();
    TestNoLoadNoFriction();
    std::printf("contact_solver_tests: all passed\n");
    return 0;
}
