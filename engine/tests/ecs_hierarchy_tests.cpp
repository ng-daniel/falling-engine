#include "engine/ecs/components/transform.h"
#include "engine/ecs/ecs_manager.h"
#include "engine/ecs/tfops.h"

#include <cassert>
#include <cmath>

#include "engine/debug/logger.h"

using namespace falling;

namespace {
Transform& TransformOf(EcsManager& manager, Entity entity) {
    Transform* transform = manager.GetComponent<Transform>(entity);
    assert(transform);
    return *transform;
}

bool Near(float left, float right) {
    return std::abs(left - right) < 0.0001f;
}

void TestSingleChildAndUnparent() {
    EcsManager manager;
    Entity parent = manager.CreateEntity();
    Entity child = manager.CreateEntity();

    manager.Parent(parent, child);
    assert(TransformOf(manager, parent).firstChild == child);
    assert(TransformOf(manager, child).parent == parent);
    assert(TransformOf(manager, child).nextSibling == child);
    assert(TransformOf(manager, child).prevSibling == child);

    manager.UnParent(child);
    assert(TransformOf(manager, parent).firstChild == Entity{});
    assert(TransformOf(manager, child).parent == Entity{});
    assert(TransformOf(manager, child).nextSibling == Entity{});
    assert(TransformOf(manager, child).prevSibling == Entity{});
}

void TestSiblingInsertionAndReparenting() {
    EcsManager manager;
    Entity firstParent = manager.CreateEntity();
    Entity secondParent = manager.CreateEntity();
    Entity first = manager.CreateEntity();
    Entity second = manager.CreateEntity();
    Entity third = manager.CreateEntity();

    manager.Parent(firstParent, first);
    manager.Parent(firstParent, second);
    manager.Parent(firstParent, third);

    assert(TransformOf(manager, first).nextSibling == second);
    assert(TransformOf(manager, first).prevSibling == third);
    assert(TransformOf(manager, second).nextSibling == third);
    assert(TransformOf(manager, second).prevSibling == first);
    assert(TransformOf(manager, third).nextSibling == first);
    assert(TransformOf(manager, third).prevSibling == second);

    manager.Parent(secondParent, second);
    assert(TransformOf(manager, first).nextSibling == third);
    assert(TransformOf(manager, first).prevSibling == third);
    assert(TransformOf(manager, third).nextSibling == first);
    assert(TransformOf(manager, third).prevSibling == first);
    assert(TransformOf(manager, secondParent).firstChild == second);
    assert(TransformOf(manager, second).parent == secondParent);

    // removing the head child moves the parent's first-child link to the next sibling
    manager.UnParent(first);
    assert(TransformOf(manager, firstParent).firstChild == third);
}

void TestDestroyedEntityLinksAreClearedBeforeRidReuse() {
    EcsManager manager;
    Entity parent = manager.CreateEntity();
    Entity child = manager.CreateEntity();
    Entity firstGrandchild = manager.CreateEntity();
    Entity secondGrandchild = manager.CreateEntity();
    manager.Parent(parent, child);
    manager.Parent(child, firstGrandchild);
    manager.Parent(child, secondGrandchild);

    manager.DestroyEntity(child);
    manager.FlushRemovals();

    // a new entity can now take the destroyed child's runtime id
    Entity reused = manager.CreateEntity();
    assert(reused.index == child.index);

    assert(TransformOf(manager, parent).firstChild == Entity{});
    assert(TransformOf(manager, firstGrandchild).parent == Entity{});
    assert(TransformOf(manager, secondGrandchild).parent == Entity{});
    assert(TransformOf(manager, reused).parent == Entity{});
    assert(TransformOf(manager, reused).firstChild == Entity{});
    assert(TransformOf(manager, firstGrandchild).nextSibling == Entity{});
    assert(TransformOf(manager, secondGrandchild).nextSibling == Entity{});
}

void TestSyncUpdatesEveryChildOfAMovedParent() {
    EcsManager manager;
    Entity scene = manager.CreateEntity();
    Entity parent = manager.CreateEntity();
    manager.Parent(scene, parent);
    Entity children[3] = {manager.CreateEntity(), manager.CreateEntity(), manager.CreateEntity()};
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
    Entity parent = manager.CreateEntity();
    Entity child = manager.CreateEntity();

    manager.Parent(parent, child);
    manager.Parent(child, parent);
    manager.Parent(parent, parent);

    assert(TransformOf(manager, parent).parent == Entity{});
    assert(TransformOf(manager, parent).firstChild == child);
    assert(TransformOf(manager, child).parent == parent);

    // "no entity" and destroyed entities are ignored too
    Entity destroyed = manager.CreateEntity();
    manager.DestroyEntity(destroyed);
    manager.FlushRemovals();
    for (const Entity dead : {destroyed, Entity{}}) {
        manager.Parent(dead, child);
        manager.Parent(parent, dead);
        manager.UnParent(dead);
        assert(manager.GetParent(dead) == Entity{});
        assert(manager.GetChildren(dead).empty());
    }
    assert(manager.GetParent(parent) == Entity{});
    assert(manager.GetParent(child) == parent);
    assert(manager.GetChildren(parent) == std::vector<Entity>{child});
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
