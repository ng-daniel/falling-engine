#pragma once

const int PHYS_HZ = 60; // 60 hz physics simulation
const float PHYS_DT = 1.0f / PHYS_HZ;
const float PHYS_GRAVITY = 2.0f;// 9.81f; // Gravity constant
const int PHYS_MAX_STEPS = 5; // maximum physics steps per frame

enum ColliderType {
    SPHERE
};