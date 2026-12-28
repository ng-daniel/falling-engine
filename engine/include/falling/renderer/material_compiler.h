#pragma once
   
#include "falling/assets/asset_data.h"
#include "falling/renderer/renderer_structures.h"
#include "falling/assets/asset_manager.h"

namespace falling {

/**
 * @brief Builds runtime shader programs and attaches them to materials.
 *
 * This service only changes in-memory asset data. The runtime shader link is not
 * represented in asset metadata or serialization.
 */
class MaterialShaderService {
public:
    /**
     * @brief Creates a runtime shader program description and assigns its UUID
     * to materialAsset.runtimeShader.
     */
    static ShaderProgramData CompileMaterial(
        UUID materialId,
        UUID vertexShaderId,
        UUID fragmentShaderId,
        AssetManager& assetManager
    );
};

} // namespace falling
