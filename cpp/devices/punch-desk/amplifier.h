#pragma once

// The amplifier of the punch desk and what stands round it: its bend, the
// supply it draws from, the iron it drives and the ring of that iron. The
// kit's Stage and Iron do the bending; what is here is what makes this desk
// quick.
//
// Why a stroke's front comes out of it whole and its body does not:
//
//   1. The amplifier draws on a small reservoir. A front of ten milliseconds
//      finds it full and goes through at full size; a body that goes on uses
//      it up, and the amplifier turns itself down, slowly, before it has to
//      bend much. The rails come nearer as well, by less.
//   2. A core's flux is the voltage summed over time. A front is over before
//      the core is full; the body fills it, and its lows round off.
//   3. The leakage of a step-up winding rings with its capacitance at some
//      kilohertz. What damps the ring is the resistance of the amplifier in
//      front. Output transistors that carry a stroke's current have little of
//      it, so the ring is free; once the supply has given way there is more,
//      and the ring is damped.
//
// So the snap is in the timing. The bend itself is long and round, and only
// the lows and the middle go into it: see Middle.

#include "../../kit/desk.h"
#include "../../kit/kit.h"

namespace livemix {
namespace punch_desk {

// Where the amplifier stops in the end, in full scale: +8.3 dBFS.
constexpr float kRail = 2.6f;

// Two matched halves, so next to no second harmonic. The slope gives a
// little from the first volt on and is gone at twice the rail: a third that
// grows 2 dB with each dB and a fifth far under it.
inline kit::StageSpec amplifier() {
  kit::StageSpec spec;
  spec.up = spec.down = kRail;
  spec.knee = 1.0f;
  spec.second = 0.00005f;
  spec.couple_hz = 1.5f;
  return spec;
}

// The same amplifier as one of a strip's: its rails and its knee stray like
// any part, but the two halves are matched, so next to nothing is left of an
// ordinary stage's lean to one side.
inline kit::StageSpec amplifier_of(const kit::SideTolerance& own, float guard) {
  kit::StageSpec spec = amplifier();
  const float second = spec.second;
  spec = own.bend(spec);
  spec.second = second + 0.005f * own.bias;
  spec.guard = guard;
  return spec;
}

// The output iron: a small core with a step-up, which a full level fills in
// the middle lows, not only in the deepest. Its low corner has no bump.
inline kit::IronSpec output_iron() {
  kit::IronSpec spec;
  spec.full_hz = 64.0f;
  spec.soft = 1.0f;
  spec.lag = 0.0003f;
  spec.low_hz = 5.0f;
  spec.low_q = 0.7f;
  spec.ring_hz = 0.0f;  // it rings inside the band: see Ring
  return spec;
}

// The supply both sides share, and what it leaves of the amplifier's gain.
// Runs at the device's rate.
class Supply {
 public:
  void init(float rate) {
    go_ = 1.0f / (kGoSeconds * rate);
    come_ = 1.0f / (kComeSeconds * rate);
    sag_ = 1.0f / (kSagSeconds * rate);
    quick_ = 1.0f / (kQuickSeconds * rate);
    slow_ = 1.0f / (kSlowSeconds * rate);
    reset();
  }
  void reset() {
    used_ = sagged_ = current_ = risen_ = 0.0f;
    left_ = 1.0f;
  }

  // `asked` is the size of what the amplifier is asked for, the mean of both
  // sides; `depth` 0 (a stiff supply) to 2 (a small one).
  void tick(float asked, float depth) {
    // The idle current covers what is small. The most it can give is 3.
    const float square = asked * asked;
    const float wanted = asked * square / (square + kIdle);
    const float drawn = wanted / (1.0f + wanted * (1.0f / 3.0f));
    used_ = settle_to_zero(used_ + (drawn - used_) * (drawn > used_ ? go_ : come_));
    sagged_ = settle_to_zero(sagged_ + (used_ - sagged_) * sag_);
    current_ = settle_to_zero(current_ + (drawn - current_) * (drawn > current_ ? quick_ : slow_));
    risen_ = settle_to_zero(risen_ + (current_ - risen_) * quick_);
    left_ = 1.0f / (1.0f + depth * sagged_);
  }

  float left() const { return left_; }  // 1 full
  // The current of a front: what is drawn now while the supply is still full.
  float front() const { return kit::max(0.0f, risen_ - 1.5f * used_); }

 private:
  static constexpr float kIdle = 0.36f;
  static constexpr float kGoSeconds = 0.012f;
  static constexpr float kComeSeconds = 0.09f;
  static constexpr float kSagSeconds = 0.009f;
  static constexpr float kQuickSeconds = 0.0006f;
  static constexpr float kSlowSeconds = 0.008f;

  float go_ = 0.0f, come_ = 0.0f, sag_ = 0.0f, quick_ = 0.0f, slow_ = 0.0f;
  float used_ = 0.0f, sagged_ = 0.0f, current_ = 0.0f, risen_ = 0.0f, left_ = 1.0f;
};

// The lows and the middle, which are what the circuit bends. A core is not
// filled by the highs, and an amplifier with little to do up there does not
// bend them: so what they are given is the clean way round.
class Middle {
 public:
  static constexpr float kHz = 2200.0f;
  void init(float rate) {
    go_ = 1.0f - std::exp(-kit::kTwoPi * kHz / rate);
    reset();
  }
  void reset() { low_[0] = low_[1] = 0.0f; }
  float process(int side, float x) { return low_[side] = settle_to_zero(low_[side] + (x - low_[side]) * go_); }

 private:
  float go_ = 0.0f, low_[2] = {};
};

// The ring of the winding, broad and damped, on top of what goes through.
// It bends nothing, so it runs at the device's own rate.
class Ring {
 public:
  static constexpr float kHz = 6500.0f;
  static constexpr float kQ = 0.75f;

  void init(float rate) {
    rate_ = rate;
    set(1.0f, 1.0f);
    reset();
  }
  void reset() { one_ = two_ = kit::Two{}; }
  // The two sides' own corners.
  void set(float left, float right) {
    const float corner[2] = {left, right};
    for (int s = 0; s < 2; ++s) {
      const double g = std::tan(3.14159265358979 * kHz * corner[s] / rate_), k = 1.0 / kQ;
      a1_[s] = 1.0 / (1.0 + g * (g + k));
      a2_[s] = g * a1_[s];
      a3_[s] = g * a2_[s];
    }
  }
  // `height` is what is added at the middle of the ring: 0.41 is 3 dB.
  void process(float* left, float* right, float height) {
    kit::Two x = {*left, *right};
    const kit::Two v3 = x - two_;
    const kit::Two band = a1_ * one_ + a2_ * v3;
    const kit::Two low = two_ + a2_ * one_ + a3_ * v3;
    one_ = 2.0 * band - one_;
    two_ = 2.0 * low - two_;
    const auto still = one_ * one_ + two_ * two_ < 1.0e-30;
    one_ = still ? kit::two(0.0) : one_;
    two_ = still ? kit::two(0.0) : two_;
    x += band * static_cast<double>(height / kQ);
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

 private:
  float rate_ = 48000.0f;
  kit::Two a1_ = {}, a2_ = {}, a3_ = {}, one_ = {}, two_ = {};
};

}  // namespace punch_desk
}  // namespace livemix
