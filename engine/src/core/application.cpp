#include "engine/core/application.h"
#include "engine/core/window_manager.h"
#include "engine/debug/logger.h"
#include "engine/debug/profiler.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/renderer/components/mesh_renderer.h"
#include "engine/input/input_manager.h"
#include "engine/utils/time.h"

#include <stdexcept>

namespace falling {

Application::Application(std::filesystem::path assetRoot, const ApplicationConfig& config)
    : assetManager(assetRoot)
    , scriptSystem(ecsManager, assetManager, inputManager, window)
    , renderer(assetManager, config.renderer)
    , physicsManager(ecsManager, config.physics)
    {
    Profiler::SetFpsLogging(config.profiler.logFps);
    Profiler::SetReportLogging(config.profiler.logReport);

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
    Time::Reset();
    Profiler::Reset();

    while (!window.ShouldClose()) {
        Time::Update();
        Profiler::BeginFrame();

        {
            ProfileScope scope("CPU TIME");
        
            {
                ProfileScope scope("Input Update");
                inputManager.Update();
            }

            {
                ProfileScope scope("Physics Update");
                physicsManager.Update(Time::GetDeltaTime());
            }
                    
            {
                ProfileScope scope("Script Update");
                scriptSystem.UpdateAllScripts();
            }

            {
                ProfileScope scope("World Transform Sync");
                TFOps::UpdateWorldMatrices(ecsManager);
            }

            renderer.BeginFrame(inputManager);
            {
                ProfileScope scope("Mesh Submission");            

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
                ProfileScope scope("Render (CPU side)");
                Profiler::AddRenderStats(renderer.Render());
            }

            renderer.EndFrame();
            ecsManager.FlushRemovals();
        }

        window.EndFrame();

        Profiler::EndFrame();
    }
}

} // namespace falling
