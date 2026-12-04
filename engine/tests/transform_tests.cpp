#include "engine/ecs/components/transform.h"
#include "engine/ecs/tfops.h"
#include "engine/utils/transform_utils.h"

#include <cassert>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "engine/debug/logger.h"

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
    Logger::Info("TransformTests", "Finished Transform Tests");
}
