#include "falling/entities/entity.h"
#include "falling/entities/entity_warehouse.h"
#include <string>
#include <utility>
#include "falling/entities/components/transform.h"

namespace falling {

/**
 * @brief Initializes brand new entity
 * 
 * @return Entity 
 */
Entity EntityWarehouse::CreateEntityNew() {
    Entity entity;
    if (!freeRuntimeIds.empty()) {
        entity.index = freeRuntimeIds.back();
        freeRuntimeIds.pop_back();
    } else {
        entity.index = static_cast<EntityIndex>(generations.size());
        generations.push_back(0);
        names.emplace_back();
    }
    entity.generation = generations[entity.index];

    // add transform by default
    AddComponent<Transform>(entity);

    return entity;
}

/**
 * @brief Deletes an entity and all of its components
 * 
 * @param entity 
 */
void EntityWarehouse::DeleteEntity(Entity entity) {
    if (!IsAlive(entity)) {
        return;
    }    
    RemoveAllComponents(entity);
    generations[entity.index]++;
    names[entity.index].clear();
    freeRuntimeIds.push_back(entity.index);
}

void EntityWarehouse::SetName(Entity entity, std::string name) {
    if (IsAlive(entity)) {
        names[entity.index] = std::move(name);
    }
}

std::string EntityWarehouse::GetName(Entity entity) const {
    return IsAlive(entity) ? names[entity.index] : std::string();
}

/**
 * @brief Loop through all component arrays and delete the
 * component associated with the given entity if int exists
 * 
 * @param entity 
 */
void EntityWarehouse::RemoveAllComponents(Entity entity) {
    for (auto& array : componentArrays) {
        if (array) {
            array->DeleteComponent(entity.index);
        }
    }
}

/**
 * @brief Gets all components
 * 
 * @param entity 
 * @param components 
 *
 * @details Iterate over each component array, if entity has component there, add it to the components vector
 * component vector is readonly, getallcomponents should not be used for modifying stuff
 */
void EntityWarehouse::GetAllComponents(Entity entity, std::vector<const Component*>& components) const {
    if (!IsAlive(entity)) {
        return;
    }
    int numComponentTypes = componentArrays.size();
    for (int i = 0; i < numComponentTypes; i++) {
        auto& array = componentArrays[i];
        if (array) {
            const Component* component = array->GetComponent(entity.index);
            if (component) {
                components.push_back(component);
            }
        }
    }
}

void EntityWarehouse::GetAllComponents(Entity entity, std::vector<Component*>& components) {
    if (!IsAlive(entity)) {
        return;
    }
    for (auto& array : componentArrays) {
        if (array) {
            if (Component* component = array->GetComponent(entity.index)) {
                components.push_back(component);
            }
        }
    }
}

} // namespace falling
