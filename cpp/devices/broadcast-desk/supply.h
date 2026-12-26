#pragma once

// What the two sides of a desk share without meaning to: its supply, and the
// air between their wires (Leak, at the end).
//
// The one supply that both sides of a desk hang on: a reservoir, a resistance
// in front of it, and every stage that draws from it.
//
// The current goes with the size of what both sides put out. While a loud
// moment lasts the reservoir sinks, in kSinkSeconds; when it is over the
// supply fills it again, slowly. A choke and a second capacitor stand before
// the stages (kChokeSeconds), so they follow the loudness and not the wave.
// Two things follow a lower supply, and both are here:
//
//   gain     a stage with little feedback amplifies less, in step with the
//            load. The desk is lined up at its home level, so a mix there
//            comes out about as it went in: a stroke in it leans back a
//            little, and what stands between two strokes comes a little
//            nearer. That is what holds a mix together, long before anything
//            in it bends;
//   rail     the stage stops earlier: rail() is by how much, for the drive of
//            the stage that hangs on it.
//
// Both sides give way together, whichever of them is loud, so a picture never
// tips. That is the lean.
//
// step() and add() once a sample, tick() every kTick of them.

#include <cmath>

#include "../../kit/math.h"
#include "../../kit/regions.h"

namespace livemix {
namespace broadcast {

class Supply {
 public:
  static constexpr int kTick = 16;

  void init(float sample_rate) {
    sink_ = 1.0f - std::exp(-kTick / (kSinkSeconds * sample_rate));
    rise_ = 1.0f - std::exp(-kTick / (kRiseSeconds * sample_rate));
    choke_ = 1.0f - std::exp(-kTick / (kChokeSeconds * sample_rate));
    highest_.init(sample_rate / kTick);
    reset();
  }
  void reset() {
    drawn_ = 0.0f;
    highest_.reset();
    load_ = passed_ = 0.0f;
    gain_ = target_ = 1.0f;
    slope_ = 0.0f;
    rail_ = 1.0f, sunk_ = 0.0f;
  }

  void add(float left, float right) { drawn_ = kit::max(drawn_, std::fabs(left) + std::fabs(right)); }

  // `soft` 0 to 12: the loss at full scale is 1 / (1 + soft), so 1 is 6 dB.
  void tick(float soft) {
    // 1 for a sine at full scale on both sides.
    const float now = 0.5f * highest_.take(drawn_);
    drawn_ = 0.0f;
    passed_ += (now - passed_) * choke_;
    if (passed_ < 1.0e-6f) passed_ = 0.0f;
    load_ += (passed_ - load_) * (passed_ > load_ ? sink_ : rise_);
    if (load_ < 1.0e-6f) load_ = 0.0f;
    // Past half again of full scale the supply cannot give more.
    const float held = kit::min(load_, 1.5f);
    const float want = soft * held;
    sunk_ = want;
    // It is lined up again as Lean is turned, a little less each time.
    const float home = soft * kHomeLoad / (1.0f + 0.8f * soft * kHomeLoad);
    gain_ = target_;
    target_ = (1.0f + home) / (1.0f + want);
    slope_ = (target_ - gain_) * (1.0f / kTick);
    rail_ = 1.0f + kRail * kit::min(want, 1.0f);
  }

  void step() { gain_ += slope_; }
  float gain() const { return gain_; }
  // The drive of what hangs on it: 1 at rest, more as its rails sink.
  float rail() const { return rail_; }
  // How far it gives way, in dB: 0 or more.
  float lean() const { return kit::gain_to_db(1.0f + sunk_); }
  bool still() const { return target_ == 1.0f && gain_ == 1.0f; }

 private:
  static constexpr float kSinkSeconds = 0.008f;
  static constexpr float kRiseSeconds = 0.3f;
  static constexpr float kChokeSeconds = 0.006f;
  static constexpr float kRail = 0.3f;
  static constexpr float kHomeLoad = 0.15f;  // what a mix at -18 dBFS draws

  kit::Highest highest_;
  float sink_ = 0.0f, rise_ = 0.0f, choke_ = 0.0f;
  float drawn_ = 0.0f, load_ = 0.0f, passed_ = 0.0f, gain_ = 1.0f, target_ = 1.0f, slope_ = 0.0f;
  float rail_ = 1.0f, sunk_ = 0.0f;
};

// What one side of a run of old cable gives the other: a floor through the
// shared earth, and over that a share that goes through the air between the
// wires and rises by 6 dB an octave, from about 200 Hz to 2.5 kHz. What a side
// gives it loses, so what is alike on both passes untouched and nothing gets
// louder. The shared earth grows with the square of `share`: a little leak is
// all in the highs, and at 1 they are in the middle and the lows half way.
// Runs at any rate.
class Leak {
 public:
  void init(float rate) {
    const float t = std::tan(kit::kPi * kCornerHz / rate);
    pole_ = t / (1.0f + t);
    reset();
  }
  void reset() { state_ = 0.0f; }
  void process(float* left, float* right, float share) {
    const float apart = *right - *left;
    const float v = (apart - state_) * pole_;
    const float low = v + state_;
    state_ = flush_denormal(low + v);
    const float earth = kEarth * share * share;
    const float over = earth * apart + (0.5f * share - earth) * (apart - low);
    *left += over;
    *right -= over;
  }

 private:
  static constexpr float kCornerHz = 2500.0f;
  static constexpr float kEarth = 0.25f;
  float pole_ = 0.0f, state_ = 0.0f;
};

}  // namespace broadcast
}  // namespace livemix
