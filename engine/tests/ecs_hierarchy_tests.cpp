#include "engine/ecs/components/transform.h"
#include "engine/ecs/ecs_manager.h"
#include "engine/ecs/tfops.h"

#include <cassert>
#include <cmath>

#include "engine/debug/logger.h"
#include "engine/utils/uuid.h"

using namespace falling;

namespace {
Transform& TransformOf(EcsManager& manager, Entity entity) {
    Transform* transform = manager.GetComponent<Transform>(entity);
    assert(transform);
    return *transform;
}

ECS_RID RidOf(EcsManager& manager, UUID id) {
    if (id == INVALID_UUID) {
        return INVALID_ECS_RID;
    }
    Entity* entity = manager.GetEntity(id);
    assert(entity);
    return entity->entityRuntimeIdx;
}

// The runtime-id links must always point at the same entities as their UUID twins.
void AssertRidLinksMatch(EcsManager& manager, Entity entity) {
    const Transform& transform = TransformOf(manager, entity);
    assert(transform.parentRid == RidOf(manager, transform.parentEntityId));
    assert(transform.firstChildRid == RidOf(manager, transform.firstChildEntityId));
    assert(transform.nextSiblingRid == RidOf(manager, transform.nextSiblingEntityId));
}

bool Near(float left, float right) {
    return std::abs(left - right) < 0.0001f;
}

void TestSingleChildAndUnparent() {
    EcsManager manager;
    Entity parent = *manager.CreateEntity();
    Entity child = *manager.CreateEntity();

    manager.Parent(parent, child);
    assert(TransformOf(manager, parent).firstChildEntityId == child.entityId);
    assert(TransformOf(manager, child).parentEntityId == parent.entityId);
    assert(TransformOf(manager, child).nextSiblingEntityId == child.entityId);
    assert(TransformOf(manager, child).prevSiblingEntityId == child.entityId);
    AssertRidLinksMatch(manager, parent);
    AssertRidLinksMatch(manager, child);

    manager.UnParent(child);
    assert(TransformOf(manager, parent).firstChildEntityId == INVALID_UUID);
    assert(TransformOf(manager, child).parentEntityId == INVALID_UUID);
    assert(TransformOf(manager, child).nextSiblingEntityId == INVALID_UUID);
    assert(TransformOf(manager, child).prevSiblingEntityId == INVALID_UUID);
    AssertRidLinksMatch(manager, parent);
    AssertRidLinksMatch(manager, child);
}

void TestSiblingInsertionAndReparenting() {
    EcsManager manager;
    Entity firstParent = *manager.CreateEntity();
    Entity secondParent = *manager.CreateEntity();
    Entity first = *manager.CreateEntity();
    Entity second = *manager.CreateEntity();
    Entity third = *manager.CreateEntity();

    manager.Parent(firstParent, first);
    manager.Parent(firstParent, second);
    manager.Parent(firstParent, third);

    assert(TransformOf(manager, first).nextSiblingEntityId == second.entityId);
    assert(TransformOf(manager, first).prevSiblingEntityId == third.entityId);
    assert(TransformOf(manager, second).nextSiblingEntityId == third.entityId);
    assert(TransformOf(manager, second).prevSiblingEntityId == first.entityId);
    assert(TransformOf(manager, third).nextSiblingEntityId == first.entityId);
    assert(TransformOf(manager, third).prevSiblingEntityId == second.entityId);
    for (const Entity& entity : {firstParent, first, second, third}) {
        AssertRidLinksMatch(manager, entity);
    }

    manager.Parent(secondParent, second);
    assert(TransformOf(manager, first).nextSiblingEntityId == third.entityId);
    assert(TransformOf(manager, first).prevSiblingEntityId == third.entityId);
    assert(TransformOf(manager, third).nextSiblingEntityId == first.entityId);
    assert(TransformOf(manager, third).prevSiblingEntityId == first.entityId);
    assert(TransformOf(manager, secondParent).firstChildEntityId == second.entityId);
    assert(TransformOf(manager, second).parentEntityId == secondParent.entityId);
    for (const Entity& entity : {firstParent, secondParent, first, second, third}) {
        AssertRidLinksMatch(manager, entity);
    }

    // removing the head child moves the parent's first-child link to the next sibling
    manager.UnParent(first);
    assert(TransformOf(manager, firstParent).firstChildEntityId == third.entityId);
    for (const Entity& entity : {firstParent, first, third}) {
        AssertRidLinksMatch(manager, entity);
    }
}

void TestDestroyedEntityLinksAreClearedBeforeRidReuse() {
    EcsManager manager;
    Entity parent = *manager.CreateEntity();
    Entity child = *manager.CreateEntity();
    Entity firstGrandchild = *manager.CreateEntity();
    Entity secondGrandchild = *manager.CreateEntity();
    manager.Parent(parent, child);
    manager.Parent(child, firstGrandchild);
    manager.Parent(child, secondGrandchild);

    manager.DestroyEntity(child);
    manager.FlushRemovals();

    // a new entity can now take the destroyed child's runtime id
    Entity reused = *manager.CreateEntity();
    assert(reused.entityRuntimeIdx == child.entityRuntimeIdx);

    assert(TransformOf(manager, parent).firstChildRid == INVALID_ECS_RID);
    for (const Entity& entity : {parent, firstGrandchild, secondGrandchild, reused}) {
        AssertRidLinksMatch(manager, entity);
    }
    assert(TransformOf(manager, firstGrandchild).nextSiblingRid == INVALID_ECS_RID);
    assert(TransformOf(manager, secondGrandchild).nextSiblingRid == INVALID_ECS_RID);
}

void TestSyncUpdatesEveryChildOfAMovedParent() {
    EcsManager manager;
    Entity scene = *manager.CreateEntity();
    manager.SetScene(scene);
    Entity parent = *manager.CreateEntity();
    manager.Parent(scene, parent);
    Entity children[3] = {*manager.CreateEntity(), *manager.CreateEntity(), *manager.CreateEntity()};
    for (Entity& child : children) {
        manager.Parent(parent, child);
        TFOps::SetLocalPosition(TransformOf(manager, child), glm::vec3(1.0f, 0.0f, 0.0f));
    }
    TFOps::UpdateWorldMatrices(manager);

    // only the parent moves; its clean children must still be recomputed
    TFOps::SetLocalPosition(TransformOf(manager, parent), glm::vec3(0.0f, 5.0f, 0.0f));
    assert(Near(TransformOf(manager, children[0]).GetCachedWorldMatrix()[3][1], 0.0f)); // stale before sync
    TFOps::UpdateWorldMatrices(manager);

    for (Entity& child : children) {
        const glm::mat4 world = TransformOf(manager, child).GetCachedWorldMatrix();
        assert(Near(world[3][0], 1.0f));
        assert(Near(world[3][1], 5.0f));
        assert(Near(world[3][2], 0.0f));
    }
}

void TestInvalidRelationshipsAreIgnored() {
    EcsManager manager;
    Entity parent = *manager.CreateEntity();
    Entity child = *manager.CreateEntity();

    manager.Parent(parent, child);
    manager.Parent(child, parent);
    manager.Parent(parent, parent);

    assert(TransformOf(manager, parent).parentEntityId == INVALID_UUID);
    assert(TransformOf(manager, parent).firstChildEntityId == child.entityId);
    assert(TransformOf(manager, child).parentEntityId == parent.entityId);
}
}

int main() {
    Logger::Info("ECSHierarchyTest", "Running ECS Hierarchy Tests");
    Logger::Info("ECSHierarchyTest", "Running TestSingleChildAndUnparent");
    TestSingleChildAndUnparent();
    Logger::Info("ECSHierarchyTest", "Running TestSiblingInsertionAndReparenting");
    TestSiblingInsertionAndReparenting();
    Logger::Info("ECSHierarchyTest", "Running TestInvalidRelationshipsAreIgnored");
    TestInvalidRelationshipsAreIgnored();
    Logger::Info("ECSHierarchyTest", "Running TestDestroyedEntityLinksAreClearedBeforeRidReuse");
    TestDestroyedEntityLinksAreClearedBeforeRidReuse();
    Logger::Info("ECSHierarchyTest", "Running TestSyncUpdatesEveryChildOfAMovedParent");
    TestSyncUpdatesEveryChildOfAMovedParent();
    Logger::Info("ECSHierarchyTest", "All ECS Hierarchy Tests Completed");
}
