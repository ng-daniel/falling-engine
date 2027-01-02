#include "falling/physics/physics_manager.h"
#include "falling/scripting/script_manager.h"
#include "falling/utils/time.h"

#include <cassert>
#include <filesystem>
#include <string>

using namespace falling;

namespace {
// AssetManager requires an existing root; an empty one loads no assets.
std::filesystem::path EmptyAssetRoot() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "falling_engine_script_tests";
    std::filesystem::create_directories(root);
    return root;
}

struct CounterScript : ScriptData {
    int value = 0;
    static inline int creates = 0;
    static inline int updates = 0;
    static inline int destroys = 0;
    static inline int createdValue = 0;
    static inline int destroyedValue = 0;
    static inline float lastDt = 0.0f;

    std::string GetType() const override { return "CounterScript"; }

    static void OnCreate(ScriptContext&, Entity, CounterScript& data) {
        ++CounterScript::creates;
        CounterScript::createdValue = data.value;
    }
    static void OnUpdate(ScriptContext&, Entity, CounterScript& data) {
        ++CounterScript::updates;
        ++data.value;
        CounterScript::lastDt = Time::GetDeltaTime();
    }
    static void OnDestroy(ScriptContext&, Entity, CounterScript& data) {
        ++CounterScript::destroys;
        CounterScript::destroyedValue = data.value;
    }
};

struct OtherScript : ScriptData {
    static inline int updates = 0;
    static inline int destroys = 0;
    std::string GetType() const override { return "OtherScript"; }

    static void OnUpdate(ScriptContext&, Entity, OtherScript&) { ++OtherScript::updates; }
    static void OnDestroy(ScriptContext&, Entity, OtherScript&) { ++OtherScript::destroys; }
};

struct NoOpScript : ScriptData {
    std::string GetType() const override { return "NoOpScript"; }
};

struct CollisionScript : ScriptData {
    int calls = 0;
    Collision last;
    std::string GetType() const override { return "CollisionScript"; }

    static void OnCollisionDetected(ScriptContext&, Entity, CollisionScript& data, const Collision& collision) {
        ++data.calls;
        data.last = collision;
    }
};

static_assert(HasCollisionCallback<CollisionScript>);
static_assert(!HasCollisionCallback<OtherScript>);
static_assert(!HasCollisionCallback<NoOpScript>);

struct ValueComponent : Component {
    int value = 0;
    std::string GetType() const override { return "ValueComponent"; }
};

struct ReferenceScript : ScriptData {
    Entity target;
    int ownValue = -1;
    int targetValue = -1;
    std::string GetType() const override { return "ReferenceScript"; }

    static void OnUpdate(ScriptContext& context, Entity entity, ReferenceScript& data) {
        if (ValueComponent* own = context.entities.GetComponent<ValueComponent>(entity)) {
            data.ownValue = own->value;
        }
        if (ValueComponent* value = context.entities.GetComponent<ValueComponent>(data.target)) {
            data.targetValue = value->value;
        } else {
            data.targetValue = -1;
        }
    }
};

struct RemoveDuringUpdateScript : ScriptData {
    static inline Entity target;
    static inline Entity cleanup;
    static inline int updates = 0;
    static inline int destroys = 0;
    std::string GetType() const override { return "RemoveDuringUpdateScript"; }

    static void OnUpdate(ScriptContext& context, Entity entity, RemoveDuringUpdateScript&) {
        ++updates;
        context.entities.RemoveComponent<RemoveDuringUpdateScript>(entity);
        if (entity != target) {
            context.entities.DestroyEntity(target);
        }
    }

    static void OnDestroy(ScriptContext& context, Entity, RemoveDuringUpdateScript&) {
        ++destroys;
        context.entities.DestroyEntity(cleanup);
    }
};

struct LateRegisteredScript : ScriptData {
    static inline int creates = 0;
    static inline int updates = 0;
    std::string GetType() const override { return "LateRegisteredScript"; }
    static void OnCreate(ScriptContext&, Entity, LateRegisteredScript&) { ++creates; }
    static void OnUpdate(ScriptContext&, Entity, LateRegisteredScript&) { ++updates; }
};

struct AddsScriptOnUpdate : ScriptData {
    static inline int updates = 0;
    bool added = false;
    std::string GetType() const override { return "AddsScriptOnUpdate"; }

    static void OnUpdate(ScriptContext& context, Entity entity, AddsScriptOnUpdate& data) {
        ++updates;
        if (!data.added) {
            data.added = true;
            LateRegisteredScript* added = context.scripts.AddScript<LateRegisteredScript>(entity);
            assert(added);
        }
    }
};

struct TrailingScript : ScriptData {
    static inline int updates = 0;
    std::string GetType() const override { return "TrailingScript"; }
    static void OnUpdate(ScriptContext&, Entity, TrailingScript&) { ++updates; }
};

struct InputScript : ScriptData {
    bool sawKeyDown = false;
    std::string GetType() const override { return "InputScript"; }
    static void OnUpdate(ScriptContext& context, Entity, InputScript& data) {
        data.sawKeyDown = context.input.IsKeyDown(KeyCode::E);
    }
};

void ResetCounters() {
    CounterScript::creates = 0;
    CounterScript::updates = 0;
    CounterScript::destroys = 0;
    CounterScript::createdValue = 0;
    CounterScript::destroyedValue = 0;
    CounterScript::lastDt = 0.0f;
    OtherScript::updates = 0;
    OtherScript::destroys = 0;
}

void TestLifecycleAndDenseUpdates() {
    ResetCounters();
    EntityManager entities;
    const Entity first = entities.CreateEntity();
    const Entity second = entities.CreateEntity();
    {
        AssetManager assets(EmptyAssetRoot());
        InputManager input;
        WindowManager window;
        PhysicsManager physics(entities);
        ScriptManager scripts(entities, assets, input, window, physics);
        const bool counterRegistered = scripts.RegisterScript<CounterScript>();
        const bool otherRegistered = scripts.RegisterScript<OtherScript>();
        assert(counterRegistered);
        assert(otherRegistered);
        assert(!scripts.RegisterScript<CounterScript>());

        CounterScript initial;
        initial.value = 9;
        assert(entities.AddComponent<CounterScript>(first, initial));
        assert(CounterScript::createdValue == 9);
        assert(entities.AddComponent<CounterScript>(second));
        assert(entities.AddComponent<OtherScript>(first));
        assert(CounterScript::creates == 2);
        assert(CounterScript::createdValue == 0);

        Time::Reset();
        Time::Update();
        const float frameDt = Time::GetDeltaTime();
        scripts.UpdateAllScripts();
        assert(CounterScript::updates == 2);
        assert(CounterScript::lastDt == frameDt);
        assert(OtherScript::updates == 1);
        assert(entities.GetComponent<CounterScript>(first)->value == 10);
        assert(entities.GetComponent<CounterScript>(second)->value == 1);

        entities.RemoveComponent<CounterScript>(first);
        assert(CounterScript::destroys == 0);
        assert(entities.GetEntityComponentView<CounterScript>().size() == 2);
        entities.FlushRemovals();
        assert(CounterScript::destroys == 1);
        assert(CounterScript::destroyedValue == 10);
        assert(entities.GetEntityComponentView<CounterScript>().size() == 1);
        entities.DestroyEntity(second);
        assert(entities.IsEntityAlive(second));
        entities.FlushRemovals();
        assert(CounterScript::destroys == 2);
        assert(CounterScript::destroyedValue == 1);
        assert(OtherScript::destroys == 0);
        assert(entities.GetEntityComponentView<CounterScript>().empty());
        entities.DestroyEntity(first);
        entities.FlushRemovals();
        assert(OtherScript::destroys == 1);
    }
    assert(CounterScript::destroys == 2);
}

void TestScriptManagerProxies() {
    ResetCounters();
    EntityManager entities;
    const Entity entity = entities.CreateEntity();
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);

    CounterScript initial;
    initial.value = 4;
    CounterScript* added = scripts.AddScript<CounterScript>(entity, initial);
    assert(added);
    assert(!scripts.RegisterScript<CounterScript>());
    assert(CounterScript::creates == 1);
    assert(CounterScript::createdValue == 4);
    assert(scripts.GetScript<CounterScript>(entity)->value == 4);

    scripts.UpdateAllScripts();
    assert(CounterScript::updates == 1);
    assert(scripts.GetScript<CounterScript>(entity)->value == 5);

    scripts.RemoveScript<CounterScript>(entity);
    assert(CounterScript::destroys == 0);
    entities.FlushRemovals();
    assert(CounterScript::destroys == 1);
    assert(CounterScript::destroyedValue == 5);
    assert(!scripts.GetScript<CounterScript>(entity));
}

void TestInheritedNoOpCallbacks() {
    EntityManager entities;
    const Entity entity = entities.CreateEntity();
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);

    NoOpScript* data = scripts.AddScript<NoOpScript>(entity);
    assert(data);
    scripts.UpdateAllScripts();
    scripts.RemoveScript<NoOpScript>(entity);
    entities.FlushRemovals();
    assert(!scripts.GetScript<NoOpScript>(entity));
}

void TestCollisionDispatch() {
    EntityManager entities;
    const Entity a = entities.CreateEntity();
    const Entity b = entities.CreateEntity();
    const Entity c = entities.CreateEntity();
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);

    scripts.AddScript<CollisionScript>(a);
    scripts.AddScript<CollisionScript>(b);
    scripts.AddScript<OtherScript>(c); // no collision callback, thus no call

    const glm::vec3 point(1.0f, 2.0f, 3.0f);
    const glm::vec3 normal(0.0f, 1.0f, 0.0f);
    const CollisionEvent events[] = {
        {a, b, point, normal, 0.25f},
        {c, a, point, normal, 0.5f},
    };
    scripts.DispatchCollisions(events);

    // a is in the two events. As b in the second event, a gets the opposite normal.
    const CollisionScript* scriptA = scripts.GetScript<CollisionScript>(a);
    assert(scriptA->calls == 2);
    assert(scriptA->last.other == c);
    assert(scriptA->last.point == point);
    assert(scriptA->last.normal == -normal);
    assert(scriptA->last.penetration == 0.5f);

    // b is b in the first event, thus its normal points from b to a.
    const CollisionScript* scriptB = scripts.GetScript<CollisionScript>(b);
    assert(scriptB->calls == 1);
    assert(scriptB->last.other == a);
    assert(scriptB->last.normal == -normal);
    assert(scriptB->last.penetration == 0.25f);

    // An empty list gives no calls.
    scripts.DispatchCollisions({});
    assert(scriptA->calls == 2);
    assert(scriptB->calls == 1);
}

void TestCollisionDispatchAsA() {
    EntityManager entities;
    const Entity a = entities.CreateEntity();
    const Entity b = entities.CreateEntity();
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);

    scripts.AddScript<CollisionScript>(a);

    const glm::vec3 normal(1.0f, 0.0f, 0.0f);
    const CollisionEvent events[] = {{a, b, glm::vec3(0.0f), normal, 0.1f}};
    scripts.DispatchCollisions(events);

    // As a, the script gets other = b and the normal as it is.
    const CollisionScript* script = scripts.GetScript<CollisionScript>(a);
    assert(script->calls == 1);
    assert(script->last.other == b);
    assert(script->last.normal == normal);
}

void TestComponentAccessFromScript() {
    EntityManager entities;
    const Entity owner = entities.CreateEntity();
    const Entity target = entities.CreateEntity();
    entities.AddComponent<ValueComponent>(owner)->value = 7;
    entities.AddComponent<ValueComponent>(target)->value = 12;

    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);
    ReferenceScript initial;
    initial.target = target;
    ReferenceScript* script = scripts.AddScript<ReferenceScript>(owner, initial);
    assert(script);

    scripts.UpdateAllScripts();
    assert(scripts.GetScript<ReferenceScript>(owner)->ownValue == 7);
    assert(scripts.GetScript<ReferenceScript>(owner)->targetValue == 12);

    entities.DestroyEntity(target);
    entities.FlushRemovals();
    const Entity replacement = entities.CreateEntity();
    assert(replacement.index == target.index);
    entities.AddComponent<ValueComponent>(replacement)->value = 99;
    scripts.UpdateAllScripts();
    assert(scripts.GetScript<ReferenceScript>(owner)->targetValue == -1);
}

void TestRegistrationAfterExistingComponent() {
    ResetCounters();
    EntityManager entities;
    const Entity entity = entities.CreateEntity();
    CounterScript initial;
    initial.value = 17;
    entities.AddComponent<CounterScript>(entity, initial);
    {
        AssetManager assets(EmptyAssetRoot());
        InputManager input;
        WindowManager window;
        PhysicsManager physics(entities);
        ScriptManager scripts(entities, assets, input, window, physics);
        scripts.RegisterScript<CounterScript>();
        assert(CounterScript::creates == 0);
        scripts.UpdateAllScripts();
        assert(CounterScript::updates == 1);
        assert(entities.GetComponent<CounterScript>(entity)->value == 18);
        entities.RemoveComponent<CounterScript>(entity);
        entities.FlushRemovals();
        assert(CounterScript::destroys == 1);
        assert(CounterScript::destroyedValue == 18);
    }
    assert(CounterScript::destroys == 1);
    assert(!entities.GetComponent<CounterScript>(entity));
}

void TestDeferredRemovalDuringUpdate() {
    RemoveDuringUpdateScript::updates = 0;
    RemoveDuringUpdateScript::destroys = 0;
    EntityManager entities;
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);
    const Entity first = entities.CreateEntity();
    const Entity second = entities.CreateEntity();
    const Entity cleanup = entities.CreateEntity();
    RemoveDuringUpdateScript::target = second;
    RemoveDuringUpdateScript::cleanup = cleanup;
    RemoveDuringUpdateScript* firstData = scripts.AddScript<RemoveDuringUpdateScript>(first);
    RemoveDuringUpdateScript* secondData = scripts.AddScript<RemoveDuringUpdateScript>(second);
    assert(firstData && secondData);

    scripts.UpdateAllScripts();
    assert(RemoveDuringUpdateScript::updates == 2);
    assert(RemoveDuringUpdateScript::destroys == 0);
    assert(firstData == scripts.GetScript<RemoveDuringUpdateScript>(first));
    assert(secondData == scripts.GetScript<RemoveDuringUpdateScript>(second));
    assert(entities.IsEntityAlive(second));
    entities.DestroyEntity(second); // duplicate request must not invoke OnDestroy twice
    const Entity added = entities.CreateEntity();
    ValueComponent* addedValue = entities.AddComponent<ValueComponent>(added);
    assert(addedValue);
    addedValue->value = 42;

    entities.FlushRemovals();
    assert(RemoveDuringUpdateScript::destroys == 2);
    assert(!scripts.GetScript<RemoveDuringUpdateScript>(first));
    assert(!entities.IsEntityAlive(second));
    assert(!entities.IsEntityAlive(cleanup));
    assert(entities.GetEntityComponentView<RemoveDuringUpdateScript>().empty());
    assert(entities.GetComponent<ValueComponent>(added) == addedValue);
    assert(addedValue->value == 42);
}

void TestRegistrationDuringUpdate() {
    AddsScriptOnUpdate::updates = 0;
    TrailingScript::updates = 0;
    LateRegisteredScript::creates = 0;
    LateRegisteredScript::updates = 0;

    EntityManager entities;
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);
    const Entity entity = entities.CreateEntity();
    AddsScriptOnUpdate* source = scripts.AddScript<AddsScriptOnUpdate>(entity);
    TrailingScript* trailing = scripts.AddScript<TrailingScript>(entity);
    assert(source && trailing);

    scripts.UpdateAllScripts();
    assert(AddsScriptOnUpdate::updates == 1);
    assert(TrailingScript::updates == 1);
    assert(LateRegisteredScript::creates == 1);
    assert(LateRegisteredScript::updates == 0);
    assert(scripts.GetScript<LateRegisteredScript>(entity));

    scripts.UpdateAllScripts();
    assert(AddsScriptOnUpdate::updates == 2);
    assert(TrailingScript::updates == 2);
    assert(LateRegisteredScript::updates == 1);
}

void TestInputFromScript() {
    EntityManager entities;
    AssetManager assets(EmptyAssetRoot());
    InputManager input;
    WindowManager window;
    PhysicsManager physics(entities);
    ScriptManager scripts(entities, assets, input, window, physics);
    const InputScript* script = scripts.AddScript<InputScript>(entities.CreateEntity());

    scripts.UpdateAllScripts();
    assert(!script->sawKeyDown);

    input.HandleKey(69, 1); // GLFW_KEY_E, GLFW_PRESS
    scripts.UpdateAllScripts();
    assert(script->sawKeyDown);
}

}

int main() {
    TestLifecycleAndDenseUpdates();
    TestScriptManagerProxies();
    TestInheritedNoOpCallbacks();
    TestCollisionDispatch();
    TestCollisionDispatchAsA();
    TestComponentAccessFromScript();
    TestRegistrationAfterExistingComponent();
    TestDeferredRemovalDuringUpdate();
    TestRegistrationDuringUpdate();
    TestInputFromScript();
}
