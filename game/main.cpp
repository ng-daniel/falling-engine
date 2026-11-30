#include <cmath>
#include <stdexcept>

#include "engine/assets/asset_data.h"
#include "engine/ecs/components/transform.h"
#include "include/generated/asset_ids.h"
#include "engine/core/application.h"
#include "engine/renderer/material_compiler.h"

#include "engine/tools/ecs_extras.h"

#include "engine/debug/logger.h"
#include "engine/utils/random.h"

#include "assets/scripts/rotator.h"
#include "assets/scripts/initializer.h"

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
    Application app = Application("./game/assets");

    EcsManager& ecsManager = app.GetECSManager();
    Entity * rootEntity = ecsManager.GetEntity(ecsManager.CreateEntity()->entityId);
    ecsManager.SetScene(*rootEntity);
    
    AssetManager& assetManager = app.GetAssetManager();
    ScriptManager& scriptManager = app.GetScriptSystem();

    const Entity * newEntity = ecsManager.CreateEntity();
    Initializer::Initialize(
        *scriptManager.AddScript<Initializer>(*newEntity),
        14, 14, 13, 3.0f,
        GameAssets::HAMMERHEAD_SHARK_MODEL.GetUUID()
    );
    MaterialAsset * mat = assetManager.RequestAsset<MaterialAsset>(GameAssets::HAMMERHEAD_SHARK_MATERIAL_MATERIAL);
    mat->baseColorFactor = glm::vec4(0.0f,0.0f,1.0f,0.0f);
    
    const ShaderProgramData basicShaderProgram = MaterialShaderService::CompileMaterial(
        GameAssets::HAMMERHEAD_SHARK_MATERIAL_MATERIAL.GetUUID(),
        GameAssets::BASICVERT_SHADER.GetUUID(),
        GameAssets::BASICFRAG_SHADER.GetUUID(),
        assetManager
    );
    app.GetRenderer().RegisterShaderProgram(basicShaderProgram);

    Logger::Info("main", "Finished compiling shader program with ID: " + std::to_string(basicShaderProgram.id));

    app.Run();

    return 0;
}
