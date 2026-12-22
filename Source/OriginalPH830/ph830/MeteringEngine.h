#pragma once
#include <array>
#include <atomic>

namespace ph830 {

/** Lock-free audio-to-GUI telemetry. The audio thread is the only writer of the peaks,
    except for the exchange() performed by the reader; a lost peak is harmless. */
struct MeteringEngine {
    std::array<std::atomic<float>, 2> inputPeak {}, outputPeak {}, mixerPeak {};
    std::array<std::atomic<float>, 2> modulation {}, shiftHz {};
    std::atomic<float> lfoPhase { 0.0f };

    static void raise(std::atomic<float>& a, float v) noexcept {
        if (v > a.load(std::memory_order_relaxed)) a.store(v, std::memory_order_relaxed);
    }
    static float take(std::atomic<float>& a) noexcept {
        return a.exchange(0.0f, std::memory_order_relaxed);
    }
};

} // namespace ph830
