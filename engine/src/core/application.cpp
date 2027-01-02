#include "falling/core/application.h"
#include "falling/core/window_manager.h"
#include "falling/debug/logger.h"
#include "falling/debug/profiler.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/tfops.h"
#include "falling/renderer/components/camera.h"
#include "falling/renderer/components/mesh_renderer.h"
#include "falling/input/input_manager.h"
#include "falling/utils/time.h"

#include <stdexcept>

namespace falling {

Application::Application(std::filesystem::path assetRoot, const ApplicationConfig& config)
    : assetManager(assetRoot)
    , physicsManager(entityManager, config.physics)
    , scriptManager(entityManager, assetManager, inputManager, window, physicsManager)
    , renderer(assetManager, config.renderer)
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
    const Entity cameraEntity = entityManager.GetMainCamera();
    const Camera * camera = entityManager.GetComponent<Camera>(cameraEntity);
    if (!camera) {
        return std::nullopt;
    }
    const Transform * transform = entityManager.GetComponent<Transform>(cameraEntity);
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
                ProfileScope scope("Collision Dispatch");
                scriptManager.DispatchCollisions(physicsManager.GetCollisionEvents());
            }
                    
            {
                ProfileScope scope("Script Update");
                scriptManager.UpdateAllScripts();
            }

            {
                ProfileScope scope("World Transform Sync");
                TFOps::UpdateWorldMatrices(entityManager);
            }

            const std::optional<FrameCameraData> cameraFrame = GetMainCameraFrame();
            FrameCameraData frameCameraData = cameraFrame.value_or(FrameCameraData{});
            renderer.BeginFrame(frameCameraData, window.GetFramebufferSize());

            if (cameraFrame) {
                warnedNoCamera = false;
                
                ProfileScope scope("Mesh Submission");            
                EntityComponentView<MeshRenderer> meshRenderers = entityManager.GetEntityComponentView<MeshRenderer>();
                for (auto [entity, meshRenderer] : meshRenderers) {
                    Transform * tf = entityManager.GetComponent<Transform>(entity); 
                    renderer.SubmitMesh(
                        meshRenderer.meshId,
                        tf->GetCachedWorldMatrix()
                    );
                }
            }
            else if (!warnedNoCamera) {
                warnedNoCamera = true;
                Logger::Warning("Application", "Missing Main Camera!");
            }
            
            
            {
                ProfileScope scope("Render (CPU side)");
                Profiler::AddRenderStats(renderer.Render());
            }

            renderer.EndFrame();
            entityManager.FlushRemovals();
        }

        window.EndFrame();

        Profiler::EndFrame();
    }
}

} // namespace falling
