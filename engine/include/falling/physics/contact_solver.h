#pragma once

#include "falling/physics/physics_structures.h"
#include <span>

namespace falling {

struct ContactSolverSettings {
    float restitution = PHYS_RESTITUTION;
    float restitutionThreshold = PHYS_RESTITUTION_THRESHOLD;
    float baumgarte = PHYS_BAUMGARTE;
    float slop = PHYS_PENETRATION_SLOP;
    float friction = PHYS_FRICTION;
    int iterations = PHYS_SOLVER_ITERATIONS;
};

/**
 * @brief Projected Gauss-Seidel solver for contact constraints with Coulomb friction. Impulses act at the contact
 * point, so they change both linear and angular velocity.
 *
 * Works on constraints built by the narrowphase and never touches the ECS. Each tick, call
 * PreStep, WarmStart, Solve and StoreImpulses in that order, then integrate positions.
 *
 * Only the building blocks (InvMass, ComputeEffectiveMass, RelativeVelocity, ApplyImpulse)
 * know how a body moves. They work along any ContactAxis of a constraint.
 */
namespace ContactSolver {
    /**
     * @brief Inverse mass of a body, 0 for a static body (nullptr).
     */
    float InvMass(const Rigidbody* rb);

    /**
     * @brief Mass felt by an impulse along the axis at the contact point:
     * 1 / (invMassA + invMassB + the angular terms of each body).
     * An off-center push also turns the body, so it feels lighter than at the center.
     * Needs rA, rB and the axis' angularA, angularB set (PreStep).
     */
    float ComputeEffectiveMass(const ContactConstraint& c, const ContactAxis& axis);

    /**
     * @brief Velocity of B's contact point relative to A's along the axis, including each
     * body's spin about its center. Along the normal (A -> B) it is negative when approaching.
     */
    float RelativeVelocity(const ContactConstraint& c, const ContactAxis& axis);

    /**
     * @brief Applies an impulse along the axis at the contact point, pushing B along +axis
     * and A along -axis, and turning each body by its lever arm.
     */
    void ApplyImpulse(const ContactConstraint& c, const ContactAxis& axis, float impulse);

    /**
     * @brief Two unit tangents perpendicular to the unit normal and to each other, spanning
     * the contact plane. They only depend on the normal.
     */
    void ComputeTangents(const glm::vec3& normal, glm::vec3& tangent1, glm::vec3& tangent2);

    /**
     * @brief Computes each constraint's lever arms and tangents, each axis' angular terms and effective mass, and target
     * separation velocity, the larger of the restitution bounce and the Baumgarte penetration push-out.
     * Reads each body's invInertiaWorld, which must be current.
     * Must run before WarmStart: restitution reads the incoming velocity.
     */
    void PreStep(std::span<ContactConstraint> constraints, const ContactSolverSettings& settings, float dt);

    /**
     * @brief Applies each constraint's accumulated impulse from the last tick.
     */
    void WarmStart(std::span<const ContactConstraint> constraints);

    /**
     * @brief Runs the solver passes. For each constraint, friction first: the impulse that stops
     * the contact point sliding, its length clamped to friction * normal impulse. Then the
     * normal, keeping its accumulated impulse nonnegative.
     */
    void Solve(std::span<ContactConstraint> constraints, int iterations, float friction);

    /**
     * @brief Writes each constraint's accumulated impulse to its pair, for next tick's warm start.
     */
    void StoreImpulses(std::span<const ContactConstraint> constraints, std::span<ColliderPair> pairs);
}

} // namespace falling
