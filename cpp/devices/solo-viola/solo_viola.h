#pragma once

// Solo Viola: one viola, one player.
//
// The player, the bow and the strings are those of every bowed instrument here
// (`cpp/kit/bowed`). What makes this one a viola stands in solo_viola_make.h.

#include "solo_viola_make.h"

namespace livemix {

class SoloViola : public bowed::Bowed<solo_viola::Viola> {
 public:
  // One for each string, and how long a chord takes to come together.
  static constexpr int kVoices = 4;
  static constexpr float kChordSeconds = 0.06f;
  static_assert(kVoices == bowed::Instrument::kStrings && kChordSeconds == kGathers);
  static_assert(static_cast<int>(solo_viola::kNumParams) == kCount && static_cast<int>(solo_viola::kVolume) == kCount - 1 &&
                static_cast<int>(solo_viola::kWood) == kCount - 2);
};

namespace solo_viola {
using bowed::kLong;
using bowed::kPlucked;
using bowed::kShort;
using bowed::kThrown;
using bowed::kTremolo;
}  // namespace solo_viola

}  // namespace livemix
