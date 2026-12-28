#pragma once

#include "falling/utils/uuid.h"

namespace falling {

class AssetHandle
{
public:
    constexpr explicit AssetHandle(UUID uuid)
        : assetUUID(uuid)
    {}
    constexpr UUID GetUUID() const { return assetUUID; }
private:
    UUID assetUUID;
};

} // namespace falling
