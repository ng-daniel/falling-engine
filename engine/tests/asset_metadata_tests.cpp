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
        WriteFile(root.path / "broken.gltf", R"({"asset":{"version":"2.0"},"scenes":[{}],"images":[
            {"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4//8/AAX+Av4N70a4AAAAAElFTkSuQmCC"},
            {}
        ]})");

        AssetManager assets(root.path);
        const UUID id = assets.GetAllSourceAssets().front().id;
        Check(!assets.LoadSourceAsset(id), "a partly broken model fails to load");
        Check(assets.GetRuntimeAssetsForSource(id).size() == 1, "its first image was stored");
        Check(!assets.LoadSourceAsset(id), "a partly broken model fails again");
    }

    // One white pixel as PPM. stb_image goes by the contents, so it can be saved as .png.
    const std::string TINY_IMAGE = "P6 1 1 255\n\xff\xff\xff";

    // Loads models/model.gltf, whose only image is imageUri.
    bool LoadModelWithImage(const std::filesystem::path& root, const std::string& imageUri) {
        std::filesystem::create_directories(root / "models");
        const std::filesystem::path model = root / "models" / "model.gltf";
        WriteFile(model, R"({"asset":{"version":"2.0"},"scenes":[{}],"images":[{"uri":")" + imageUri + R"("}]})");

        AssetManager assets(root);
        for (const AssetInfo& source : assets.GetAllSourceAssets()) {
            if (source.path == model) {
                return assets.LoadSourceAsset(source.id);
            }
        }
        Check(false, "the model is found");
        return false;
    }

    void TestModelImagePaths() {
        const TempAssetRoot root;
        std::filesystem::create_directories(root.path / "models");
        std::filesystem::create_directories(root.path / "textures");
        WriteFile(root.path / "textures" / "a.png", TINY_IMAGE);
        WriteFile(root.path / "models" / "my image.png", TINY_IMAGE);

        Check(!LoadModelWithImage(root.path, "missing.png"), "a missing image fails to load");
        Check(LoadModelWithImage(root.path, "../textures/a.png"), "an image in another folder loads");
        Check(LoadModelWithImage(root.path, "my%20image.png"), "an image with a space in its name loads");
    }

    void TestModelWithoutSceneFails() {
        const TempAssetRoot root;
        WriteFile(root.path / "empty.gltf", R"({"asset":{"version":"2.0"}})");
        AssetManager assets(root.path);
        Check(!assets.LoadSourceAsset(assets.GetAllSourceAssets().front().id), "a model without a scene fails to load");
    }

    // Loads the only asset file and returns the assets listed for it.
    std::vector<AssetInfo> LoadAndList(const std::filesystem::path& root) {
        AssetManager assets(root);
        const UUID id = assets.GetAllSourceAssets().front().id;
        Check(assets.LoadSourceAsset(id), "the asset loads");
        return assets.GetRuntimeAssetsForSource(id);
    }

    void TestRenamedAssetIsNotLoadedUnderItsOldName() {
        const TempAssetRoot root;
        const auto rename = [&](const std::string& from, const std::string& to) {
            std::filesystem::rename(root.path / from, root.path / to);
            std::filesystem::rename(root.path / (from + ".meta"), root.path / (to + ".meta"));
        };

        WriteFile(root.path / "old.vert", "void main() {}\n");
        const std::vector<AssetInfo> original = LoadAndList(root.path);
        Check(original.size() == 1 && original[0].loaded, "the original asset is loaded");

        rename("old.vert", "new.vert");
        const std::vector<AssetInfo> renamed = LoadAndList(root.path);
        Check(renamed.size() == 2, "the old name stays in the metadata");
        Check(renamed[0].name == "old" && !renamed[0].loaded, "the old name is not loaded");
        Check(renamed[1].name == "new" && renamed[1].loaded, "the new name is loaded");

        rename("new.vert", "old.vert");
        const std::vector<AssetInfo> restored = LoadAndList(root.path);
        Check(restored[0].loaded && restored[0].id == original[0].id, "the old name gets its ID back");
        Check(!restored[1].loaded, "the new name is no longer loaded");
    }
}

int main() {
    TestOldMetadataWithWrongPathLoadsUnchanged();
    TestNewMetadataHasNoPathAndSurvivesMove();
    TestMalformedMetadataSkipsOnlyThatAsset();
    TestLoadSourceAsset();
    TestPartlyBrokenModelKeepsFailing();
    TestModelImagePaths();
    TestModelWithoutSceneFails();
    TestRenamedAssetIsNotLoadedUnderItsOldName();
    return 0;
}
