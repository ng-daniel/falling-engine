#include "falling/assets/asset_manager.h"
#include "falling/debug/logger.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "generator.h"

using namespace falling;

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

        out << "#include <falling/assets/asset_handle.h>\n";
        out << "#include <falling/utils/uuid.h>\n\n";

        out << "namespace GameAssets\n{\n";

        size_t numAssets = exportNames.size();
        for (size_t i = 0; i < numAssets; i++)
        {
            out << "    constexpr falling::AssetHandle "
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
 * @param assetRootDir Directory to scan for assets.
 * @param outputDir Directory to write asset_ids.h to. Created if it does not exist.
 */
void AssetHeaderGenerator::Generate(const std::string& assetRootDir, const std::string& outputDir) {
    
    // phase 1: import every source asset, which registers its runtime assets

    AssetManager assets(assetRootDir);
    const std::vector<AssetInfo> sourceAssets = assets.GetAllSourceAssets();
    Logger::Info(
        "AssetHeaderGenerator",
        "Source assets: " + std::to_string(sourceAssets.size())
    );

    for (const AssetInfo& source : sourceAssets) {
        Logger::Info("AssetHeaderGenerator", "Importing asset: " + source.path.string());
        if (!assets.LoadSourceAsset(source.id)) {
            throw std::runtime_error("Failed to import asset: " + source.path.string());
        }
    }

    // phase 2: collect the runtime assets
    // sorted by export name so regenerating the header gives a stable order

    std::map<std::string, AssetInfo> runtimeAssets;
    for (const AssetInfo& source : sourceAssets) {
        for (const AssetInfo& runtime : assets.GetRuntimeAssetsForSource(source.id)) {
            if (!runtime.loaded) {
                Logger::Warning(
                    "AssetHeaderGenerator",
                    "Skipping '" + runtime.name + "', it is no longer contained in " + source.path.string()
                );
                continue;
            }
            runtimeAssets[runtime.name] = runtime;
        }
    }

    std::vector<std::string> keys;
    std::vector<UUID> values;
    std::vector<std::string> types;
    for (const auto& [name, info] : runtimeAssets) {
        keys.push_back(name);
        values.push_back(info.id);
        types.push_back(info.type);
    }

    // phase 3: write the header

    std::vector<std::string> transformedKeys = TransformExportNames(keys, types);
    WriteHeaderFile(outputDir, transformedKeys, values);
}