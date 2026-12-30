#pragma once

#include "falling/entities/components/component.h"
#include "falling/entities/entity_index.h"
#include "falling/entities/entity.h"
#include "falling/entities/entity_warehouse.h"
#include "falling/entities/component_registry.h"
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <glm/mat4x4.hpp>

namespace falling {

struct Transform;

class EntityManager {
public:

    /// ENTITY OPS
    /// ----------------------------------------------

	Entity CreateEntity();

	/**
	 * @brief Deferred entity freeing
	 * 
	 * @param entity 
	 */
	void DestroyEntity(Entity entity);
	void FlushRemovals();
	bool IsEntityAlive(Entity entity) const;

	Entity GetEntity(EntityIndex index) const { return warehouse.GetEntity(index); }

	/** @brief Names are for debugging: empty unless set, and not unique. */
	void SetName(Entity entity, std::string name) { warehouse.SetName(entity, std::move(name)); }
	std::string GetName(Entity entity) const { return warehouse.GetName(entity); }

    /// COMPONENT OPS
    /// pretty self explanatory these ones
    /// ----------------------------------------------

	template <typename T>
	T * AddComponent(Entity entity) {
		T* component = warehouse.AddComponent<T>(entity);
		if (component) {
			componentRegistry.OnCreate(entity, *component);
		}
		return component;
	}
	
	template <typename T>
	T * AddComponent(Entity entity, T initialValue) {
		T* component = warehouse.AddComponent<T>(entity);
		if (component) {
			*component = std::move(initialValue);
			componentRegistry.OnCreate(entity, *component);
		}
		return component;
	}

	template <typename T>
	void RemoveComponent(Entity entity) {
		static_assert(!std::is_same_v<T, Transform>, "You cannot remove a Transform from an entity.");
		if (warehouse.GetComponent<T>(entity)) {
			pendingRemovals.push_back({entity, &RemoveComponentNow<T>});
		}
	}

	template <typename T>
	T * GetComponent(Entity entity) {
		return warehouse.GetComponent<T>(entity);
	}

	/**
	 * @brief Engine use: skips the liveness check for hot loops. Only pass the
	 * index of an entity known to be alive, otherwise use GetComponent.
	 */
	template <typename T>
	T * GetComponentUnchecked(EntityIndex index) {
		return warehouse.GetComponentUnchecked<T>(index);
	}
	
	template <typename T>
	const T * GetComponentReadOnly(Entity entity) const {
		return warehouse.GetComponentReadOnly<T>(entity);
	}
	
	template <typename T>
	bool HasComponent(Entity entity) const {
		return warehouse.HasComponent<T>(entity);
	}

	const ComponentInfo * GetComponentInfo(const std::string& type) const {
		return componentRegistry.GetComponentInfo(type);
	}
	ComponentRegistry& GetComponentRegistry() {
		return componentRegistry;
	}

	void GetAllComponents(Entity entity, std::vector<const Component*>& components) const {
		warehouse.GetAllComponents(entity, components);
	}

	template <typename T>
	EntityComponentView<T> GetEntityComponentView() {
		return warehouse.GetEntityComponentView<T>();
	}

	/// HIERARCHY OPS
	/// ----------------------------------------------

	void Parent(Entity parent, Entity child);
	void UnParent(Entity child);
	
	glm::mat4 ComputeWorldMatrix(EntityIndex index);
	Entity GetParent(Entity child);
	std::vector<Entity> GetChildren(Entity parent);

	/// CAMERA OPS
	/// ----------------------------------------------

	void SetMainCamera(Entity entity) { mainCamera = entity; }
	Entity GetMainCamera() const { return mainCamera; }

private:
	struct PendingRemoval {
		Entity entity;
		void (*removeComponent)(EntityManager&, Entity); // nullptr means destroy the entity
	};

	EntityWarehouse warehouse;
	ComponentRegistry componentRegistry;
	std::vector<PendingRemoval> pendingRemovals;
	bool flushingRemovals = false;
	Entity mainCamera;

	template <typename T>
	static void RemoveComponentNow(EntityManager& entities, Entity entity) {
		if (T* component = entities.warehouse.GetComponent<T>(entity)) {
			entities.componentRegistry.OnDestroy(entity, *component);
			entities.warehouse.RemoveComponent<T>(entity);
		}
	}

	void DestroyEntityNow(Entity entity);
	void DetachEntity(Entity entity);
};

} // namespace falling
