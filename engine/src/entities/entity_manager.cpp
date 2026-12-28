#include "falling/entities/entity_manager.h"

#include "falling/entities/components/transform.h"

#include <stdexcept>

namespace falling {

/**
 * @brief Creates a brand new entity and returns it
 * 
 * @return Entity 
 */
Entity EntityManager::CreateEntity() {
	return warehouse.CreateEntityNew();
}

/**
 * @brief Adds an entity to the deletion queue, which is executed at
 * the end of a frame.
 * 
 * @param entity 
 */
void EntityManager::DestroyEntity(Entity entity) {
	if (!warehouse.IsAlive(entity)) {
		return;
	}
	pendingRemovals.push_back({entity, nullptr});
}

/**
 * @brief Executes the deletion queue at the end of a frame.
 * 
 */
void EntityManager::FlushRemovals() {
	if (flushingRemovals) {
		return;
	}
	flushingRemovals = true;
	for (size_t i = 0; i < pendingRemovals.size(); ++i) {
		const PendingRemoval removal = pendingRemovals[i];
		if (!warehouse.IsAlive(removal.entity)) {
			continue;
		}
		if (removal.removeComponent) {
			removal.removeComponent(*this, removal.entity);
		} else {
			DestroyEntityNow(removal.entity);
		}
	}
	pendingRemovals.clear();
	flushingRemovals = false;
}

/**
 * @brief Instantly destroys and frees entities, including its children.
 * Primarily used by FlushRemovals.
 * 
 * @param entity 
 */
void EntityManager::DestroyEntityNow(Entity entity) {
	std::vector<Component*> components;
	warehouse.GetAllComponents(entity, components);
	for (Component* component : components) {
		componentRegistry.OnDestroy(entity, *component);
	}
	for (Transform* transform = warehouse.GetComponent<Transform>(entity);
		transform && warehouse.HasComponent<Transform>(transform->firstChild);
		transform = warehouse.GetComponent<Transform>(entity)) {
		DestroyEntityNow(transform->firstChild);
	}
	DetachEntity(entity);
	warehouse.DeleteEntity(entity);
}

bool EntityManager::IsEntityAlive(Entity entity) const {
	return warehouse.IsAlive(entity);
}

/**
 * @brief Remove an entity from its parent and sibling relationships
 * 
 * @param entity 
 */
void EntityManager::DetachEntity(Entity entity) {
	Transform* transform = warehouse.GetComponent<Transform>(entity);
	if (!transform || transform->parent == Entity{}) {
		return;
	}

	const bool isOnlyChild = transform->nextSibling == entity;
	Transform* parentTransform = warehouse.GetComponent<Transform>(transform->parent);
	if (parentTransform && parentTransform->firstChild == entity) {
		parentTransform->firstChild = isOnlyChild ? Entity{} : transform->nextSibling;
	}

	if (!isOnlyChild) {
		if (Transform* next = warehouse.GetComponent<Transform>(transform->nextSibling)) {
			next->prevSibling = transform->prevSibling;
		}
		if (Transform* prev = warehouse.GetComponent<Transform>(transform->prevSibling)) {
			prev->nextSibling = transform->nextSibling;
		}
	}

	transform->parent = Entity{};
	transform->nextSibling = Entity{};
	transform->prevSibling = Entity{};
	transform->SetDirty();
}

void EntityManager::Parent(Entity parent, Entity child) {
	Transform* parentTransform = warehouse.GetComponent<Transform>(parent);
	Transform* childTransform = warehouse.GetComponent<Transform>(child);
	if (!parentTransform || !childTransform) {
		// no op bad input case
		return;
	}

	// the child can't be the parent itself or one of its ancestors
	for (const Transform* ancestor = parentTransform; ancestor;
		ancestor = warehouse.GetComponent<Transform>(ancestor->parent)) {
		if (ancestor == childTransform) {
			return;
		}
	}

	DetachEntity(child);
	childTransform->parent = parent;
	childTransform->SetDirty();

	// resolve sibling relationships and first child reference for the parent

	const Entity head = parentTransform->firstChild;
	Transform* headTransform = warehouse.GetComponent<Transform>(head);
	const Entity tail = headTransform ? headTransform->prevSibling : Entity{};
	Transform* tailTransform = warehouse.GetComponent<Transform>(tail);
	if (!tailTransform) {
		parentTransform->firstChild = child;
		childTransform->nextSibling = child;
		childTransform->prevSibling = child;
		return;
	}

	// insert sibling at tail of circular linked list of siblings
	tailTransform->nextSibling = child;
	childTransform->prevSibling = tail;
	headTransform->prevSibling = child;
	childTransform->nextSibling = head;
}

void EntityManager::UnParent(Entity child) {
	DetachEntity(child);
}

/**
 * @brief Computes the world matrix of a live entity
 *
 * @param index index of a live entity (e.g. from a component view)
 * @return glm::mat4
 */
glm::mat4 EntityManager::ComputeWorldMatrix(EntityIndex index) {
	const Transform * transform = warehouse.GetComponentUnchecked<Transform>(index);
	if (!transform) {
		throw std::runtime_error("Local transform not found for entity");
	}
	glm::mat4 worldMatrix = transform->GetMatrix();
	while (transform->parent != Entity{}) {
		transform = warehouse.GetComponentUnchecked<Transform>(transform->parent.index);
		if (!transform) {
			throw std::runtime_error("Parent transform not found for entity");
		}
		worldMatrix = Transform::ComposeTransforms(transform->GetMatrix(), worldMatrix);
	}
	return worldMatrix;
}

Entity EntityManager::GetParent(Entity child) {
	const Transform* transform = warehouse.GetComponent<Transform>(child);
	return transform ? transform->parent : Entity{};
}

std::vector<Entity> EntityManager::GetChildren(Entity parent) {
	std::vector<Entity> children;
	const Transform* parentTransform = warehouse.GetComponent<Transform>(parent);
	if (!parentTransform) {
		return children;
	}
	Entity child = parentTransform->firstChild;
	while (const Transform* transform = warehouse.GetComponent<Transform>(child)) {
		children.push_back(child);
		child = transform->nextSibling;
		if (child == parentTransform->firstChild) {
			break;
		}
	}
	return children;
}

} // namespace falling
