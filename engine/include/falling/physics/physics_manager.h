#pragma once

#include "falling/physics/physics_config.h"
#include <memory>

namespace falling {

class EntityManager;
class PhysicsSystem;

/**
 * @brief Small wrapper public API for the physics simulation and its queries.
 * Forwards to the internal PhysicsSystem.
 */
class PhysicsManager {
public:
    explicit PhysicsManager(EntityManager& entityManager, const PhysicsConfig& config = {});
    ~PhysicsManager();
    PhysicsManager(const PhysicsManager&) = delete;
    PhysicsManager& operator=(const PhysicsManager&) = delete;

    /**
     * @brief Advances the simulation by dt, in fixed ticks of PHYS_DT.
     */
    void Update(float dt);

private:
    std::unique_ptr<PhysicsSystem> system;
};

} // namespace falling
