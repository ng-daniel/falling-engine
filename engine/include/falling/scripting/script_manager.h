#pragma once

#include <algorithm>
#include <cstddef>
#include <typeindex>
#include <type_traits>
#include <utility>
#include <vector>

#include "falling/assets/asset_manager.h"
#include "falling/core/window_manager.h"
#include "falling/entities/entity_manager.h"
#include "falling/input/input_manager.h"
#include "falling/physics/physics_manager.h"
#include "falling/scripting/components/script_data.h"

namespace falling {

class ScriptManager;

/**
 * @brief Common engine resources exposed to all user scripts.
 */
struct ScriptContext {
    ScriptManager& scripts;

    EntityManager& entities;
    AssetManager& assets;
    InputManager& input;
    WindowManager& window;
    PhysicsManager& physics;
};

/**
 * @brief Stores the update callback for a specific script type.
 * 
 */
struct ScriptRegistryInfo {
    std::type_index type;
    void (*updateCallback)(ScriptContext&);
};

/**
 * @brief Responsible for a couple things:
 * 1. When a new script is created, register it in the list
 */
class ScriptManager {
public:
    ScriptManager(EntityManager& entities, AssetManager& assets, InputManager& input, WindowManager& window, PhysicsManager& physics)
        : context{*this, entities, assets, input, window, physics} {}
    ~ScriptManager() {}
    ScriptManager(const ScriptManager&) = delete;
    ScriptManager& operator=(const ScriptManager&) = delete;

    /**
     * @brief Adds script data and registers its behavior on first use.
     * @tparam T Script data type with static lifecycle callbacks.
     * @param entity Entity that owns the script data.
     * @param initialValue Initial script data.
     * @return The added script data, or nullptr if it could not be added.
     */
    template <typename T>
    T* AddScript(Entity entity, T initialValue = T{}) {
        if (!IsTypeAlreadyRegistered(typeid(T))) {
            RegisterScript<T>();
        }
        return context.entities.AddComponent<T>(entity, std::move(initialValue));
    }

    /**
     * @brief Returns script data through the entity manager.
     */
    template <typename T>
    T* GetScript(Entity entity) {
        return context.entities.GetComponent<T>(entity);
    }

    /**
     * @brief Removes script data through the entity manager.
     * 
     */
    template <typename T>
    void RemoveScript(Entity entity) {
        context.entities.RemoveComponent<T>(entity);
    }

    /**
     * @brief Registers a script component's static lifecycle callbacks.
     * Only call once per script type.
     * 
     * @tparam T Script data component type.
     */
    template <typename T>
    bool RegisterScript() {
        static_assert(std::is_base_of_v<ScriptData, T>, "Script data must derive from ScriptData");

        if (IsTypeAlreadyRegistered(typeid(T))) {
            return false;
        }

        context.entities.GetComponentRegistry().RegisterLifecycle<T>(
            [this](Entity entity, T* data) {
                T::OnCreate(context, entity, *data);
            },
            [this](Entity entity, T* data) {
                T::OnDestroy(context, entity, *data);
            }
        );

        registrations.push_back({typeid(T), &UpdateScriptType<T>});
        return true;
    }

    /**
     * @brief Updates types registered at the start of this pass.
     * Types registered by a callback begin updating on the next pass.
     */
    void UpdateAllScripts() {
        const size_t registrationCount = registrations.size();
        for (size_t i = 0; i < registrationCount; ++i) {
            const auto updateCallback = registrations[i].updateCallback;
            updateCallback(context);
        }
    }

private:
    template <typename T>
    static void UpdateScriptType(ScriptContext& context) {
        for (auto [entity, data] : context.entities.GetEntityComponentView<T>()) {
            T::OnUpdate(context, entity, data);
        }
    }

    bool IsTypeAlreadyRegistered(const std::type_index& type) {
        bool typeExists = std::any_of(
            registrations.begin(),
            registrations.end(),
            [type](const ScriptRegistryInfo& registration) { return registration.type == type; }
        );
        return typeExists;
    }

    ScriptContext context;
    std::vector<ScriptRegistryInfo> registrations;
};

} // namespace falling
