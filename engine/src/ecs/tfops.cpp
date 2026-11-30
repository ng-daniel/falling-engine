#include "engine/ecs/tfops.h"
#include "engine/ecs/components/transform.h"
#include "engine/utils/uuid.h"
#include <utility>
#include <vector>

void TFOps::SetLocalPosition(Transform& transform, glm::vec3 newVal) {
    transform.localPosition = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalPosition(Transform& transform, glm::vec3 diff) {
    SetLocalPosition(transform, transform.GetPosition() + diff);
}

void TFOps::SetLocalRotation(Transform& transform, glm::quat newVal) {
    transform.localRotation = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalRotation(Transform& transform, glm::quat diff) {
    SetLocalRotation(transform, transform.GetRotation() * diff);
}

void TFOps::SetLocalScale(Transform& transform, glm::vec3 newVal) {
    transform.localScale = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalScale(Transform& transform, glm::vec3 diff) {
    SetLocalScale(transform, transform.GetScale() + diff);
}

void TFOps::UpdateWorldMatrices(EcsManager &ecs) {
    std::vector<std::pair<Transform*, bool>> stack;
    
    // for (auto [rid, root] : ecs.GetEntityComponentView<Transform>()) {
    //     if (root.parentEntityId != INVALID_UUID) {
    //         continue;
    //     }

    //     bool changed = root.dirty;
    //     if (changed) {
    //         root.worldmatrix = root.GetMatrix();
    //         root.dirty = false;
    //     }
        
    //     stack.push_back({ecs.GetEntity(rid)->entityId, changed});
    // }

    UUID rootUUID = ecs.GetScene();
    Transform * rootT = ecs.GetComponent<Transform>(rootUUID);
    stack.push_back({rootT,false});
    
    while (stack.size() > 0) {
        auto cur = stack.back();
        stack.pop_back();
        
        Transform * tf = cur.first;
        if (!tf) {
            continue;
        }
        // Transform * parent = ecs.GetComponent<Transform>(tf->parentEntityId);
        // if (parent) {
        //     tf->worldmatrix = tf->GetMatrix() * parent->worldmatrix;
        // }
        
        UUID firstChild = tf->firstChildEntityId;
        UUID curChild = firstChild;
        Transform * child = ecs.GetComponent<Transform>(firstChild);
        
        while (child != nullptr) {
            bool dirty = cur.second || child->dirty;
            stack.push_back({child,dirty});
            
            if (dirty) {
                child->worldmatrix = Transform::ComposeTransforms(
                    tf->worldmatrix,
                    child->GetMatrix()
                );
                child->dirty = false;
            }

            curChild = child->nextSiblingEntityId;
            if (curChild == firstChild) {
                break;
            }

            child = ecs.GetComponent<Transform>(curChild);
        }
    }
}