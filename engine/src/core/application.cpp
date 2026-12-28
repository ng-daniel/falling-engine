#include "falling/core/application.h"
#include "falling/core/window_manager.h"
#include "falling/debug/logger.h"
#include "falling/debug/profiler.h"
#include "falling/ecs/components/transform.h"
#include "falling/ecs/tfops.h"
#include "falling/renderer/components/camera.h"
#include "falling/renderer/components/mesh_renderer.h"
#include "falling/input/input_manager.h"
#include "physics/physics_manager.h"
#include "falling/utils/time.h"

#include <stdexcept>

namespace falling {

Application::Application(std::filesystem::path assetRoot, const ApplicationConfig& config)
    : assetManager(assetRoot)
    , scriptSystem(ecsManager, assetManager, inputManager, window)
    , renderer(assetManager, config.renderer)
    , physicsManager(std::make_unique<PhysicsManager>(ecsManager, config.physics))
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
    const Entity cameraEntity = ecsManager.GetMainCamera();
    const Camera * camera = ecsManager.GetComponent<Camera>(cameraEntity);
    if (!camera) {
        return std::nullopt;
    }
    const Transform * transform = ecsManager.GetComponent<Transform>(cameraEntity);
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
                physicsManager->Update(Time::GetDeltaTime());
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
                    for (auto [entity, meshRenderer] : meshRenderers) {
                        Transform * tf = ecsManager.GetComponent<Transform>(entity); 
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
