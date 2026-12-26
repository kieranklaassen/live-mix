#pragma once

// What this mixer does to a whole sound at any level: it packs it.
//
// It is built to be loud in a room. Its lows stand up and are the same on both
// sides, for a room adds them up anyway; its top is open; and the middle steps
// back between the two, so that it can be loud for a night. Behind that one
// supply feeds everything: with each kick what is not low is pressed back and
// comes up again before the next, and what is quiet is brought up to it. So
// the mix is dense and near and moves with the kick.

#include "../../kit/regions.h"

namespace livemix {
namespace club_mixer_dsp {

struct Crowd {
  static constexpr float kLowsHz = 120.0f, kMiddleHz = 500.0f, kHighsHz = 4200.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float packs;                            // dB for each dB over the middle of it
    float lifts;                            // and for each dB under it
    float mono;                             // of the lows of what tells the sides apart
    float wide;                             // and of its highs
  };
  static constexpr Table kPlaces[3] = {
      {-0.1f, 0.0f, -0.1f, 2.3f, 0.05f, 0.03f, -0.6f, 0.0f},
      {0.6f, 0.4f, -0.4f, 0.1f, 0.4f, 0.14f, -2.0f, 0.4f},
      {2.6f, -0.7f, -0.9f, 1.7f, 0.18f, 0.12f, -5.0f, 1.6f},
  };

  void init(float looks) {
    pressed_.set_times(0.008f, 0.13f, looks);
    reset();
  }
  void reset() { pressed_.value = kMiddleOf; }
  void look(const kit::Regions&, const Table& at, float level, float, float* common, float* apart) {
    const float held = pressed_.take(kit::worth(level, kMiddleOf - 18.0f, kMiddleOf)) - kMiddleOf;
    const float packed = at.packs * held;
    turn_ = held > 0.0f ? -kMost * packed / (kMost + packed) : -at.lifts * held;
    common[0] = at.lows + (held > 0.0f ? 0.6f : 0.7f) * turn_;
    common[1] = at.low_middle + turn_;
    common[2] = at.middle + turn_;
    common[3] = at.highs + turn_;
    for (int i = 0; i < kit::Regions::kCount; ++i) apart[i] = common[i];
    apart[0] += at.mono;
    apart[1] += 0.2f * at.mono;
    apart[2] += 0.7f * at.wide;
    apart[3] += at.wide;
  }

 private:
  static constexpr float kMiddleOf = 3.2f, kMost = 4.0f;  // dB
  kit::Hand pressed_;
  float turn_ = 0.0f;
};

}  // namespace club_mixer_dsp
}  // namespace livemix
