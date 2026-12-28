#include <cmath>
#include <stdexcept>

#include "engine/assets/asset_data.h"
#include "engine/ecs/components/transform.h"
#include "include/asset_ids.h"
#include "engine/core/application.h"
#include "engine/ecs/tfops.h"
#include "engine/renderer/components/camera.h"
#include "engine/renderer/material_compiler.h"

#include "engine/tools/ecs_extras.h"

#include "engine/debug/logger.h"
#include "engine/utils/random.h"

#include "scripts/rotator.h"
#include "scripts/fly_camera.h"
#include "scripts/initializer.h"

using namespace falling;

struct TestConfig {
    UUID model;
    UUID material;
    int x;
    int y;
    int z;
    float spacing = 2.0f;
    bool boxColliders = false;
};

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
    TestConfig ryujin = {
        GameAssets::RYUJIN7_M_MODEL.GetUUID(),
        GameAssets::RYUJIN7_M_MATERIAL_MATERIAL.GetUUID(),
        22,
        22,
        22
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

    TestConfig ryujinPlane = {
        GameAssets::RYUJIN7_M_MODEL.GetUUID(),
        GameAssets::RYUJIN7_M_MATERIAL_MATERIAL.GetUUID(),
        100,
        1,
        100
    };

    TestConfig shark = {
        GameAssets::HAMMERHEAD_SHARK_MODEL.GetUUID(),
        GameAssets::HAMMERHEAD_SHARK_MATERIAL_MATERIAL.GetUUID(),
        14,
        14,
        13
    };

    TestConfig sayjin = {
        GameAssets::SAYJINBALL_MODEL.GetUUID(),
        GameAssets::SAYJINBALL_MATERIAL_001_MATERIAL.GetUUID(),
        22,
        22,
        22
    };

    // cubes are spaced apart so their unit-extent boxes do not start face to face
    TestConfig cube = {
        GameAssets::CUBE_MODEL.GetUUID(),
        GameAssets::CUBE_MATERIAL_MATERIAL.GetUUID(),
        20,
        20,
        20,
        2.5f,
        true
    };

    TestConfig testConfig = ryujinPhys;
    
    
    Application app = Application("./examples/demo/assets");

    EcsManager& ecsManager = app.GetECSManager();
    Entity * rootEntity = ecsManager.GetEntity(ecsManager.CreateEntity()->entityId);
    ecsManager.SetScene(*rootEntity);
    
    AssetManager& assetManager = app.GetAssetManager();
    ScriptManager& scriptManager = app.GetScriptSystem();

    Entity camera = *ecsManager.CreateEntity();
    ecsManager.AddComponent<Camera>(camera);
    TFOps::SetLocalPosition(*ecsManager.GetComponent<Transform>(camera), glm::vec3(0.0f, 2.0f, 4.0f));
    scriptManager.AddScript<FlyCamera>(camera)->pitchDegrees = -14.0f;
    ecsManager.SetMainCamera(camera);

    const Entity * newEntity = ecsManager.CreateEntity();
    Initializer::Initialize(
        *scriptManager.AddScript<Initializer>(*newEntity),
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

    //Logger::Info("main", "Finished compiling shader program with ID: " + std::to_string(basicShaderProgram.id));

    app.Run();

    return 0;
}
