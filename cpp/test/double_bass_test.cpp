// Double Bass: what the player and the instrument have to do, measured.

#include "../devices/double-bass/double_bass.h"

namespace bowed_measure {
using Played = livemix::DoubleBass;
}

#include "bowed_lines.h"

using namespace bowed_measure;

// The low string goes on under its nut, down to C.
void goes_down_to_c() {
  const Stereo s = play(kStill, {on(0.0, 1, 24.0f)}, 2.4);
  const double off_by = pitch_of(s.left, midi(24.0f), 0.8, 2.2);
  EXPECT(std::fabs(off_by) < 5.0 && level(s.left, 0.8, 2.2) > -36.0, SAY("the low C is %.1f cents off and sounds at %.1f dB", off_by, level(s.left, 0.8, 2.2)));
}

int main() {
  up = -8.0f;
  kin = {"double-bass", {28.0f, 33.0f, 38.0f, 43.0f}, 24.0f, 60.0f, 45.4f, 16.0, 5.0, 24.0, 110.0, 2, 8.0};
  Conformance spec;
  spec.name = "double-bass";
  spec.num_params = double_bass::kNumParams;
  spec.mins = double_bass::kParamMin;
  spec.maxs = double_bass::kParamMax;
  spec.defaults = double_bass::kParamDefault;
  spec.tail_seconds = 14.0f;
  spec.max_peak = 1.01f;
  all_of(spec);
  edges(double_bass::Bass::kIs, kin.lowest, kin.open[0]);
  goes_down_to_c();
  return finish("double-bass");
}
