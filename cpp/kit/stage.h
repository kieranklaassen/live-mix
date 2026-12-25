#pragma once

// One amplifier stage: where it bends, how suddenly, to which side, how fast
// it can move, and how it comes back after it was hit too hard. Not part of
// kit.h.
//
//   #include "../../kit/stage.h"
//
//   kit::Stage stage_;                             // both sides
//   // init, at the rate the stage RUNS at (twice the device's inside kit::Twice):
//   //   kit::StageSpec spec = kit::class_a_stage();
//   //   spec.second = 0.05f;                       // 5 % second harmonic at 0 dBFS
//   //   stage_.init(2.0f * sample_rate());  stage_.set(spec);
//   // a control clock, while a knob moves:  stage_.set(spec);   // clears nothing
//   // each sample, in place:
//   stage_.process(&left, &right, heat);           // heat: amount.h
//
// The law. Under the knee the stage is a straight wire with, if asked, a
// square and a cube term; over it the slope falls along a smoothstep to
// nothing, and the output stands at the rail. The curve and its first two
// derivatives have no corner, so its harmonics die away fast.
//
// Fold-back. Run it at twice the device's rate. On top of that what the
// curve does between two samples is integrated exactly (its antiderivative
// is a polynomial) and only the difference from the plain curve is added, so
// the straight path loses no highs, the rails are exact and nothing is late.
// At 48 kHz a 5 kHz sine folds back under -100 dB at 0 dBFS for each of the
// ready stages below, and 6 to 10 dB less than the plain curve when driven far
// past the rail. `guard` buys 10 dB more for a fuzz (see StageSpec).

#include "amount.h"
#include "math.h"

namespace livemix {
namespace kit {

struct StageSpec {
  // Where the output stops, above and below, in full scale: 1.41 is +3 dBFS,
  // 21 dB over a home level of -18. 0.05 to 16.
  float up = 1.41f;
  float down = 1.41f;
  // How gently it gets there. 1: the slope falls from the first volt on (a
  // valve, no feedback). 0.5: straight for half the way (discrete
  // transistors). 0.1: straight to nine tenths, then the rail (an integrated
  // amplifier with much feedback). 0.05 to 1.
  float knee = 0.5f;
  // The harmonics under the knee, as the share of a sine at 0 dBFS: the
  // second falls 6 dB with each 6 dB of level, the third 12 dB. So 0.04 is
  // 4 % at 0 dBFS and 0.5 % at -18. `second` -0.1 to 0.1: positive swells the
  // upper half, negative the lower. `third` 0 to 0.05. Held to what the
  // rails leave room for, so the curve always rises.
  float second = 0.0f;
  float third = 0.0f;
  // The highest frequency at which a sine at 0 dBFS passes whole; over it the
  // stage cannot follow and turns it to a triangle. At half that speed it
  // begins to round. 0: no limit. 4000 is slow, 40000 hardly heard. A stage
  // that is made to slew hard folds back more (16000, a 5 kHz sine at +12
  // dBFS: -34 dBFS in place of -52).
  float slew_hz = 0.0f;
  // Bias that moves under overload (0 to 1: the share of the move that
  // reaches the curve). When a peak passes `conduct` (a share of `up`) the
  // coupling capacitor charges within 3 ms and pushes the signal down, away
  // from the upper rail; it comes back in `recover` seconds (0.02 to 0.2).
  // With a gentle knee the slope is less down there: the stage turns itself
  // down softly after a peak and comes back slowly.
  float shift = 0.0f;
  float conduct = 0.5f;
  float recover = 0.1f;
  // The coupling capacitor at the output: a corner in hertz (0.5 to 20) that
  // takes away the offset a lopsided bend makes. At 2 Hz it costs 0.01 dB and
  // 3 degrees at 40 Hz.
  float couple_hz = 2.0f;
  // 0: no loss at any level. 1: for a drive of 12 dB and more over the rail:
  // 10 dB less fold-back, for 1.1 dB less at 15 kHz (at 48 kHz) and a delay
  // of half a sample at the stage's rate.
  float guard = 0.0f;
};

// Three ready stages. Figures: rail, then second and third at 0 dBFS.
// A single transistor in class A: +4 dBFS, even harmonics first, 4 %.
inline StageSpec class_a_stage() {
  StageSpec spec;
  spec.up = 1.75f, spec.down = 1.45f, spec.knee = 0.6f, spec.second = 0.04f, spec.third = 0.004f;
  spec.shift = 0.3f, spec.conduct = 0.75f, spec.recover = 0.05f;
  return spec;
}
// A valve without feedback: round from the start, 6 %, leans back when hit.
inline StageSpec valve_stage() {
  StageSpec spec;
  spec.up = 1.5f, spec.down = 1.9f, spec.knee = 1.0f, spec.second = 0.06f;
  spec.shift = 1.0f, spec.conduct = 0.3f, spec.recover = 0.1f;
  return spec;
}
// An operational amplifier with much feedback: nothing, then the rail.
inline StageSpec op_amp_stage() {
  StageSpec spec;
  spec.up = 1.6f, spec.down = 1.55f, spec.knee = 0.25f, spec.slew_hz = 40000.0f;
  return spec;
}

// The curves of the two sides, by themselves: without the bias, the slew
// limit or the memory. bend(v) is what a stage adds to v, bent(v) its output,
// area(v) the antiderivative of bend; v is the signal times the drive. A
// display draws bent().
class StageCurve {
 public:
  void set(int side, const StageSpec& spec) {
    const double up = clamp(spec.up, 0.05f, 16.0f), down = clamp(spec.down, 0.05f, 16.0f);
    const double knee = clamp(spec.knee, 0.05f, 1.0f);
    // The square and the cube term end where the nearer rail is reached.
    const double end = (up < down ? up : down) * (1.0 + knee);
    end_[side] = end;
    inv_end_[side] = 1.0 / end;
    even_[side] = end * clamp(static_cast<float>(2.0 * end * spec.second), -0.32f, 0.32f);
    odd_[side] = end * clamp(static_cast<float>(4.0 * end * end * spec.third), 0.0f, 0.6f);
    // They leave a constant behind; the rails are set so that it is in them.
    const double top = up + odd_[side] * kCubeEnd - even_[side] * kSquareEnd;
    const double bottom = down + odd_[side] * kCubeEnd + even_[side] * kSquareEnd;
    const double limit[2] = {top > 0.5 * up ? top : 0.5 * up, bottom > 0.5 * down ? bottom : 0.5 * down};
    for (int half = 0; half < 2; ++half) {
      from_[half][side] = limit[half] * (1.0 - knee);
      width_[half][side] = 2.0 * knee * limit[half];
      inv_width_[half][side] = 1.0 / width_[half][side];
    }
  }

  float bent(int side, float v) const { return static_cast<float>(v + bend(side, v)); }
  double bend(int side, double v) const {
    Two bends, areas;
    at(two(v), &bends, &areas);
    return bends[side];
  }
  double area(int side, double v) const {
    Two bends, areas;
    at(two(v), &bends, &areas);
    return areas[side];
  }

  // The two at once, for both sides.
  void at(Two v, Two* bend, Two* area) const {
    const auto below = v < 0.0;
    const Two size = below ? -v : v, sign = below ? two(-1.0) : two(1.0);
    const Two width = below ? width_[1] : width_[0];
    // The knee, and past its end the whole of what is over the rail.
    const Two in = over(size - (below ? from_[1] : from_[0]), two(0.0));
    const Two u = under(in * (below ? inv_width_[1] : inv_width_[0]), two(1.0)), u3 = u * u * u;
    const Two past = over(in - width, two(0.0));
    const Two lost = width * u3 * (1.0 - 0.5 * u) + past;
    const Two lost_area = width * width * u3 * u * (0.25 - 0.1 * u) + 0.5 * past * (width + past);
    // The square and the cube, each ending with no slope.
    const Two far = size * inv_end_, t = under(far, two(1.0)), w = t * t, rest = far - t;
    const Two square = w * (1.0 - w * (1.0 - w * (1.0 / 3.0)));
    const Two cube = t * w * (1.0 - w * (1.2 - w * (3.0 / 7.0)));
    const Two square_area = t * w * (1.0 / 3.0 - w * (0.2 - w * (1.0 / 21.0))) + rest * kSquareEnd;
    const Two cube_area = w * w * (0.25 - w * (0.2 - w * (3.0 / 56.0))) + rest * kCubeEnd;
    *bend = even_ * square - sign * (lost + odd_ * cube);
    *area = end_ * (sign * even_ * square_area - odd_ * cube_area) - lost_area;
  }

 private:
  static constexpr double kSquareEnd = 1.0 / 3.0;
  static constexpr double kCubeEnd = 8.0 / 35.0;

  // [above or below]
  Two from_[2] = {{1.0, 1.0}, {1.0, 1.0}};   // where the knee begins
  Two width_[2] = {{1.0, 1.0}, {1.0, 1.0}};  // over what stretch of input it ends
  Two inv_width_[2] = {{1.0, 1.0}, {1.0, 1.0}};
  Two end_ = {1.0, 1.0}, inv_end_ = {1.0, 1.0}, even_ = {}, odd_ = {};
};

// Both sides of a stage. The input must be a number: a device guards that at
// its own input. Bounded: when a drive throws the output from rail to rail
// within one sample, that one sample may stand half the swing over the rail.
// Cost for both: 38 ns in WebAssembly with "vector": true, 54 with a slew limit.
class Stage {
 public:
  void init(float rate) {
    rate_ = rate > 1000.0f ? rate : 48000.0f;
    set(StageSpec());
    reset();
  }

  void reset() {
    last_ = last_bend_ = last_area_ = Two{};
    held_ = moving_ = coupled_ = Two{};
    rested_ = true;
  }

  void set(const StageSpec& spec) { set(spec, spec); }
  void set(const StageSpec& left, const StageSpec& right) {
    set_side(0, left);
    set_side(1, right);
    biased_ = shift_[0] > 0.0 || shift_[1] > 0.0;
    slewed_ = left.slew_hz > 0.0f || right.slew_hz > 0.0f;
  }

  void process(float* left, float* right, const Heat& heat) {
    if (heat.in == 0.0f) {
      if (!rested_) reset();
      return;
    }
    rested_ = false;
    const Two x = {*left, *right};
    const Two driven = x * static_cast<double>(heat.in);
    Two v = driven, rest = {}, bend, area;

    if (biased_) {
      const Two past = over(driven - held_ - conduct_, two(0.0));
      held_ = under(held_ + past * charge_ - held_ * discharge_, most_);
      held_ = held_ > 1.0e-15 ? held_ : two(0.0);
      if (held_[0] + held_[1] > 0.0) {
        v -= shift_ * held_;
        curve_.at(-shift_ * held_, &rest, &area);
      }
    }

    // The mean of the bend over the way from the last sample to this one;
    // half the rise is given back, so it stands for this moment and not for
    // half a sample ago.
    curve_.at(v, &bend, &area);
    const Two way = v - last_, rise = bend - last_bend_;
    const auto far = size_of(way) > 1.0e-4;
    const Two mean = (area - last_area_) / (far ? way : two(1.0));
    Two added = (far ? mean + 0.5 * rise : bend) - guard_ * (way + rise) - rest;
    last_ = v;
    last_bend_ = bend;
    last_area_ = area;

    if (slewed_) {
      // Whole up to half the speed, then along the same smooth knee.
      const Two wanted = driven + added - moving_;
      const Two speed = size_of(wanted) * inv_step_;
      const Two u = under(over(speed - 0.5, two(0.0)), two(1.0));
      const Two move = (under(speed, two(0.5)) + u - u * u * u * (1.0 - 0.5 * u)) * step_;
      moving_ += wanted < 0.0 ? -move : move;
      added = moving_ - driven;
    }

    Two y = x + added * static_cast<double>(heat.out);
    coupled_ += (y - coupled_) * couple_;
    coupled_ = size_of(coupled_) < 1.0e-15 ? two(0.0) : coupled_;
    y -= coupled_ * static_cast<double>(heat.share);
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  const StageCurve& curve() const { return curve_; }
  // How far the bias stands off its rest, in full scale at the curve.
  float bias(int side) const { return static_cast<float>(shift_[side] * held_[side]); }

 private:
  static constexpr double kChargeSeconds = 0.003;

  void set_side(int s, const StageSpec& spec) {
    curve_.set(s, spec);
    last_bend_[s] = curve_.bend(s, last_[s]);
    last_area_[s] = curve_.area(s, last_[s]);
    guard_[s] = 0.5 * clamp(spec.guard, 0.0f, 1.0f);
    // No limit is one far out of reach.
    step_[s] = spec.slew_hz > 0.0f ? kTwoPi * spec.slew_hz / rate_ : 1.0e9;
    inv_step_[s] = 1.0 / step_[s];
    shift_[s] = clamp(spec.shift, 0.0f, 1.0f);
    conduct_[s] = clamp(spec.conduct, 0.0f, 2.0f) * clamp(spec.up, 0.05f, 16.0f);
    charge_ = 1.0 / (kChargeSeconds * rate_);
    discharge_[s] = 1.0 / (clamp(spec.recover, 0.002f, 5.0f) * rate_);
    most_[s] = 1.5 * clamp(spec.down, 0.05f, 16.0f);
    couple_[s] = 1.0 - std::exp(-kTwoPi * clamp(spec.couple_hz, 0.1f, 40.0f) / rate_);
  }

  StageCurve curve_;
  double rate_ = 48000.0, charge_ = 0.0;
  Two guard_ = {}, step_ = {}, inv_step_ = {}, shift_ = {}, conduct_ = {};
  Two discharge_ = {}, most_ = {}, couple_ = {};
  bool biased_ = false, slewed_ = false, rested_ = true;

  Two last_ = {}, last_bend_ = {}, last_area_ = {};
  Two held_ = {};     // what the coupling capacitor at the input holds
  Two moving_ = {};   // where the output stands, behind the slew limit
  Two coupled_ = {};  // what the coupling capacitor at the output holds
};

}  // namespace kit
}  // namespace livemix
