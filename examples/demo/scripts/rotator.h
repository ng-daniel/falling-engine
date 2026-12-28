#pragma once

#include <falling/falling.h>
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>

struct Rotator : falling::ScriptData {
    float speed;
    float hoverOscillationSpeed;
    float hoverOscillationAmplitude;
    float timer;
    glm::vec3 initialPosition = glm::vec3(0.0f);
    glm::vec3 rotationAxis = glm::vec3(0.0f);
    
    std::string GetType() const override { return "Rotator"; }

    static void RotateAmount(falling::EntityManager& entities, falling::Transform& transform, float amount, const glm::vec3& axis) {
        // use quaternion math to rotate the transform by the given amount around the specified axis
        glm::quat currentRotation = transform.GetLocalRotation();
        glm::quat deltaRotation = glm::angleAxis(glm::radians(amount), axis);
        glm::quat newRotation = deltaRotation * currentRotation;
        
        falling::TFOps::SetWorldRotation(
            entities,
            transform,
            newRotation
        );
    }
    
    static void OnCreate(falling::ScriptContext& context, falling::Entity entity, falling::ScriptData& scriptData) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.speed = 1.0f; // Default rotation speed
        rotator.hoverOscillationSpeed = 1.0f; // Default hover oscillation speed
        rotator.hoverOscillationAmplitude = 1.0f; // Default hover oscillation amplitude
        rotator.timer = 0.0f; // Initialize timer
        rotator.initialPosition = context.entities.GetComponent<falling::Transform>(entity)->GetLocalPosition();
        rotator.rotationAxis = glm::vec3(0.0f, 1.0f, 0.0f); // Default rotation axis
    }

    static void OnUpdate(falling::ScriptContext& context, falling::Entity entity, falling::ScriptData& scriptData) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        falling::Transform * transform = context.entities.GetComponent<falling::Transform>(entity);
        Rotator::RotateAmount(context.entities, *transform, rotator.speed * falling::Time::GetDeltaTime(), rotator.rotationAxis);
        float hoverOffset = std::sin(
            rotator.timer * rotator.hoverOscillationSpeed
        ) * rotator.hoverOscillationAmplitude;
        falling::TFOps::SetWorldPosition(
            context.entities,
            *transform,
            glm::vec3(
                rotator.initialPosition.x,
                rotator.initialPosition.y + hoverOffset,
                rotator.initialPosition.z
            )
        );
        rotator.timer += falling::Time::GetDeltaTime();
    }

    static void SetSpeed(falling::ScriptData& scriptData, float newSpeed) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.speed = newSpeed;
    }

    static void SetHoverOscillationSpeed(falling::ScriptData& scriptData, float newSpeed) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.hoverOscillationSpeed = newSpeed;
    }

    static void SetHoverOscillationAmplitude(falling::ScriptData& scriptData, float newAmplitude) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.hoverOscillationAmplitude = newAmplitude;
    }

    static void SetRotationAxis(falling::ScriptData& scriptData, const glm::vec3& newAxis) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.rotationAxis = newAxis;
    }

    static void SetInitialTimer(falling::ScriptData& scriptData, float initialTimer) {
        Rotator& rotator = static_cast<Rotator&>(scriptData);
        rotator.timer = initialTimer;
    }
};
