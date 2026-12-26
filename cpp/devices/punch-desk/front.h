#pragma once

// What this desk does to a whole sound at any level: it lets fronts out and
// keeps short what follows them.
//
// The amplifier is quick and stiff. Its supply is full when a stroke comes and
// it hands on a little more than it was given for as long as that lasts, some
// thirty milliseconds (amplifier.h has what that does when it is driven). It
// holds the winding behind it hard, so the lows stop when the stroke does and
// do not ring on: they are dry, and shorter than they were. What it is built
// to carry is the middle, which stands firm. And both sides are fed from one
// point, so the picture is drawn to the front and the centre.

#include "../../kit/regions.h"

namespace livemix {
namespace punch_desk {

struct Front {
  static constexpr float kLowsHz = 110.0f, kMiddleHz = 600.0f, kHighsHz = 4000.0f;
  struct Table {
    float lows, low_middle, middle, highs;  // dB, at rest
    float steps;                            // of a front, dB for each dB it stands out
    float most;                             // the most of that
    float stops;                            // of what falls behind a stroke
    float narrow;                           // of what tells the sides apart
  };
  static constexpr Table kPlaces[3] = {
      {-2.3f, -0.9f, 2.1f, -1.9f, 0.42f, 2.6f, 0.09f, -0.2f},
      {-0.5f, -0.2f, -0.1f, -0.5f, 0.36f, 2.4f, 0.26f, -0.5f},
      {-1.6f, -0.6f, 0.6f, 0.2f, 0.12f, 1.4f, 0.0f, -2.4f},
  };

  void init(float looks) {
    body_.set_times(0.035f, 0.12f, looks);
    passage_.set_times(0.03f, 0.4f, looks);
    reset();
  }
  void reset() { body_.value = passage_.value = kQuiet; }
  void look(const kit::Regions&, const Table& at, float level, float, float* common, float* apart) {
    level = kit::max(level, kQuiet);
    const float front = kit::max(0.0f, level - body_.take(level) - 2.5f);
    step_ = at.most * front * at.steps / (at.most + front * at.steps);
    const float behind = kit::clamp(passage_.take(level) - level - 3.0f, 0.0f, 16.0f);
    const float stop = at.stops * behind;
    common[0] = at.lows + step_ - 1.6f * stop;
    common[1] = at.low_middle + 0.7f * step_ - stop;
    common[2] = at.middle + step_ - 0.7f * stop;
    common[3] = at.highs + 0.6f * step_ - 0.7f * stop;
    for (int i = 0; i < kit::Regions::kCount; ++i) apart[i] = common[i] + at.narrow;
    apart[0] += at.narrow;
  }

 private:
  static constexpr float kQuiet = -36.0f;
  kit::Hand body_, passage_;
  float step_ = 0.0f;
};

}  // namespace punch_desk
}  // namespace livemix
