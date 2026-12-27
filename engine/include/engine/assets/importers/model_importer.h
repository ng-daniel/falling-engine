#pragma once

#include "engine/assets/asset_data.h"
#include "engine/assets/asset_structures.h"

#include "external/cgltf.h"
#include "engine/assets/asset_warehouse_service.h"

#include <unordered_set>

namespace falling {

/**
* @brief Represents a task for importing a model asset.
* Stores temporary mapping buffers
* ONLY USE INTERNALLY by the ModelImporter class,
* since cgltf data is only valid during the import process
*
* Also contains a reference to AssetWarehouseService to allow for metadata lookups,
* primarily for external image assets for .glTF separate files format.
*/
class ModelImportContext {
public:
    ModelImportContext(SourceAssetMetadata& metadata, AssetWarehouseService& assetWarehouseService, const std::filesystem::path& modelDirectory) 
        : sourceAssetMetadata(metadata), assetWarehouseService(assetWarehouseService), modelDirectory(modelDirectory) {}
    ~ModelImportContext() = default;

    SourceAssetMetadata& sourceAssetMetadata;
    AssetWarehouseService& assetWarehouseService;
    std::filesystem::path modelDirectory;
    const cgltf_data* parsedData = nullptr;

    // cgltf to engine asset mappings in order of lowest to highest dependency level
    std::unordered_map<cgltf_image*, UUID> importedImages;
    std::unordered_map<cgltf_texture*, UUID> importedTextures;
    std::unordered_map<cgltf_material*, UUID> importedMaterials;
    std::unordered_map<cgltf_mesh*, UUID> importedMeshes;

    // Names assigned to this model's sub-assets; external images belong to their own source.
    std::unordered_set<std::string> usedSubAssetIdentifiers;
};

/**
 * @brief Handles loading of model assets.
 */
class ModelImporter {
public:
    ~ModelImporter() = default;

    static const ModelAsset * LoadAsset(
        SourceAssetMetadata& metadata,
        AssetWarehouseService& assetWarehouseService
    );
    static std::string_view GetName() { return importerName; }
    static std::string_view GetType() { return importerType; }
private:
    constexpr static const std::string_view importerName = "ModelImporter";
    constexpr static const std::string_view importerType = "Model";

    static const MeshAsset* ProcessMesh(
        const cgltf_mesh& mesh,
        ModelImportContext& importData
    );

    static const MaterialAsset* ProcessMaterial(
        const cgltf_material& material,
        const std::string& materialName,
        ModelImportContext& importData
    );

    static const TextureAsset* ProcessTexture(
        const cgltf_texture& texture,
        ModelImportContext& importData
    );
    
    static const ImageAsset* ProcessImage(
        const cgltf_image& image,
        const std::string& imageName,
        ModelImportContext& importData
    );

    static const std::unique_ptr<ModelAsset> CompileModelAsset(
        const cgltf_scene& scene,
        ModelImportContext& importData
    );
};

} // namespace falling
