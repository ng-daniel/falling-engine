#include "engine/ecs/ecs_manager.h"

#include "engine/ecs/components/transform.h"
#include "engine/debug/logger.h"
#include "engine/utils/uuid.h"

#include <unordered_set>

namespace falling {

/**
 * @brief Creates a brand new entity and returns it
 * 
 * @return Entity 
 */
const Entity * EcsManager::CreateEntity() {
	return warehouse.CreateEntityNew();
}
const Entity * EcsManager::CreateEntity(UUID entityId, std::string name) {
	return warehouse.CreateEntityFromScene(entityId, name);
}

/**
 * @brief Queues an entity and its components for removal.
 * 
 * @param entity 
 */
void EcsManager::DestroyEntity(Entity entity) {
	if (!warehouse.IsAlive(entity)) {
		return;
	}
	pendingRemovals.push_back({entity.entityId, entity.entityRuntimeIdx, nullptr});
}

void EcsManager::FlushRemovals() {
	if (flushingRemovals) {
		return;
	}
	flushingRemovals = true;
	for (size_t i = 0; i < pendingRemovals.size(); ++i) {
		const PendingRemoval removal = pendingRemovals[i];
		Entity* current = warehouse.FindEntity(removal.entityId);
		if (!current || current->entityRuntimeIdx != removal.entityRuntimeIdx) {
			continue;
		}
		const Entity entity = *current;
		if (removal.removeComponent) {
			removal.removeComponent(*this, entity);
		} else {
			DestroyEntityNow(entity);
		}
	}
	pendingRemovals.clear();
	flushingRemovals = false;
}

void EcsManager::DestroyEntityNow(Entity entity) {
	std::vector<Component*> components;
	warehouse.GetAllComponents(entity, components);
	for (Component* component : components) {
		componentRegistry.OnDestroy(entity, *component);
	}

	// Keep surviving entities from retaining references to a deleted parent or
	// sibling. Children become detached root-level entities.
	Transform* transform = warehouse.GetComponent<Transform>(entity);
	if (transform) {
		DetachEntity(entity);
		while (transform->firstChildEntityId != INVALID_UUID) {
			Entity* child = warehouse.FindEntity(transform->firstChildEntityId);
			if (!child) {
				transform->firstChildEntityId = INVALID_UUID;
				transform->firstChildRid = INVALID_ECS_RID;
				break;
			}
			DetachEntity(*child);
		}
	}
	warehouse.DeleteEntity(entity);
}

/**
 * @brief Checks if an entity is alive/valid by asking the warehouse
 * 
 * @param entity 
 * @return true 
 * @return false 
 */
bool EcsManager::IsEntityAlive(const Entity& entity) const {
	return warehouse.IsAlive(entity);
}

/**
 * @brief Returns ptr to requested entity via UUID
 * 
 * @param entityId 
 * @return Entity* 
 */
Entity * EcsManager::GetEntity(UUID entityId) {
	return warehouse.FindEntity(entityId);
}
Entity * EcsManager::GetEntity(ECS_RID entityRid) {
	return warehouse.FindEntityByRuntimeId(entityRid);
}
const Entity * EcsManager::GetEntity(UUID entityId) const {
	return warehouse.FindEntityReadOnly(entityId);
}

void EcsManager::RegisterComponents() {
	// componentRegistry.RegisterSerialization<Transform>(
	// 	TransformSerializer::Serialize,
	// 	TransformSerializer::Deserialize
	// );
}

/**
 * @brief Remove an entity from its parent and sibling relationships
 * 
 * @param entity 
 */
void EcsManager::DetachEntity(Entity& entity) {
	Transform* transform = warehouse.GetComponent<Transform>(entity);
	if (!transform || transform->parentEntityId == INVALID_UUID) {
		return;
	}

	Entity* parent = warehouse.FindEntity(transform->parentEntityId);
	Transform* parentTransform = parent ? warehouse.GetComponent<Transform>(*parent) : nullptr;
	Entity* nextSibling = warehouse.FindEntity(transform->nextSiblingEntityId);
	Transform* nextSiblingTransform = nextSibling
		? warehouse.GetComponent<Transform>(*nextSibling)
		: nullptr;
	Entity* prevSibling = warehouse.FindEntity(transform->prevSiblingEntityId);
	Transform* prevSiblingTransform = prevSibling
		? warehouse.GetComponent<Transform>(*prevSibling)
		: nullptr;

	const bool isOnlyChild = transform->nextSiblingEntityId == entity.entityId &&
		transform->prevSiblingEntityId == entity.entityId;
	if (parentTransform && parentTransform->firstChildEntityId == entity.entityId) {
		parentTransform->firstChildEntityId = isOnlyChild ? INVALID_UUID : transform->nextSiblingEntityId;
		parentTransform->firstChildRid = isOnlyChild ? INVALID_ECS_RID : transform->nextSiblingRid;
	}

	if (!isOnlyChild) {
		if (nextSiblingTransform) {
			nextSiblingTransform->prevSiblingEntityId = transform->prevSiblingEntityId;
		}
		if (prevSiblingTransform) {
			prevSiblingTransform->nextSiblingEntityId = transform->nextSiblingEntityId;
			prevSiblingTransform->nextSiblingRid = transform->nextSiblingRid;
		}
	}

	transform->parentEntityId = INVALID_UUID;
	transform->parentRid = INVALID_ECS_RID;
	transform->nextSiblingEntityId = INVALID_UUID;
	transform->nextSiblingRid = INVALID_ECS_RID;
	transform->prevSiblingEntityId = INVALID_UUID;
	transform->SetDirty();
}

void EcsManager::Parent(Entity& parent, Entity& child) {
	Transform* parentTransform = warehouse.GetComponent<Transform>(parent);
	Transform* childTransform = warehouse.GetComponent<Transform>(child);
	if (!parentTransform || !childTransform || parent.entityId == child.entityId) {
		// no op bad input case
		return;
	}

	// Walking upward from the prospective parent detects both a descendant
	// relationship and pre-existing corruption that would otherwise loop.
	std::unordered_set<UUID> visited;
	for (Entity* ancestor = &parent; ancestor && visited.insert(ancestor->entityId).second;) {
		if (ancestor->entityId == child.entityId) {
			return;
		}
		Transform* ancestorTransform = warehouse.GetComponent<Transform>(*ancestor);
		ancestor = ancestorTransform && ancestorTransform->parentEntityId != INVALID_UUID
			? warehouse.FindEntity(ancestorTransform->parentEntityId)
			: nullptr;
	}

	DetachEntity(child);
	childTransform->parentEntityId = parent.entityId;
	childTransform->parentRid = parent.entityRuntimeIdx;
	childTransform->SetDirty();

	// resolve sibling relationships and first child reference for the parent

	if (parentTransform->firstChildEntityId == INVALID_UUID) {
		parentTransform->firstChildEntityId = child.entityId;
		parentTransform->firstChildRid = child.entityRuntimeIdx;
		childTransform->nextSiblingEntityId = child.entityId;
		childTransform->nextSiblingRid = child.entityRuntimeIdx;
		childTransform->prevSiblingEntityId = child.entityId;
	} else {

		// insert sibling at tail of circular linked list of siblings
		
		UUID siblingHeadId = parentTransform->firstChildEntityId;
		Entity* siblingHead = warehouse.FindEntity(siblingHeadId);
		Transform* siblingHeadTransform = siblingHead
			? warehouse.GetComponent<Transform>(*siblingHead)
			: nullptr;
		if (!siblingHeadTransform) {
			parentTransform->firstChildEntityId = child.entityId;
			parentTransform->firstChildRid = child.entityRuntimeIdx;
			childTransform->nextSiblingEntityId = child.entityId;
			childTransform->nextSiblingRid = child.entityRuntimeIdx;
			childTransform->prevSiblingEntityId = child.entityId;
			return;
		}
		UUID siblingTailId = siblingHeadTransform->prevSiblingEntityId;
		Entity* siblingTail = warehouse.FindEntity(siblingTailId);
		Transform* siblingTailTransform = siblingTail
			? warehouse.GetComponent<Transform>(*siblingTail)
			: nullptr;
		if (!siblingTailTransform) {
			parentTransform->firstChildEntityId = child.entityId;
			parentTransform->firstChildRid = child.entityRuntimeIdx;
			childTransform->nextSiblingEntityId = child.entityId;
			childTransform->nextSiblingRid = child.entityRuntimeIdx;
			childTransform->prevSiblingEntityId = child.entityId;
			return;
		}
		siblingTailTransform->nextSiblingEntityId = child.entityId;
		siblingTailTransform->nextSiblingRid = child.entityRuntimeIdx;
		childTransform->prevSiblingEntityId = siblingTailId;
		siblingHeadTransform->prevSiblingEntityId = child.entityId;
		childTransform->nextSiblingEntityId = siblingHeadId;
		childTransform->nextSiblingRid = siblingHead->entityRuntimeIdx;
	}
}

void EcsManager::UnParent(Entity& child) {
	DetachEntity(child);
}

/**
 * @brief Computes the world matrix of a live entity
 *
 * @param entityRuntimeIdx runtime id from live storage (e.g. a component view)
 * @return glm::mat4
 */
glm::mat4 EcsManager::ComputeWorldMatrix(ECS_RID entityRuntimeIdx) {
	const Transform * transform = warehouse.GetComponentByRuntimeId<Transform>(entityRuntimeIdx);
	if (!transform) {
		throw std::runtime_error("Local transform not found for entity");
	}
	glm::mat4 worldMatrix = transform->GetMatrix();
	while (transform->parentEntityId != INVALID_UUID) {
		// FindEntity succeeding means the parent is alive, so skip the second liveness check
		const Entity * parentEntity = warehouse.FindEntity(transform->parentEntityId);
		if (!parentEntity) {
			throw std::runtime_error("Parent entity not found for entity");
		}
		transform = warehouse.GetComponentByRuntimeId<Transform>(parentEntity->entityRuntimeIdx);
		if (!transform) {
			throw std::runtime_error("Parent transform not found for entity");
		}
		worldMatrix = Transform::ComposeTransforms(transform->GetMatrix(), worldMatrix);
	}
	return worldMatrix;
}

Entity* EcsManager::GetParent(Entity& child) {
	Transform* childTransform = warehouse.GetComponent<Transform>(child);
	if (!childTransform) {
		return nullptr;
	}
	UUID parentId = childTransform->parentEntityId;
	if (parentId == 0) {
		return nullptr;
	}
	return warehouse.FindEntity(parentId);
}

std::vector<Entity*> EcsManager::GetChildren(Entity& parent) {
	std::vector<Entity*> children;
	Transform* parentTransform = warehouse.GetComponent<Transform>(parent);
	if (!parentTransform) {
		return children;
	}
	UUID childId = parentTransform->firstChildEntityId;
	if (childId == 0) {
		return children;
	}
	do {
		Entity* child = warehouse.FindEntity(childId);
		if (!child) {
			break;
		}
		children.push_back(child);
		Transform* childTransform = warehouse.GetComponent<Transform>(*child);
		if (!childTransform) {
			break;
		}
		childId = childTransform->nextSiblingEntityId;
	} while (childId != parentTransform->firstChildEntityId);
	return children;
}

void EcsManager::SetScene(Entity& entity) {
	warehouse.SetScene(entity);
}

UUID EcsManager::GetScene() {
	return warehouse.GetRootEntityId();
}

} // namespace falling
