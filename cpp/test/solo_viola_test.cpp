// Solo Viola: what the player and the instrument have to do, measured.

#include "../devices/solo-viola/solo_viola.h"

namespace bowed_measure {
using Played = livemix::SoloViola;
}

#include "bowed_lines.h"

using namespace bowed_measure;

// The box is small for its strings: of the lowest notes the first partial is weak.
void low_notes_are_veiled() {
  const auto p = partials(play(kStill, {on(0.0, 1, 50.0f)}, 1.6).left, midi(50.0f), 0.6, 1.5, 4);
  EXPECT(std::max(p[1], p[2]) > p[0] + 2.0, SAY("of the low D the second or third partial is %.1f dB over the first", std::max(p[1], p[2]) - p[0]));
}

int main() {
  up = 12.0f;
  kin = {"solo-viola", {48.0f, 55.0f, 62.0f, 69.0f}, 48.0f, 84.0f, 65.9f, 3.0, 3.0, 20.0, 90.0, 1, 10.0};
  Conformance spec;
  spec.name = "solo-viola";
  spec.num_params = solo_viola::kNumParams;
  spec.mins = solo_viola::kParamMin;
  spec.maxs = solo_viola::kParamMax;
  spec.defaults = solo_viola::kParamDefault;
  spec.tail_seconds = 14.0f;
  spec.max_peak = 1.01f;
  all_of(spec);
  edges(solo_viola::Viola::kIs, kin.lowest, kin.open[0]);
  low_notes_are_veiled();
  return finish("solo-viola");
}
