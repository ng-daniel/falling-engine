#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"
#include "falling/utils/transform_utils.h"

#include <cassert>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "falling/debug/logger.h"

using namespace falling;

namespace {
    bool Near(float left, float right) {
        return std::abs(left - right) < 0.0001f;
    }

    void AssertVector(const glm::vec3& actual, const glm::vec3& expected) {
        assert(Near(actual.x, expected.x));
        assert(Near(actual.y, expected.y));
        assert(Near(actual.z, expected.z));
    }

    // q and -q describe the same rotation, so compare their absolute dot.
    void AssertSameRotation(const glm::quat& actual, const glm::quat& expected) {
        assert(Near(std::abs(glm::dot(actual, expected)), 1.0f));
    }

    void AssertMatrix(const glm::mat4& actual, const glm::mat4& expected) {
        for (std::size_t i = 0; i < 16; ++i) {
            assert(Near(glm::value_ptr(actual)[i], glm::value_ptr(expected)[i]));
        }
    }

    void TestIdentityDefaults() {
        Transform transform;
        AssertVector(transform.GetLocalPosition(), glm::vec3(0.0f));
        AssertVector(transform.GetLocalScale(), glm::vec3(1.0f));
        AssertSameRotation(transform.GetLocalRotation(), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
        AssertMatrix(transform.GetMatrix(), glm::mat4(1.0f));
    }

    void TestPositionSetters() {
        Transform transform;
        TFOps::SetLocalPosition(transform, glm::vec3(1.0f, 2.0f, 3.0f));
        AssertVector(transform.GetLocalPosition(), glm::vec3(1.0f, 2.0f, 3.0f));

        TFOps::ChangeLocalPosition(transform, glm::vec3(2.0f, -1.0f, 4.0f));
        AssertVector(transform.GetLocalPosition(), glm::vec3(3.0f, 1.0f, 7.0f));
    }

    void TestScaleSetters() {
        Transform transform;
        TFOps::SetLocalScale(transform, glm::vec3(2.0f, 3.0f, 4.0f));
        AssertVector(transform.GetLocalScale(), glm::vec3(2.0f, 3.0f, 4.0f));

        TFOps::ChangeLocalScale(transform, glm::vec3(1.0f));
        AssertVector(transform.GetLocalScale(), glm::vec3(3.0f, 4.0f, 5.0f));
    }

    void TestRotationSetters() {
        Transform transform;
        const glm::quat quarterZ = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::quat quarterX = glm::angleAxis(glm::half_pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));

        TFOps::SetLocalRotation(transform, quarterZ);
        AssertSameRotation(transform.GetLocalRotation(), quarterZ);

        // ChangeRotation applies the diff after the current rotation (current * diff).
        TFOps::ChangeLocalRotation(transform, quarterX);
        AssertSameRotation(transform.GetLocalRotation(), quarterZ * quarterX);
    }

    void TestSettersDoNotDisturbOtherChannels() {
        Transform transform;
        const glm::quat rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
        TFOps::SetLocalPosition(transform, glm::vec3(5.0f, 6.0f, 7.0f));
        TFOps::SetLocalRotation(transform, rotation);
        TFOps::SetLocalScale(transform, glm::vec3(2.0f, 3.0f, 4.0f));

        AssertVector(transform.GetLocalPosition(), glm::vec3(5.0f, 6.0f, 7.0f));
        AssertSameRotation(transform.GetLocalRotation(), rotation);
        AssertVector(transform.GetLocalScale(), glm::vec3(2.0f, 3.0f, 4.0f));
    }

    void TestMatrixMatchesTRS() {
        Transform transform;
        const glm::vec3 position(1.0f, -2.0f, 3.0f);
        const glm::quat rotation = glm::angleAxis(0.7f, glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)));
        const glm::vec3 scale(2.0f, 0.5f, 3.0f);
        TFOps::SetLocalPosition(transform, position);
        TFOps::SetLocalRotation(transform, rotation);
        TFOps::SetLocalScale(transform, scale);

        AssertMatrix(transform.GetMatrix(), Transform::FromTRS(position, rotation, scale));
    }

    void TestCompositionAppliesParentRotationAndScale() {
        Transform parent;
        Transform child;
        TFOps::SetLocalPosition(parent, glm::vec3(10.0f, 0.0f, 0.0f));
        TFOps::SetLocalRotation(parent, glm::angleAxis(
            glm::half_pi<float>(), glm::vec3(0.0f, 0.0f, 1.0f)));
        TFOps::SetLocalScale(parent, glm::vec3(2.0f));
        TFOps::SetLocalPosition(child, glm::vec3(1.0f, 0.0f, 0.0f));

        const glm::mat4 world = Transform::ComposeTransforms(parent.GetMatrix(), child.GetMatrix());
        AssertVector(TransformUtils::Decompose(world).translation, glm::vec3(10.0f, 2.0f, 0.0f));
    }

    void TestDecomposeHandlesNegativeScale() {
        const glm::quat expected = glm::quat::wxyz(0.0f, 0.0f, -1.0f, 0.0f);
        const glm::mat4 matrix = Transform::FromTRS(
            glm::vec3(0.0f), expected, glm::vec3(-0.0788578f, -0.0788578f, -0.0628706f));

        AssertSameRotation(TransformUtils::Decompose(matrix).rotation, expected);
    }

    /// WORLD SPACE OPS
    /// ----------------------------------------------

    const glm::quat QUARTER_TURN_Y = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));

    // scene root -> parent (at (5, 0, 0), quarter turn about Y, uniform parentScale) -> child
    // with world matrices synced, as they are when scripts run in the main loop
    struct WorldScene {
        Entity parent;
        Entity child;
    };

    WorldScene BuildWorldScene(EntityManager& entities, float parentScale) {
        const Entity root = entities.CreateEntity();
        const WorldScene scene{ entities.CreateEntity(), entities.CreateEntity() };
        entities.Parent(root, scene.parent);
        entities.Parent(scene.parent, scene.child);

        Transform& parent = *entities.GetComponent<Transform>(scene.parent);
        TFOps::SetLocalPosition(parent, glm::vec3(5.0f, 0.0f, 0.0f));
        TFOps::SetLocalRotation(parent, QUARTER_TURN_Y);
        TFOps::SetLocalScale(parent, glm::vec3(parentScale));
        TFOps::UpdateWorldMatrices(entities);
        return scene;
    }

    void TestWorldSettersWithoutParent() {
        EntityManager entities;
        Transform transform; // no parent: world ops act directly on the local pose

        TFOps::SetWorldPosition(entities, transform, glm::vec3(1.0f, 2.0f, 3.0f));
        TFOps::ChangeWorldPosition(entities, transform, glm::vec3(1.0f, 0.0f, 0.0f));
        AssertVector(transform.GetLocalPosition(), glm::vec3(2.0f, 2.0f, 3.0f));

        const glm::quat diff = glm::angleAxis(0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        TFOps::SetWorldRotation(entities, transform, QUARTER_TURN_Y);
        TFOps::ChangeWorldRotation(entities, transform, diff);
        AssertSameRotation(transform.GetLocalRotation(), diff * QUARTER_TURN_Y);

        TFOps::SetWorldScale(entities, transform, glm::vec3(2.0f, 3.0f, 4.0f));
        TFOps::ChangeWorldScale(entities, transform, glm::vec3(1.0f));
        AssertVector(transform.GetLocalScale(), glm::vec3(3.0f, 4.0f, 5.0f));
    }

    void TestWorldPositionUnderParent() {
        EntityManager entities;
        const WorldScene scene = BuildWorldScene(entities, 1.0f);
        Transform& child = *entities.GetComponent<Transform>(scene.child);

        TFOps::SetWorldPosition(entities, child, glm::vec3(5.0f, 2.0f, -1.0f));
        AssertVector(child.GetLocalPosition(), glm::vec3(1.0f, 2.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(child.GetWorldPosition(), glm::vec3(5.0f, 2.0f, -1.0f));

        // a world offset ignores the parent's translation but follows its rotation
        TFOps::ChangeWorldPosition(entities, child, glm::vec3(0.0f, 0.0f, -1.0f));
        AssertVector(child.GetLocalPosition(), glm::vec3(2.0f, 2.0f, 0.0f));
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(child.GetWorldPosition(), glm::vec3(5.0f, 2.0f, -2.0f));
    }

    void TestWorldRotationUnderParent() {
        EntityManager entities;
        const WorldScene scene = BuildWorldScene(entities, 1.0f);
        Transform& child = *entities.GetComponent<Transform>(scene.child);

        const glm::quat target = glm::angleAxis(0.3f, glm::vec3(0.0f, 0.0f, 1.0f));
        TFOps::SetWorldRotation(entities, child, target);
        TFOps::UpdateWorldMatrices(entities);
        AssertSameRotation(child.GetWorldRotation(), target);

        // the change is applied about the world X axis, not the child's local X axis
        const glm::quat diff = glm::angleAxis(0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        TFOps::ChangeWorldRotation(entities, child, diff);
        TFOps::UpdateWorldMatrices(entities);
        AssertSameRotation(child.GetWorldRotation(), diff * target);
    }

    void TestWorldScaleUnderParent() {
        EntityManager entities;
        const WorldScene scene = BuildWorldScene(entities, 2.0f);
        Transform& child = *entities.GetComponent<Transform>(scene.child);

        TFOps::SetWorldScale(entities, child, glm::vec3(4.0f, 6.0f, 8.0f));
        AssertVector(child.GetLocalScale(), glm::vec3(2.0f, 3.0f, 4.0f));
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(child.GetWorldScale(), glm::vec3(4.0f, 6.0f, 8.0f));

        TFOps::ChangeWorldScale(entities, child, glm::vec3(2.0f, 0.0f, 0.0f));
        AssertVector(child.GetLocalScale(), glm::vec3(3.0f, 3.0f, 4.0f));
        TFOps::UpdateWorldMatrices(entities);
        AssertVector(child.GetWorldScale(), glm::vec3(6.0f, 6.0f, 8.0f));
    }

    void TestWorldScaleSkipsZeroParentScale() {
        EntityManager entities;
        const WorldScene scene = BuildWorldScene(entities, 0.0f);
        Transform& child = *entities.GetComponent<Transform>(scene.child);

        TFOps::SetWorldScale(entities, child, glm::vec3(4.0f));
        TFOps::ChangeWorldScale(entities, child, glm::vec3(4.0f));
        AssertVector(child.GetLocalScale(), glm::vec3(1.0f));
    }
}

int main() {
    Logger::Info("TransformTests", "Starting Transform Tests");
    Logger::Info("TransformTests", "Running TestIdentityDefaults");
    TestIdentityDefaults();
    Logger::Info("TransformTests", "Running TestPositionSetters");
    TestPositionSetters();
    Logger::Info("TransformTests", "Running TestScaleSetters");
    TestScaleSetters();
    Logger::Info("TransformTests", "Running TestRotationSetters");
    TestRotationSetters();
    Logger::Info("TransformTests", "Running TestSettersDoNotDisturbOtherChannels");
    TestSettersDoNotDisturbOtherChannels();
    Logger::Info("TransformTests", "Running TestMatrixMatchesTRS");
    TestMatrixMatchesTRS();
    Logger::Info("TransformTests", "Running TestCompositionAppliesParentRotationAndScale");
    TestCompositionAppliesParentRotationAndScale();
    Logger::Info("TransformTests", "Running TestDecomposeHandlesNegativeScale");
    TestDecomposeHandlesNegativeScale();
    Logger::Info("TransformTests", "Running TestWorldSettersWithoutParent");
    TestWorldSettersWithoutParent();
    Logger::Info("TransformTests", "Running TestWorldPositionUnderParent");
    TestWorldPositionUnderParent();
    Logger::Info("TransformTests", "Running TestWorldRotationUnderParent");
    TestWorldRotationUnderParent();
    Logger::Info("TransformTests", "Running TestWorldScaleUnderParent");
    TestWorldScaleUnderParent();
    Logger::Info("TransformTests", "Running TestWorldScaleSkipsZeroParentScale");
    TestWorldScaleSkipsZeroParentScale();
    Logger::Info("TransformTests", "Finished Transform Tests");
}
