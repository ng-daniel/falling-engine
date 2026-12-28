#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "falling/assets/asset_handle.h"
#include "falling/assets/asset_structures.h"
#include "falling/assets/asset_data.h"

namespace falling {

class AssetImporterService;
class AssetWarehouseService;

/**
 * @brief Public API for loading assets and listing what is in the asset folder.
 */
class AssetManager {
public:
    AssetManager(std::filesystem::path root);
    ~AssetManager();

    /// Loading = put existing asset into memory
    /// -------------------------------------------------------------------------

    template <typename T>
    T* RequestAsset(UUID id) {
        return static_cast<T*>(RequestAsset(id, GetRequestedAssetType<T>()));
    }
    template <typename T>
    T* RequestAsset(AssetHandle id) {
        return RequestAsset<T>(id.GetUUID());
    }

    /**
     * @brief Requests an asset of the specified type and ID, but returns a const pointer.
     * @tparam T The type of the asset to request.
     * @param id The ID of the asset to request.
     * @return A const pointer to the requested asset, or nullptr if not found.
     */
    template <typename T>
    const T* RequestAssetReadOnly(UUID id) {
        return RequestAsset<T>(id);
    }
    template <typename T>
    const T* RequestAssetReadOnly(AssetHandle id) {
        return RequestAssetReadOnly<T>(id.GetUUID());
    }

    /// Listing = find out what is in the asset folder (used by the asset header generator)
    /// -------------------------------------------------------------------------

    std::vector<AssetInfo> GetAllSourceAssets() const;
    /**
     * @brief Lists the assets a source file contains, e.g. the meshes of a model.
     * A file that was never loaded before lists nothing until LoadSourceAsset.
     */
    std::vector<AssetInfo> GetRuntimeAssetsForSource(UUID sourceAssetId) const;
    /**
     * @brief Loads everything in a source file. RequestAsset does this when needed.
     * @return false if the file is unknown or failed to load.
     */
    bool LoadSourceAsset(UUID sourceAssetId);

private:
    template <typename T>
    static constexpr Asset::AssetType GetRequestedAssetType() {
        if constexpr (std::is_same_v<T, ModelAsset>) {
            return Asset::AssetType::Model;
        } else if constexpr (std::is_same_v<T, MeshAsset>) {
            return Asset::AssetType::Mesh;
        } else if constexpr (std::is_same_v<T, MaterialAsset>) {
            return Asset::AssetType::Material;
        } else if constexpr (std::is_same_v<T, TextureAsset>) {
            return Asset::AssetType::Texture;
        } else if constexpr (std::is_same_v<T, ImageAsset>) {
            return Asset::AssetType::Image;
        } else if constexpr (std::is_same_v<T, ShaderAsset>) {
            return Asset::AssetType::Shader;
        } else {
            static_assert(!sizeof(T*), "Unsupported asset type requested from AssetManager.");
        }
    }

    Asset* RequestAsset(UUID id, Asset::AssetType expectedType);

    std::unique_ptr<AssetImporterService> assetImporterService;
    std::unique_ptr<AssetWarehouseService> assetWarehouseService;
};

} // namespace falling
