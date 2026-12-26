#pragma once

// What the iron and the capacitors of this desk do to a whole sound, at any
// level: the weight of it.
//
// A winding that is fed through a capacitor stands up a little over the corner
// the two make, so the lows come out broader than they went in, and the low
// middle with them. The resistance of the pair damps the leakage of the
// winding, so the top is let down early and evenly and turns silken. And iron
// is slow: a low that stands is given more after a moment and keeps it for a
// while, and a stroke has its first moment rounded off, for the current that
// would carry it has to build up first.

#include "../../kit/regions.h"

namespace livemix {
namespace iron_desk {

struct Weight {
  static constexpr float kLowsHz = 130.0f, kMiddleHz = 520.0f, kHighsHz = 3600.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float swell;                            // the most a standing low is given on top
    float rounds;                           // of a front, in dB for each dB
    float holds;                            // of what stands over home, the same
    float narrow;                           // the lows of what tells the sides apart, dB
  };
  static constexpr Table kPlaces[3] = {
      {-0.4f, 2.3f, 0.9f, 0.9f, 0.1f, 0.12f, 0.08f, 0.0f},
      {0.2f, 1.4f, 0.0f, 0.6f, 0.2f, 0.24f, 0.28f, -1.0f},
      {2.4f, 1.6f, -0.6f, 1.0f, 0.5f, 0.02f, 0.06f, -3.0f},
  };

  void init(float looks) {
    lows_.init(looks);
    stands_.set_times(0.07f, 0.45f, looks);
    builds_.set_times(0.03f, 0.12f, looks);
    held_.set_times(0.02f, 0.3f, looks);
    reset();
  }
  void reset() {
    lows_.reset();
    stands_.value = builds_.value = held_.value = kQuiet;
    front_ = 0.0f;
  }
  void look(const kit::Regions& heard, const Table& at, float level, float drive, float* common, float* apart) {
    const float low = kit::max(kit::over_home(lows_.take(heard.common(0) * drive)), kQuiet);
    const float stands = kit::clamp((stands_.take(low) + 14.0f) * (1.0f / 14.0f), 0.0f, 1.0f);
    level = kit::max(level, kQuiet);
    front_ = kit::clamp(level - builds_.take(level) - 2.0f, 0.0f, 14.0f);
    const float over = kit::max(0.0f, held_.take(level));
    const float round = at.rounds * front_, hold = at.holds * over;
    common[0] = at.lows + at.swell * stands - 0.4f * round - 0.6f * hold;
    common[1] = at.low_middle - 0.7f * round - hold;
    common[2] = at.middle - round - hold;
    common[3] = at.highs - round - 0.5f * hold;
    for (int i = 0; i < kit::Regions::kCount; ++i) apart[i] = common[i];
    apart[0] += at.narrow;
    apart[1] += 0.3f * at.narrow;
  }

 private:
  static constexpr float kQuiet = -40.0f;
  kit::Highest lows_;
  kit::Hand stands_, builds_, held_;
  float front_ = 0.0f;
};

}  // namespace iron_desk
}  // namespace livemix
