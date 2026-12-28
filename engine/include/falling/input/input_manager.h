#pragma once

#include <array>
#include <cstddef>

#include "falling/input/input_structures.h"
#include <glm/vec2.hpp>

namespace falling {

class InputManager {
public:
    InputManager() = default;
    ~InputManager() = default;

    void Update();
    bool IsKeyPressed(KeyCode key) const;
    bool IsKeyDown(KeyCode key) const;
    bool IsKeyReleased(KeyCode key) const;
    glm::vec2 GetCursorPosition() const;
    glm::vec2 GetCursorDelta() const;

    void HandleKey(int key, int action);
    void HandleMouseButton(int button, int action);
    void HandleScroll(double yOffset);
    void HandleCursorPosition(double xPosition, double yPosition);

private:
    struct KeyState {
        bool pressed = false;
        bool down = false;
        bool released = false;
    };

    static KeyCode GLFWToKeyCode(int key);
    static KeyCode GLFWToMouseCode(int button);
    static bool IsValidKey(KeyCode key);

    void SetKeyState(KeyCode key, int action);
    void SetKeyState(KeyCode key);

    std::array<KeyState, static_cast<std::size_t>(KeyCode::Count)> keyStates{};

    glm::vec2 cursorPosition = glm::vec2(0.0f);
    glm::vec2 cursorDelta = glm::vec2(0.0f);
    bool hasCursorSample = false;
};

} // namespace falling
