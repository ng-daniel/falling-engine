#pragma once

#include <glm/vec3.hpp>

namespace falling {

const float PHYS_GRAVITY = 9.81f; // Gravity constant

// contact solver defaults, see ContactSolverSettings
const int PHYS_SOLVER_ITERATIONS = 30;          // solver passes over the contacts per tick
const float PHYS_RESTITUTION = 0.5f;            // bounciness, 0 = no bounce, 1 = elastic
const float PHYS_RESTITUTION_THRESHOLD = 1.0f;  // speed in m/s, slow collisions never bounce
const float PHYS_BAUMGARTE = 0.2f;              // fraction of the penetration corrected per tick
const float PHYS_PENETRATION_SLOP = 0.01f;      // penetration left uncorrected, avoids jitter at rest
                                                // amt of "tolerance" for penetration values
const float PHYS_FRICTION = 0.5f;               // friction coefficient: max friction impulse / normal impulse

struct ContactSolverSettings {
    float restitution = PHYS_RESTITUTION;
    float restitutionThreshold = PHYS_RESTITUTION_THRESHOLD;
    float baumgarte = PHYS_BAUMGARTE;
    float slop = PHYS_PENETRATION_SLOP;
    float friction = PHYS_FRICTION;
    int iterations = PHYS_SOLVER_ITERATIONS;
};

struct PhysicsConfig {
    glm::vec3 gravity = glm::vec3(0.0f, -PHYS_GRAVITY, 0.0f); // acceleration in m/s^2
    ContactSolverSettings solver = {}; // bounciness, friction, ...
};

} // namespace falling
