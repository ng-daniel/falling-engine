#pragma once

#include "engine/ecs/components/component.h"
#include "engine/utils/uuid.h"

namespace falling {

class MeshRenderer : public Component {
public:
    std::string GetType() const override { return "MeshRenderer"; }
    UUID meshId;

    void SetMesh(UUID meshId);
};

} // namespace falling
