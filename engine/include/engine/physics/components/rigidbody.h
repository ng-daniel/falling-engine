#pragma once

#include "engine/ecs/components/component.h"
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

struct Rigidbody : public Component {
public:
    std::string GetType() const override { return "Rigidbody"; }

    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    // used to detect changes in scene transforms for SyncFromTransforms
    glm::vec3 prevLocalPosition = glm::vec3(0.0f);
    glm::quat prevLocalRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    float mass = 1.0f;
    float invMass = 1.0f / mass;

    glm::vec3 velocity = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 forceAccumulation = glm::vec3(0.0f, 0.0f, 0.0f);
    bool hasGravity = true;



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
     * @brief Computes and applies the net velocity change based on the accumulated forces
     * over the course of the physics timestep.
     */
    static void ResolveForces(Rigidbody& body, float dt);

    static void SetMass(Rigidbody& body, float mass) {
        body.mass = mass;
        body.invMass = 1.0f / mass;
    }
};
