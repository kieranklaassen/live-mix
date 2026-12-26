#pragma once

// A pole of the first order for both sides, in the trapezoidal form. What it
// is made of is so little that the amplifier has four of them and the low cut
// one.

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

// Whoever runs it calls still() now and then, which ends a tail nobody hears.
class OnePole {
 public:
  void set(double hz, double rate) { set_g(std::tan(3.14159265358979 * hz / rate)); }
  void set_g(double g) { p_ = two(g / (1.0 + g)); }
  // The two sides of a strip are not wound quite alike.
  void set_side(int side, double hz, double rate) {
    const double g = std::tan(3.14159265358979 * hz / rate);
    p_[side] = g / (1.0 + g);
  }
  void reset() { state_ = Two{}; }
  // What lies under the corner. The rest is what lies over it.
  Two under(Two x) {
    const Two step = (x - state_) * p_;
    const Two y = state_ + step;
    state_ = y + step;
    return y;
  }
  void still() { state_ = kit::size_of(state_) < 1.0e-15 ? two(0.0) : state_; }

 private:
  Two p_ = {};
  Two state_ = {};
};

}  // namespace iron_desk
}  // namespace livemix
