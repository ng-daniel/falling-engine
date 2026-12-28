#pragma once

// Internal: public only because EntityManager is a template. Use entity_manager.h instead.

#include "falling/entities/components/component.h"
#include "falling/entities/entity.h"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <algorithm>
#include <vector>
#include <memory>
#include <utility>

namespace falling {

/**
 * @brief A paged array implementation.
 * 
 * @tparam T 
 * @tparam PAGE_SIZE 
 */
template<typename T, size_t PAGE_SIZE>
class PagedArray {
public:
    explicit PagedArray(T defaultValue = T()) : defaultValue(defaultValue) {}

    /**
     * @brief Primary accessor
     * 
     * @param index 
     * @return T* 
     */
    T* TryGet(size_t index)
    {
        const size_t page = GetPageIndex(index);
        if (page >= pages.size() || !pages[page]) {
            return nullptr;
        }

        return &pages[page][GetPageOffset(index)];
    }
    const T* TryGetReadOnly(size_t index) const
    {
        const size_t page = GetPageIndex(index);
        if (page >= pages.size() || !pages[page]) {
            return nullptr;
        }

        return &pages[page][GetPageOffset(index)];
    }
    /**
     * @brief Manually create a new page, return the index of the new page
     * 
     * @return size_t 
     */
    size_t NewPage()
    {
        size_t newPageIndex = pages.size();
        pages.resize(newPageIndex + 1);
        pages[newPageIndex] = std::make_unique<T[]>(PAGE_SIZE);
        std::fill_n(pages[newPageIndex].get(), PAGE_SIZE, defaultValue);
        pageCount++;
        return newPageIndex;
    }
    size_t GetPageCount() const {
        return pageCount;
    }

    /**
     * @brief Raw accessor, fails if page DNE
     * 
     * @param index 
     * @return T& 
     */
    T& operator[](size_t index)
    {
        const size_t page = GetPageIndex(index);
        const size_t offset = GetPageOffset(index);
        
        // required because PagedArray technically requires random access,
        // because if an older entity gets destroyed it's runtime id is reused
        // so it's not all just push sequentially, even though most of the time it will be
        return GetOrCreatePage(page)[offset];
    }
private:
    T defaultValue;
    size_t pageCount = 0;

    // MAIN DATA STORE
    std::vector<std::unique_ptr<T[]>> pages;

    size_t GetPageIndex(size_t index) const
    {
        return index / PAGE_SIZE;
    }
    size_t GetPageOffset(size_t index) const
    {
        return index % PAGE_SIZE;
    }
    T* GetOrCreatePage(size_t pageIndex)
    {
        if (pageIndex >= pages.size()) {
            pages.resize(pageIndex + 1);
        }
        if (pageIndex >= pageCount) {
            pageCount = pageIndex + 1;
        }
        if (!pages[pageIndex]) {
            pages[pageIndex] = std::make_unique<T[]>(PAGE_SIZE);
            std::fill_n(pages[pageIndex].get(), PAGE_SIZE, defaultValue);
        }
        return pages[pageIndex].get();
    }
};

/**
 * @brief Packed paged storage with stable addresses across additions.
 * Each page is a vector reserved to a fixed capacity, so appending cannot
 * move elements in existing pages.
 */
template <typename T, size_t PAGE_SIZE>
class PagedDenseArray {
public:
    static_assert(PAGE_SIZE > 0);

    template <typename... Args>
    T& EmplaceBack(Args&&... args) {
        const size_t pageIndex = count / PAGE_SIZE;
        if (pageIndex == pages.size()) {
            std::vector<T> page;
            page.reserve(PAGE_SIZE);
            pages.push_back(std::move(page));
        }
        std::vector<T>& page = pages[pageIndex];
        page.emplace_back(std::forward<Args>(args)...);
        ++count;
        return page.back();
    }

    void PopBack() {
        const size_t pageIndex = (count - 1) / PAGE_SIZE;
        pages[pageIndex].pop_back();
        --count;
        if (pages[pageIndex].empty()) {
            pages.pop_back();
        }
    }

    T& operator[](size_t index) {
        return pages[index / PAGE_SIZE][index % PAGE_SIZE];
    }

    const T& operator[](size_t index) const {
        return pages[index / PAGE_SIZE][index % PAGE_SIZE];
    }

    size_t Size() const { return count; }

private:
    size_t count = 0;
    std::vector<std::vector<T>> pages;
};

class IComponentArray {
public:
    virtual ~IComponentArray() = default;
    virtual Component * GetComponent(EntityIndex entityIndex) = 0;
    virtual const Component * GetComponentReadOnly(EntityIndex entityIndex) const = 0;
    virtual Component * CreateComponent(Entity entity) = 0;
    virtual void DeleteComponent(EntityIndex entityIndex) = 0;
};

template <typename T>
class ComponentArray : public IComponentArray {
public:
    ComponentArray() : entityToDenseMap(TOMBSTONE) {}
    ~ComponentArray() = default;

    /**
     * @brief Returns a pointer to the component associated with the given runtimeIdx, or nullptr if it doesn't exist.
     * 
     * @param entityIndex 
     * @return T* 
     */
    T * GetComponent(EntityIndex entityRuntimeIdx) override {
        const uint32_t * denseIdx = entityToDenseMap.TryGet(entityRuntimeIdx);
        if (!denseIdx) {
            return nullptr;
        }

        if (*denseIdx == TOMBSTONE) {
            return nullptr;
        }

        return &denseArray[*denseIdx];
    }
    const T * GetComponentReadOnly(EntityIndex entityRuntimeIdx) const override {
        const uint32_t * denseIdx = entityToDenseMap.TryGetReadOnly(entityRuntimeIdx);
        if (!denseIdx) {
            return nullptr;
        }

        if (*denseIdx == TOMBSTONE) {
            return nullptr;
        }

        return &denseArray[*denseIdx];
    }

    /**
     * @brief Creates a new component associated with the given entity.
     * 
     * @param entity 
     * @return T* 
     */
    T * CreateComponent(Entity entity) override {
        if (entityToDenseMap[entity.index] != TOMBSTONE) {
            return nullptr; // component already exists for this entity
        }

        const uint32_t newIdx = static_cast<uint32_t>(denseArray.Size());
        T& component = denseArray.EmplaceBack();
        try {
            denseEntityArray.EmplaceBack(entity);
        } catch (...) {
            denseArray.PopBack();
            throw;
        }
        entityToDenseMap[entity.index] = newIdx;
        return &component;
    }

    /**
     * @brief Deletes the target component by removing 
     * 
     * @param entityRuntimeIdx 
     */
    void DeleteComponent(EntityIndex entityRuntimeIdx) override {
        uint32_t * targetIdx = entityToDenseMap.TryGet(entityRuntimeIdx);
        if (!targetIdx) {
            return;
        }
        if (*targetIdx == TOMBSTONE) {
            return;
        }

        // swap the target idx with the last idx
        uint32_t lastIdx = denseArray.Size() - 1;
        if (*targetIdx != lastIdx) {
            denseArray[*targetIdx] = denseArray[lastIdx];

            const Entity swappedEntity = denseEntityArray[lastIdx];
            denseEntityArray[*targetIdx] = swappedEntity;
            entityToDenseMap[swappedEntity.index] = *targetIdx;
        }

        denseArray.PopBack(); // delete the last idx, which is now our target
        denseEntityArray.PopBack();
        *targetIdx = TOMBSTONE;
    }

    T& GetComponentAt(size_t index) {
        return denseArray[index];
    }

    Entity GetEntityAt(size_t index) const {
        return denseEntityArray[index];
    }

    EntityComponentView<T> GetEntityComponentView() {
        return {
            .array = this,
            .count = denseArray.Size()
        };
    }

private:
    static constexpr uint32_t PAGE_SIZE = 1024;
    static constexpr size_t DENSE_PAGE_SIZE = 256;

    // reserve highest value of uint32_t as a tombstone marker
    static constexpr EntityIndex MAX_ENTITIES = std::numeric_limits<EntityIndex>::max() - 1;

    // reserve highest value of uint32_t as a tombstone marker
    static constexpr uint32_t TOMBSTONE = std::numeric_limits<uint32_t>::max();

    PagedArray<uint32_t, PAGE_SIZE> entityToDenseMap; // runtimeIdx -> denseIdx
    PagedDenseArray<T, DENSE_PAGE_SIZE> denseArray; // denseIdx -> component

    // parallel arrays to map denseArray to entities
    PagedDenseArray<Entity, DENSE_PAGE_SIZE> denseEntityArray; // denseIdx -> entity
                                            // need this for the deletion swapping step
};

} // namespace falling
