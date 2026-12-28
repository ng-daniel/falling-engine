#include "falling/physics/contact_solver.h"
#include "falling/physics/components/rigidbody.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace falling {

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
/**
 * @brief Picks the first tangent from two normal components that are not both small,
 * so it never normalizes a near-zero vector, then completes the basis with a cross product.
 */
void ContactSolver::ComputeTangents(const glm::vec3& normal, glm::vec3& tangent1, glm::vec3& tangent2) {
    // 0.57735 = 1 / sqrt(3): some component of a unit vector is at least this large
    if (std::abs(normal.x) >= 0.57735f) {
        tangent1 = glm::normalize(glm::vec3(normal.y, -normal.x, 0.0f));
    }
    else {
        tangent1 = glm::normalize(glm::vec3(0.0f, normal.z, -normal.y));
    }
    tangent2 = glm::cross(normal, tangent1);
}

namespace {
    /**
     * @brief Fills the axis' spin changes per unit impulse and its effective mass.
     * The constraint's rA and rB must be set.
     */
    void PrepareAxis(const ContactConstraint& c, ContactAxis& axis) {
        axis.angularA = c.rbA ? c.rbA->invInertiaWorld * glm::cross(c.rA, axis.direction) : glm::vec3(0.0f);
        axis.angularB = c.rbB ? c.rbB->invInertiaWorld * glm::cross(c.rB, axis.direction) : glm::vec3(0.0f);
        axis.effectiveMass = ContactSolver::ComputeEffectiveMass(c, axis); // 1 / (invA + invB + angular terms)
    }
}

void ContactSolver::PreStep(std::span<ContactConstraint> constraints, const ContactSolverSettings& settings, float dt) {
    for (ContactConstraint& c : constraints) {
        // lever arms from each center of mass (the entity origin) to the contact point
        c.rA = c.rbA ? c.contactPoint - c.rbA->position : glm::vec3(0.0f);
        c.rB = c.rbB ? c.contactPoint - c.rbB->position : glm::vec3(0.0f);

        ComputeTangents(c.normal.direction, c.tangent1.direction, c.tangent2.direction);
        PrepareAxis(c, c.normal);
        PrepareAxis(c, c.tangent1);
        PrepareAxis(c, c.tangent2);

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
 * @brief Each pass, for each constraint: friction along both tangents, then the normal, whose
 * change in impulse is effectiveMass * (targetV - currentV).
 * 
 * Clamps the normal's accumulated impulse to be >= 0, since PGS should only introduce
 * repelling forces, and the friction impulse to at most friction * that normal impulse.
 *
 * @param constraints
 * @param iterations
 * @param friction friction coefficient
 */
void ContactSolver::Solve(std::span<ContactConstraint> constraints, int iterations, float friction) {
    for (int iteration = 0; iteration < iterations; ++iteration) {
        for (ContactConstraint& c : constraints) {
            // 1. friction: the impulse that would stop the contact point sliding, with the
            // accumulated friction (both tangents together) clamped to a circle of radius
            // friction * normal impulse. inside it the contact grips, on it the contact slides

            const glm::vec2 prevFriction(c.tangent1.accumulatedImpulse, c.tangent2.accumulatedImpulse);
            glm::vec2 newFriction = prevFriction + glm::vec2(
                -c.tangent1.effectiveMass * RelativeVelocity(c, c.tangent1),
                -c.tangent2.effectiveMass * RelativeVelocity(c, c.tangent2));

            const float maxFriction = friction * c.normal.accumulatedImpulse;
            const float length2 = glm::dot(newFriction, newFriction);
            if (length2 > maxFriction * maxFriction) {
                newFriction *= maxFriction / std::sqrt(length2);
            }

            c.tangent1.accumulatedImpulse = newFriction.x;
            c.tangent2.accumulatedImpulse = newFriction.y;
            ApplyImpulse(c, c.tangent1, newFriction.x - prevFriction.x);
            ApplyImpulse(c, c.tangent2, newFriction.y - prevFriction.y);

            // 2. normal, last since not sinking matters more than not sliding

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

} // namespace falling
