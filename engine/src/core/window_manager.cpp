#include "falling/core/window_manager.h"

#include "falling/input/input_manager.h"

#define GLFW_INCLUDE_NONE
#include <glad/glad.h>
#include <GLFW/glfw3.h>

namespace falling {

WindowManager::~WindowManager() {
    if (handle) {
        glfwDestroyWindow(handle);
        glfwTerminate();
    }
}

/**
 * @brief Initialize window
 * 
 * @param inputManager Input manager that receives window input events
 * @param config Title, size and vsync of the window
 * @param configure Function ref supplied by renderer/graphics device
 * for API specific GLFW configuration to run before window creation
 * @return true 
 * @return false 
 */
bool WindowManager::Init(
    InputManager& inputManager,
    const WindowConfig& config,
    const std::function<void()>& configure
) {
    if (!glfwInit()) {
        // Initialization failed
        handle = nullptr;
        return false;
    }
    if (configure) {
        configure();
    }
    handle = glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
    if (!handle) {
        // Window or OpenGL context creation failed
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(handle);
    SetVsync(config.vsync);

    // set callbacks
    this->inputManager = &inputManager;
    glfwSetWindowUserPointer(handle, this);
    glfwSetFramebufferSizeCallback(handle, FrameBufferSizeCallback);
    glfwSetKeyCallback(handle, KeyCallback);
    glfwSetMouseButtonCallback(handle, MouseButtonCallback);
    glfwSetScrollCallback(handle, ScrollCallback);
    glfwSetCursorPosCallback(handle, CursorPositionCallback);
    
    return true;
}

bool WindowManager::ShouldClose() const {
    return !handle || glfwWindowShouldClose(handle);
}

void WindowManager::RequestClose() {
    if (handle) {
        glfwSetWindowShouldClose(handle, GLFW_TRUE);
    }
}

void WindowManager::SetTitle(const std::string& title) {
    if (handle) {
        glfwSetWindowTitle(handle, title.c_str());
    }
}

void WindowManager::SetSize(int width, int height) {
    if (handle) {
        glfwSetWindowSize(handle, width, height);
    }
}

void WindowManager::SetVsync(bool enabled) {
    if (handle) {
        glfwSwapInterval(enabled ? 1 : 0);
    }
}

void WindowManager::EndFrame() {
    if (handle) {
        glfwSwapBuffers(handle);
    }
}

glm::ivec2 WindowManager::GetFramebufferSize() const {
    glm::ivec2 size(0);
    if (handle) {
        glfwGetFramebufferSize(handle, &size.x, &size.y);
    }
    return size;
}

float WindowManager::GetAspectRatio() const {
    const glm::ivec2 size = GetFramebufferSize();
    return size.x > 0 && size.y > 0 ? static_cast<float>(size.x) / static_cast<float>(size.y) : 1.0f;
}

/**
 * @brief Hide and lock the cursor to the window for unbounded mouse movement
 * 
 * @param captured 
 */
void WindowManager::SetCursorCaptured(bool captured) {
    if (!handle) {
        return;
    }
    glfwSetInputMode(handle, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported()) {
        glfwSetInputMode(handle, GLFW_RAW_MOUSE_MOTION, captured ? GLFW_TRUE : GLFW_FALSE);
    }
}

void WindowManager::FrameBufferSizeCallback(GLFWwindow*, int width, int height) {
    glViewport(0, 0, width, height);
}

void WindowManager::KeyCallback(GLFWwindow* window, int key, int, int action, int) {
    WindowManager* windowManager = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (windowManager && windowManager->inputManager) {
        windowManager->inputManager->HandleKey(key, action);
    }
}

void WindowManager::MouseButtonCallback(GLFWwindow* window, int button, int action, int) {
    WindowManager* windowManager = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (windowManager && windowManager->inputManager) {
        windowManager->inputManager->HandleMouseButton(button, action);
    }
}

void WindowManager::ScrollCallback(GLFWwindow* window, double, double yOffset) {
    WindowManager* windowManager = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (windowManager && windowManager->inputManager) {
        windowManager->inputManager->HandleScroll(yOffset);
    }
}

void WindowManager::CursorPositionCallback(GLFWwindow* window, double xPosition, double yPosition) {
    WindowManager* windowManager = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (windowManager && windowManager->inputManager) {
        windowManager->inputManager->HandleCursorPosition(xPosition, yPosition);
    }
}

} // namespace falling
