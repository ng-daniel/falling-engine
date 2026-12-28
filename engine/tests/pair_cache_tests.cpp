#include "physics/bvh.h"
#include "physics/pair_cache.h"

#include <algorithm>
#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <random>
#include <vector>

using namespace falling;

namespace {
    AABB Box(const glm::vec3& center, const glm::vec3& halfExtents) {
        return AABB{ center - halfExtents, center + halfExtents };
    }

    bool Overlap(const AABB& a, const AABB& b) {
        return a.min.x <= b.max.x && a.max.x >= b.min.x &&
               a.min.y <= b.max.y && a.max.y >= b.min.y &&
               a.min.z <= b.max.z && a.max.z >= b.min.z;
    }

    std::vector<ColliderPair> Sorted(std::span<const ColliderPair> pairs) {
        std::vector<ColliderPair> sorted(pairs.begin(), pairs.end());
        std::sort(sorted.begin(), sorted.end());
        return sorted;
    }

    // the cached pair (a, b), or nullptr if it is not in the cache
    ColliderPair* Find(PairCache& cache, EntityIndex a, EntityIndex b) {
        for (ColliderPair& pair : cache.PairsMutable()) {
            if (pair.a == a && pair.b == b) {
                return &pair;
            }
        }
        return nullptr;
    }

    // the same steps as PhysicsManager: BVH move buffer feeding the pair cache
    struct Broadphase {
        BVH bvh;
        PairCache cache;
        std::vector<ColliderPair> found;
        std::vector<EntityIndex> moved;

        void Remove(EntityIndex id) {
            bvh.Remove(id);
            cache.Invalidate(id);
        }

        void Update() {
            bvh.UpdatePairs(found, moved);
            for (const EntityIndex id : moved) {
                cache.Invalidate(id);
            }
            cache.Update(found);
        }
    };

    void TestUpdateReplacesInvalidatedPairs() {
        PairCache cache;
        cache.Invalidate(1);
        cache.Invalidate(4);
        std::vector<ColliderPair> found{ { 1, 2 }, { 1, 3 }, { 4, 5 } };
        cache.Update(found);
        assert((Sorted(cache.Pairs()) == std::vector<ColliderPair>{ { 1, 2 }, { 1, 3 }, { 4, 5 } }));

        // 1 moved away from 2: its pairs are rebuilt, (4,5) is untouched
        cache.Invalidate(1);
        found = { { 1, 3 } };
        cache.Update(found);
        assert((Sorted(cache.Pairs()) == std::vector<ColliderPair>{ { 1, 3 }, { 4, 5 } }));

        // nothing invalidated: nothing changes
        cache.Update({});
        assert((Sorted(cache.Pairs()) == std::vector<ColliderPair>{ { 1, 3 }, { 4, 5 } }));
    }

    void TestRemovedColliderDropsItsPairs() {
        PairCache cache;
        cache.Invalidate(1);
        cache.Invalidate(2);
        cache.Invalidate(4);
        std::vector<ColliderPair> found{ { 1, 2 }, { 2, 3 }, { 4, 5 } };
        cache.Update(found);

        cache.Invalidate(2); // removed: invalidated with no replacement pairs
        cache.Update({});
        assert((Sorted(cache.Pairs()) == std::vector<ColliderPair>{ { 4, 5 } }));
    }

    // a pair found again after its collider was invalidated keeps its impulse,
    // and a pair whose colliders were not invalidated is untouched
    void TestRefoundPairKeepsImpulse() {
        PairCache cache;
        cache.Invalidate(1);
        cache.Invalidate(4);
        std::vector<ColliderPair> found{ { 1, 2 }, { 4, 5 } };
        cache.Update(found);
        Find(cache, 1, 2)->cache.impulses[0] = 3.0f;
        Find(cache, 4, 5)->cache.impulses[0] = 7.0f;

        cache.Invalidate(1);
        found = { { 1, 2 } };
        cache.Update(found);
        assert(Find(cache, 1, 2) && Find(cache, 1, 2)->cache.impulses[0] == 3.0f);
        assert(Find(cache, 4, 5) && Find(cache, 4, 5)->cache.impulses[0] == 7.0f);
    }

    // the whole contact cache is carried over: count, points and every impulse
    void TestRefoundPairKeepsWholeCache() {
        PairCache cache;
        cache.Invalidate(1);
        std::vector<ColliderPair> found{ { 1, 2 } };
        cache.Update(found);
        ContactCache& stored = Find(cache, 1, 2)->cache;
        stored.count = 2;
        stored.points[1] = glm::vec3(1.0f, 2.0f, 3.0f);
        stored.impulses = { 1.0f, 2.0f, 0.0f, 0.0f };

        cache.Invalidate(1);
        cache.Update(found);
        const ContactCache& kept = Find(cache, 1, 2)->cache;
        assert(kept.count == 2);
        assert(kept.points[1] == glm::vec3(1.0f, 2.0f, 3.0f));
        assert(kept.impulses[0] == 1.0f && kept.impulses[1] == 2.0f);
    }

    ContactManifold Manifold(std::initializer_list<glm::vec3> points) {
        ContactManifold manifold;
        for (const glm::vec3& point : points) {
            manifold.points[manifold.count++] = ContactPoint{ point, 0.1f };
        }
        return manifold;
    }

    // a new point takes the impulse of the nearest old point within the match distance,
    // whatever order the points come in
    void TestMatchImpulses() {
        ContactCache cache;
        assert(cache.MatchImpulses(Manifold({ glm::vec3(0.0f) }))[0] == 0.0f); // empty cache

        cache.count = 3;
        cache.points = { glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f) };
        cache.impulses = { 1.0f, 2.0f, 3.0f, 9.0f };

        const float shift = 0.5f * PHYS_CONTACT_MATCH_DISTANCE;
        const std::array<float, MAX_MANIFOLD_POINTS> matched = cache.MatchImpulses(Manifold({
            glm::vec3(0.0f, 0.0f, 1.0f + shift),          // old point 2, moved a little
            glm::vec3(1.0f, shift, 0.0f),                 // old point 1
            glm::vec3(0.0f),                              // old point 0
            glm::vec3(5.0f, 0.0f, 0.0f),                  // new: nothing near it
        }));
        assert(matched[0] == 3.0f);
        assert(matched[1] == 2.0f);
        assert(matched[2] == 1.0f);
        assert(matched[3] == 0.0f); // slot 3 is past count, so its 9 is never matched
    }

    // a point that moved farther than the match distance starts at 0
    void TestMatchImpulsesBeyondDistance() {
        ContactCache cache;
        cache.count = 1;
        cache.impulses[0] = 1.0f;
        const glm::vec3 moved(2.0f * PHYS_CONTACT_MATCH_DISTANCE, 0.0f, 0.0f);
        assert(cache.MatchImpulses(Manifold({ moved }))[0] == 0.0f);
    }

    // two new points near one old point: only the nearer takes its impulse
    void TestMatchImpulsesUsesOldPointOnce() {
        ContactCache cache;
        cache.count = 1;
        cache.impulses[0] = 1.0f;
        const float d = 0.2f * PHYS_CONTACT_MATCH_DISTANCE;
        const std::array<float, MAX_MANIFOLD_POINTS> matched = cache.MatchImpulses(Manifold({
            glm::vec3(d, 0.0f, 0.0f), glm::vec3(2.0f * d, 0.0f, 0.0f) }));
        assert(matched[0] == 1.0f);
        assert(matched[1] == 0.0f);
    }

    // a pair that is no longer found is dropped, and a new pair starts at 0
    void TestNewPairStartsAtZero() {
        PairCache cache;
        cache.Invalidate(1);
        std::vector<ColliderPair> found{ { 1, 2 } };
        cache.Update(found);
        Find(cache, 1, 2)->cache.impulses[0] = 3.0f;

        cache.Invalidate(1);
        found = { { 1, 3 } };
        cache.Update(found);
        assert(Find(cache, 1, 2) == nullptr);
        assert(Find(cache, 1, 3) && Find(cache, 1, 3)->cache.impulses[0] == 0.0f);
    }

    // a removed collider drops its pairs even if they hold an impulse
    void TestRemovedColliderDropsImpulse() {
        PairCache cache;
        cache.Invalidate(2);
        std::vector<ColliderPair> found{ { 1, 2 }, { 2, 3 } };
        cache.Update(found);
        Find(cache, 1, 2)->cache.impulses[0] = 3.0f;
        Find(cache, 2, 3)->cache.impulses[0] = 4.0f;

        cache.Invalidate(2);
        cache.Update({});
        assert(cache.Pairs().empty());
    }

    // a static collider with a lower id than the body it overlaps must still be paired
    void TestStaticColliderWithLowerId() {
        Broadphase broadphase;
        broadphase.bvh.Insert(0, Box(glm::vec3(0.0f), glm::vec3(1.0f)));   // static
        broadphase.bvh.Insert(5, Box(glm::vec3(10.0f), glm::vec3(1.0f)));  // body, far away
        broadphase.Update();
        assert(broadphase.cache.Pairs().empty());

        broadphase.bvh.Move(5, Box(glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(1.0f)));
        broadphase.Update();
        assert((Sorted(broadphase.cache.Pairs()) == std::vector<ColliderPair>{ { 0, 5 } }));
    }

    // random moves, removals and re-inserts of freed ids: after every update the cache
    // holds exactly the pairs of live colliders whose fat AABBs overlap
    void TestRandomMatchesBruteForce() {
        Broadphase broadphase;
        std::mt19937 rng(1234);
        std::uniform_real_distribution<float> position(-15.0f, 15.0f);
        std::uniform_real_distribution<float> step(-1.0f, 1.0f);
        std::uniform_real_distribution<float> extent(0.2f, 2.0f);
        std::bernoulli_distribution moves(0.5);
        std::bernoulli_distribution churn(0.03);

        auto randomBox = [&]() {
            return Box(
                glm::vec3(position(rng), position(rng), position(rng)),
                glm::vec3(extent(rng), extent(rng), extent(rng))
            );
        };

        constexpr EntityIndex count = 300;
        std::vector<AABB> tight(count);
        std::vector<bool> alive(count, true);
        for (EntityIndex id = 0; id < count; ++id) {
            tight[id] = randomBox();
            broadphase.bvh.Insert(id, tight[id]);
        }

        for (int tick = 0; tick < 40; ++tick) {
            for (EntityIndex id = 0; id < count; ++id) {
                if (churn(rng)) {
                    // remove a live collider, or re-add a removed one (id reuse)
                    if (alive[id]) {
                        broadphase.Remove(id);
                    }
                    else {
                        tight[id] = randomBox();
                        broadphase.bvh.Insert(id, tight[id]);
                    }
                    alive[id] = !alive[id];
                    continue;
                }
                if (alive[id] && moves(rng)) {
                    const glm::vec3 delta(step(rng), step(rng), step(rng));
                    tight[id].min += delta;
                    tight[id].max += delta;
                    broadphase.bvh.Move(id, tight[id], delta);
                }
            }

            broadphase.Update();
            assert(broadphase.bvh.Validate());

            std::vector<ColliderPair> expected;
            for (EntityIndex a = 0; a < count; ++a) {
                for (EntityIndex b = a + 1; b < count; ++b) {
                    if (alive[a] && alive[b] &&
                        Overlap(*broadphase.bvh.GetFatAABB(a), *broadphase.bvh.GetFatAABB(b))) {
                        expected.push_back({ a, b });
                    }
                }
            }
            assert(Sorted(broadphase.cache.Pairs()) == expected);
        }
    }
}

int main() {
    TestUpdateReplacesInvalidatedPairs();
    TestRemovedColliderDropsItsPairs();
    TestRefoundPairKeepsImpulse();
    TestRefoundPairKeepsWholeCache();
    TestMatchImpulses();
    TestMatchImpulsesBeyondDistance();
    TestMatchImpulsesUsesOldPointOnce();
    TestNewPairStartsAtZero();
    TestRemovedColliderDropsImpulse();
    TestStaticColliderWithLowerId();
    TestRandomMatchesBruteForce();
    std::printf("pair_cache_tests: all passed\n");
    return 0;
}
