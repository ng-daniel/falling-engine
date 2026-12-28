#include "falling/tools/entity_extras.h"

#include "falling/renderer/components/mesh_renderer.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/tfops.h"

#include "falling/debug/logger.h"

namespace falling {

namespace {
    /**
     * @brief Recursively builds an entity hierarchy from the given model node.
     * 
     * @param modelNode 
     * @param parent 
     * @param entityManager 
     */
    void BuildModelNode(const ModelNode& modelNode, Entity parent, EntityManager& entityManager) {    
        
        // create entity for node
        const Entity entity = entityManager.CreateEntity();
        entityManager.SetName(entity, modelNode.name);

        // apply transform data
        Transform* transform = entityManager.GetComponent<Transform>(entity);
        TFOps::SetLocalPosition(*transform, modelNode.relativePosition);
        TFOps::SetLocalRotation(*transform, modelNode.relativeRotation);
        TFOps::SetLocalScale(*transform, modelNode.relativeScale);

        // add mesh renderer if the node has a mesh
        if (modelNode.hasMesh) {
            MeshRenderer* meshRenderer = entityManager.AddComponent<MeshRenderer>(entity);
            meshRenderer->SetMesh(modelNode.meshId);
        }

        // parent the entity to its parent in the hierarchy
        entityManager.Parent(parent, entity);

        // its recursing time
        for (const ModelNode& child : modelNode.children) {
            BuildModelNode(child, entity, entityManager);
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
 * @param entityManager
 * @param modelId
 * @return Entity
 */
Entity EntityExtras::BuildEntityFromModel(AssetManager& assetManager, EntityManager& entityManager, UUID modelId) {
    // fetch model
    ModelAsset * model = assetManager.RequestAsset<ModelAsset>(modelId);
    
    // create model root
    const Entity root = entityManager.CreateEntity();
    entityManager.SetName(root, model->name);

    // build hierarchy
    for (const ModelNode& tree : model->trees) {
        BuildModelNode(tree, root, entityManager);
    }

    return root;
}

} // namespace falling
