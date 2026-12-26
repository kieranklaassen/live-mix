#pragma once

// Solo Violin: one violin, one player.
//
// The player, the bow and the strings are those of every bowed instrument here
// (`cpp/kit/bowed`). What makes this one a violin stands in solo_violin_make.h.

#include "solo_violin_make.h"

namespace livemix {

class SoloViolin : public bowed::Bowed<solo_violin::Violin> {
 public:
  // One for each string, and how long a chord takes to come together.
  static constexpr int kVoices = 4;
  static constexpr float kChordSeconds = 0.06f;
  static_assert(kVoices == bowed::Instrument::kStrings && kChordSeconds == kGathers);
  static_assert(static_cast<int>(solo_violin::kNumParams) == kCount && static_cast<int>(solo_violin::kVolume) == kCount - 1 &&
                static_cast<int>(solo_violin::kWood) == kCount - 2);
};

namespace solo_violin {
using bowed::kLong;
using bowed::kPlucked;
using bowed::kShort;
using bowed::kThrown;
using bowed::kTremolo;
}  // namespace solo_violin

}  // namespace livemix
