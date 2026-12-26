#pragma once

// What a line of this desk does to a whole sound at any level: it is even.
//
// Everything that leaves the house goes through it, and nothing may stick out.
// So behind the stages each region is held to what it has been of late: a note
// of a bass that booms, a voice that comes too near, a cymbal that is too
// bright leans back towards the rest of its own region, and the others do not
// move with it. It takes some milliseconds, so a stroke is still a stroke, and
// comes back within half a second. At rest there is a little less where a
// mix gets muddy and a little more where words are, and a group carries what
// the two others leave out below.

#include "../../kit/regions.h"

namespace livemix {
namespace broadcast {

struct Even {
  static constexpr float kLowsHz = 120.0f, kMiddleHz = 520.0f, kHighsHz = 4000.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float leans;                            // of what a region stands over itself, dB for each dB
    float most;                             // the most of that
    float wide;                             // of what tells the sides apart, over the lows
  };
  static constexpr Table kPlaces[3] = {
      {-0.3f, -1.7f, 1.9f, 0.5f, 0.16f, 3.0f, 0.3f},
      {2.0f, 1.2f, 1.3f, 1.6f, 0.4f, 4.5f, 0.3f},
      {-1.5f, -0.05f, 1.85f, 2.3f, 0.3f, 4.0f, 1.2f},
  };

  void init(float looks) {
    for (int i = 0; i < kRegions; ++i) {
      highest_[i].init(looks);
      now_[i].set_times(0.028f - 0.005f * i, 0.42f - 0.06f * i, looks);
      late_[i].set_times(1.2f, 1.6f, looks);
    }
    reset();
  }
  void reset() {
    for (int i = 0; i < kRegions; ++i) {
      highest_[i].reset();
      now_[i].value = late_[i].value = kQuiet;
    }
  }
  void look(const kit::Regions& heard, const Table& at, float, float drive, float* common, float* apart) {
    const float rest[kRegions] = {at.lows, at.low_middle, at.middle, at.highs};
    for (int i = 0; i < kRegions; ++i) {
      const float own = kit::max(kit::over_home(highest_[i].take(drive * kit::max(heard.common(i), heard.apart(i)))), kQuiet);
      const float now = now_[i].take(own);
      // A sound that begins is not held to the silence before it.
      late_[i].value = kit::max(late_[i].take(own), now - kFurthest);
      const float over = kit::max(0.0f, now - late_[i].value + 1.0f);
      const float lean = at.leans * over;
      common[i] = rest[i] - at.most * lean / (at.most + lean);
      apart[i] = common[i] + (i == 0 ? 0.0f : at.wide);
    }
  }

 private:
  static constexpr int kRegions = kit::Regions::kCount;
  static constexpr float kQuiet = -40.0f, kFurthest = 6.0f;
  kit::Highest highest_[kRegions];
  kit::Hand now_[kRegions], late_[kRegions];
};

}  // namespace broadcast
}  // namespace livemix
