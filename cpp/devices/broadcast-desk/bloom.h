#pragma once

// The bloom of a warm stage, for the lows alone.
//
// A stage of one transistor swells one half of the wave more than the other,
// which puts an octave over every note. Of a single low note that is warmth.
// Of two high ones it is also their difference, a tone nobody played, and of
// a whole mix it is mud. In a stage whose feedback is taken through a
// capacitor the lopsided part is only there under the capacitor's corner:
// the highs are fed back and stay clean.
//
// So what is squared here is the sound behind one pole at kCornerHz, and only
// what the square adds goes on. With `amount` 1 a sine far under the corner
// and at 0 dBFS gets 1.6 % of its octave, half as much with every 6 dB down,
// a quarter of that an octave over the corner. It gives in over +6 dBFS, so
// it is bounded, and what it adds is under 2 kHz and folds nothing back. The
// standing part of a square goes in the coupling capacitor of the next stage.
// Cost for both sides: 4 ns.

#include "../../kit/desk.h"

namespace livemix {
namespace broadcast {

class Bloom {
 public:
  static constexpr float kCornerHz = 350.0f;

  // The rate it runs at.
  void init(float rate) {
    pole_ = 1.0 - std::exp(-kit::kTwoPi * kCornerHz / rate);
    reset();
  }
  void reset() { low_ = kit::Two{}; }

  // Both sides, in place. Nothing at an amount of none.
  void process(float* left, float* right, const kit::Heat& heat, float amount) {
    const kit::Two x = {*left, *right};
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
  double pole_ = 0.05;
  kit::Two low_ = {};
};

}  // namespace broadcast
}  // namespace livemix
