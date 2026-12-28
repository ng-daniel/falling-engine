#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "falling/assets/asset_structures.h"
#include "falling/serialization/asset_metadata_serializer.h"

namespace falling {

/**
 * @brief Service for managing asset metadata.
 * 
 * This service provides functionality to load and write asset metadata.
 */
class AssetMetadataService {
public:
	std::unordered_map<UUID, SourceAssetMetadata> LoadAssetMetadata(const std::filesystem::path& assetDirectory);
	RuntimeAssetMetadata GenerateRuntimeAssetMetadataFromAsset(
		const Asset& asset,
		const SourceAssetMetadata& sourceMetadata
	);
	RuntimeAssetMetadata GenerateRuntimeAssetMetadataNew(
		const Asset& asset,
		const SourceAssetMetadata& sourceMetadata,
		const std::string& subAssetIdentifier
	);
	void WriteMetadataAndUUID(const SourceAssetMetadata& metadata, const std::filesystem::path& assetPath);

	SourceAssetMetadata GenerateSourceMetadata(const std::filesystem::path& assetPath);
	std::filesystem::path GenerateMetadataFilePath(const std::filesystem::path& assetPath) const;

private:
	const std::string assetMetadataExtension = ".meta";

	AssetMetadataSerializer metadataSerializer;

	SourceAssetMetadata ReadMetadataAndUUID(const std::filesystem::path& assetPath);
};

} // namespace falling
