#include "falling/ecs/tfops.h"
#include "falling/ecs/components/transform.h"
#include <glm/matrix.hpp>
#include <utility>
#include <vector>

namespace falling {

namespace {
    // parent's Transform or nullptr for root-level transforms
    const Transform* GetParentTransform(EcsManager& ecs, const Transform& transform) {
        return ecs.GetComponent<Transform>(transform.parent);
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
    for (auto [entity, root] : ecs.GetEntityComponentView<Transform>()) {
        if (!root.dirty) {
            continue;
        }

        bool hasDirtyAncestor = false;
        const Transform * parent = ecs.GetComponentUnchecked<Transform>(root.parent.index);
        while (parent) {
            if (parent->dirty) {
                hasDirtyAncestor = true;
                break;
            }
            parent = ecs.GetComponentUnchecked<Transform>(parent->parent.index);
        }
        if (hasDirtyAncestor) {
            continue;
        }

        root.UpdateWorldMatrix(ecs.ComputeWorldMatrix(entity.index));
        stack.push_back({&root,true });
    }

    while (stack.size() > 0) {
        auto cur = stack.back();
        stack.pop_back();
        
        Transform * tf = cur.first;
        if (!tf) {
            continue;
        }
        const Entity firstChild = tf->firstChild;
        Transform * child = ecs.GetComponentUnchecked<Transform>(firstChild.index);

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

            if (child->nextSibling == firstChild) {
                break;
            }

            child = ecs.GetComponentUnchecked<Transform>(child->nextSibling.index);
        }
    }
}

} // namespace falling
