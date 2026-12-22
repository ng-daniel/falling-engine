#pragma once

#include "engine/physics/physics_structures.h"
#include <span>

struct ContactSolverSettings {
    float restitution = PHYS_RESTITUTION;
    float restitutionThreshold = PHYS_RESTITUTION_THRESHOLD;
    float baumgarte = PHYS_BAUMGARTE;
    float slop = PHYS_PENETRATION_SLOP;
    int iterations = PHYS_SOLVER_ITERATIONS;
};

/**
 * @brief Translation-only projected Gauss-Seidel solver for contact constraints.
 *
 * Works on constraints built by the narrowphase and never touches the ECS. Each tick, call
 * PreStep, WarmStart, Solve and StoreImpulses in that order, then integrate positions.
 *
 * Only the building blocks (InvMass, ComputeEffectiveMass, RelativeNormalVelocity,
 * ApplyNormalImpulse) know how a body moves, so rotation only changes those.
 */
namespace ContactSolver {
    /**
     * @brief Inverse mass of a body, 0 for a static body (nullptr).
     */
    float InvMass(const Rigidbody* rb);

    /**
     * @brief Mass felt by an impulse along the contact normal: 1 / (invMassA + invMassB).
     */
    float ComputeEffectiveMass(const ContactConstraint& c);

    /**
     * @brief Velocity of B relative to A along the normal (A -> B), negative when approaching.
     */
    float RelativeNormalVelocity(const ContactConstraint& c);

    /**
     * @brief Applies an impulse along the normal, pushing B along +n and A along -n.
     */
    void ApplyNormalImpulse(const ContactConstraint& c, float impulse);

    /**
     * @brief Computes each constraint's effective mass and target separation velocity, the larger of
     * the restitution bounce and the Baumgarte penetration push-out.
     * Must run before WarmStart: restitution reads the incoming velocity.
     */
    void PreStep(std::span<ContactConstraint> constraints, const ContactSolverSettings& settings, float dt);

    /**
     * @brief Applies each constraint's accumulated impulse from the last tick.
     */
    void WarmStart(std::span<const ContactConstraint> constraints);

    /**
     * @brief Runs the solver passes, keeping each accumulated impulse nonnegative.
     */
    void Solve(std::span<ContactConstraint> constraints, int iterations);

    /**
     * @brief Writes each constraint's accumulated impulse to its pair, for next tick's warm start.
     */
    void StoreImpulses(std::span<const ContactConstraint> constraints, std::span<ColliderPair> pairs);
}
