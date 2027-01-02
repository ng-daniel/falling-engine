#include "falling/physics/physics_manager.h"
#include "physics/physics_system.h"

namespace falling {

PhysicsManager::PhysicsManager(EntityManager& entityManager, const PhysicsConfig& config)
    : system(std::make_unique<PhysicsSystem>(entityManager, config)) {}

PhysicsManager::~PhysicsManager() = default;

void PhysicsManager::Update(float dt) {
    system->Update(dt);
}

void PhysicsManager::SyncTransforms() {
    system->SyncTransforms();
}

std::optional<RaycastHit> PhysicsManager::Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) {
    return system->Raycast(origin, direction, maxDistance);
}

void PhysicsManager::RaycastAll(const glm::vec3& origin, const glm::vec3& direction, float maxDistance, std::vector<RaycastHit>& out) {
    system->RaycastAll(origin, direction, maxDistance, out);
}

void PhysicsManager::OverlapSphere(const glm::vec3& center, float radius, std::vector<Entity>& out) {
    system->OverlapSphere(center, radius, out);
}

void PhysicsManager::OverlapBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::quat& rotation, std::vector<Entity>& out) {
    system->OverlapBox(center, halfExtents, rotation, out);
}

std::span<const CollisionEvent> PhysicsManager::GetCollisionEvents() const {
    return system->GetCollisionEvents();
}

} // namespace falling
