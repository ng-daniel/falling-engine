#include "engine/core/application.h"
#include "engine/core/window_manager.h"
#include "engine/debug/logger.h"
#include "engine/debug/profiler.h"
#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/renderer/components/camera.h"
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
    if (!renderer.Init()) {
        throw std::runtime_error("Failed to initialize the renderer");
    }

    Logger::Info("Application", "Application initialized.");
}

Application::~Application() = default;

std::optional<FrameCameraData> Application::GetMainCameraFrame() {
    const UUID cameraId = ecsManager.GetMainCamera();
    const Camera * camera = ecsManager.GetComponent<Camera>(cameraId);
    if (!camera) {
        return std::nullopt;
    }
    const Transform * transform = ecsManager.GetComponent<Transform>(cameraId);
    return FrameCameraData{
        Camera::GetView(*transform), 
        camera->GetProjection(
            window.GetAspectRatio()
        )
    };
}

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

            const std::optional<FrameCameraData> cameraFrame = GetMainCameraFrame();
            FrameCameraData frameCameraData = cameraFrame.value_or(FrameCameraData{});
            renderer.BeginFrame(frameCameraData);
            {
                ProfileScope scope("Mesh Submission");            
                if (cameraFrame) {
                    EntityComponentView<MeshRenderer> meshRenderers = ecsManager.GetEntityComponentView<MeshRenderer>();
                    for (auto [entityRuntimeId, meshRenderer] : meshRenderers) {
                        Transform * tf = ecsManager.GetComponent<Transform>(entityRuntimeId); 
                        renderer.SubmitMesh(
                            meshRenderer.meshId,
                            tf->GetCachedWorldMatrix()
                        );
                    }
                }
                else {
                    Logger::Warning("Application", "Missing Main Camera!");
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
