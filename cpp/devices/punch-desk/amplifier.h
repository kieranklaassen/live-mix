#pragma once

// The amplifier of the punch desk and what stands round it: its bend, the
// supply it draws from, the iron it drives and the ring of that iron. The
// kit's Stage and Iron do the bending; what is here is what makes this desk
// quick.
//
// Why a stroke's front comes out of it whole and its body does not:
//
//   1. The amplifier draws on a small reservoir of its own. A front of ten
//      milliseconds finds it full and goes through at full size; a body that
//      goes on uses it up, and the amplifier turns itself down, slowly, before
//      it has to bend much. Its rails come nearer as well: so the front has
//      room over it, and the body is what thickens.
//      What fills it is a regulator that is wound to rise with its load, but
//      only with the load of the passage and not of one stroke. So a passage
//      keeps its level, and the next front, which finds the reservoir full
//      again and the regulator still up, stands higher than it came in.
//   2. A core's flux is the voltage summed over time. A front is over before
//      the core is full; the body fills it, and its lows round off.
//   3. The leakage of a step-up winding rings with its capacitance at some
//      kilohertz. What damps the ring is the resistance of the amplifier in
//      front. Output transistors that carry a stroke's current have little of
//      it, so the ring is free; once the supply has given way there is more,
//      and the ring is damped. The further the winding steps up, the lower it
//      rings and the more of it there is.
//
// So the snap is in the timing. The bend itself is long and round, and only
// the lows and the middle go into it: see Middle.

#include "../../kit/desk.h"
#include "../../kit/kit.h"

namespace livemix {
namespace punch_desk {

// Where the amplifier stops in the end, in full scale: +9.5 dBFS with
// a full supply.
constexpr float kRail = 3.0f;

// Two matched halves, so next to no second harmonic. Feedback holds it
// straight at a home level; from there on the slope gives, its third harmonic
// up by 2 dB for each one the level goes up by, so it is clean when quiet and
// thick when loud, with no corner between the two.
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

// The output iron: a core with a step-up. Half way a full level fills it in the
// deepest lows alone, 28 Hz and under; at the top it is a small one that is full
// from the middle lows down. Its low corner has no bump, and
// is the higher the further the winding steps up: 7 Hz half way, so that the
// front of a low drum does not droop, and 36 at the top, where the lows are
// short.
inline kit::IronSpec output_iron(float step) {
  kit::IronSpec spec;
  const float steps = step * step;
  spec.full_hz = 17.0f + steps * (40.0f + 15.0f * steps);
  spec.soft = 1.0f;
  spec.lag = 0.0002f;
  spec.low_hz = 3.0f + 33.0f * step * step * step;
  spec.low_q = 0.7f;
  spec.ring_hz = 0.0f;  // it rings inside the band: see Ring
  return spec;
}

// The supply both sides share, and what it leaves of the amplifier's gain:
// the small reservoir and the regulator that fills it.
// Runs at the device's rate.
class Supply {
 public:
  void init(float rate) {
    go_ = 1.0f / (kGoSeconds * rate);
    rate_ = rate;
    rest(0.09f);
    sag_ = 1.0f / (kSagSeconds * rate);
    rise_ = 1.0f / (kRiseSeconds * rate);
    fall_ = 1.0f / (kFallSeconds * rate);
    quick_ = 1.0f / (kQuickSeconds * rate);
    slow_ = 1.0f / (kSlowSeconds * rate);
    reset();
  }
  void reset() {
    used_ = sagged_ = load_ = current_ = risen_ = 0.0f;
    left_ = whole_ = 1.0f;
  }

  // How long the reservoir takes to fill again, in seconds.
  void rest(float seconds) { come_ = 1.0f / (seconds * rate_); }

  // `asked` is the size of what the amplifier is asked for, the mean of both
  // sides; `depth` 0 (a stiff supply) to 4 (a small one); `lift` 0 to 1 is
  // the share of it that the regulator makes good.
  void tick(float asked, float depth, float lift) {
    // The idle current covers what is small, and there is a most it can give.
    const float square = asked * asked;
    const float wanted = asked * square / (square + kIdle);
    const float drawn = wanted / (1.0f + wanted * (1.0f / kMost));
    used_ = settle_to_zero(used_ + (drawn - used_) * (drawn > used_ ? go_ : come_));
    sagged_ = settle_to_zero(sagged_ + (used_ - sagged_) * sag_);
    load_ = settle_to_zero(load_ + (used_ - load_) * (used_ > load_ ? rise_ : fall_));
    current_ = settle_to_zero(current_ + (drawn - current_) * (drawn > current_ ? quick_ : slow_));
    risen_ = settle_to_zero(risen_ + (current_ - risen_) * quick_);
    left_ = 1.0f / (1.0f + depth * sagged_);
    const float given = lift * depth * load_;
    whole_ = left_ * (1.0f + given / (1.0f + 1.2f * given));
  }

  float left() const { return left_; }    // of the reservoir: 1 full
  float whole() const { return whole_; }  // the gain: with what the regulator gives
  // The current of a front: what is drawn now while the supply is still full.
  float front() const { return kit::max(0.0f, risen_ - 1.5f * used_); }

 private:
  static constexpr float kIdle = 0.15f;
  static constexpr float kMost = 1.0f;
  static constexpr float kGoSeconds = 0.018f;
  static constexpr float kSagSeconds = 0.012f;
  static constexpr float kRiseSeconds = 0.16f;
  static constexpr float kFallSeconds = 0.18f;
  static constexpr float kQuickSeconds = 0.0006f;
  static constexpr float kSlowSeconds = 0.008f;

  float rate_ = 48000.0f, go_ = 0.0f, come_ = 0.0f, sag_ = 0.0f, rise_ = 0.0f, fall_ = 0.0f, quick_ = 0.0f, slow_ = 0.0f;
  float used_ = 0.0f, sagged_ = 0.0f, load_ = 0.0f, current_ = 0.0f, risen_ = 0.0f, left_ = 1.0f, whole_ = 1.0f;
};

// The lows and the middle, which are what the circuit bends. A core is not
// filled by the highs, and an amplifier with little to do up there does not
// bend them: so what they are given is the clean way round.
class Middle {
 public:
  static constexpr float kHz = 2600.0f;
  void init(float rate) {
    go_ = 1.0f - std::exp(-kit::kTwoPi * kHz / rate);
    reset();
  }
  void reset() { low_[0] = low_[1] = added_[0] = added_[1] = 0.0f; }
  float process(int side, float x) { return low_[side] = settle_to_zero(low_[side] + (x - low_[side]) * go_); }
  // What they add comes out through the same winding, which rounds its top.
  float added(int side, float x) { return added_[side] = settle_to_zero(added_[side] + (x - added_[side]) * go_); }

 private:
  float go_ = 0.0f, low_[2] = {}, added_[2] = {};
};

// The ring of the winding, broad and damped, on top of what goes through.
// It bends nothing, so it runs at the device's own rate.
class Ring {
 public:
  // Where a winding with next to no step rings; with the full one, an octave
  // under it.
  static constexpr float kHz = 8000.0f;
  static constexpr float kQ = 0.75f;

  void init(float rate) {
    rate_ = rate;
    set(1.0f, 1.0f, 0.5f);
    reset();
  }
  void reset() { one_ = two_ = kit::Two{}; }
  // The two sides' own corners, and the step, 0 to 1.
  void set(float left, float right, float step) {
    const float corner[2] = {left, right};
    for (int s = 0; s < 2; ++s) {
      const double g = std::tan(3.14159265358979 * kHz * std::exp2(-step) * corner[s] / rate_), k = 1.0 / kQ;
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
