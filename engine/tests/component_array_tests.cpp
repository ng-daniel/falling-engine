#include "falling/entities/entity_warehouse.h"
#include "falling/entities/components/transform.h"

#include <cassert>

using namespace falling;

namespace {
struct FirstComponent : Component {
    int value = 0;
    std::string GetType() const override { return "FirstComponent"; }
};

struct SecondComponent : Component {
    int value = 0;
    std::string GetType() const override { return "SecondComponent"; }
};

void TestQueriesBeforeCreation() {
    EntityWarehouse warehouse;
    Entity entity = warehouse.CreateEntityNew();
    const EntityWarehouse& readOnly = warehouse;

    assert(warehouse.GetComponent<FirstComponent>(entity) == nullptr);
    assert(readOnly.GetComponentReadOnly<SecondComponent>(entity) == nullptr);

    // Create the higher-ID array first, leaving a gap for the first type.
    warehouse.AddComponent<SecondComponent>(entity)->value = 22;
    assert(!readOnly.HasComponent<FirstComponent>(entity));
    assert(warehouse.GetEntityComponentView<FirstComponent>().empty());
    warehouse.RemoveComponent<FirstComponent>(entity);
    warehouse.AddComponent<FirstComponent>(entity)->value = 11;

    assert(readOnly.GetComponentReadOnly<FirstComponent>(entity)->value == 11);
    assert(readOnly.GetComponentReadOnly<SecondComponent>(entity)->value == 22);
    warehouse.RemoveComponent<FirstComponent>(entity);
    assert(!readOnly.HasComponent<FirstComponent>(entity));
    assert(readOnly.GetComponentReadOnly<SecondComponent>(entity)->value == 22);
}

void TestSeparateWarehouses() {
    EntityWarehouse first;
    EntityWarehouse second;
    Entity firstEntity = first.CreateEntityNew();
    Entity secondEntity = second.CreateEntityNew();

    first.AddComponent<FirstComponent>(firstEntity)->value = 1;
    first.AddComponent<SecondComponent>(firstEntity)->value = 2;
    second.AddComponent<SecondComponent>(secondEntity)->value = 3;
    assert(second.GetComponent<FirstComponent>(secondEntity) == nullptr);
    second.AddComponent<FirstComponent>(secondEntity)->value = 4;

    assert(first.GetComponent<FirstComponent>(firstEntity)->value == 1);
    assert(first.GetComponent<SecondComponent>(firstEntity)->value == 2);
    assert(second.GetComponent<FirstComponent>(secondEntity)->value == 4);
    assert(second.GetComponent<SecondComponent>(secondEntity)->value == 3);
    second.DeleteEntity(secondEntity);
    assert(first.GetComponent<FirstComponent>(firstEntity)->value == 1);
}

void TestPagedDenseGrowthAndMappings() {
    EntityWarehouse warehouse;
    const Entity first = warehouse.CreateEntityNew();
    const Entity second = warehouse.CreateEntityNew();
    FirstComponent* firstComponent = warehouse.AddComponent<FirstComponent>(first);
    FirstComponent* secondComponent = warehouse.AddComponent<FirstComponent>(second);
    firstComponent->value = 1;
    secondComponent->value = 2;
    Transform* firstTransform = warehouse.GetComponent<Transform>(first);
    assert(firstTransform);

    Entity lastAdded = second;
    size_t visited = 0;
    auto initialView = warehouse.GetEntityComponentView<FirstComponent>();
    for (auto [entity, component] : initialView) {
        if (entity == first) {
            for (int i = 0; i < 600; ++i) {
                lastAdded = warehouse.CreateEntityNew();
                warehouse.AddComponent<FirstComponent>(lastAdded)->value = 1000 + i;
            }
            component.value = 41;
        }
        ++visited;
    }

    assert(visited == 2);
    assert(initialView.size() == 2);
    assert(firstComponent == warehouse.GetComponent<FirstComponent>(first));
    assert(secondComponent == warehouse.GetComponent<FirstComponent>(second));
    assert(firstTransform == warehouse.GetComponent<Transform>(first));
    assert(firstComponent->value == 41);
    assert(secondComponent->value == 2);

    auto fullView = warehouse.GetEntityComponentView<FirstComponent>();
    assert(fullView.size() == 602);
    for (auto [entity, component] : fullView) {
        assert(warehouse.GetComponent<FirstComponent>(entity) == &component);
    }

    warehouse.RemoveComponent<FirstComponent>(second);
    assert(!warehouse.GetComponent<FirstComponent>(second));
    assert(warehouse.GetComponent<FirstComponent>(lastAdded)->value == 1599);
    auto afterRemoval = warehouse.GetEntityComponentView<FirstComponent>();
    assert(afterRemoval.size() == 601);
    for (auto [entity, component] : afterRemoval) {
        assert(warehouse.GetComponent<FirstComponent>(entity) == &component);
    }
}

void TestHandlesDoNotOutliveTheirEntity() {
    EntityWarehouse warehouse;
    const Entity old = warehouse.CreateEntityNew();
    warehouse.AddComponent<FirstComponent>(old)->value = 1;
    warehouse.SetName(old, "old");
    assert(warehouse.GetName(old) == "old");
    warehouse.DeleteEntity(old);

    const Entity reused = warehouse.CreateEntityNew();
    assert(reused.index == old.index);
    assert(reused != old);
    assert(warehouse.GetName(reused).empty());
    warehouse.AddComponent<FirstComponent>(reused)->value = 2;
    warehouse.SetName(reused, "reused");

    // nothing done through the old handle, or through Entity{}, reaches the new entity
    for (const Entity dead : {old, Entity{}}) {
        assert(!warehouse.IsAlive(dead));
        assert(!warehouse.GetComponent<FirstComponent>(dead));
        assert(!warehouse.HasComponent<FirstComponent>(dead));
        assert(!warehouse.AddComponent<SecondComponent>(dead));
        std::vector<Component*> components;
        warehouse.GetAllComponents(dead, components);
        assert(components.empty());
        assert(warehouse.GetName(dead).empty());
        warehouse.SetName(dead, "dead");
        warehouse.RemoveComponent<FirstComponent>(dead);
        warehouse.DeleteEntity(dead);
    }
    assert(warehouse.IsAlive(reused));
    assert(warehouse.GetComponent<FirstComponent>(reused)->value == 2);
    assert(warehouse.GetName(reused) == "reused");
}
}

int main() {
    TestHandlesDoNotOutliveTheirEntity();
    TestQueriesBeforeCreation();
    TestSeparateWarehouses();
    TestPagedDenseGrowthAndMappings();
}
