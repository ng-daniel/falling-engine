#pragma once

#include "falling/entities/entity_index.h"
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <tuple>

namespace falling {

struct Entity {
    EntityIndex index = INVALID_ENTITY_INDEX; // slot in the ECS component arrays
    std::uint32_t generation = 0;             // how many earlier entities used the slot

    bool operator==(const Entity&) const = default;
};

template <typename T>
class ComponentArray;

/**
 * @brief Iterates a snapshot of the current dense component count.
 * Additions keep the view valid but appear only in a new view.
 * @tparam T
 */
template <typename T>
struct EntityComponentView {
    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type = std::ptrdiff_t;
        using value_type = std::tuple<Entity, T&>;

        const EntityComponentView* view;
        size_t index;

        value_type operator*() const {
            return {view->array->GetEntityAt(index), view->array->GetComponentAt(index)};
        }

        Iterator& operator++() {
            ++index;
            return *this;
        }

        Iterator operator++(int) {
            Iterator previous = *this;
            ++(*this);
            return previous;
        }

        bool operator==(const Iterator& other) const {
            return view == other.view && index == other.index;
        }

        bool operator!=(const Iterator& other) const {
            return !(*this == other);
        }
    };

    Iterator begin() const { return {this, 0}; }
    Iterator end() const { return {this, count}; }
    size_t size() const { return count; }
    bool empty() const { return count == 0; }

    ComponentArray<T>* array = nullptr;
    size_t count = 0;
};

} // namespace falling
