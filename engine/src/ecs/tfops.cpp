#include "engine/ecs/tfops.h"
#include "engine/ecs/components/transform.h"
#include "engine/utils/uuid.h"
#include <glm/matrix.hpp>
#include <utility>
#include <vector>

namespace falling {

namespace {
    // parent's Transform via the runtime link, or nullptr for root-level transforms
    const Transform* GetParentTransform(EcsManager& ecs, const Transform& transform) {
        if (transform.parentRid == INVALID_ECS_RID) {
            return nullptr;
        }
        return ecs.GetComponent<Transform>(transform.parentRid);
    }

    // value / divisor per component, using fallback where the divisor is zero
    glm::vec3 DivideOr(glm::vec3 value, glm::vec3 divisor, glm::vec3 fallback) {
        glm::vec3 result;
        for (int i = 0; i < 3; ++i) {
            result[i] = divisor[i] != 0.0f ? value[i] / divisor[i] : fallback[i];
        }
        return result;
    }
}

/// WORLD SPACE OPS
/// ----------------------------------------------

void TFOps::SetWorldPosition(EcsManager& ecs, Transform& transform, glm::vec3 newVal) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        SetLocalPosition(transform, newVal);
        return;
    }
    const glm::mat4 inverseParent = glm::inverse(parent->GetCachedWorldMatrix());
    SetLocalPosition(transform, glm::vec3(inverseParent * glm::vec4(newVal, 1.0f)));
}

void TFOps::ChangeWorldPosition(EcsManager& ecs, Transform& transform, glm::vec3 diff) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        ChangeLocalPosition(transform, diff);
        return;
    }
    // an offset is a direction (w = 0): parent translation does not apply
    const glm::mat4 inverseParent = glm::inverse(parent->GetCachedWorldMatrix());
    ChangeLocalPosition(transform, glm::vec3(inverseParent * glm::vec4(diff, 0.0f)));
}

void TFOps::SetWorldRotation(EcsManager& ecs, Transform& transform, glm::quat newVal) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        SetLocalRotation(transform, newVal);
        return;
    }
    SetLocalRotation(transform, glm::inverse(parent->GetWorldRotation()) * newVal);
}

void TFOps::ChangeWorldRotation(EcsManager& ecs, Transform& transform, glm::quat diff) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        SetLocalRotation(transform, diff * transform.GetLocalRotation());
        return;
    }
    // world' = diff * parent * local  =>  local' = inverse(parent) * diff * parent * local
    const glm::quat parentRotation = parent->GetWorldRotation();
    SetLocalRotation(
        transform,
        glm::inverse(parentRotation) * diff * parentRotation * transform.GetLocalRotation()
    );
}

void TFOps::SetWorldScale(EcsManager& ecs, Transform& transform, glm::vec3 newVal) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        SetLocalScale(transform, newVal);
        return;
    }
    SetLocalScale(
        transform,
        DivideOr(newVal, parent->GetWorldScale(), transform.GetLocalScale())
    );
}

void TFOps::ChangeWorldScale(EcsManager& ecs, Transform& transform, glm::vec3 diff) {
    const Transform* parent = GetParentTransform(ecs, transform);
    if (!parent) {
        ChangeLocalScale(transform, diff);
        return;
    }
    ChangeLocalScale(
        transform,
        DivideOr(diff, parent->GetWorldScale(), glm::vec3(0.0f))
    );
}

/// LOCAL SPACE OPS
/// ----------------------------------------------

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
    
    // preprocessing
    // for every transform, only push onto stack if
    // 1. it is dirty
    // 2. none of it's ancestors are dirty
    for (auto [rid, root] : ecs.GetEntityComponentView<Transform>()) {
        if (!root.dirty) {
            continue;
        }

        ECS_RID parentRid = root.parentRid;
        bool hasDirtyAncestor = false;
        while (parentRid != INVALID_ECS_RID) {
            Transform * parent = ecs.GetComponent<Transform>(parentRid);
            if (parent && parent->dirty) {
                hasDirtyAncestor = true;
                break;
            }
            if (parent) {
                parentRid = parent->parentRid;
            } else {
                break;
            }
        }
        if (hasDirtyAncestor) {
            continue;
        }

        root.UpdateWorldMatrix(ecs.ComputeWorldMatrix(rid));
        stack.push_back({&root,true });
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

} // namespace falling
