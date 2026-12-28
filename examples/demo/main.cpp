#include <cmath>
#include <stdexcept>

#include <falling/falling.h>
#include "include/asset_ids.h"

#include "scripts/rotator.h"
#include "scripts/fly_camera.h"
#include "scripts/initializer.h"

using namespace falling;

void PrintModelNodeTree(ModelNode node, int depth = 0) {
    std::string indent(depth * 2, ' ');
    Logger::Info("main", indent + "Node name: " + node.name + ", Mesh ID: " + std::to_string(node.meshId));
    Logger::Info("main", "Position: (" +
        std::to_string(node.relativePosition.x) + ", " +
        std::to_string(node.relativePosition.y) + ", " +
        std::to_string(node.relativePosition.z) + ")");
    Logger::Info("main", indent + "Rotation: (" +
        std::to_string(node.relativeRotation.x) + ", " +
        std::to_string(node.relativeRotation.y) + ", " +
        std::to_string(node.relativeRotation.z) + ")");
    Logger::Info("main", indent + "Scale: (" +
        std::to_string(node.relativeScale.x) + ", " +
        std::to_string(node.relativeScale.y) + ", " +
        std::to_string(node.relativeScale.z) + ")");
    for (auto& child : node.children) {
        PrintModelNodeTree(child, depth + 1);
    }
}

int main() {

    // Configuration for the test scene

    struct TestConfig {
        UUID model;
        UUID material;
        int x;
        int y;
        int z;
        float spacing = 2.0f;
        bool boxColliders = false;
    };

    TestConfig ryujinPhys = {
        GameAssets::RYUJIN7_M_MODEL.GetUUID(),
        GameAssets::RYUJIN7_M_MATERIAL_MATERIAL.GetUUID(),
        5,
        100,
        5,
        2.5f,
        true
    };
    TestConfig testConfig = ryujinPhys;
    
    // Initialize the application

    Application app = Application("./examples/demo/assets");

    EntityManager& entityManager = app.GetEntityManager();
    AssetManager& assetManager = app.GetAssetManager();
    ScriptManager& scriptManager = app.GetScriptManager();

    const Entity camera = entityManager.CreateEntity();
    entityManager.AddComponent<Camera>(camera);
    TFOps::SetLocalPosition(*entityManager.GetComponent<Transform>(camera), glm::vec3(0.0f, 2.0f, 4.0f));
    
    FlyCamera flyCamera;
    flyCamera.pitchDegrees = -14.0f;
    scriptManager.AddScript<FlyCamera>(
        camera,
        flyCamera
    );

    entityManager.SetMainCamera(camera);

    const Entity spawner = entityManager.CreateEntity();
    Initializer::Initialize(
        *scriptManager.AddScript<Initializer>(spawner),
        testConfig.x, testConfig.y, testConfig.z, testConfig.spacing,
        testConfig.model,
        GameAssets::CUBE_MODEL.GetUUID(),
        testConfig.boxColliders
    );
    MaterialAsset * mat = assetManager.RequestAsset<MaterialAsset>(testConfig.material);
    mat->baseColorFactor = glm::vec4(1.0f,1.0f,1.0f,1.0f);
    
    const ShaderProgramData basicShaderProgram = MaterialShaderService::CompileMaterial(
        testConfig.material,
        GameAssets::BASICVERT_SHADER.GetUUID(),
        GameAssets::BASICFRAG_SHADER.GetUUID(),
        assetManager
    );
    app.GetRenderer().RegisterShaderProgram(basicShaderProgram);

    const ShaderProgramData floorShaderProgram = MaterialShaderService::CompileMaterial(
        GameAssets::CUBE_MATERIAL_MATERIAL.GetUUID(),
        GameAssets::BASICVERT_SHADER.GetUUID(),
        GameAssets::BASICFRAG_SHADER.GetUUID(),
        assetManager
    );
    app.GetRenderer().RegisterShaderProgram(floorShaderProgram);

    app.Run();
    return 0;
}
