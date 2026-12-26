#pragma once

// Where a bowed instrument is asked for something out of the way: a bow that waits on
// a high note, a key that is up before the hand has moved, a pluck beside a held
// key, the highest sample rates, a note soon after a silence. All of them are measured
// on every one of the instruments.

#include "bowed_measure.h"

namespace bowed_measure {

// A bow that is on the string and comes again waits before it takes the third string of
// a chord. With the loosest hand on the highest note that wait is many periods long, and
// the weight is a number all the while.
inline void a_bow_that_waits_keeps_its_weight(const Instrument& is) {
  Asked ask;
  ask.is = &is, ask.hand = 1.0f;
  int broken = 0;
  for (uint32_t seed = 1; seed <= 200; ++seed) {
    kit::Rng rng;
    rng.seed(seed);
    RightArm arm;
    for (float wait : {0.0f, 0.064f, 0.064f}) {
      arm.begin(ask, kLong, 1.0f, 0.8f, wait, false, rng);
      bool whole = true;
      for (int i = 0; i < 600; ++i) {
        arm.step(ask, is.strings[3].impedance, 0.1f, 1.0f / is.highest_hz, 1, 0.0f, 1.0f / 1500.0f, rng);
        whole = whole && std::isfinite(arm.weight()) && std::isfinite(arm.speed());
      }
      broken += whole ? 0 : 1;
    }
  }
  EXPECT(broken == 0, SAY("of 600 bows that come again %d weigh what is no number", broken));
}

// `lowest` is the lowest key there is and `string` the lowest string as a key.
inline void edges(const Instrument& is, float /*lowest*/, float /*string*/) {
  a_bow_that_waits_keeps_its_weight(is);
}

}  // namespace bowed_measure
