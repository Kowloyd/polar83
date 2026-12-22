#pragma once
#include "Modulation/ModulationEngine.h"

namespace polar {

enum class Curve : int { Linear, Bezier, Exponential, Logarithmic, Step, Random, SmoothRandom, count };
inline constexpr const char* kCurveNames = "Linear|Bezier|Exponential|Logarithmic|Step|Random|Smooth Random";

/** Breakpoint. `curve` and `bend` describe the segment that starts here. */
struct TimePoint { float t = 0, v = 0.5f; Curve curve = Curve::Linear; float bend = 0; };

struct TimeLane {
    static constexpr int kMaxPoints = 256;
    int param = -1;                                    // controlled parameter or -1
    bool enabled = true;
    int count = 0;
    std::array<TimePoint, kMaxPoints> point {};        // sorted by t

    bool active() const noexcept { return enabled && param >= 0 && count > 0; }
    double evaluate(double t, std::uint32_t seed) const noexcept;
    /** Inserts in time order; false when the lane is full. */
    bool insert(TimePoint p) noexcept;
    void erase(int index) noexcept;
};

struct Timeline {
    static constexpr int kLanes = 8;
    std::array<TimeLane, kLanes> lane {};
};

/** Playhead. Position is 0..1 over the timeline length. */
class TimeDesigner {
public:
    enum Mode { OneShot, Loop, Reverse, PingPong, Hold, RandomEvolution };
    void prepare(double fs, int tick) noexcept { dt_ = tick / fs; reset(); }
    void reset() noexcept { pos_ = 0; dir_ = 1; running_ = false; finished_ = false; pass_ = 0; amount_ = 0; rng_.setSeed(830); from_ = to_ = 0; leg_ = 1; wasPlaying_ = wasOn_ = false; }
    void start() noexcept { pos_ = 0; dir_ = 1; running_ = true; finished_ = false; ++pass_; from_ = 0; to_ = 0; leg_ = 1; }
    void stop() noexcept { running_ = false; finished_ = false; }

    void tick(const Values& v, const HostInfo& host) noexcept;
    /** How strongly the curves replace the base values, 0..1; fades to avoid jumps. */
    double amount() const noexcept { return amount_; }
    double position() const noexcept { return shown_; }
    bool running() const noexcept { return running_; }
    std::uint32_t pass() const noexcept { return pass_; }

private:
    double dt_ = 0.00067, pos_ = 0, dir_ = 1, amount_ = 0, shown_ = 0;
    double from_ = 0, to_ = 0, leg_ = 1, legLength_ = 1;
    bool running_ = false, finished_ = false, wasPlaying_ = false, wasOn_ = false;
    std::uint32_t pass_ = 0;
    Random rng_ { 830 };
};

} // namespace polar
