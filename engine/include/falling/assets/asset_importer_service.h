#pragma once

#include "falling/assets/asset_structures.h"
#include "falling/assets/asset_warehouse_service.h"
#include <vector>

namespace falling {

class AssetImporterService {
public:
    AssetImporterService() = default;
    ~AssetImporterService() = default;

    std::vector<const Asset*> ImportSourceAsset(
        SourceAssetMetadata& metadata,
        AssetWarehouseService& assetWarehouseService
    );
};

} // namespace falling
