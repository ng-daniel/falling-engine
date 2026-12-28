#pragma once

#include "falling/assets/asset_data.h"
#include "falling/renderer/renderer_structures.h"
#include "falling/renderer/render_stats.h"
#include <glm/vec2.hpp>

namespace falling {


class GraphicsDevice {
public:
    virtual ~GraphicsDevice() = default;

    virtual void ConfigureWindow() = 0;
    virtual bool Init() = 0;
    virtual void Close() = 0;

    virtual void BeginFrame(const glm::vec3& clearColor, glm::ivec2 framebufferSize) = 0;
    virtual RenderStats Render(const RenderData& renderData) = 0;
    virtual void EndFrame() = 0;

    virtual void InitializeGPUBuffersForMesh(MeshRenderData& renderData, const MeshAsset * meshAsset) = 0;
    
    virtual SPDEVICE_RID CreateShaderProgram(
        const std::string& vertexSource,
        const std::string& fragmentSource
    ) = 0;
    virtual void DestroyShaderProgram(SPDEVICE_RID programId) = 0;

    virtual TDEVICE_RID CreateTexture(
        const TextureAsset& texture,
        const ImageAsset& image
    ) = 0;
    virtual void DestroyTexture(TDEVICE_RID textureId) = 0;
};

} // namespace falling
