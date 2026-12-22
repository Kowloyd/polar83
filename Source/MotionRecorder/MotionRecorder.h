#pragma once
#include "Parameters/Params.h"

namespace polar {

/** Recorded movements: up to four parameters, 50 values per second, 60 seconds. */
struct MotionData {
    static constexpr int kTracks = 4, kRate = 50, kMax = 60 * kRate;
    int length = 0;                                             // samples in every used track
    std::array<int, kTracks> param { -1, -1, -1, -1 };          // parameter index or -1
    std::array<std::array<float, kMax>, kTracks> value {};      // normalised 0..1
};

/** Collects movements on the message thread: whatever is moved while recording gets a track. */
class MotionCapture {
public:
    void begin(const std::array<float, kNumParams>& now) {
        data_ = MotionData {}; start_ = last_ = now; active_ = true;
    }
    /** Call kRate times per second with the current normalised values. */
    bool push(const std::array<float, kNumParams>& now) {
        if (!active_ || data_.length >= MotionData::kMax) return false;
        for (int i = 0; i < kNumParams; ++i) {
            const auto k = static_cast<std::size_t>(i);
            if (!table::kRaw[i].mod || std::abs(now[k] - start_[k]) < 0.002f) continue;
            if (std::find(data_.param.begin(), data_.param.end(), i) != data_.param.end()) continue;
            const auto free = std::find(data_.param.begin(), data_.param.end(), -1);
            if (free == data_.param.end()) break;
            *free = i;
            auto& t = data_.value[static_cast<std::size_t>(free - data_.param.begin())];
            std::fill(t.begin(), t.begin() + data_.length, start_[k]);
        }
        for (std::size_t t = 0; t < data_.param.size(); ++t)
            if (data_.param[t] >= 0) data_.value[t][static_cast<std::size_t>(data_.length)] = now[static_cast<std::size_t>(data_.param[t])];
        ++data_.length;
        return true;
    }
    const MotionData& end() { active_ = false; return data_; }
    bool active() const noexcept { return active_; }
    const MotionData& data() const noexcept { return data_; }
private:
    MotionData data_;
    std::array<float, kNumParams> start_ {}, last_ {};
    bool active_ = false;
};

/** Playback on the audio thread. */
class MotionPlayer {
public:
    void prepare(double fs, int tick) noexcept { dt_ = tick / fs; reset(); }
    void reset() noexcept { pos_ = 0; dir_ = 1; done_ = false; primed_ = false; }
    void restart() noexcept { reset(); }

    void tick(const MotionData& d, const Values& v) noexcept {
        playing_ = v.on(P::mrPlay) && d.length > 1;
        if (!playing_) { reset(); return; }
        const double end = d.length - 1, move = dt_ * MotionData::kRate * v[P::mrSpeed];
        const int mode = v.choice(P::mrMode);
        if (mode == 1) { pos_ += move; if (pos_ >= end) { pos_ = end; done_ = true; } }
        else if (mode == 3) {
            pos_ += dir_ * move;
            if (pos_ >= end) { pos_ = end; dir_ = -1; } else if (pos_ <= 0) { pos_ = 0; dir_ = 1; }
        } else { pos_ += move; if (pos_ >= end) pos_ = std::fmod(pos_, end); }
        const double at = mode == 2 ? end - pos_ : pos_;
        const int i = std::clamp(static_cast<int>(at), 0, d.length - 2);
        const double f = at - i;
        const int q = v.choice(P::mrQuant);
        const double k = primed_ ? 1.0 - std::exp(-dt_ / (0.002 + 0.8 * v[P::mrSmooth] * v[P::mrSmooth])) : 1.0;
        for (std::size_t t = 0; t < 4; ++t) {
            if (d.param[t] < 0) { value_[t] = 0.0; continue; }
            const auto& s = d.value[t];
            double x = lerp(s[static_cast<std::size_t>(i)], s[static_cast<std::size_t>(i) + 1], f);
            if (q > 1) x = std::floor(x * (q - 1) + 0.5) / (q - 1);
            value_[t] += k * (x - value_[t]);
        }
        primed_ = true;
    }
    bool playing() const noexcept { return playing_; }
    double value(std::size_t t) const noexcept { return value_[t]; }
    double position() const noexcept { return pos_; }
private:
    double dt_ = 0.00067, pos_ = 0, dir_ = 1;
    bool done_ = false, primed_ = false, playing_ = false;
    std::array<double, 4> value_ {};
};

} // namespace polar
