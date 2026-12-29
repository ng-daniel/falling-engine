#include "falling/physics/physics_manager.h"
#include "physics/physics_system.h"

namespace falling {

PhysicsManager::PhysicsManager(EntityManager& entityManager, const PhysicsConfig& config)
    : system(std::make_unique<PhysicsSystem>(entityManager, config)) {}

PhysicsManager::~PhysicsManager() = default;

void PhysicsManager::Update(float dt) {
    system->Update(dt);
}

} // namespace falling
