#pragma once

// What this desk does to a whole sound at any level: it draws it together.
//
// The faders of a desk of cells all hang on one control voltage, and that
// leans a little with whatever plays: the whole of a mix goes down and comes
// back as one, by a few dB in a group and at the sum, so that what is small in it comes nearer to
// what is large and all of it breathes in one time. The lows do not lead that.
//
// Hundreds of small integrated amplifiers stand in the way of the sound, with
// a capacitor each in front. In the lows the two sides share those of the bus
// and come closer to one; in the highs each side has its own way through, and
// they stand further apart. And what the cells let pass around them lies over
// the whole as a soft shelf: so a mix is narrow and wide at once, and lit from
// above.

#include "../../kit/regions.h"

namespace livemix {
namespace glue_desk {

struct Together {
  static constexpr float kLowsHz = 120.0f, kMiddleHz = 520.0f, kHighsHz = 5000.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float draws;                            // dB for each dB a sound stands off the middle
    float narrow;                           // of the lows of what tells the sides apart
    float wide;                             // and of its highs
  };
  static constexpr Table kPlaces[3] = {
      {-0.1f, -1.4f, -0.3f, 1.5f, 0.05f, -1.0f, 0.4f},
      {1.6f, 1.3f, 0.6f, 1.3f, 0.58f, -2.0f, 0.8f},
      {3.3f, -1.5f, -1.1f, 1.9f, 0.42f, -7.0f, 3.4f},
  };

  void init(float looks) {
    highest_.init(looks);
    held_.set_times(0.03f, 0.45f, looks);
    reset();
  }
  void reset() {
    highest_.reset();
    held_.value = kMiddleOf;
  }
  void look(const kit::Regions& heard, const Table& at, float, float drive, float* common, float* apart) {
    // What leads is what lies over the lows.
    const float peak = 0.6f * (heard.common(1) + heard.common(2)) + 0.4f * heard.common(0);
    const float held = held_.take(kit::worth(kit::over_home(highest_.take(1.4f * peak * drive)), kMiddleOf - 30.0f, kMiddleOf));
    turn_ = kit::min(-at.draws * (held - kMiddleOf), kMost);
    common[0] = at.lows + 0.8f * turn_;
    common[1] = at.low_middle + turn_;
    common[2] = at.middle + turn_;
    common[3] = at.highs + turn_;
    apart[0] = common[0] + at.narrow;
    apart[1] = common[1] + 0.25f * at.narrow;
    apart[2] = common[2] + 0.4f * at.wide;
    apart[3] = common[3] + at.wide;
  }

 private:
  static constexpr float kMiddleOf = 6.3f, kMost = 9.0f;  // dB
  kit::Highest highest_;
  kit::Hand held_;
  float turn_ = 0.0f;
};

}  // namespace glue_desk
}  // namespace livemix
