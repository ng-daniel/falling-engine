#pragma once

#include "engine/ecs/components/component.h"
#include "engine/ecs/ecs_runtime_id.h"
#include "engine/ecs/ecs_structures.h"
#include "engine/ecs/ecs_warehouse.h"
#include "engine/ecs/ecs_component_registry.h"
#include <string>
#include <utility>
#include <vector>
#include <glm/mat4x4.hpp>

namespace falling {

class EcsManager {
public:

    /// ENTITY OPS
    /// ----------------------------------------------

	Entity CreateEntity();

	/** @brief Queues an entity for destruction at the next FlushRemovals call. */
	void DestroyEntity(Entity entity);
	/**
	 * @brief Applies queued component and entity removals at a safe point.
	 * Queued entities and components remain accessible until this call.
	 * Component references may be invalidated by the removals.
	 */
	void FlushRemovals();
	bool IsEntityAlive(Entity entity) const;

	/** @brief Names are for debugging: empty unless set, and not unique. */
	void SetName(Entity entity, std::string name) { warehouse.SetName(entity, std::move(name)); }
	std::string GetName(Entity entity) const { return warehouse.GetName(entity); }

    /// COMPONENT OPS
    /// pretty self explanatory these ones
    /// all of them are safe with Entity{} and destroyed entities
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
	T * GetComponentUnchecked(ECS_RID index) {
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
	ECSComponentRegistry& GetComponentRegistry() {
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
	
	glm::mat4 ComputeWorldMatrix(ECS_RID index);
	Entity GetParent(Entity child);
	std::vector<Entity> GetChildren(Entity parent);

	/// CAMERA OPS
	/// ----------------------------------------------

	void SetMainCamera(Entity entity) { mainCamera = entity; }
	Entity GetMainCamera() const { return mainCamera; }

private:
	struct PendingRemoval {
		Entity entity;
		void (*removeComponent)(EcsManager&, Entity); // nullptr means destroy the entity
	};

	EcsWarehouse warehouse;
	ECSComponentRegistry componentRegistry;
	std::vector<PendingRemoval> pendingRemovals;
	bool flushingRemovals = false;
	Entity mainCamera;

	template <typename T>
	static void RemoveComponentNow(EcsManager& ecs, Entity entity) {
		if (T* component = ecs.warehouse.GetComponent<T>(entity)) {
			ecs.componentRegistry.OnDestroy(entity, *component);
			ecs.warehouse.RemoveComponent<T>(entity);
		}
	}

	void DestroyEntityNow(Entity entity);
	void DetachEntity(Entity entity);
};

} // namespace falling
