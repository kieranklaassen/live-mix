#pragma once

// What a small mixer in a box does to a whole sound at any level.
//
// Its amplifiers share one cheap supply and one thin ground, so the sides lean
// into each other and the picture is small. Its capacitors are small as well
// and its wires long: the middle stands in front, a little boxed in. Whatever
// was recorded on it was set by hand to a meter with a slow needle, and the
// supply does the same: it leans a little on a passage and stays there.

#include "../../kit/regions.h"

namespace livemix {
namespace cassette_desk_dsp {

struct SmallBox {
  static constexpr float kLowsHz = 90.0f, kMiddleHz = 600.0f, kHighsHz = 3800.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float leans;                            // dB for each dB over the middle of it
    float small;                            // of what tells the sides apart
    float rounds;                           // of a front, dB for each dB
  };
  static constexpr Table kPlaces[3] = {
      {-1.0f, 0.6f, 2.1f, 2.1f, 0.1f, -0.4f, 0.24f},
      {0.2f, 0.9f, 1.0f, 1.9f, 0.4f, -1.2f, 0.14f},
      {-1.8f, 0.7f, 2.0f, 0.2f, 0.14f, -3.0f, 0.12f},
  };

  void init(float looks) {
    needle_.set_times(0.12f, 0.7f, looks);
    builds_.set_times(0.025f, 0.10f, looks);
    reset();
  }
  void reset() {
    needle_.value = kMiddleOf;
    builds_.value = kMiddleOf - 30.0f;
  }
  void look(const kit::Regions&, const Table& at, float level, float, float* common, float* apart) {
    turn_ = -at.leans * (needle_.take(kit::worth(level, kMiddleOf - 14.0f, kMiddleOf)) - kMiddleOf);
    const float heard = kit::max(level, kMiddleOf - 30.0f);
    const float round = at.rounds * kit::clamp(heard - builds_.take(heard) - 2.0f, 0.0f, 14.0f);
    common[0] = at.lows + turn_ - 0.5f * round;
    common[1] = at.low_middle + turn_ - round;
    common[2] = at.middle + turn_ - round;
    common[3] = at.highs + turn_ - 0.5f * round;
    for (int i = 0; i < kit::Regions::kCount; ++i) apart[i] = common[i] + at.small;
  }

 private:
  static constexpr float kMiddleOf = 3.0f;
  kit::Hand needle_, builds_;
  float turn_ = 0.0f;
};

}  // namespace cassette_desk_dsp
}  // namespace livemix
