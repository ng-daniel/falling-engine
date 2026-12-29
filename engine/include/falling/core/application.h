#pragma once

#include <filesystem>
#include <optional>
#include "falling/input/input_manager.h"
#include "falling/renderer/renderer.h"
#include "falling/core/window_manager.h"
#include "falling/assets/asset_manager.h"
#include "falling/entities/entity_manager.h"
#include "falling/scripting/script_manager.h"
#include "falling/physics/physics_manager.h"
#include "falling/debug/profiler.h"

namespace falling {

/**
 * @brief Initialization settings, used in initializatio only
 * values are transferred by value to the respective subsystems
 */
struct ApplicationConfig {
    WindowConfig window = {};
    RendererConfig renderer = {};
    PhysicsConfig physics = {};
    ProfilerConfig profiler = {};
};

/**
 * @brief Main application class that manages the game loop and overall application state.
 */
class Application {
public:
    explicit Application(std::filesystem::path assetRoot, const ApplicationConfig& config = {});
    ~Application();

    void Run();

    AssetManager& GetAssetManager() { return assetManager; }
    EntityManager& GetEntityManager() { return entityManager; }
    ScriptManager& GetScriptManager() { return scriptManager; }
    PhysicsManager& GetPhysicsManager() { return physicsManager; }
    Renderer& GetRenderer() { return renderer; }
    InputManager& GetInputManager() { return inputManager; }
    WindowManager& GetWindow() { return window; }
private:
    std::optional<FrameCameraData> GetMainCameraFrame();

    InputManager inputManager;
    WindowManager window;
    AssetManager assetManager;
    EntityManager entityManager;
    PhysicsManager physicsManager;
    ScriptManager scriptManager;
    Renderer renderer;

    bool warnedNoCamera = false;
};

} // namespace falling
