#pragma once

// What the valves of this desk do to a whole sound at any level: they breathe.
//
// A valve wound to slide has no corner under which it does nothing. Its gain
// goes down a little with every sound it carries and comes up again when that
// is over, unhurried, for the capacitor at its cathode is large. So what is
// loud sinks into the rest and what is quiet comes up out of it, long before
// the grid conducts (glow.h).
//
// The low middle is where such a stage is richest: the cathode's capacitor
// makes the gain whole again from some hundred hertz on, and the deepest lows
// stay a little behind. The air stands open while little plays. And at the sum
// one pair of valves has what left and right have in common and the other what
// tells them apart; the second is the quieter one, so it stands higher on its
// curve, and the picture is wider than it was.

#include "../../kit/regions.h"

namespace livemix {
namespace valve_desk_dsp {

struct Breath {
  static constexpr float kLowsHz = 90.0f, kMiddleHz = 480.0f, kHighsHz = 4500.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float slides;                           // dB for each dB a sound stands over the middle of the curve
    float air;                              // how much more of that the highs do when it is quiet
    float wide;                             // dB more of what tells the sides apart, over the low middle
    float rounds;                           // of a front, dB for each dB
  };
  static constexpr Table kPlaces[3] = {
      {-1.5f, 2.6f, 0.6f, 0.2f, 0.11f, 0.2f, 0.1f, 0.14f},
      {1.2f, 1.0f, 0.0f, 2.1f, 0.31f, 0.1f, 0.8f, 0.2f},
      {-0.5f, 1.0f, 0.1f, 2.0f, 0.18f, 0.2f, 2.8f, 0.04f},
  };

  void init(float looks) {
    held_.set_times(0.004f, 0.34f, looks);
    slow_.set_times(0.25f, 1.6f, looks);
    builds_.set_times(0.03f, 0.12f, looks);
    reset();
  }
  void reset() {
    held_.value = slow_.value = kMiddleOf;
    builds_.value = kMiddleOf - 28.0f;
  }
  void look(const kit::Regions&, const Table& at, float level, float, float* common, float* apart) {
    const float quiet = kit::worth(level, kMiddleOf - 28.0f, kMiddleOf), heard = kit::max(level, kMiddleOf - 28.0f);
    const float held = 0.7f * held_.take(quiet) + 0.3f * slow_.take(quiet);
    turn_ = -at.slides * kit::clamp(held - kMiddleOf, -18.0f, 24.0f);
    const float up = kit::max(turn_, 0.0f);
    const float round = at.rounds * kit::clamp(heard - builds_.take(heard) - 2.0f, 0.0f, 14.0f);
    common[0] = at.lows + 0.7f * turn_ - 0.5f * round;
    common[1] = at.low_middle + turn_ - round;
    common[2] = at.middle + turn_ - round;
    common[3] = at.highs + turn_ + at.air * up - 0.5f * round;
    for (int i = 0; i < kit::Regions::kCount; ++i) apart[i] = common[i];
    apart[1] += 0.6f * at.wide;
    apart[2] += at.wide;
    apart[3] += 1.2f * at.wide;
  }

 private:
  static constexpr float kMiddleOf = 5.8f;
  kit::Hand held_, slow_, builds_;
  float turn_ = 0.0f;
};

}  // namespace valve_desk_dsp
}  // namespace livemix
