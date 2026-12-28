#include "falling/tools/ecs_extras.h"

#include "falling/renderer/components/mesh_renderer.h"
#include "falling/ecs/components/transform.h"
#include "falling/ecs/tfops.h"

#include "falling/debug/logger.h"

namespace falling {

namespace {
    /**
     * @brief Recursively builds an entity hierarchy from the given model node.
     * 
     * @param modelNode 
     * @param parent 
     * @param ecsManager 
     */
    void BuildModelNode(const ModelNode& modelNode, Entity parent, EcsManager& ecsManager) {    
        
        // create entity for node
        const Entity entity = ecsManager.CreateEntity();
        ecsManager.SetName(entity, modelNode.name);

        // apply transform data
        Transform* transform = ecsManager.GetComponent<Transform>(entity);
        TFOps::SetLocalPosition(*transform, modelNode.relativePosition);
        TFOps::SetLocalRotation(*transform, modelNode.relativeRotation);
        TFOps::SetLocalScale(*transform, modelNode.relativeScale);

        // add mesh renderer if the node has a mesh
        if (modelNode.hasMesh) {
            MeshRenderer* meshRenderer = ecsManager.AddComponent<MeshRenderer>(entity);
            meshRenderer->SetMesh(modelNode.meshId);
        }

        // parent the entity to its parent in the hierarchy
        ecsManager.Parent(parent, entity);

        // its recursing time
        for (const ModelNode& child : modelNode.children) {
            BuildModelNode(child, entity, ecsManager);
        }
    }
}

/**
 * @brief From the given model asset, build an entity hierarchy in the ECS.
 * This function will create a root entity for the model and recursively
 * create child entities for each node in the model's hierarchy.
 * Also applies the relative transform data from model asset to entity transform.
 *
 * @param assetManager
 * @param ecsManager
 * @param modelId
 * @return Entity
 */
Entity ECSExtras::BuildEntityFromModel(AssetManager& assetManager, EcsManager& ecsManager, UUID modelId) {
    // fetch model
    ModelAsset * model = assetManager.RequestAsset<ModelAsset>(modelId);
    
    // create model root
    const Entity root = ecsManager.CreateEntity();
    ecsManager.SetName(root, model->name);

    // build hierarchy
    for (const ModelNode& tree : model->trees) {
        BuildModelNode(tree, root, ecsManager);
    }

    return root;
}

} // namespace falling
