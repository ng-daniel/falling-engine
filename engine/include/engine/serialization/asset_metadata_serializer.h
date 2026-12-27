#pragma once

#include "engine/assets/asset_data.h"
#include "serializer.h"

namespace falling {

class AssetMetadataSerializer : public Serializer<SourceAssetMetadata> {
public:
    void Read(SourceAssetMetadata& metadata, const std::filesystem::path& metaPath) override;
    void Write(const SourceAssetMetadata& metadata, const std::filesystem::path& metaPath) override;
};

} // namespace falling
