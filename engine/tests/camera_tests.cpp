#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"
#include "falling/renderer/components/camera.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

using namespace falling;

namespace {
    const glm::vec3 UP(0.0f, 1.0f, 0.0f);

    // Unlike assert, this still runs in Release builds.
    void Check(bool condition, const std::string& description) {
        if (!condition) {
            std::cerr << "FAILED: " << description << '\n';
            std::exit(1);
        }
    }

    void CheckMatrix(const glm::mat4& actual, const glm::mat4& expected, const std::string& description) {
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                Check(std::abs(actual[column][row] - expected[column][row]) < 0.0001f, description);
            }
        }
    }

    glm::mat4 ViewOf(EntityManager& entities, const Entity& camera) {
        TFOps::UpdateWorldMatrices(entities);
        return Camera::GetView(*entities.GetComponent<Transform>(camera));
    }

    void TestViewFollowsTransform() {
        EntityManager entities;
        const Entity camera = entities.CreateEntity();
        CheckMatrix(ViewOf(entities, camera), glm::mat4(1.0f), "an unmoved camera has an identity view");

        const glm::vec3 position(1.0f, 2.0f, 4.0f);
        const glm::quat rotation = glm::angleAxis(glm::radians(35.0f), UP)
            * glm::angleAxis(glm::radians(-14.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(camera), position);
        TFOps::SetLocalRotation(*entities.GetComponent<Transform>(camera), rotation);

        const glm::vec3 forward = rotation * glm::vec3(0.0f, 0.0f, -1.0f);
        CheckMatrix(ViewOf(entities, camera), glm::lookAt(position, position + forward, UP), "the view matches lookAt");
    }

    void TestParentMovesCameraWithoutScalingView() {
        EntityManager entities;
        Entity parent = entities.CreateEntity();
        Entity camera = entities.CreateEntity();
        entities.Parent(parent, camera);
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(camera), glm::vec3(0.0f, 1.0f, 0.0f));

        // turned left by 90 degrees, so the camera looks down -X
        TFOps::SetLocalPosition(*entities.GetComponent<Transform>(parent), glm::vec3(5.0f, 0.0f, 0.0f));
        TFOps::SetLocalRotation(*entities.GetComponent<Transform>(parent), glm::angleAxis(glm::radians(90.0f), UP));
        TFOps::SetLocalScale(*entities.GetComponent<Transform>(parent), glm::vec3(2.0f));

        // the parent's scale moves the camera from y=1 to y=2, but must not stretch the view
        const glm::vec3 position(5.0f, 2.0f, 0.0f);
        CheckMatrix(
            ViewOf(entities, camera),
            glm::lookAt(position, position + glm::vec3(-1.0f, 0.0f, 0.0f), UP),
            "a child camera follows its parent and ignores scale"
        );
    }

    void TestProjectionUsesSettings() {
        Camera camera;
        camera.fovDegrees = 75.0f;
        camera.nearPlane = 0.5f;
        camera.farPlane = 50.0f;
        CheckMatrix(
            camera.GetProjection(1.5f),
            glm::perspective(glm::radians(75.0f), 1.5f, 0.5f, 50.0f),
            "the projection uses the camera's settings"
        );
    }

    void TestMainCamera() {
        EntityManager entities;
        Check(!entities.GetComponent<Camera>(entities.GetMainCamera()), "there is no main camera by default");

        const Entity first = entities.CreateEntity();
        const Entity second = entities.CreateEntity();
        entities.AddComponent<Camera>(first);
        entities.AddComponent<Camera>(second);
        entities.SetMainCamera(first);
        entities.SetMainCamera(second);
        Check(entities.GetMainCamera() == second, "the last camera set is the main one");

        entities.DestroyEntity(second);
        entities.FlushRemovals();
        Check(!entities.GetComponent<Camera>(entities.GetMainCamera()), "a destroyed main camera is not found");
    }
}

int main() {
    TestViewFollowsTransform();
    TestParentMovesCameraWithoutScalingView();
    TestProjectionUsesSettings();
    TestMainCamera();
    return 0;
}
