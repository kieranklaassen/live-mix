#pragma once

// What a warm stage does to the lows alone: it lifts them, and it puts an
// octave over them.
//
// The stage takes its feedback from a winding of the output iron, and a
// winding gives the less the lower the note. So under kLiftHz there is less
// feedback, and two things follow.
//
//   weight   With less feedback there is more gain: a shelf that rises over
//            three octaves and stands at 1 + lift far down. The more flux
//            stands in the core the less the winding gives, so a loud low
//            note grows a little while it is held, and the lift goes slowly
//            when it is over (set_lift, which the device calls with the flux
//            it saw).
//   octave   With less feedback the stage is lopsided: it swells one half of
//            the wave more than the other. Of a single low note that is
//            warmth. Of two high ones it is also their difference, a tone
//            nobody played, and of a whole mix it is mud. Under the corner
//            the lows have it, over it the highs are fed back and stay clean.
//
// What is squared is the sound behind one pole at kCornerHz, and only what
// the square adds goes on. With `amount` 1 a sine far under the corner
// and at 0 dBFS gets 1.6 % of its octave, half as much with every 6 dB down,
// a quarter of that an octave over the corner. It gives in over +6 dBFS, so
// it is bounded, and what it adds is under 2 kHz and folds nothing back. The
// standing part of a square goes in the coupling capacitor of the next stage.
// Cost for both sides: 6 ns.

#include "../../kit/desk.h"

namespace livemix {
namespace broadcast {

class Bloom {
 public:
  static constexpr float kCornerHz = 350.0f;
  static constexpr float kLiftHz = 110.0f;

  // The rate it runs at.
  void init(float rate) {
    pole_ = 1.0 - std::exp(-kit::kTwoPi * kCornerHz / rate);
    lift_pole_ = 1.0 - std::exp(-kit::kTwoPi * kLiftHz / rate);
    reset();
  }
  void reset() {
    low_ = deep_ = kit::Two{};
    snap_lift(static_cast<float>(lift_to_));
  }
  void snap_lift(float lift) {
    lift_ = lift_to_ = lift;
    lift_slope_ = 0.0;
  }

  // The lift far down, as a share of the sound (0.2 is 1.6 dB), reached in a
  // straight line over the next `steps` calls of process(). Once every `steps`.
  void set_lift(float lift, int steps) {
    lift_ = lift_to_;
    lift_to_ = lift;
    lift_slope_ = (lift_to_ - lift_) / steps;
  }

  // Both sides, in place.
  void process(float* left, float* right, const kit::Heat& heat, float amount) {
    kit::Two x = {*left, *right};
    deep_ += (x - deep_) * lift_pole_;
    deep_ = kit::size_of(deep_) < 1.0e-15 ? kit::two(0.0) : deep_;
    lift_ += lift_slope_;
    x += deep_ * lift_;
    low_ += (x - low_) * pole_;
    low_ = kit::size_of(low_) < 1.0e-15 ? kit::two(0.0) : low_;
    const kit::Two v = low_ * static_cast<double>(heat.in), square = v * v;
    const kit::Two added = square / (1.0 + kRound * square) * (kSwell * amount * heat.out);
    *left = static_cast<float>(x[0] + added[0]);
    *right = static_cast<float>(x[1] + added[1]);
  }

 private:
  static constexpr double kSwell = 0.032;
  static constexpr double kRound = 0.12;
  double pole_ = 0.05, lift_pole_ = 0.01;
  double lift_ = 0.0, lift_to_ = 0.0, lift_slope_ = 0.0;
  kit::Two low_ = {}, deep_ = {};
};

}  // namespace broadcast
}  // namespace livemix
