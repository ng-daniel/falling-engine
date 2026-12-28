#include "falling/debug/profiler.h"
#include "falling/debug/logger.h"

#include <cassert>
#include <string>
#include <utility>

namespace falling {

namespace {
    const float FPS_SAMPLE_INTERVAL = 1.0f; // seconds between FPS updates and logs
}

ProfileFrame Profiler::currentFrame;
ProfileFrame Profiler::lastFrame;
std::vector<std::size_t> Profiler::liveScopeStack;
Profiler::Clock::time_point Profiler::frameStart;
bool Profiler::recording = false;
Profiler::Clock::time_point Profiler::fpsSampleStart = Profiler::Clock::now();
std::uint32_t Profiler::fpsFrameCount = 0;
float Profiler::fps = 0.0f;
bool Profiler::logFps = false;
bool Profiler::logReport = false;

void Profiler::Reset() {
    assert(liveScopeStack.empty());

    currentFrame = {};
    lastFrame = {};
    recording = false;
    fpsSampleStart = Clock::now();
    fpsFrameCount = 0;
    fps = 0.0f;
}

void Profiler::BeginFrame() {
    assert(!recording);
    assert(liveScopeStack.empty());

    currentFrame.samples.clear();
    currentFrame.durationMs = 0.0;
    currentFrame.renderStats = {};
    frameStart = Clock::now();
    recording = true;
}

void Profiler::EndFrame() {
    assert(recording);
    assert(liveScopeStack.empty());

    const Clock::time_point frameEnd = Clock::now();
    currentFrame.durationMs = std::chrono::duration<double, std::milli>(
        frameEnd - frameStart
    ).count();
    std::swap(currentFrame, lastFrame);
    recording = false;

    fpsFrameCount++;
    const float elapsed = std::chrono::duration<float>(frameEnd - fpsSampleStart).count();
    if (elapsed < FPS_SAMPLE_INTERVAL) {
        return;
    }
    fps = static_cast<float>(fpsFrameCount) / elapsed;
    fpsSampleStart = frameEnd;
    fpsFrameCount = 0;

    if (logFps) {
        // round to nearest integer
        Logger::Info("Profiler", "FPS: " + std::to_string(static_cast<std::uint32_t>(fps + 0.5f)));
    }
    if (logReport) {
        LogLastFrame();
    }
}

void Profiler::AddRenderStats(const RenderStats& stats) {
    assert(recording);
    currentFrame.renderStats.vertices += stats.vertices;
    currentFrame.renderStats.indices += stats.indices;
    currentFrame.renderStats.triangles += stats.triangles;
}

std::size_t Profiler::BeginScope(const char* name, Clock::time_point startTime) {
    if (!recording) {
        return NOT_RECORDED;
    }

    const std::size_t parentIndex = liveScopeStack.empty()
        ? ProfileSample::NO_PARENT
        : liveScopeStack.back();
    const std::size_t sampleIndex = currentFrame.samples.size();
    const double startOffsetMs = std::chrono::duration<double, std::milli>(
        startTime - frameStart
    ).count();

    currentFrame.samples.push_back(
        {name,
             parentIndex,
             startOffsetMs,
             0.0
        }
    );
    liveScopeStack.push_back(sampleIndex);
    return sampleIndex;
}

void Profiler::EndScope(std::size_t sampleIndex, Clock::time_point startTime) {
    if (sampleIndex == NOT_RECORDED) {
        return;
    }
    assert(recording);
    assert(!liveScopeStack.empty());
    assert(liveScopeStack.back() == sampleIndex);

    currentFrame.samples[sampleIndex].durationMs = std::chrono::duration<double, std::milli>(
        Clock::now() - startTime
    ).count();
    liveScopeStack.pop_back();
}

void Profiler::LogLastFrame() {
    Logger::Info("Profiler", "FRAME PERFORMANCE DATA:");
    Logger::Info("Profiler", "----------------------------------------");
    Logger::Info("Profiler", "Duration: " + std::to_string(lastFrame.durationMs) + " ms");
    Logger::Info("Profiler", "Submitted vertices: " + std::to_string(lastFrame.renderStats.vertices));
    Logger::Info("Profiler", "Submitted indices: " + std::to_string(lastFrame.renderStats.indices));
    Logger::Info("Profiler", "Submitted triangles: " + std::to_string(lastFrame.renderStats.triangles));
    for (const auto& sample : lastFrame.samples) {
        std::string indent;
        std::size_t parentIndex = sample.parentIndex;
        while (parentIndex != ProfileSample::NO_PARENT) {
            indent += "  ";
            parentIndex = lastFrame.samples[parentIndex].parentIndex;
        }
        Logger::Info("Profiler", indent + sample.name + ": " + std::to_string(sample.durationMs) + " ms");
    }
    Logger::Info("Profiler", "----------------------------------------");
}

ProfileScope::ProfileScope(const char* name)
    : startTime(std::chrono::steady_clock::now())
    , sampleIndex(Profiler::BeginScope(name, startTime)) {
}

ProfileScope::~ProfileScope() {
    Profiler::EndScope(sampleIndex, startTime);
}

} // namespace falling
