#pragma once

#include "engine/core/window_manager.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/input/input_manager.h"
#include "engine/scripting/components/script_data.h"
#include "engine/scripting/script_manager.h"
#include "engine/utils/time.h"

#include <algorithm>
#include <string>

#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>

/**
 * Flies its entity around: WASD to move, Q/E for up and down, mouse or arrow keys to look.
 * Escape releases the cursor and clicking the window captures it again.
 */
struct FlyCamera : falling::ScriptData {
    float moveSpeed = 3.0f;
    float keyTurnSpeed = 90.0f; // degrees per second
    float mouseSensitivity = 0.1f; // degrees per pixel

    float yawDegrees = 0.0f; // 0 looks down -Z, positive turns left
    float pitchDegrees = 0.0f;
    bool cursorCaptured = false;
    bool firstUpdate = true;

    std::string GetType() const override { return "FlyCamera"; }

    static void OnUpdate(falling::ScriptContext& context, falling::Entity entity, FlyCamera& fly) {
        using falling::KeyCode;
        const falling::InputManager& input = context.input;
        const float dt = std::min(falling::Time::GetDeltaTime(), 0.1f);

        // returns 1, 0 or -1 depending on which of the two keys are held
        const auto axis = [&input](KeyCode positive, KeyCode negative) {
            return static_cast<float>(input.IsKeyDown(positive)) - static_cast<float>(input.IsKeyDown(negative));
        };

        fly.yawDegrees += axis(KeyCode::ArrowLeft, KeyCode::ArrowRight) * fly.keyTurnSpeed * dt;
        fly.pitchDegrees += axis(KeyCode::ArrowUp, KeyCode::ArrowDown) * fly.keyTurnSpeed * dt;

        // skip the mouse movement on the frame the cursor is captured, since it can jump
        if (fly.cursorCaptured && input.IsKeyPressed(KeyCode::Escape)) {
            fly.cursorCaptured = false;
            context.window.SetCursorCaptured(false);
        } else if (!fly.cursorCaptured && (fly.firstUpdate || input.IsKeyPressed(KeyCode::MouseLMB))) {
            fly.cursorCaptured = true;
            context.window.SetCursorCaptured(true);
        } else if (fly.cursorCaptured) {
            fly.yawDegrees -= input.GetCursorDelta().x * fly.mouseSensitivity;
            fly.pitchDegrees -= input.GetCursorDelta().y * fly.mouseSensitivity;
        }
        fly.firstUpdate = false;
        fly.pitchDegrees = std::clamp(fly.pitchDegrees, -89.0f, 89.0f);

        const glm::quat yaw = glm::angleAxis(glm::radians(fly.yawDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::quat pitch = glm::angleAxis(glm::radians(fly.pitchDegrees), glm::vec3(1.0f, 0.0f, 0.0f));

        // move relative to the yaw only, so looking down doesn't slow you down
        const glm::vec3 direction(
            axis(KeyCode::D, KeyCode::A),
            axis(KeyCode::Q, KeyCode::E),
            axis(KeyCode::S, KeyCode::W)
        );
        falling::Transform* transform = context.ecs.GetComponent<falling::Transform>(entity);
        falling::TFOps::ChangeLocalPosition(*transform, yaw * direction * fly.moveSpeed * dt);
        falling::TFOps::SetLocalRotation(*transform, yaw * pitch);
    }
};
