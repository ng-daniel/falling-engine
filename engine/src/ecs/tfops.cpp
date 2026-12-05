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
    SetLocalPosition(transform, transform.GetLocalPosition() + diff);
}

void TFOps::SetLocalRotation(Transform& transform, glm::quat newVal) {
    transform.localRotation = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalRotation(Transform& transform, glm::quat diff) {
    SetLocalRotation(transform, transform.GetLocalRotation() * diff);
}

void TFOps::SetLocalScale(Transform& transform, glm::vec3 newVal) {
    transform.localScale = newVal;
    transform.dirty = true;
}

void TFOps::ChangeLocalScale(Transform& transform, glm::vec3 diff) {
    SetLocalScale(transform, transform.GetLocalScale() + diff);
}

void TFOps::UpdateWorldMatrices(EcsManager &ecs) {
    std::vector<std::pair<Transform*, bool>> stack;
    
    // instead of assuming there's only one root,
    // run through all root transforms (those without a parent) and push them onto the stack
    for (auto [rid, root] : ecs.GetEntityComponentView<Transform>()) {
        if (root.parentEntityId != INVALID_UUID) {
            continue;
        }

        bool changed = root.dirty;
        if (changed) {
            root.worldmatrix = root.GetMatrix();
            root.dirty = false;
        }

        Transform * rootT = ecs.GetComponent<Transform>(rid);
        stack.push_back({rootT, changed});
    }

    // UUID rootUUID = ecs.GetScene();
    // Transform * rootT = ecs.GetComponent<Transform>(rootUUID);
    // stack.push_back({rootT,false});
    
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
        
        // follow runtime-id links: each lookup is a paged-array index, not a hash
        const ECS_RID firstChild = tf->firstChildRid;
        ECS_RID curChild = firstChild;
        Transform * child = firstChild != INVALID_ECS_RID
            ? ecs.GetComponent<Transform>(firstChild)
            : nullptr;

        while (child != nullptr) {
            bool dirty = cur.second || child->dirty;
            stack.push_back({child,dirty});
            
            if (dirty) {
                child->UpdateWorldMatrix(
                    Transform::ComposeTransforms(
                        tf->worldmatrix,
                        child->GetMatrix()
                    )
                );
            }

            curChild = child->nextSiblingRid;
            if (curChild == firstChild || curChild == INVALID_ECS_RID) {
                break;
            }

            child = ecs.GetComponent<Transform>(curChild);
        }
    }
}