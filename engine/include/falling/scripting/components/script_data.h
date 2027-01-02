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
 * A derived type can also declare
 * static void OnCollisionDetected(ScriptContext&, Entity, Derived&, const Collision&).
 * Then it gets a call for each contact of its entity in each physics tick.
 * This class has no default for this callback, so types without it get no calls.
 */
struct ScriptData : Component {
    static void OnCreate(ScriptContext&, Entity, ScriptData&) {}
    static void OnUpdate(ScriptContext&, Entity, ScriptData&) {}
    static void OnDestroy(ScriptContext&, Entity, ScriptData&) {}
};

} // namespace falling
