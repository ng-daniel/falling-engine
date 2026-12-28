#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "falling/renderer/render_stats.h"

namespace falling {

struct ProfilerConfig {
    bool logFps = true;
    bool logReport = true;
};

/**
 * @brief Represents the resulting recording from a single ProfileScope
 * Is like a node in a tree, but the tree is represented like a vector
 */
struct ProfileSample {
    static constexpr std::size_t NO_PARENT = std::numeric_limits<std::size_t>::max();
    const char* name = "";
    std::size_t parentIndex = NO_PARENT;
    double startOffsetMs = 0.0;
    double durationMs = 0.0;
};

/**
 * @brief Represents one frame in its totality,
 * and a vector of all samples taken within the frame
 * in a tree-like representation thing with the indices
 */
struct ProfileFrame {
    double durationMs = 0.0;
    std::vector<ProfileSample> samples;
    RenderStats renderStats;
};

/**
 * @brief The main class for profiling, reachable from anywhere like Time and Logger.
 * Stores the current and previous ProfileFrame and tracks the FPS.
 * Not thread safe, only use it from the main thread
 */
class Profiler {
public:
    // static class stuff
    Profiler() = delete;

    /**
     * @brief Clears the recorded frames and the FPS. Logging settings are kept
     */
    static void Reset();

    static void BeginFrame();

    /**
     * @brief Completes the current frame, and once per second
     * updates the FPS and logs whatever is enabled
     */
    static void EndFrame();
    static void AddRenderStats(const RenderStats& stats);

    /**
     * @brief Get the Last Frame object
     * The reference is only valid until the next EndFrame()
     * at which point it is overridden by the next frame
     *
     * Last frame is empty until the first frame finishes
     * 
     * @return const ProfileFrame& 
     */
    static const ProfileFrame& GetLastFrame() { return lastFrame; }

    // FPS averaged over the last second, zero until the first second has passed
    static float GetFps() { return fps; }

    static void SetFpsLogging(bool enabled) { logFps = enabled; }
    static void SetReportLogging(bool enabled) { logReport = enabled; }

private:
    
    ///
    /// SCOPE MANAGEMENT
    /// -------------------------

    // make friend so profileScopes can communicate
    // their creation and deletion via BeginScope and EndScope
    friend class ProfileScope;

    // type alias for clock bc thats a long nameee
    using Clock = std::chrono::steady_clock;

    // returned by BeginScope when there is no frame to record into
    static constexpr std::size_t NOT_RECORDED = std::numeric_limits<std::size_t>::max();

    // friends :3
    static std::size_t BeginScope(const char* name, Clock::time_point startTime);
    static void EndScope(std::size_t sampleIndex, Clock::time_point startTime);

    ///
    /// FRAME STORAGE
    /// -------------------------
    
    static ProfileFrame currentFrame;
    static ProfileFrame lastFrame;

    // a stack representing the current profile scope stack
    // changes very very often
    static std::vector<std::size_t> liveScopeStack;
    static Clock::time_point frameStart; // start timestamp of current frame 
    static bool recording; // true inbetween BeginFrame and EndFrame

    ///
    /// FPS AND LOGGING
    /// -------------------------

    static Clock::time_point fpsSampleStart;
    static std::uint32_t fpsFrameCount; // frames completed since fpsSampleStart
    static float fps;
    static bool logFps;
    static bool logReport;

    static void LogLastFrame();
};

/**
 * @brief Times the block it is declared in. Does nothing outside of a profiler frame.
 * The name is not copied, so it must be a string literal
 */
class ProfileScope {
public:
    explicit ProfileScope(const char* name);
    ~ProfileScope();
    ProfileScope(const ProfileScope&) = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;
private:
    Profiler::Clock::time_point startTime;
    std::size_t sampleIndex; // idx of the ProfileSample struct associated
                             // with the scope object
};

} // namespace falling
