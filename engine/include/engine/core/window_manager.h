#pragma once

#include <functional>
#include <string>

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
    ~WindowManager();

    bool Init(
        InputManager& inputManager,
        const WindowConfig& config,
        const std::function<void()>& configure = {}
    );
    bool ShouldClose() const;
    void ForceClose();
    void EndFrame();
    void Close();

    void GetFramebufferSize(int& width, int& height) const;
    void SetCursorCaptured(bool captured);
private:
    static void FrameBufferSizeCallback(GLFWwindow* window, int width, int height);
    static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void ScrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void CursorPositionCallback(GLFWwindow* window, double xPosition, double yPosition);

    GLFWwindow* handle = nullptr;
    InputManager* inputManager = nullptr;
    bool forceClose = false;
};

} // namespace falling
