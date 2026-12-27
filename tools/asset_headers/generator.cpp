#include "engine/assets/asset_warehouse_service.h"
#include "engine/assets/asset_importer_service.h"
#include "engine/debug/logger.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "generator.h"

namespace {
    const std::string HEADER_FILE_NAME = "asset_ids.h";
    
    std::vector<std::string> TransformExportNames(
        const std::vector<std::string>& exportNames,
        const std::vector<std::string>& types
    ) {
        std::vector<std::string> transformedNames;

        size_t numAssets = exportNames.size();
        for (size_t i = 0; i < numAssets; i++) {
            
            std::string name = exportNames[i];
            std::transform(name.begin(), name.end(), name.begin(), ::toupper);
            
            std::string type = types[i];
            std::transform(type.begin(), type.end(), type.begin(), ::toupper);
            
            name += "_" + type;
            transformedNames.push_back(name);
        }
        return transformedNames;
    }
    
    void WriteHeaderFile(const std::string& outputDir, 
        const std::vector<std::string>& exportNames,
        const std::vector<UUID>& uuids) {
        std::filesystem::create_directories(outputDir);
        const std::string outputPath = outputDir + "/" + HEADER_FILE_NAME;
        std::ofstream out(outputPath);
        if (!out) {
            throw std::runtime_error("Failed to open output file: " + outputPath);
        }

        out << "#ifndef ASSET_IDS_H\n";
        out << "#define ASSET_IDS_H\n\n";

        out << "#include <engine/assets/asset_handle.h>\n";
        out << "#include <engine/utils/uuid.h>\n\n";

        out << "namespace GameAssets\n{\n";

        size_t numAssets = exportNames.size();
        for (size_t i = 0; i < numAssets; i++)
        {
            out << "    constexpr AssetHandle "
                << exportNames[i]
                << "{ "
                << uuids[i]
                << "ULL };\n";
        }

        out << "}\n";
        out << "#endif // ASSET_IDS_H\n";
    }
}



/**
 * @brief Generates a header file containing human-readable constants that map to UUIDs of assets in the asset warehouse. 
 * 
 * @param assetRootDir Directory to scan for assets. Saved in the .meta files as given, so pass the same path the game uses.
 * @param outputDir Directory to write asset_ids.h to. Created if it does not exist.
 */
void AssetHeaderGenerator::Generate(const std::string& assetRootDir, const std::string& outputDir) {
    
    // phase 1
    
    AssetImporterService assetImporterService;
    AssetWarehouseService assetWarehouseService(assetRootDir);

    // phase 2

    std::unordered_map<UUID, SourceAssetMetadata>& sourceMetadatas = assetWarehouseService.GetAllSourceMetadatasAsReference();
    Logger::Info(
        "AssetHeaderGenerator",
        "Source metadatas size: " + std::to_string(sourceMetadatas.size())
    );

    for (auto& [id, metadata] : sourceMetadatas) {
        
        Logger::Info("AssetHeaderGenerator", "Importing asset: " + metadata.path.string());

        assetImporterService.ImportSourceAsset(metadata, assetWarehouseService);
    }

    // phase 3

    // sorted by export name so regenerating the header gives a stable order
    const std::unordered_map<std::string, UUID> exportNameUUIDs = assetWarehouseService.GetAllExportNameUUIDMappings();
    const std::map<std::string, UUID> exportNameUUIDMap(exportNameUUIDs.begin(), exportNameUUIDs.end());
    std::unordered_map<UUID, RuntimeAssetMetadata> runtimeMetadatas = assetWarehouseService.GetAllRuntimeMetadatas();

    // extract names and uuids into separate vectors
    std::vector<std::string> keys;
    std::vector<UUID> values;
    std::vector<std::string> types;
    keys.reserve(exportNameUUIDMap.size());
    values.reserve(exportNameUUIDMap.size());
    types.reserve(exportNameUUIDMap.size());
    std::transform(exportNameUUIDMap.begin(), exportNameUUIDMap.end(), std::back_inserter(keys),
                   [](const auto& pair) { return pair.first; });
    std::transform(exportNameUUIDMap.begin(), exportNameUUIDMap.end(), std::back_inserter(values),
                   [](const auto& pair) { return pair.second; });
    for (const auto& uuid : values) {
        types.push_back(runtimeMetadatas[uuid].type);
    }
    
    std::vector<std::string> transformedKeys = TransformExportNames(keys, types);
    WriteHeaderFile(outputDir, transformedKeys, values);
}