#include "physics/bvh.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace falling;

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

        constexpr EntityIndex count = 1000;
        for (EntityIndex id = 0; id < count; ++id) {
            bvh.Insert(id, Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            ));
            assert(bvh.Validate());
        }

        std::vector<EntityIndex> ids(count);
        for (EntityIndex id = 0; id < count; ++id) {
            ids[id] = id;
        }
        std::shuffle(ids.begin(), ids.end(), rng);
        const std::vector<EntityIndex> removed(ids.begin(), ids.begin() + count / 2);

        for (EntityIndex id : removed) {
            bvh.Remove(id);
            assert(bvh.Validate());
        }
        for (EntityIndex id : removed) {
            bvh.Insert(id, Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            ));
            assert(bvh.Validate());
        }
        for (EntityIndex id = 0; id < count; ++id) {
            bvh.Remove(id);
        }
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }

    // Sorted insertion along a line is the classic degenerate case for
    // incremental SAH insertion; without rotations the tree becomes a chain.
    void TestSortedLineStaysShallow() {
        BVH bvh;
        constexpr EntityIndex count = 1024;
        for (EntityIndex id = 0; id < count; ++id) {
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
        constexpr EntityIndex count = 5000;
        for (EntityIndex id = 0; id < count; ++id) {
            const float x = static_cast<float>(id % 100) * 3.0f;
            const float z = static_cast<float>(id / 100) * 3.0f;
            bvh.Insert(id, Box(glm::vec3(x, 0.0f, z), glm::vec3(1.0f)));
        }
        assert(bvh.Validate());

        for (EntityIndex id = 0; id < count; ++id) {
            bvh.Remove(id);
        }
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }
}

namespace {
    std::vector<EntityIndex> QuerySorted(BVH& bvh, const AABB& bounds) {
        std::vector<EntityIndex> results;
        bvh.Query(bounds, results);
        std::sort(results.begin(), results.end());
        return results;
    }

    bool Overlap(const AABB& a, const AABB& b) {
        return a.min.x <= b.max.x && a.max.x >= b.min.x &&
               a.min.y <= b.max.y && a.max.y >= b.min.y &&
               a.min.z <= b.max.z && a.max.z >= b.min.z;
    }

    void TestQueryEmptyTree() {
        BVH bvh;
        assert(QuerySorted(bvh, Box(glm::vec3(0.0f), glm::vec3(100.0f))).empty());
    }

    // partial overlap must hit: a containment test would miss these
    void TestQueryOverlap() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Insert(2, Box(glm::vec3(3.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Insert(3, Box(glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(1.0f)));

        // straddles the gap between 1 and 2, contains neither
        assert((QuerySorted(bvh, Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(0.8f)))
            == std::vector<EntityIndex>{ 1, 2 }));
        // small box inside leaf 3
        assert((QuerySorted(bvh, Box(glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(0.1f)))
            == std::vector<EntityIndex>{ 3 }));
        // empty space
        assert(QuerySorted(bvh, Box(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(1.0f))).empty());
        // overlapping on x only is not an overlap
        assert(QuerySorted(bvh, Box(glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(1.0f))).empty());
    }

    void TestQueryAppends() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        std::vector<EntityIndex> results{ 99 };
        bvh.Query(Box(glm::vec3(0.0f), glm::vec3(1.0f)), results);
        assert((results == std::vector<EntityIndex>{ 99, 1 }));
    }

    // the fat margin, measured through the public padding function so tests track its value
    float FatMargin() {
        return BVH::ComputeFatAABB(Box(glm::vec3(0.0f), glm::vec3(1.0f))).max.x - 1.0f;
    }

    // a thin probe box spanning [x0, x1] on x, centred on the y/z axes
    AABB XSlab(float x0, float x1) {
        return AABB{ glm::vec3(x0, -0.1f, -0.1f), glm::vec3(x1, 0.1f, 0.1f) };
    }

    // tight box half extent 1 at the origin, so the stored fat box spans [-1 - m, 1 + m]
    void TestMoveWithinFatMarginKeepsBounds() {
        const float m = FatMargin();
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Move(1, Box(glm::vec3(0.5f * m, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(bvh.Validate());

        // only the old fat box reaches past x = -1 - m/2, where a refit box would start
        assert((QuerySorted(bvh, XSlab(-1.0f - 0.9f * m, -1.0f - 0.8f * m))
            == std::vector<EntityIndex>{ 1 }));
    }

    void TestMoveOutsideFatMarginReinserts() {
        const float m = FatMargin();
        const float target = 5.0f + 4.0f * m;
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Insert(2, Box(glm::vec3(-target, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Move(1, Box(glm::vec3(target, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(bvh.Validate());

        assert(QuerySorted(bvh, Box(glm::vec3(0.0f), glm::vec3(0.5f))).empty());
        assert((QuerySorted(bvh, Box(glm::vec3(target, 0.0f, 0.0f), glm::vec3(0.5f)))
            == std::vector<EntityIndex>{ 1 }));

        // fat box ends at target + 1 + m on x: padded once, not twice
        const float edge = target + 1.0f;
        assert((QuerySorted(bvh, XSlab(edge + 0.5f * m, edge + 0.8f * m))
            == std::vector<EntityIndex>{ 1 }));
        assert(QuerySorted(bvh, XSlab(edge + 1.2f * m, edge + 1.5f * m)).empty());
    }

    // reinserting the only leaf takes the root path in both RemoveLeaf and InsertLeaf
    void TestMoveOnlyLeaf() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Move(1, Box(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(bvh.Validate());
        assert(bvh.Height() == 0);
        assert((QuerySorted(bvh, Box(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(0.5f)))
            == std::vector<EntityIndex>{ 1 }));
        assert(QuerySorted(bvh, Box(glm::vec3(0.0f), glm::vec3(0.5f))).empty());
    }

    // reinserting one of two leaves promotes the sibling to root, then rebuilds the parent
    void TestMoveWithTwoLeaves() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Insert(2, Box(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Move(1, Box(glm::vec3(-10.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        assert(bvh.Validate());
        assert(bvh.Height() == 1);
        assert((QuerySorted(bvh, Box(glm::vec3(-10.0f, 0.0f, 0.0f), glm::vec3(0.5f)))
            == std::vector<EntityIndex>{ 1 }));
    }

    // handles stay valid across many reinserting moves
    void TestMoveThenRemove() {
        BVH bvh;
        constexpr EntityIndex count = 64;
        for (EntityIndex id = 0; id < count; ++id) {
            bvh.Insert(id, Box(glm::vec3(float(id) * 3.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        }
        for (int step = 1; step <= 50; ++step) {
            for (EntityIndex id = 0; id < count; ++id) {
                bvh.Move(id, Box(
                    glm::vec3(float(id) * 3.0f, float(step) * 5.0f, 0.0f),
                    glm::vec3(1.0f)
                ));
            }
            assert(bvh.Validate());
        }
        for (EntityIndex id = 0; id < count; ++id) {
            bvh.Remove(id);
        }
        assert(bvh.Validate());
        assert(bvh.Height() == -1);
    }

    void TestFatAABBStretchesAlongDisplacement() {
        const float m = FatMargin();
        const float d = 0.5f;
        const AABB fat = BVH::ComputeFatAABB(
            Box(glm::vec3(0.0f), glm::vec3(1.0f)),
            glm::vec3(d, -d, 0.0f)
        );
        const float ahead = 4.0f * d; // DISPLACEMENT_MULTIPLIER ticks of motion
        const float eps = 1e-5f;
        assert(std::abs(fat.max.x - (1.0f + m + ahead)) < eps);
        assert(std::abs(fat.min.x - (-1.0f - m)) < eps);
        assert(std::abs(fat.min.y - (-1.0f - m - ahead)) < eps);
        assert(std::abs(fat.max.y - (1.0f + m)) < eps);
        assert(std::abs(fat.min.z - (-1.0f - m)) < eps);
        assert(std::abs(fat.max.z - (1.0f + m)) < eps);
    }

    // after one reinsert with velocity, the next few steps along it stay inside the box
    void TestMoveWithVelocityDefersReinsert() {
        const float m = FatMargin();
        const float s = 0.5f;
        const glm::vec3 displacement(s, 0.0f, 0.0f);
        const float start = 10.0f + 4.0f * m; // outside the initial fat box
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Move(1, Box(glm::vec3(start, 0.0f, 0.0f), glm::vec3(1.0f)), displacement);

        // stretched box ends at start + 1 + m + 4s on x
        const float farEdge = start + 1.0f + m + 4.0f * s;
        const AABB farProbe = XSlab(farEdge - 0.05f, farEdge - 0.01f);
        assert((QuerySorted(bvh, farProbe) == std::vector<EntityIndex>{ 1 }));

        for (int step = 1; step <= 3; ++step) {
            const float x = start + float(step) * s;
            bvh.Move(1, Box(glm::vec3(x, 0.0f, 0.0f), glm::vec3(1.0f)), displacement);
            assert(bvh.Validate());
            // a rebuild would have moved the far edge to x + 1 + m + 4s
            assert((QuerySorted(bvh, farProbe) == std::vector<EntityIndex>{ 1 }));
            assert(QuerySorted(bvh, XSlab(farEdge + 0.01f, farEdge + 0.05f)).empty());
        }
    }

    void TestMoveUnknownId() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Move(42, Box(glm::vec3(5.0f), glm::vec3(1.0f))); // logged, ignored
        assert(bvh.Validate());
    }

    // random moves, then every query must find exactly the leaves whose true boxes overlap,
    // plus possibly leaves whose fat box overlaps (never fewer)
    void TestRandomMoveQueryMatchesBruteForce() {
        BVH bvh;
        std::mt19937 rng(99);
        std::uniform_real_distribution<float> position(-50.0f, 50.0f);
        std::uniform_real_distribution<float> step(-2.0f, 2.0f);
        std::uniform_real_distribution<float> extent(0.2f, 2.0f);

        constexpr EntityIndex count = 500;
        std::vector<AABB> tight(count);
        for (EntityIndex id = 0; id < count; ++id) {
            tight[id] = Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            );
            bvh.Insert(id, tight[id]);
        }

        for (int frame = 0; frame < 20; ++frame) {
            for (EntityIndex id = 0; id < count; ++id) {
                const glm::vec3 delta(step(rng), step(rng), step(rng));
                tight[id].min += delta;
                tight[id].max += delta;
                bvh.Move(id, tight[id], delta);
            }
            assert(bvh.Validate());

            for (int q = 0; q < 20; ++q) {
                const AABB query = Box(
                    glm::vec3(position(rng), position(rng), position(rng)),
                    glm::vec3(5.0f)
                );
                const std::vector<EntityIndex> found = QuerySorted(bvh, query);
                for (EntityIndex id = 0; id < count; ++id) {
                    if (Overlap(tight[id], query)) {
                        assert(std::binary_search(found.begin(), found.end(), id));
                    }
                }
                assert(std::adjacent_find(found.begin(), found.end()) == found.end());
            }
        }
    }

    std::vector<ColliderPair> SortedPairs(std::vector<ColliderPair> pairs) {
        std::sort(pairs.begin(), pairs.end());
        return pairs;
    }

    // every insert is a move: the first UpdatePairs reports each overlap once,
    // and a tick where nothing moved reports nothing and visits no nodes
    void TestUpdatePairsInsertThenStationary() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Insert(2, Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Insert(3, Box(glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(1.0f)));

        std::vector<ColliderPair> pairs;
        std::vector<EntityIndex> moved;
        bvh.UpdatePairs(pairs, moved);
        assert((SortedPairs(pairs) == std::vector<ColliderPair>{ { 1, 2 } }));
        std::sort(moved.begin(), moved.end());
        assert((moved == std::vector<EntityIndex>{ 1, 2, 3 }));

        bvh.Move(1, Box(glm::vec3(0.0f), glm::vec3(1.0f))); // inside its fat box, no reinsert
        bvh.UpdatePairs(pairs, moved);
        assert(pairs.empty());
        assert(moved.empty());
        assert(bvh.lastQueryVisitedNodeCount == 0);
    }

    // a leaf that moved and was then removed before UpdatePairs is not reported,
    // and re-adding the same id in the same tick reports only the new leaf
    void TestUpdatePairsSkipsRemovedLeaf() {
        BVH bvh;
        bvh.Insert(1, Box(glm::vec3(0.0f), glm::vec3(1.0f)));
        bvh.Insert(2, Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Insert(3, Box(glm::vec3(20.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        std::vector<ColliderPair> pairs;
        std::vector<EntityIndex> moved;
        bvh.UpdatePairs(pairs, moved);

        bvh.Move(1, Box(glm::vec3(-10.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Remove(1);
        bvh.UpdatePairs(pairs, moved);
        assert(pairs.empty());
        assert(moved.empty());

        bvh.Move(2, Box(glm::vec3(-10.0f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.Remove(2);
        bvh.Insert(2, Box(glm::vec3(20.5f, 0.0f, 0.0f), glm::vec3(1.0f)));
        bvh.UpdatePairs(pairs, moved);
        assert((pairs == std::vector<ColliderPair>{ { 2, 3 } }));
        assert((moved == std::vector<EntityIndex>{ 2 }));
        assert(bvh.Validate());
    }

    // after random moves, UpdatePairs reports exactly the fat overlaps that involve a
    // reinserted leaf, each once, and moved holds exactly the reinserted leaves
    void TestUpdatePairsMatchesBruteForce() {
        BVH bvh;
        std::mt19937 rng(7);
        std::uniform_real_distribution<float> position(-15.0f, 15.0f);
        std::uniform_real_distribution<float> step(-1.0f, 1.0f);
        std::uniform_real_distribution<float> extent(0.2f, 2.0f);
        std::bernoulli_distribution moves(0.3);

        constexpr EntityIndex count = 300;
        std::vector<AABB> tight(count);
        for (EntityIndex id = 0; id < count; ++id) {
            tight[id] = Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            );
            bvh.Insert(id, tight[id]);
        }

        std::vector<ColliderPair> pairs;
        std::vector<EntityIndex> moved;
        for (int tick = 0; tick < 30; ++tick) {
            std::vector<AABB> fatBefore(count);
            for (EntityIndex id = 0; id < count; ++id) {
                fatBefore[id] = *bvh.GetFatAABB(id);
            }
            for (EntityIndex id = 0; id < count; ++id) {
                if (!moves(rng)) {
                    continue;
                }
                const glm::vec3 delta(step(rng), step(rng), step(rng));
                tight[id].min += delta;
                tight[id].max += delta;
                bvh.Move(id, tight[id], delta);
            }

            bvh.UpdatePairs(pairs, moved);
            assert(bvh.Validate());

            // tick 0 also carries the initial inserts, so derive the moved set from the tree
            std::vector<bool> isMoved(count, tick == 0);
            if (tick > 0) {
                for (EntityIndex id = 0; id < count; ++id) {
                    const AABB fat = *bvh.GetFatAABB(id);
                    isMoved[id] = fat.min != fatBefore[id].min || fat.max != fatBefore[id].max;
                }
            }
            std::vector<EntityIndex> expectedMoved;
            for (EntityIndex id = 0; id < count; ++id) {
                if (isMoved[id]) {
                    expectedMoved.push_back(id);
                }
            }
            std::sort(moved.begin(), moved.end());
            assert(moved == expectedMoved);

            std::vector<ColliderPair> expected;
            for (EntityIndex a = 0; a < count; ++a) {
                for (EntityIndex b = a + 1; b < count; ++b) {
                    if ((isMoved[a] || isMoved[b]) &&
                        Overlap(*bvh.GetFatAABB(a), *bvh.GetFatAABB(b))) {
                        expected.push_back({ a, b });
                    }
                }
            }
            assert(SortedPairs(pairs) == expected);
        }
    }
}

int main() {
    TestEmptyTree();
    TestSingleInsertRemove();
    TestErrorPaths();
    TestRandomInsertRemove();
    TestSortedLineStaysShallow();
    TestGrowsPastInitialCapacity();
    TestQueryEmptyTree();
    TestQueryOverlap();
    TestQueryAppends();
    TestMoveWithinFatMarginKeepsBounds();
    TestMoveOutsideFatMarginReinserts();
    TestMoveOnlyLeaf();
    TestMoveWithTwoLeaves();
    TestMoveThenRemove();
    TestFatAABBStretchesAlongDisplacement();
    TestMoveWithVelocityDefersReinsert();
    TestMoveUnknownId();
    TestRandomMoveQueryMatchesBruteForce();
    TestUpdatePairsInsertThenStationary();
    TestUpdatePairsSkipsRemovedLeaf();
    TestUpdatePairsMatchesBruteForce();
    std::printf("bvh_tests: all passed\n");
    return 0;
}
