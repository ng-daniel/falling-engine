#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/ecs/components/component.h"
#include "engine/ecs/ecs_structures.h"
#include "engine/ecs/ecs_component_array.h"

namespace falling {

/**
 * @brief Manages create, read, and deletion of entities
 * and their associated components in the ECS.
 */
class EcsWarehouse {
public:
    const Entity * CreateEntityNew();
    const Entity * CreateEntityFromScene(UUID entityId, std::string name);
    void DeleteEntity(Entity entity);
    bool IsAlive(const Entity& entity) const;
    Entity * FindEntity(UUID entityId);
    const Entity * FindEntityReadOnly(UUID entityId) const;

    Entity * FindEntityByRuntimeId(ECS_RID runtimeId);

    template <typename T>
    T * AddComponent(const Entity& entity) {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        TryAddComponentArray<T>();
        EcsComponentArray<T> * array = GetArray<T>();
        return array->CreateComponent(entity.entityRuntimeIdx);
    }
    
    template <typename T>
    void RemoveComponent(const Entity& entity) {
        if (!IsAlive(entity)) {
            return;
        }
        EcsComponentArray<T> * array = GetArray<T>();
        if (array) {
            array->DeleteComponent(entity.entityRuntimeIdx);
        }
    }
    void RemoveAllComponents(Entity entity);

    template <typename T>
    T * GetComponent(const Entity& entity) {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        EcsComponentArray<T> * array = GetArray<T>();
        if (array) {
            return array->GetComponent(entity.entityRuntimeIdx);
        }
        return nullptr;
    }
    template <typename T>
    const T * GetComponentReadOnly(const Entity& entity) const {
        if (!IsAlive(entity)) {
            return nullptr;
        }
        const EcsComponentArray<T> * array = GetArrayReadOnly<T>();
        if (array) {
            return array->GetComponentReadOnly(entity.entityRuntimeIdx);
        }
        return nullptr;
    }
    /**
     * @brief Returns the component for a runtime id without the liveness check.
     * Only use with runtime ids taken from live storage (an EntityComponentView,
     * or an Entity just returned by FindEntity).
     */
    template <typename T>
    T * GetComponentByRuntimeId(ECS_RID entityRuntimeIdx) {
        EcsComponentArray<T> * array = GetArray<T>();
        return array ? array->GetComponent(entityRuntimeIdx) : nullptr;
    }
    void GetAllComponents(const Entity& entity, std::vector<const Component*>& components) const;
    /**
     * @brief Collects mutable components currently owned by an entity.
     * @param entity Entity whose components are collected.
     * @param components Receives pointers to the entity's components.
     */
    void GetAllComponents(const Entity& entity, std::vector<Component*>& components);

    template <typename T>
    bool HasComponent(const Entity& entity) const {
        return GetComponentReadOnly<T>(entity) != nullptr;
    }

    /**
     * @brief Access a read only view of all entities
     * 
     * @return const std::unordered_map<UUID, Entity>& 
     */
    const std::unordered_map<UUID, Entity>& GetEntityDump() const {
        return uuidToEntityMap;
    }

    UUID GetRootEntityId() const {
        return rootEntityId;
    }

    void SetScene(Entity& entity) {
        rootEntityId = entity.entityId;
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
    // entity runtime ID assignment
    ECS_RID nextRuntimeId = 0;
    std::vector<ECS_RID> freeRuntimeIds;

    // primary storage maps
    UUID rootEntityId;
    std::unordered_map<UUID, Entity> uuidToEntityMap;
    std::unordered_map<ECS_RID, Entity> runtimeIdToEntityMap;
    std::vector<std::unique_ptr<IEcsComponentArray>> componentArrays;
    
    Entity * CreateEntity(UUID uuid, std::string name);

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
