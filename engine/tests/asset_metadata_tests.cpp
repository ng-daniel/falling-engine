#include "engine/assets/asset_manager.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace falling;

namespace {
    // Unlike assert, this still runs in Release builds.
    void Check(bool condition, const std::string& description) {
        if (!condition) {
            std::cerr << "FAILED: " << description << '\n';
            std::exit(1);
        }
    }

    void WriteFile(const std::filesystem::path& path, const std::string& contents) {
        std::ofstream file(path);
        file << contents;
    }

    std::string ReadFile(const std::filesystem::path& path) {
        std::ifstream file(path);
        std::ostringstream contents;
        contents << file.rdbuf();
        return contents.str();
    }

    // An empty asset root, unique per run and removed when the test ends.
    struct TempAssetRoot {
        std::filesystem::path path = std::filesystem::temp_directory_path()
            / ("falling_engine_asset_metadata_tests_" + std::to_string(std::random_device{}()));

        TempAssetRoot() { std::filesystem::create_directories(path); }
        ~TempAssetRoot() {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    };

    AssetInfo LoadOnlySourceAsset(const std::filesystem::path& root) {
        AssetManager assets(root);
        const std::vector<AssetInfo> sources = assets.GetAllSourceAssets();
        Check(sources.size() == 1, "exactly one source asset is found");
        return sources.front();
    }

    // .meta files used to save the asset's path. Those must still load, using the real location.
    void TestOldMetadataWithWrongPathLoadsUnchanged() {
        const TempAssetRoot root;
        const std::filesystem::path shader = root.path / "basic.vert";
        const std::filesystem::path meta = root.path / "basic.vert.meta";
        const std::string oldMetadata =
            R"({"UUID":"1234","assetType":"Shader","path":"/nowhere/wrong.vert","runtimeAssets":[]})";
        WriteFile(shader, "void main() {}\n");
        WriteFile(meta, oldMetadata);

        const AssetInfo asset = LoadOnlySourceAsset(root.path);
        Check(asset.id == 1234, "old metadata keeps its UUID");
        Check(asset.path == shader, "path comes from the asset's real location");
        Check(ReadFile(meta) == oldMetadata, "loading does not rewrite the metadata file");
    }

    void TestNewMetadataHasNoPathAndSurvivesMove() {
        const TempAssetRoot root;
        WriteFile(root.path / "basic.vert", "void main() {}\n");

        const AssetInfo original = LoadOnlySourceAsset(root.path);
        const std::string metadata = ReadFile(root.path / "basic.vert.meta");
        Check(!metadata.empty(), "metadata is generated for a new asset");
        Check(metadata.find("\"path\"") == std::string::npos, "new metadata does not save a path");

        const std::filesystem::path movedDir = root.path / "shaders";
        std::filesystem::create_directories(movedDir);
        std::filesystem::rename(root.path / "basic.vert", movedDir / "basic.vert");
        std::filesystem::rename(root.path / "basic.vert.meta", movedDir / "basic.vert.meta");

        const AssetInfo moved = LoadOnlySourceAsset(root.path);
        Check(moved.id == original.id, "a moved asset keeps its UUID");
        Check(moved.path == movedDir / "basic.vert", "a moved asset has its new path");
        Check(ReadFile(movedDir / "basic.vert.meta") == metadata, "moving does not rewrite the metadata file");
    }
}

int main() {
    TestOldMetadataWithWrongPathLoadsUnchanged();
    TestNewMetadataHasNoPathAndSurvivesMove();
    return 0;
}
