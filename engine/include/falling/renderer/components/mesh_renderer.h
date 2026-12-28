#pragma once

#include "falling/entities/components/component.h"
#include "falling/utils/uuid.h"

namespace falling {

class MeshRenderer : public Component {
public:
    std::string GetType() const override { return "MeshRenderer"; }
    UUID meshId;

    void SetMesh(UUID meshId);
};

} // namespace falling
