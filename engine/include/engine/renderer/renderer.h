#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/utils/uuid.h"
#include "engine/renderer/debug_camera.h"
#include "engine/renderer/renderer_structures.h"
#include "engine/renderer/graphics_device.h"
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "engine/assets/asset_manager.h"

namespace falling {

class WindowManager;
class InputManager;

struct RendererConfig {
    glm::vec3 clearColor = glm::vec3(0.0f);
};

class Renderer {
public:
    explicit Renderer(AssetManager& assetManager, const RendererConfig& config = {});
    ~Renderer();

    void ConfigureWindow();
    bool Init(WindowManager& window);
    void BeginFrame(const InputManager& inputManager);
    void SubmitMesh(UUID meshId, const glm::mat4& worldTransform);
    RenderStats Render();
    void EndFrame();

    /// SHADER STUFF
    /// --------------------

    /**
     * @brief Compiles a runtime shader program on the graphics device and caches it by UUID.
     * @return The program UUID.
     */
    UUID RegisterShaderProgram(const ShaderProgramData& shaderProgram);

private:
    // dependencies to external systems
    AssetManager& assetManagerRef;
    WindowManager* window = nullptr;
    RendererConfig config;
    DebugCamera debugCamera;

    // graphics device and caches
    std::unique_ptr<GraphicsDevice> device;
    std::vector<BatchedRenderSubmission> meshBatches;
    std::unordered_map<UUID, std::size_t> batchIndexByMeshId;

    RenderData frameData;
    
    std::unordered_map<UUID, MeshRenderData> meshCache;
    std::unordered_map<UUID, ShaderProgramData> shaderCache;
    std::unordered_map<UUID, TDEVICE_RID> textureCache;

    MeshRenderData* GetOrCreateMeshRenderData(UUID meshId);
    TDEVICE_RID GetOrCreateTexture(UUID textureId);
    bool BuildMaterialShaderData(
        UUID materialId,
        SPDEVICE_RID& shaderProgramId,
        GraphicsDeviceMaterialData& resolvedMaterial
    );
    void BuildDrawCommands();
};

} // namespace falling
