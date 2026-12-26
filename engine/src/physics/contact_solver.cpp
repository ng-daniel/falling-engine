#include "engine/physics/contact_solver.h"
#include "engine/physics/components/rigidbody.h"

#include <algorithm>
#include <cassert>
#include <glm/geometric.hpp>

float ContactSolver::InvMass(const Rigidbody* rb) {
    return rb ? rb->invMass : 0.0f;
}

/**
 * @brief 1 / (invA + invB)
 * 
 * @param c 
 * @return float 
 */
float ContactSolver::ComputeEffectiveMass(const ContactConstraint& c) {
    const float invMassSum = InvMass(c.rbA) + InvMass(c.rbB);
    assert(invMassSum > 0.0f); // the narrowphase skips pairs of two static colliders
    return 1.0f / invMassSum;
}

/**
 * @brief Computes relative velocity of B in relation to A along
 * the contact normal.
 * 
 * @param c 
 * @return float 
 */
float ContactSolver::RelativeNormalVelocity(const ContactConstraint& c) {
    const glm::vec3 velocityA = c.rbA ? c.rbA->velocity : glm::vec3(0.0f);
    const glm::vec3 velocityB = c.rbB ? c.rbB->velocity : glm::vec3(0.0f);
    return glm::dot(velocityB - velocityA, c.contactNormal);
}

/**
 * @brief Converts the given impulse into real rigidbody velocity changes
 * along the contact normal, applying it instantly.
 *
 * Is negative for rbA because impulse is the value for B relative to A.
 * 
 * @param c 
 * @param impulse 
 */
void ContactSolver::ApplyNormalImpulse(const ContactConstraint& c, float impulse) {
    if (c.rbA) {
        c.rbA->velocity -= c.contactNormal * (impulse * c.rbA->invMass);
    }
    if (c.rbB) {
        c.rbB->velocity += c.contactNormal * (impulse * c.rbB->invMass);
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
        c.effectiveMass = ComputeEffectiveMass(c); // 1 / (invA + invB)
        
        // 1. compute bounce if applicable
        
        const float incomingVelocity = RelativeNormalVelocity(c); // negative = B moving towards A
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
        ApplyNormalImpulse(c, c.accumulatedImpulse);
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
            const float deltaImpulse = c.effectiveMass * (c.targetVelocity - RelativeNormalVelocity(c));
            
            const float prevImpulse = c.accumulatedImpulse;
            c.accumulatedImpulse = std::max(prevImpulse + deltaImpulse, 0.0f);
            
            ApplyNormalImpulse(c, c.accumulatedImpulse - prevImpulse);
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
        pairs[c.pairIndex].cache.impulses[c.pointIndex] = c.accumulatedImpulse;
    }
}
