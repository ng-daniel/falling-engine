#include "falling/assets/asset_manager.h"

#include "assets/asset_importer_service.h"
#include "assets/asset_warehouse_service.h"
#include "falling/debug/logger.h"

namespace falling {

/*
Asset Manager Implementation
--------------------------------

On startup, initializes the asset warehouse by scanning the asset directory.
Determines the appropriate AssetImporter for each asset based on file extension.

Lazily imports assets when requested by external code and stores them in the asset warehouse.
*/

namespace {
    AssetInfo BuildAssetInfo(const SourceAssetMetadata& sourceMetadata) {
        AssetInfo info;
        info.id = sourceMetadata.id;
        info.sourceId = sourceMetadata.id;
        info.name = sourceMetadata.path.stem().string();
        info.type = sourceMetadata.type;
        info.path = sourceMetadata.path;
        info.loaded = sourceMetadata.loaded;
        return info;
    }

    AssetInfo BuildAssetInfo(const RuntimeAssetMetadata& runtimeMetadata, const SourceAssetMetadata& sourceMetadata) {
        AssetInfo info;
        info.id = runtimeMetadata.id;
        info.sourceId = runtimeMetadata.sourceId;
        info.name = runtimeMetadata.exportName;
        info.type = runtimeMetadata.type;
        info.path = sourceMetadata.path;
        return info;
    }
}

/**
 * @brief Constructs an AssetManager instance.
 * 
 * @param root The root directory where assets are located.
 * 
 * @details
 * Initializes the asset warehouse from the asset root.
 */
AssetManager::AssetManager(std::filesystem::path root)
    : assetImporterService(std::make_unique<AssetImporterService>())
    , assetWarehouseService(std::make_unique<AssetWarehouseService>(root)) {}

AssetManager::~AssetManager() = default;


/**
 * @brief Requests an asset of the specified type and ID.
 * 
 * @tparam T The type of the asset to request.
 * @param id The runtime asset ID of the asset to request.
 * 
 * @return A pointer to the requested asset, or nullptr if not found.
 * 
 * @details
 * This is the main interface for external code to request assets from the AssetManager.
 * First searches the asset warehouse for the asset.
 * If not found, it loads the asset from disk by looking up metadata
 * in the asset warehouse and storing the loaded asset there.
 */
Asset* AssetManager::RequestAsset(UUID id, Asset::AssetType expectedType)
{
    RuntimeAssetMetadata* metadata = assetWarehouseService->FindRuntimeMetadata(id);
    if (!metadata) {
        Logger::Warning(
            "AssetManager::RequestAsset",
            "Asset with ID " + std::to_string(id) + " not found in asset warehouse metadata."
        );
        return nullptr;
    }

    if (!assetWarehouseService->HasLoadedAsset(id)) {
        SourceAssetMetadata* sourceMetadata = assetWarehouseService->FindSourceMetadata(metadata->id);
        if (!sourceMetadata) {
            Logger::Error(
                "AssetManager::RequestAsset",
                "Asset with ID " + std::to_string(id) + " has runtime metadata but no source metadata."
            );
            return nullptr;
        }

        assetImporterService->ImportSourceAsset(*sourceMetadata, *assetWarehouseService);
    }

    Asset* asset = assetWarehouseService->GetLoadedAsset(id);
    if (!asset) {
        Logger::Error(
            "AssetManager::RequestAsset",
            "Asset with ID " + std::to_string(id) + " failed to load."
        );
        return nullptr;
    }

    if (asset->type != expectedType) {
        Logger::Error(
            "AssetManager::RequestAsset",
            "Asset with ID " + std::to_string(id) + " is not of the requested type."
        );
        return nullptr;
    }

    // Logger::Info(
    //     "AssetManager::RequestAsset",
    //     "Asset with ID " + std::to_string(id) + " loaded and returned."
    // );
    return asset;
}

bool AssetManager::LoadSourceAsset(UUID sourceAssetId) {
    SourceAssetMetadata* sourceMetadata = assetWarehouseService->FindSourceMetadataById(sourceAssetId);
    if (!sourceMetadata) {
        Logger::Warning(
            "AssetManager::LoadSourceAsset",
            "Source asset not found: " + std::to_string(sourceAssetId)
        );
        return false;
    }
    if (sourceMetadata->loaded) {
        return true;
    }

    try {
        assetImporterService->ImportSourceAsset(*sourceMetadata, *assetWarehouseService);
    } catch (const std::runtime_error& e) {
        Logger::Error("AssetManager::LoadSourceAsset", e.what());
        return false;
    }
    return true;
}

std::vector<AssetInfo> AssetManager::GetAllSourceAssets() const {
    std::vector<AssetInfo> result;
    for (UUID id : assetWarehouseService->GetAllSourceAssetIds()) {
        const SourceAssetMetadata* metadata = assetWarehouseService->FindSourceMetadataReadOnly(id);
        if (metadata) {
            result.push_back(BuildAssetInfo(*metadata));
        }
    }
    return result;
}

std::vector<AssetInfo> AssetManager::GetRuntimeAssetsForSource(UUID sourceAssetId) const {
    std::vector<AssetInfo> result;
    const SourceAssetMetadata* sourceMetadata = assetWarehouseService->FindSourceMetadataReadOnly(sourceAssetId);
    if (!sourceMetadata) {
        return result;
    }
    for (const RuntimeAssetMetadata& runtimeMetadata : sourceMetadata->assetMetadatas) {
        AssetInfo info = BuildAssetInfo(runtimeMetadata, *sourceMetadata);
        info.loaded = assetWarehouseService->HasLoadedAsset(info.id);
        result.push_back(info);
    }
    return result;
}

} // namespace falling
