#pragma once

// Double Bass: one double bass, one player.
//
// The player, the bow and the strings are those of every bowed instrument here
// (`cpp/kit/bowed`). What makes this one a double bass stands in double_bass_make.h.

#include "double_bass_make.h"

namespace livemix {

class DoubleBass : public bowed::Bowed<double_bass::Bass> {
 public:
  // One for each string, and how long a chord takes to come together.
  static constexpr int kVoices = 4;
  static constexpr float kChordSeconds = 0.06f;
  static_assert(kVoices == bowed::Instrument::kStrings && kChordSeconds == kGathers);
  static_assert(static_cast<int>(double_bass::kNumParams) == kCount && static_cast<int>(double_bass::kVolume) == kCount - 1 &&
                static_cast<int>(double_bass::kWood) == kCount - 2);
};

namespace double_bass {
using bowed::kLong;
using bowed::kPlucked;
using bowed::kShort;
using bowed::kThrown;
using bowed::kTremolo;
}  // namespace double_bass

}  // namespace livemix
