#include "engine/core/window_manager.h"

#include "engine/input/input_manager.h"

#define GLFW_INCLUDE_NONE
#include <glad/glad.h>
#include <GLFW/glfw3.h>

namespace falling {

WindowManager::~WindowManager() {
    Close();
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
    
    if (config.vsync)
        glfwSwapInterval(1);
    else
        glfwSwapInterval(0);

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

void WindowManager::Close() {
    if (handle) {
        glfwDestroyWindow(handle);
        glfwTerminate();
        handle = nullptr;
    }
    inputManager = nullptr;
}

bool WindowManager::ShouldClose() const {
    return forceClose || (handle ? glfwWindowShouldClose(handle) : true);
}

void WindowManager::ForceClose() {
    forceClose = true;
}

void WindowManager::EndFrame() {
    if (handle) {
        glfwSwapBuffers(handle);
    }
}

void WindowManager::GetFramebufferSize(int& width, int& height) const {
    if (!handle) {
        width = 0;
        height = 0;
        return;
    }
    glfwGetFramebufferSize(handle, &width, &height);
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
