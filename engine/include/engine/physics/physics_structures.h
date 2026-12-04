#pragma once

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const float PHYS_GRAVITY = 9.81f; // Gravity constant

enum ColliderType {
    SPHERE
};