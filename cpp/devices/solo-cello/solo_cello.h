#pragma once

// Solo Cello: one cello, one player.
//
// The player, the bow and the strings are those of every bowed instrument here
// (`cpp/kit/bowed`). What makes this one a cello stands in solo_cello_make.h.

#include "solo_cello_make.h"

namespace livemix {

class SoloCello : public bowed::Bowed<solo_cello::Cello> {
 public:
  // One for each string, and how long a chord takes to come together.
  static constexpr int kVoices = 4;
  static constexpr float kChordSeconds = 0.06f;
  static_assert(kVoices == bowed::Instrument::kStrings && kChordSeconds == kGathers);
  static_assert(static_cast<int>(solo_cello::kNumParams) == static_cast<int>(bowed::kKnobs) &&
                static_cast<int>(solo_cello::kVolume) == static_cast<int>(bowed::kVolume));
};

namespace solo_cello {
using bowed::kLong;
using bowed::kPlucked;
using bowed::kShort;
using bowed::kThrown;
using bowed::kTremolo;
}  // namespace solo_cello

}  // namespace livemix
