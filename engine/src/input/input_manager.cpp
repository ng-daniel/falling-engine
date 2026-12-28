#include "falling/input/input_manager.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace falling {

void InputManager::Update() {
    // reset press and release frame events
    for (KeyState& state : keyStates) {
        state.pressed = false;
        state.released = false;
    }

    // reset mouse scroll and move events
    keyStates[static_cast<std::size_t>(KeyCode::MouseScrollUp)].down = false;
    keyStates[static_cast<std::size_t>(KeyCode::MouseScrollDown)].down = false;
    keyStates[static_cast<std::size_t>(KeyCode::MouseMove)].down = false;
    cursorDelta = glm::vec2(0.0f);

    glfwPollEvents();
}

/**
 * @brief Check if the specified key was pressed in the current frame
 * 
 * @param key 
 * @return true 
 * @return false 
 */
bool InputManager::IsKeyPressed(KeyCode key) const {
    return IsValidKey(key) && keyStates[static_cast<std::size_t>(key)].pressed;
}

/**
 * @brief Check if the specified key is currently being held down,
 * regardless of whether it was pressed in the current frame
 * 
 * @param key 
 * @return true 
 * @return false 
 */
bool InputManager::IsKeyDown(KeyCode key) const {
    return IsValidKey(key) && keyStates[static_cast<std::size_t>(key)].down;
}

/**
 * @brief Check if the specified key was released in the current frame
 * 
 * @param key 
 * @return true 
 * @return false 
 */
bool InputManager::IsKeyReleased(KeyCode key) const {
    return IsValidKey(key) && keyStates[static_cast<std::size_t>(key)].released;
}

glm::vec2 InputManager::GetCursorPosition() const {
    return cursorPosition;
}

/**
 * @brief Get the cursor movement accumulated during the current frame
 * 
 * @return glm::vec2 
 */
glm::vec2 InputManager::GetCursorDelta() const {
    return cursorDelta;
}

void InputManager::HandleKey(int key, int action) {
    SetKeyState(GLFWToKeyCode(key), action);
}

void InputManager::HandleMouseButton(int button, int action) {
    SetKeyState(GLFWToMouseCode(button), action);
}

void InputManager::HandleScroll(double yOffset) {
    if (yOffset > 0.0) {
        SetKeyState(KeyCode::MouseScrollUp);
    } else if (yOffset < 0.0) {
        SetKeyState(KeyCode::MouseScrollDown);
    }
}

void InputManager::HandleCursorPosition(double xPosition, double yPosition) {
    const glm::vec2 position(static_cast<float>(xPosition), static_cast<float>(yPosition));
    // the first sample has no previous position to diff against
    if (hasCursorSample) {
        cursorDelta.x += position.x - cursorPosition.x;
        cursorDelta.y += position.y - cursorPosition.y;
    }
    cursorPosition = position;
    hasCursorSample = true;
    SetKeyState(KeyCode::MouseMove);
}

/**
 * @brief Translation bit to map GLFW key codes to public KeyCode enums
 * 
 * @param key 
 * @return KeyCode 
 */
KeyCode InputManager::GLFWToKeyCode(int key) {
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) {
        return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + key - GLFW_KEY_A);
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) {
        return static_cast<KeyCode>(static_cast<int>(KeyCode::Num0) + key - GLFW_KEY_0);
    }

    switch (key) {
        case GLFW_KEY_ESCAPE: return KeyCode::Escape;
        case GLFW_KEY_ENTER: return KeyCode::Enter;
        case GLFW_KEY_TAB: return KeyCode::Tab;
        case GLFW_KEY_BACKSPACE: return KeyCode::Backspace;
        case GLFW_KEY_INSERT: return KeyCode::Insert;
        case GLFW_KEY_DELETE: return KeyCode::Delete;
        case GLFW_KEY_RIGHT: return KeyCode::ArrowRight;
        case GLFW_KEY_LEFT: return KeyCode::ArrowLeft;
        case GLFW_KEY_DOWN: return KeyCode::ArrowDown;
        case GLFW_KEY_UP: return KeyCode::ArrowUp;
        case GLFW_KEY_F1: return KeyCode::F1;
        case GLFW_KEY_F2: return KeyCode::F2;
        case GLFW_KEY_F3: return KeyCode::F3;
        case GLFW_KEY_F4: return KeyCode::F4;
        case GLFW_KEY_F5: return KeyCode::F5;
        case GLFW_KEY_F6: return KeyCode::F6;
        case GLFW_KEY_F7: return KeyCode::F7;
        case GLFW_KEY_F8: return KeyCode::F8;
        case GLFW_KEY_F9: return KeyCode::F9;
        case GLFW_KEY_F10: return KeyCode::F10;
        case GLFW_KEY_F11: return KeyCode::F11;
        case GLFW_KEY_F12: return KeyCode::F12;
        default: return KeyCode::Unknown;
    }
}

/**
 * @brief Map GLFW mouse button codes to public KeyCode enums
 * 
 * @param button 
 * @return KeyCode 
 */
KeyCode InputManager::GLFWToMouseCode(int button) {
    switch (button) {
        case GLFW_MOUSE_BUTTON_LEFT: return KeyCode::MouseLMB;
        case GLFW_MOUSE_BUTTON_RIGHT: return KeyCode::MouseRMB;
        default: return KeyCode::Unknown;
    }
}

bool InputManager::IsValidKey(KeyCode key) {
    return key > KeyCode::Unknown && key < KeyCode::Count;
}

/**
 * @brief Map GLFW key actions to internal keystates
 * 
 * @param key 
 * @param action 
 */
void InputManager::SetKeyState(KeyCode key, int action) {
    if (!IsValidKey(key)) {
        return;
    }

    KeyState& state = keyStates[static_cast<std::size_t>(key)];
    if (action == GLFW_PRESS) {
        if (!state.down) {
            state.pressed = true;
        }
        state.down = true;
    } else if (action == GLFW_RELEASE) {
        if (state.down) {
            state.released = true;
        }
        state.down = false;
    } else if (action == GLFW_REPEAT) {
        state.down = true;
    }
}

void InputManager::SetKeyState(KeyCode key) {
    if (!IsValidKey(key)) {
        return;
    }

    KeyState& state = keyStates[static_cast<std::size_t>(key)];
    state.pressed = true;
    state.down = true;
}

} // namespace falling
