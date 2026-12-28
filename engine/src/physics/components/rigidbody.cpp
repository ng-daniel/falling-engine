#include "falling/physics/components/rigidbody.h"
#include <glm/vec3.hpp>
#include <glm/geometric.hpp>

namespace falling {

void Rigidbody::AddImpulse(Rigidbody &body, glm::vec3 impulse) {
    glm::vec3 dv = impulse / body.mass;
    body.velocity = body.velocity + dv;
}

void Rigidbody::AddImpulseAtPoint(Rigidbody &body, glm::vec3 impulse, glm::vec3 point) {
    body.velocity += impulse * body.invMass;
    body.angularVelocity += body.invInertiaWorld * glm::cross(point - body.position, impulse);
}

void Rigidbody::AddForce(Rigidbody &body, glm::vec3 force) {
    body.forceAccumulation = body.forceAccumulation + force;
}

void Rigidbody::AddTorque(Rigidbody &body, glm::vec3 torque) {
    body.torqueAccumulation += torque;
}

void Rigidbody::ResolveForces(Rigidbody &body, float dt) {
    glm::vec3 a = body.forceAccumulation / body.mass;
    glm::vec3 dv  = a * dt;
    body.velocity = body.velocity + dv;
    body.forceAccumulation = glm::vec3(0.0f, 0.0f, 0.0f);

    // gyroscopic effects are ignored
    body.angularVelocity += body.invInertiaWorld * body.torqueAccumulation * dt;
    body.torqueAccumulation = glm::vec3(0.0f);
}

/**
 * @brief Semi-implicit Euler: dq/dt = 0.5 * (0, w) * q, renormalized so the rotation
 * does not drift away from unit length.
 */
void Rigidbody::Integrate(Rigidbody &body, float dt) {
    body.position += body.velocity * dt;

    const glm::vec3& w = body.angularVelocity;
    const glm::quat spin(0.0f, w.x, w.y, w.z);
    body.rotation = glm::normalize(body.rotation + spin * body.rotation * (0.5f * dt));
}

void Rigidbody::UpdateInvInertiaWorld(Rigidbody &body) {
    glm::vec3 invInertiaLocal(0.0f);
    for (int i = 0; i < 3; ++i) {
        if (body.inertiaPerMass[i] > 0.0f) {
            invInertiaLocal[i] = body.invMass / body.inertiaPerMass[i];
        }
    }
    const glm::mat3 r = glm::mat3_cast(body.rotation);
    // r * diag(invInertiaLocal) scales each column of r
    glm::mat3 scaled = r;
    for (int i = 0; i < 3; ++i) {
        scaled[i] *= invInertiaLocal[i];
    }
    body.invInertiaWorld = scaled * glm::transpose(r);
}

} // namespace falling
