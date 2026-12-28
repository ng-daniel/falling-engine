#pragma once

// Internal: public only because EcsManager is a template. Use ecs_manager.h instead.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "falling/ecs/components/component.h"
#include "falling/ecs/ecs_structures.h"
#include "falling/ecs/ecs_component_array.h"

namespace falling {

/**
 * @brief Manages create, read, and deletion of entities
 * and their associated components in the ECS.
 */
class EcsWarehouse {
public:
    Entity CreateEntityNew();
    void DeleteEntity(Entity entity);
    
    /**
     * @brief True until the entity is deleted. Safe for any handle, including
     * Entity{} and handles whose index was reused.
     */
    bool IsAlive(Entity entity) const {
        return entity.index < generations.size() && generations[entity.index] == entity.generation;
    }

    // names are for debugging, empty unless set and not unique
    void SetName(Entity entity, std::string name);
    std::string GetName(Entity entity) const;

    template <typename T>
    T * AddComponent(Entity entity) {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        TryAddComponentArray<T>();
        EcsComponentArray<T> * array = GetArray<T>();
        return array->CreateComponent(entity);
    }
    
    template <typename T>
    void RemoveComponent(Entity entity) {
        if (!IsAlive(entity)) {
            return;
        }
        EcsComponentArray<T> * array = GetArray<T>();
        if (array) {
            array->DeleteComponent(entity.index);
        }
    }
    void RemoveAllComponents(Entity entity);

    template <typename T>
    T * GetComponent(Entity entity) {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        EcsComponentArray<T> * array = GetArray<T>();
        if (array) {
            return array->GetComponent(entity.index);
        }
        return nullptr;
    }
    template <typename T>
    const T * GetComponentReadOnly(Entity entity) const {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        const EcsComponentArray<T> * array = GetArrayReadOnly<T>();
        if (array) {
            return array->GetComponentReadOnly(entity.index);
        }
        return nullptr;
    }
    /**
     * @brief Returns the component at an index without the liveness check.
     * Only use with the index of an entity known to be alive.
     */
    template <typename T>
    T * GetComponentUnchecked(ECS_RID index) {
        EcsComponentArray<T> * array = GetArray<T>();
        return array ? array->GetComponent(index) : nullptr;
    }
    void GetAllComponents(Entity entity, std::vector<const Component*>& components) const;
    /**
     * @brief Collects mutable components currently owned by an entity.
     * @param entity Entity whose components are collected.
     * @param components Receives pointers to the entity's components.
     */
    void GetAllComponents(Entity entity, std::vector<Component*>& components);

    template <typename T>
    bool HasComponent(Entity entity) const {
        return GetComponentReadOnly<T>(entity) != nullptr;
    }

    template <typename T>
    EntityComponentView<T> GetEntityComponentView() {
        EcsComponentArray<T>* array = GetArray<T>();
        if (!array) {
            return {};
        }
        return array->GetEntityComponentView();
    }

private:
    // both indexed by Entity::index
    std::vector<std::uint32_t> generations; // bumped when the entity at that index is deleted
    std::vector<std::string> names;
    std::vector<ECS_RID> freeRuntimeIds;

    std::vector<std::unique_ptr<IEcsComponentArray>> componentArrays;
    
    static uint32_t NextComponentTypeId() {
        static uint32_t nextTypeId = 0;
        return nextTypeId++;
    }

    template <typename T>
    static uint32_t GetComponentTypeId() {
        // Type IDs are shared by all warehouses, independent of allocated arrays.
        static const uint32_t typeId = NextComponentTypeId();
        return typeId;
    }

    template <typename T>
    EcsComponentArray<T> * GetArray() {
        uint32_t typeId = GetComponentTypeId<T>();
        if (typeId >= componentArrays.size()) {
            return nullptr;
        }
        return static_cast<EcsComponentArray<T> *>(componentArrays[typeId].get());
    }
    template <typename T>
    const EcsComponentArray<T> * GetArrayReadOnly() const {
        uint32_t typeId = GetComponentTypeId<T>();
        if (typeId >= componentArrays.size()) {
            return nullptr;
        }
        return static_cast<const EcsComponentArray<T> *>(componentArrays[typeId].get());
    }

    template <typename T>
    void TryAddComponentArray() {
        uint32_t typeId = GetComponentTypeId<T>();
        if (typeId >= componentArrays.size()) {
            componentArrays.resize(typeId + 1);
        }
        if (!componentArrays[typeId]) {
            componentArrays[typeId] = std::make_unique<EcsComponentArray<T>>();
        }
        // component array already exists
    }
};

} // namespace falling
