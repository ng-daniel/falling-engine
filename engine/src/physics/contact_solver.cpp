#include "engine/physics/contact_solver.h"
#include "engine/physics/components/rigidbody.h"

#include <algorithm>
#include <cassert>
#include <glm/geometric.hpp>

float ContactSolver::InvMass(const Rigidbody* rb) {
    return rb ? rb->invMass : 0.0f;
}

/**
 * @brief 1 / (invA + invB + angular terms)
 *
 * An angular term is how much a unit impulse's spin speeds up the contact point along the
 * axis: dot((invInertia * (r x d)) x r, d). A static body has none.
 *
 * @param c
 * @param axis
 * @return float
 */
float ContactSolver::ComputeEffectiveMass(const ContactConstraint& c, const ContactAxis& axis) {
    float invMassSum = InvMass(c.rbA) + InvMass(c.rbB);
    invMassSum += glm::dot(glm::cross(axis.angularA, c.rA), axis.direction);
    invMassSum += glm::dot(glm::cross(axis.angularB, c.rB), axis.direction);
    assert(invMassSum > 0.0f); // the narrowphase skips pairs of two static colliders
    return 1.0f / invMassSum;
}

/**
 * @brief Computes relative velocity of B's contact point in relation to A's along
 * the axis. A point's velocity is its body's velocity plus spin x lever arm.
 *
 * @param c
 * @param axis
 * @return float
 */
float ContactSolver::RelativeVelocity(const ContactConstraint& c, const ContactAxis& axis) {
    const glm::vec3 velocityA = c.rbA ? c.rbA->velocity + glm::cross(c.rbA->angularVelocity, c.rA) : glm::vec3(0.0f);
    const glm::vec3 velocityB = c.rbB ? c.rbB->velocity + glm::cross(c.rbB->angularVelocity, c.rB) : glm::vec3(0.0f);
    return glm::dot(velocityB - velocityA, axis.direction);
}

/**
 * @brief Converts the given impulse into real rigidbody velocity changes
 * along the axis, applying it instantly at the contact point.
 * The axis' angularA / angularB are the spin changes per unit impulse, precomputed in PreStep.
 *
 * Is negative for rbA because impulse is the value for B relative to A.
 * 
 * @param c
 * @param axis
 * @param impulse
 */
void ContactSolver::ApplyImpulse(const ContactConstraint& c, const ContactAxis& axis, float impulse) {
    if (c.rbA) {
        c.rbA->velocity -= axis.direction * (impulse * c.rbA->invMass);
        c.rbA->angularVelocity -= axis.angularA * impulse;
    }
    if (c.rbB) {
        c.rbB->velocity += axis.direction * (impulse * c.rbB->invMass);
        c.rbB->angularVelocity += axis.angularB * impulse;
    }
}

/**
 * @brief Pre-computes the effective mass and target velocity for all
 * contact constraints.
 * 
 * @param constraints 
 * @param settings 
 * @param dt 
 */
void ContactSolver::PreStep(std::span<ContactConstraint> constraints, const ContactSolverSettings& settings, float dt) {
    for (ContactConstraint& c : constraints) {
        // lever arms from each center of mass (the entity origin) to the contact point,
        // and the spin a unit impulse along the normal gives each body
        ContactAxis& normal = c.normal;
        if (c.rbA) {
            c.rA = c.contactPoint - c.rbA->position;
            normal.angularA = c.rbA->invInertiaWorld * glm::cross(c.rA, normal.direction);
        }
        if (c.rbB) {
            c.rB = c.contactPoint - c.rbB->position;
            normal.angularB = c.rbB->invInertiaWorld * glm::cross(c.rB, normal.direction);
        }

        normal.effectiveMass = ComputeEffectiveMass(c, normal); // 1 / (invA + invB + angular terms)
        
        // 1. compute bounce if applicable
        
        const float incomingVelocity = RelativeVelocity(c, c.normal); // negative = B moving towards A
                                                                  // positve = B moving away from B
        float bounce = 0.0f;
        if (incomingVelocity < -settings.restitutionThreshold) {
            // if B moving towards A at speed greater than restitution threshold,
            // create a bounce
            bounce = -settings.restitution * incomingVelocity;
        }

        // 2. compute push out velocity

        // computes the velocity required to reduce the penetration depth
        // based on the baumgarte coeff, and the current penetration depth
        const float pushOut = (settings.baumgarte / dt) * std::max(c.penetrationDepth - settings.slop, 0.0f);

        // 3. set target vel. to the bigger one
        c.targetVelocity = std::max(bounce, pushOut);
    }
}

/**
 * @brief Applies the previous tick's accumulated impulse, or
 * 0 if the pair is brand new this tick.
 * 
 * @param constraints 
 */
void ContactSolver::WarmStart(std::span<const ContactConstraint> constraints) {
    for (const ContactConstraint& c : constraints) {
        ApplyImpulse(c, c.normal, c.normal.accumulatedImpulse);
    }
}

/**
 * @brief Computes desired change in impulse based on effectiveMass * (targetV - currentV)
 * along the contact normal.
 * 
 * Clamps the new accumulated impulse to be >= 0, since PGS should only introduce
 * repelling forces.
 * 
 * @param constraints 
 * @param iterations 
 */
void ContactSolver::Solve(std::span<ContactConstraint> constraints, int iterations) {
    for (int iteration = 0; iteration < iterations; ++iteration) {
        for (ContactConstraint& c : constraints) {
            ContactAxis& normal = c.normal;
            const float deltaImpulse = normal.effectiveMass * (c.targetVelocity - RelativeVelocity(c, normal));

            const float prevImpulse = normal.accumulatedImpulse;
            normal.accumulatedImpulse = std::max(prevImpulse + deltaImpulse, 0.0f);

            ApplyImpulse(c, normal, normal.accumulatedImpulse - prevImpulse);
        }
    }
}

/**
 * @brief At the end of the PGS, update pair cache with the relevant
 * impulses, so we can restore them via warm start next tick.
 * 
 * @param constraints 
 * @param pairs 
 */
void ContactSolver::StoreImpulses(std::span<const ContactConstraint> constraints, std::span<ColliderPair> pairs) {
    for (const ContactConstraint& c : constraints) {
        pairs[c.pairIndex].cache.impulses[c.pointIndex] = c.normal.accumulatedImpulse;
    }
}
