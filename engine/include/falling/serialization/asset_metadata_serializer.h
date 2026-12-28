#pragma once

#include "falling/assets/asset_data.h"
#include "falling/serialization/serializer.h"

namespace falling {

class AssetMetadataSerializer : public Serializer<SourceAssetMetadata> {
public:
    void Read(SourceAssetMetadata& metadata, const std::filesystem::path& metaPath) override;
    void Write(const SourceAssetMetadata& metadata, const std::filesystem::path& metaPath) override;
};

} // namespace falling
