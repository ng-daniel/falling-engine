#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"

#include <cassert>
#include <cmath>
#include <string>
#include <vector>

#include "falling/debug/logger.h"

using namespace falling;

namespace {
struct DestroyListener : Component {
    std::string GetType() const override { return "DestroyListener"; }
};

Transform& TransformOf(EntityManager& manager, Entity entity) {
    Transform* transform = manager.GetComponent<Transform>(entity);
    assert(transform);
    return *transform;
}

bool Near(float left, float right) {
    return std::abs(left - right) < 0.0001f;
}

void TestSingleChildAndUnparent() {
    EntityManager manager;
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
    EntityManager manager;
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

void TestDestroyRemovesTheWholeSubtree() {
    EntityManager manager;
    Entity root = manager.CreateEntity();
    Entity before = manager.CreateEntity();
    Entity target = manager.CreateEntity();
    Entity after = manager.CreateEntity();
    Entity firstChild = manager.CreateEntity();
    Entity secondChild = manager.CreateEntity();
    Entity grandchild = manager.CreateEntity();
    manager.Parent(root, before);
    manager.Parent(root, target);
    manager.Parent(root, after);
    manager.Parent(target, firstChild);
    manager.Parent(target, secondChild);
    manager.Parent(firstChild, grandchild);

    manager.DestroyEntity(target);
    assert(manager.IsEntityAlive(grandchild)); // nothing happens before the flush
    manager.FlushRemovals();

    for (const Entity dead : {target, firstChild, secondChild, grandchild}) {
        assert(!manager.IsEntityAlive(dead));
    }
    assert((manager.GetChildren(root) == std::vector<Entity>{before, after}));
    assert(TransformOf(manager, before).prevSibling == after);
    assert(TransformOf(manager, after).prevSibling == before);

    // entities reusing the freed indices start without links
    for (int i = 0; i < 4; ++i) {
        const Entity reused = manager.CreateEntity();
        assert(reused.index >= target.index && reused.index <= grandchild.index);
        const Transform& transform = TransformOf(manager, reused);
        assert(transform.parent == Entity{});
        assert(transform.firstChild == Entity{});
        assert(transform.nextSibling == Entity{});
        assert(transform.prevSibling == Entity{});
    }
}

void TestUnparentedChildSurvivesDestroy() {
    EntityManager manager;
    Entity parent = manager.CreateEntity();
    Entity kept = manager.CreateEntity();
    Entity keptChild = manager.CreateEntity();
    Entity other = manager.CreateEntity();
    manager.Parent(parent, kept);
    manager.Parent(parent, other);
    manager.Parent(kept, keptChild);

    // the tree is read at the flush, so this also works after DestroyEntity
    manager.DestroyEntity(parent);
    manager.UnParent(kept);
    manager.FlushRemovals();

    assert(!manager.IsEntityAlive(parent));
    assert(!manager.IsEntityAlive(other));
    assert(manager.IsEntityAlive(kept));
    assert(manager.GetParent(kept) == Entity{});
    assert(manager.GetParent(keptChild) == kept);
}

void TestOnDestroyRunsOnceParentFirst() {
    EntityManager manager;
    Entity parent = manager.CreateEntity();
    Entity rescued = manager.CreateEntity();
    Entity child = manager.CreateEntity();
    Entity grandchild = manager.CreateEntity();
    Entity lateChild;
    std::vector<Entity> destroyed;
    manager.GetComponentRegistry().RegisterLifecycle<DestroyListener>(
        {},
        [&](Entity entity, DestroyListener*) {
            destroyed.push_back(entity);
            const Entity owner = manager.GetParent(entity);
            assert(owner == Entity{} || manager.GetComponent<DestroyListener>(owner));
            if (entity == parent) {
                manager.UnParent(rescued);
                lateChild = manager.CreateEntity();
                manager.Parent(parent, lateChild);
            }
        }
    );
    manager.Parent(parent, rescued);
    manager.Parent(parent, child);
    manager.Parent(child, grandchild);
    for (const Entity entity : {parent, rescued, child, grandchild}) {
        manager.AddComponent<DestroyListener>(entity);
    }

    manager.DestroyEntity(parent);
    manager.DestroyEntity(grandchild);
    manager.DestroyEntity(child);
    manager.FlushRemovals();

    // child and grandchild were queued too, but already died with parent
    assert((destroyed == std::vector<Entity>{parent, child, grandchild}));
    assert(manager.IsEntityAlive(rescued));
    assert(manager.GetParent(rescued) == Entity{});
    assert(lateChild != Entity{} && !manager.IsEntityAlive(lateChild));

    // a child queued before its parent dies first, and still only once
    destroyed.clear();
    Entity secondParent = manager.CreateEntity();
    manager.AddComponent<DestroyListener>(secondParent);
    manager.Parent(secondParent, rescued);
    manager.DestroyEntity(rescued);
    manager.DestroyEntity(secondParent);
    manager.FlushRemovals();
    assert((destroyed == std::vector<Entity>{rescued, secondParent}));
}

void TestSyncUpdatesEveryChildOfAMovedParent() {
    EntityManager manager;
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
    EntityManager manager;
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

void TestGetEntityFromIndex() {
    EntityManager manager;
    const Entity first = manager.CreateEntity();
    assert(manager.GetEntity(first.index) == first);

    manager.DestroyEntity(first);
    manager.FlushRemovals();

    // a reused index returns the new handle, not the destroyed one
    const Entity second = manager.CreateEntity();
    assert(manager.GetEntity(second.index) == second);
    assert(manager.GetEntity(first.index) != first);

    // an index that was never used
    assert(manager.GetEntity(second.index + 100) == Entity{});
}
}

int main() {
    Logger::Info("EntityHierarchyTest", "Running Entity Hierarchy Tests");
    Logger::Info("EntityHierarchyTest", "Running TestSingleChildAndUnparent");
    TestSingleChildAndUnparent();
    Logger::Info("EntityHierarchyTest", "Running TestSiblingInsertionAndReparenting");
    TestSiblingInsertionAndReparenting();
    Logger::Info("EntityHierarchyTest", "Running TestInvalidRelationshipsAreIgnored");
    TestInvalidRelationshipsAreIgnored();
    Logger::Info("EntityHierarchyTest", "Running TestDestroyRemovesTheWholeSubtree");
    TestDestroyRemovesTheWholeSubtree();
    Logger::Info("EntityHierarchyTest", "Running TestUnparentedChildSurvivesDestroy");
    TestUnparentedChildSurvivesDestroy();
    Logger::Info("EntityHierarchyTest", "Running TestOnDestroyRunsOnceParentFirst");
    TestOnDestroyRunsOnceParentFirst();
    Logger::Info("EntityHierarchyTest", "Running TestSyncUpdatesEveryChildOfAMovedParent");
    TestSyncUpdatesEveryChildOfAMovedParent();
    Logger::Info("EntityHierarchyTest", "Running TestGetEntityFromIndex");
    TestGetEntityFromIndex();
    Logger::Info("EntityHierarchyTest", "All Entity Hierarchy Tests Completed");
}
