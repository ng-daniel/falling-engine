#pragma once

#include "falling/entities/components/component.h"
#include "falling/entities/entity.h"

namespace falling {

struct ScriptContext;

/**
 * @brief Base class for ECS-owned script data components.
 * 
 * Derived types store per-entity state and may hide these no-op callbacks
 * with static functions taking (ScriptContext&, Entity, Derived&).
 *
 * Optional callback: OnCollisionDetected
 */
struct ScriptData : Component {
    static void OnCreate(ScriptContext&, Entity, ScriptData&) {}
    static void OnUpdate(ScriptContext&, Entity, ScriptData&) {}
    static void OnDestroy(ScriptContext&, Entity, ScriptData&) {}
};

} // namespace falling
