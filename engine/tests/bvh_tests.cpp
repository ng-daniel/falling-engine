#include "engine/physics/bvh.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

namespace {
    AABB Box(const glm::vec3& center, const glm::vec3& halfExtents) {
        return AABB{ center - halfExtents, center + halfExtents };
    }

    void TestEmptyTree() {
        BVH bvh;
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }

    void TestSingleInsertRemove() {
        BVH bvh;
        bvh.Insert(7, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        assert(bvh.Validate());
        assert(bvh.Height() == 0);

        bvh.Remove(7);
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }

    void TestErrorPaths() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Insert(1, Box(glm::vec3(5.0f), glm::vec3(1.0f))); // duplicate, rejected
        bvh.Remove(42);                                         // unknown, rejected
        assert(bvh.Validate());
        assert(bvh.Height() == 0);
    }

    void TestRandomInsertRemove() {
        BVH bvh;
        std::mt19937 rng(1234);
        std::uniform_real_distribution<float> position(-100.0f, 100.0f);
        std::uniform_real_distribution<float> extent(0.1f, 3.0f);

        constexpr ECS_RID count = 1000;
        for (ECS_RID id = 0; id < count; ++id) {
            bvh.Insert(id, Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            ));
            assert(bvh.Validate());
        }

        std::vector<ECS_RID> ids(count);
        for (ECS_RID id = 0; id < count; ++id) {
            ids[id] = id;
        }
        std::shuffle(ids.begin(), ids.end(), rng);
        const std::vector<ECS_RID> removed(ids.begin(), ids.begin() + count / 2);

        for (ECS_RID id : removed) {
            bvh.Remove(id);
            assert(bvh.Validate());
        }
        for (ECS_RID id : removed) {
            bvh.Insert(id, Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            ));
            assert(bvh.Validate());
        }
        for (ECS_RID id = 0; id < count; ++id) {
            bvh.Remove(id);
        }
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }

    // Sorted insertion along a line is the classic degenerate case for
    // incremental SAH insertion; without rotations the tree becomes a chain.
    void TestSortedLineStaysShallow() {
        BVH bvh;
        constexpr ECS_RID count = 1024;
        for (ECS_RID id = 0; id < count; ++id) {
            bvh.Insert(id, Box(glm::vec3(float(id) * 2.0f, 0.0f, 0.0f), glm::vec3(0.5f)));
        }
        assert(bvh.Validate());

        const int height = bvh.Height();
        std::printf("bvh_tests: sorted line of %u leaves, height %d\n", count, height);
        assert(height <= 4 * 10); // 4 * log2(1024)
    }
}

namespace {
    // the pool starts at 8192 nodes; 5000 leaves need 9999, forcing a grow mid-insert
    void TestGrowsPastInitialCapacity() {
        BVH bvh;
        constexpr ECS_RID count = 5000;
        for (ECS_RID id = 0; id < count; ++id) {
            const float x = static_cast<float>(id % 100) * 3.0f;
            const float z = static_cast<float>(id / 100) * 3.0f;
            bvh.Insert(id, Box(glm::vec3(x, 0.0f, z), glm::vec3(1.0f)));
        }
        assert(bvh.Validate());

        for (ECS_RID id = 0; id < count; ++id) {
            bvh.Remove(id);
        }
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }
}

int main() {
    TestEmptyTree();
    TestSingleInsertRemove();
    TestErrorPaths();
    TestRandomInsertRemove();
    TestSortedLineStaysShallow();
    TestGrowsPastInitialCapacity();
    std::printf("bvh_tests: all passed\n");
    return 0;
}
