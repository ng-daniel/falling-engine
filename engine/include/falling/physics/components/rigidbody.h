#pragma once

#include "falling/entities/components/component.h"
#include <glm/vec3.hpp>
#include <glm/mat3x3.hpp>
#include <glm/gtc/quaternion.hpp>

namespace falling {

struct Rigidbody : public Component {
public:
    std::string GetType() const override { return "Rigidbody"; }

    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 scale = glm::vec3(1.0f); // mirrors the transform's world scale, set by the physics manager

    // used to detect changes in scene transforms for SyncFromTransforms
    glm::vec3 prevLocalPosition = glm::vec3(0.0f);
    glm::quat prevLocalRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 prevLocalScale = glm::vec3(1.0f);

    float mass = 1.0f;
    float invMass = 1.0f / mass;

    glm::vec3 velocity = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 forceAccumulation = glm::vec3(0.0f, 0.0f, 0.0f);
    bool hasGravity = true;

    glm::vec3 angularVelocity = glm::vec3(0.0f);    // world space, radians per second
    glm::vec3 torqueAccumulation = glm::vec3(0.0f);

    // principal moments of inertia divided by mass, in local space
    // derived from colliders added in the physics manager, otherwise default: unit sphere, 2/5 r^2 
    glm::vec3 inertiaPerMass = glm::vec3(0.4f);
    // R * diag(1 / (mass * inertiaPerMass)) * R^T, kept current by UpdateInvInertiaWorld
    glm::mat3 invInertiaWorld = glm::mat3(1.0f / 0.4f);

    /**
     * @brief Adds to the accumulated force over the course of a physics tick,
     * total accumulated force is evaluated all at once at the end of each tick.
     */
    static void AddForce(Rigidbody& body, glm::vec3 force);

    /**
     * @brief Immediately applies the change in velocity caused by the
     * provided impulse.
     */
    static void AddImpulse(Rigidbody& body, glm::vec3 impulse);

    /**
     * @brief Adds to the accumulated torque (world space), evaluated with the forces.
     */
    static void AddTorque(Rigidbody& body, glm::vec3 torque);

    /**
     * @brief Immediately applies an impulse at a world-space point, changing both the
     * velocity and, if the point is off the center of mass, the angular velocity.
     */
    static void AddImpulseAtPoint(Rigidbody& body, glm::vec3 impulse, glm::vec3 point);

    /**
     * @brief Computes and applies the net velocity and angular velocity change from the
     * accumulated forces and torques over the course of the physics timestep.
     */
    static void ResolveForces(Rigidbody& body, float dt);

    /**
     * @brief Moves and rotates the body by its velocity and angular velocity over dt.
     */
    static void Integrate(Rigidbody& body, float dt);

    /**
     * @brief Recomputes invInertiaWorld from the current rotation, mass and inertia.
     */
    static void UpdateInvInertiaWorld(Rigidbody& body);

    static void SetMass(Rigidbody& body, float mass) {
        body.mass = mass;
        body.invMass = 1.0f / mass;
        UpdateInvInertiaWorld(body);
    }

    /**
     * @brief Sets the moments of inertia per unit of mass, along the local principal axes.
     * A moment of 0 locks rotation about that axis.
     */
    static void SetInertiaPerMass(Rigidbody& body, glm::vec3 inertiaPerMass) {
        body.inertiaPerMass = inertiaPerMass;
        UpdateInvInertiaWorld(body);
    }
};

} // namespace falling
