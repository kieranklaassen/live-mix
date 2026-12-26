// Solo Violin: what the player and the instrument have to do, measured.

#include "../devices/solo-violin/solo_violin.h"

namespace bowed_measure {
using Played = livemix::SoloViolin;
}

#include "bowed_lines.h"

using namespace bowed_measure;

// High and loud it is rounder than low down: the second and third partials stay well
// under the first, and little is left over 4 kHz.
void high_notes_are_round() {
  for (float gain : {0.6f, 1.0f}) {
    const Stereo s = play({{kRoom, 0.0f}}, {on(0.0, 1, 88.0f, gain)}, 2.4);
    const auto p = partials(s.left, midi(88.0f), 0.6, 2.2, 6);
    const double next = 10.0 * std::log10(std::pow(10.0, 0.1 * (p[1] - p[0])) + std::pow(10.0, 0.1 * (p[2] - p[0])));
    EXPECT(next < (gain > 0.8f ? -4.0 : -8.0), SAY("E6 at %.1f: the second and third partial together %.1f dB under the first", gain, next));
  }
}

int main() {
  up = 19.0f;
  kin = {"solo-violin", {55.0f, 62.0f, 69.0f, 76.0f}, 55.0f, 91.0f, 69.2f, 3.0, 3.0, 18.0, 90.0, 1, 11.0};
  Conformance spec;
  spec.name = "solo-violin";
  spec.num_params = solo_violin::kNumParams;
  spec.mins = solo_violin::kParamMin;
  spec.maxs = solo_violin::kParamMax;
  spec.defaults = solo_violin::kParamDefault;
  spec.tail_seconds = 14.0f;
  spec.max_peak = 1.01f;
  all_of(spec);
  edges(solo_violin::Violin::kIs, kin.lowest, kin.open[0]);
  high_notes_are_round();
  return finish("solo-violin");
}
