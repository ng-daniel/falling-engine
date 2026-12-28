#include "engine/renderer/components/mesh_renderer.h"
#include "engine/utils/uuid.h"

namespace falling {

void MeshRenderer::SetMesh(UUID meshId) {
    this->meshId = meshId;
}

} // namespace falling
