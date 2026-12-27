#include "engine/core/application.h"
#include "engine/core/window_manager.h"
#include "engine/debug/logger.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/renderer/components/mesh_renderer.h"
#include "engine/input/input_manager.h"
#include "engine/utils/time.h"

#include <stdexcept>

namespace falling {

Application::Application(std::filesystem::path assetRoot, const ApplicationConfig& config)
    : assetManager(assetRoot)
    , scriptSystem(ecsManager, assetManager)
    , renderer(assetManager, config.renderer)
    , physicsManager(ecsManager, profiler, config.physics)
    , logFps(config.logFps)
    , logProfiler(config.logProfiler)
    {
    // 1. assetManager and ECS are initialized first

    // 2. initialize the window and apply target graphics configuration
    if (!window.Init(inputManager, config.window, [this]() { renderer.ConfigureWindow(); })) {
        throw std::runtime_error("Failed to initialize the application window");
    }

    // 3. initialize the renderer after its graphics context exists
    if (!renderer.Init(window)) {
        throw std::runtime_error("Failed to initialize the renderer");
    }

    Logger::Info("Application", "Application initialized.");
}

Application::~Application() = default;

void Application::Run() {
    Time::SetFpsTrackingInterval(1.0f);
    Time::ToggleFPSTracking(true);
    Time::ToggleFPSLogging(logFps);
    Time::Reset();
    unsigned int framesSinceLog = 0;

    while (!window.ShouldClose()) {
        Time::Update();
        profiler.BeginFrame();

        {
            ProfileScope scope(profiler, "CPU TIME");
        
            {
                ProfileScope scope(profiler, "Input Update");
                inputManager.Update();
            }

            {
                ProfileScope scope(profiler, "Physics Update");
                physicsManager.Update(Time::GetDeltaTime());
            }
                    
            {
                ProfileScope scope(profiler, "Script Update");
                scriptSystem.UpdateAllScripts();
            }

            {
                ProfileScope scope(profiler, "World Transform Sync");
                TFOps::UpdateWorldMatrices(ecsManager);
            }

            renderer.BeginFrame(inputManager);
            {
                ProfileScope scope(profiler, "Mesh Submission");            

                EntityComponentView<MeshRenderer> meshRenderers = ecsManager.GetEntityComponentView<MeshRenderer>();
                for (auto [entityRuntimeId, meshRenderer] : meshRenderers) {
                    Transform * tf = ecsManager.GetComponent<Transform>(entityRuntimeId); 
                    renderer.SubmitMesh(
                        meshRenderer.meshId,
                        tf->GetCachedWorldMatrix()
                    );
                }
            }
            
            {
                ProfileScope scope(profiler, "Render (CPU side)");
                profiler.AddRenderStats(renderer.Render());
            }

            renderer.EndFrame();
            ecsManager.FlushRemovals();
        }

        window.EndFrame();

        profiler.EndFrame();
        if (logProfiler && framesSinceLog >= 60) {
            profiler.LogLastFrame();
            framesSinceLog = 0;
        }
        framesSinceLog++;
    }
}

} // namespace falling
