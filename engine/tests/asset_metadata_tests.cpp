#include "falling/assets/asset_manager.h"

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

    // One broken .meta file must not stop the other assets from loading.
    void TestMalformedMetadataSkipsOnlyThatAsset() {
        const std::vector<std::string> malformedFiles = {
            "",
            "{ not json",
            "[]",
            "{}",
            R"({"UUID":1234,"assetType":"Shader","runtimeAssets":[]})",
            R"({"UUID":"abc","assetType":"Shader","runtimeAssets":[]})",
            R"({"UUID":"99999999999999999999999","assetType":"Shader","runtimeAssets":[]})",
            R"({"UUID":"1234","assetType":"Shader","runtimeAssets":5})",
            R"({"UUID":"1234","assetType":"Shader","runtimeAssets":[{}]})",
        };

        for (const std::string& malformed : malformedFiles) {
            const TempAssetRoot root;
            const std::filesystem::path brokenMeta = root.path / "broken.vert.meta";
            WriteFile(root.path / "broken.vert", "void main() {}\n");
            WriteFile(brokenMeta, malformed);
            WriteFile(root.path / "good.vert", "void main() {}\n");

            const AssetInfo asset = LoadOnlySourceAsset(root.path);
            Check(asset.path == root.path / "good.vert", "the valid asset still loads next to: " + malformed);
            Check(ReadFile(brokenMeta) == malformed, "a malformed metadata file is left as it is");
        }
    }

    void TestLoadSourceAsset() {
        const TempAssetRoot root;
        WriteFile(root.path / "basic.vert", "void main() {}\n");

        AssetManager assets(root.path);
        const UUID id = assets.GetAllSourceAssets().front().id;
        Check(!assets.LoadSourceAsset(id + 1), "loading an unknown asset fails");
        Check(assets.LoadSourceAsset(id), "loading a valid asset succeeds");
        Check(assets.LoadSourceAsset(id), "loading it again succeeds");
        Check(assets.GetRuntimeAssetsForSource(id).size() == 1, "loading twice does not list it twice");
    }

    // The first image is valid and gets stored, the second one has no data.
    void TestPartlyBrokenModelKeepsFailing() {
        const TempAssetRoot root;
        WriteFile(root.path / "broken.gltf", R"({"asset":{"version":"2.0"},"images":[
            {"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4//8/AAX+Av4N70a4AAAAAElFTkSuQmCC"},
            {}
        ]})");

        AssetManager assets(root.path);
        const UUID id = assets.GetAllSourceAssets().front().id;
        Check(!assets.LoadSourceAsset(id), "a partly broken model fails to load");
        Check(assets.GetRuntimeAssetsForSource(id).size() == 1, "its first image was stored");
        Check(!assets.LoadSourceAsset(id), "a partly broken model fails again");
    }
}

int main() {
    TestOldMetadataWithWrongPathLoadsUnchanged();
    TestNewMetadataHasNoPathAndSurvivesMove();
    TestMalformedMetadataSkipsOnlyThatAsset();
    TestLoadSourceAsset();
    TestPartlyBrokenModelKeepsFailing();
    return 0;
}
