#pragma once

#include <filesystem>
#include <memory>
#include <unordered_map>
#include <vector>

#include "falling/assets/asset_structures.h"
#include "assets/asset_metadata_service.h"

namespace falling {

/**
 * @brief Manages the storage and retrieval of assets and their metadata.
 */
class AssetWarehouseService {
public:
	AssetWarehouseService(const std::filesystem::path& assetRoot);

	SourceAssetMetadata* FindSourceMetadata(UUID runtimeAssetUUID);
	const SourceAssetMetadata* FindSourceMetadataReadOnly(UUID id) const;
	SourceAssetMetadata* FindSourceMetadataById(UUID sourceAssetId);
	RuntimeAssetMetadata* FindRuntimeMetadata(UUID runtimeAssetUUID);

	std::vector<UUID> GetAllSourceAssetIds() const;

	bool HasLoadedAsset(UUID id) const;

	Asset* GetLoadedAsset(UUID id);
	const Asset* GetLoadedAssetReadOnly(UUID id) const;
	SourceAssetMetadata* DependencyResolver(const std::filesystem::path& assetPath);
	void StoreRuntimeMetadata(const RuntimeAssetMetadata& metadata);
	void StoreSourceMetadata(const SourceAssetMetadata& sourceMetadata);

	const Asset* StoreAsset(SourceAssetMetadata& metadata, std::unique_ptr<Asset> asset);

private:
	AssetMetadataService assetMetadataService;
	
	std::unordered_map<std::string, UUID> exportNameToUUIDMap;
	std::unordered_map<std::filesystem::path, UUID> filePathToUUIDMap;

	std::unordered_map<UUID, SourceAssetMetadata> sourceMetadatas;
	std::unordered_map<UUID, RuntimeAssetMetadata> runtimeMetadatas;
	std::unordered_map<UUID, std::unique_ptr<Asset>> loadedAssets;
};

} // namespace falling
