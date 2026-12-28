#include "falling/debug/profiler.h"

#include <cassert>
#include <chrono>
#include <cstdint>
#include <limits>
#include <string_view>
#include <thread>

using namespace falling;

namespace {
    void TestIndexedGeometryCounts() {
        RenderStats stats;
        stats.AddIndexedTriangles(4, 6, 10);
        assert(stats.vertices == 40);
        assert(stats.indices == 60);
        assert(stats.triangles == 20);

        // Incomplete triangles are discarded independently for each instance.
        stats.AddIndexedTriangles(5, 7, 2);
        assert(stats.vertices == 50);
        assert(stats.indices == 74);
        assert(stats.triangles == 24);

        stats.AddIndexedTriangles(4, 6, 0);
        stats.AddIndexedTriangles(4, 0, 10);
        assert(stats.vertices == 50);
        assert(stats.indices == 74);
        assert(stats.triangles == 24);
    }

    void TestGeometryCountsUse64BitArithmetic() {
        const std::uint32_t count = std::numeric_limits<std::uint32_t>::max();
        RenderStats stats;
        stats.AddIndexedTriangles(count, count, 3);
        assert(stats.vertices == 12'884'901'885ULL);
        assert(stats.indices == 12'884'901'885ULL);
        assert(stats.triangles == 4'294'967'295ULL);

        Profiler::Reset();
        Profiler::BeginFrame();
        Profiler::AddRenderStats(stats);
        Profiler::AddRenderStats(stats);
        Profiler::EndFrame();
        const RenderStats& total = Profiler::GetLastFrame().renderStats;
        assert(total.vertices == 25'769'803'770ULL);
        assert(total.indices == 25'769'803'770ULL);
        assert(total.triangles == 8'589'934'590ULL);
    }

    void TestFrameRenderStats() {
        Profiler::Reset();
        const RenderStats& initial = Profiler::GetLastFrame().renderStats;
        assert(initial.vertices == 0);
        assert(initial.indices == 0);
        assert(initial.triangles == 0);

        Profiler::BeginFrame();
        Profiler::AddRenderStats({40, 60, 20});
        Profiler::AddRenderStats({3, 3, 1});
        Profiler::EndFrame();
        const RenderStats& completed = Profiler::GetLastFrame().renderStats;
        assert(completed.vertices == 43);
        assert(completed.indices == 63);
        assert(completed.triangles == 21);

        // Last frame stays available while the next frame is being recorded.
        Profiler::BeginFrame();
        Profiler::AddRenderStats({4, 6, 2});
        assert(Profiler::GetLastFrame().renderStats.vertices == 43);
        assert(Profiler::GetLastFrame().renderStats.indices == 63);
        assert(Profiler::GetLastFrame().renderStats.triangles == 21);
        Profiler::EndFrame();
        assert(Profiler::GetLastFrame().renderStats.vertices == 4);
        assert(Profiler::GetLastFrame().renderStats.indices == 6);
        assert(Profiler::GetLastFrame().renderStats.triangles == 2);

        // Both reused frame buffers must reset, including frames with no draws.
        for (int i = 0; i < 2; ++i) {
            Profiler::BeginFrame();
            Profiler::EndFrame();
            assert(Profiler::GetLastFrame().renderStats.vertices == 0);
            assert(Profiler::GetLastFrame().renderStats.indices == 0);
            assert(Profiler::GetLastFrame().renderStats.triangles == 0);
        }
    }

    void TestNestedScopesAndCompletedFrame() {
        Profiler::Reset();
        assert(Profiler::GetLastFrame().samples.empty());

        Profiler::BeginFrame();
        {
            ProfileScope outer("Render");
            {
                ProfileScope inner("Build commands");
            }
        }
        {
            ProfileScope sibling("Present");
        }
        Profiler::EndFrame();

        const ProfileFrame& frame = Profiler::GetLastFrame();
        assert(frame.samples.size() == 3);
        assert(std::string_view(frame.samples[0].name) == "Render");
        assert(std::string_view(frame.samples[1].name) == "Build commands");
        assert(std::string_view(frame.samples[2].name) == "Present");
        assert(frame.samples[0].parentIndex == ProfileSample::NO_PARENT);
        assert(frame.samples[1].parentIndex == 0);
        assert(frame.samples[2].parentIndex == ProfileSample::NO_PARENT);

        for (const ProfileSample& sample : frame.samples) {
            assert(sample.startOffsetMs >= 0.0);
            assert(sample.durationMs >= 0.0);
            assert(sample.startOffsetMs + sample.durationMs <= frame.durationMs);
        }
    }

    void TestNextFrameReplacesCompletedFrame() {
        Profiler::Reset();
        Profiler::BeginFrame();
        {
            ProfileScope scope("First");
        }
        Profiler::EndFrame();
        assert(std::string_view(Profiler::GetLastFrame().samples[0].name) == "First");

        Profiler::BeginFrame();
        assert(Profiler::GetLastFrame().samples.size() == 1);
        Profiler::EndFrame();
        assert(Profiler::GetLastFrame().samples.empty());
        assert(Profiler::GetLastFrame().durationMs >= 0.0);
    }

    void TestFpsAveragesOverOneSecond() {
        Profiler::Reset();
        assert(Profiler::GetFps() == 0.0f);

        // no FPS until a full second has been sampled
        Profiler::BeginFrame();
        Profiler::EndFrame();
        assert(Profiler::GetFps() == 0.0f);

        // 2 frames in just over a second, so slightly under 2 FPS
        Profiler::BeginFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1010));
        Profiler::EndFrame();
        assert(Profiler::GetFps() > 1.0f);
        assert(Profiler::GetFps() < 2.0f);

        Profiler::Reset();
        assert(Profiler::GetFps() == 0.0f);
    }

    void TestScopesOutsideFrameAreIgnored() {
        Profiler::Reset();
        {
            // opened before the frame, so it must not end up in it
            ProfileScope outside("Outside");
            Profiler::BeginFrame();
            {
                ProfileScope inside("Inside");
            }
            Profiler::EndFrame();
        }
        {
            ProfileScope after("After");
        }

        const ProfileFrame& frame = Profiler::GetLastFrame();
        assert(frame.samples.size() == 1);
        assert(std::string_view(frame.samples[0].name) == "Inside");
        assert(frame.samples[0].parentIndex == ProfileSample::NO_PARENT);
    }
}

int main() {
    TestIndexedGeometryCounts();
    TestGeometryCountsUse64BitArithmetic();
    TestFrameRenderStats();
    TestNestedScopesAndCompletedFrame();
    TestNextFrameReplacesCompletedFrame();
    TestFpsAveragesOverOneSecond();
    TestScopesOutsideFrameAreIgnored();
}
