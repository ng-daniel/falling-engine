#include "falling/renderer/components/mesh_renderer.h"
#include "falling/utils/uuid.h"

namespace falling {

void MeshRenderer::SetMesh(UUID meshId) {
    this->meshId = meshId;
}

} // namespace falling
