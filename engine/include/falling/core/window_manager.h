#pragma once

#include <functional>
#include <string>

#include <glm/vec2.hpp>

struct GLFWwindow;

namespace falling {

class InputManager;

struct WindowConfig {
    std::string title = "Falling Engine";
    int width = 800;
    int height = 600;
    bool vsync = false;
};

class WindowManager {
public:
    WindowManager() = default;
    ~WindowManager();
    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;

    /**
     * @brief Only closes after current frame finishes
     */
    void RequestClose();
    bool ShouldClose() const;
    void SetTitle(const std::string& title);
    void SetSize(int width, int height);
    void SetVsync(bool enabled);
    void SetCursorCaptured(bool captured);
    glm::ivec2 GetFramebufferSize() const;
    float GetAspectRatio() const;

    /**
     * @brief used by engine only, not for use in application code
     */
    bool Init(
        InputManager& inputManager,
        const WindowConfig& config,
        const std::function<void()>& configure = {}
    );
    
    /**
     * @brief you probably shouldnt call this either
     * 
     */
    void EndFrame();

private:
    static void FrameBufferSizeCallback(GLFWwindow* window, int width, int height);
    static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void ScrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void CursorPositionCallback(GLFWwindow* window, double xPosition, double yPosition);

    GLFWwindow* handle = nullptr;
    InputManager* inputManager = nullptr;
};

} // namespace falling
