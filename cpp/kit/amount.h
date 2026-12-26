#pragma once

// How much of a circuit is there: the one law by which every part of a desk
// (iron.h, stage.h, desk.h) goes down to nothing. Not part of kit.h.
//
// Each part gives back its input plus what the part adds to it, and only
// what it adds is scaled. So at none the output is the input bit for bit,
// with the delay it always has (none), whatever else is set.
//
//   kit::Amount amount_;                         // one a device
//   // init:         amount_.init(sample_rate());
//   // set_param:    amount_.set(param(kAmount), primed());
//   // each sample, once for both sides:
//   const kit::Heat heat = amount_.tick();
//   x = stage_[c].process(x, heat);
//   x = output_[c].process(x, heat.times(places_.now().output));

#include "math.h"
#include "smooth.h"

namespace livemix {
namespace kit {

// Two sides at once: a pair of doubles, on which the vector instructions work
// together where a device has them; without them the same arithmetic is done
// one side after the other, to the same last bit. +, -, *,
// / and < work on it as on a number, and `a < b ? x : y` chooses by side.
typedef double Two __attribute__((vector_size(16)));

inline Two two(double both) { return Two{both, both}; }
inline Two size_of(Two x) { return x < 0.0 ? -x : x; }
inline Two over(Two x, Two floor) { return x > floor ? x : floor; }
inline Two under(Two x, Two top) { return x < top ? x : top; }
inline Two root_of(Two x) { return Two{std::sqrt(x[0]), std::sqrt(x[1])}; }

// Under this drive a part is taken as absent. What a part adds falls at
// least as fast as the drive, so there is nothing to hear in the step.
constexpr float kHeatFloor = 1.0e-5f;

// What a part is told each sample. `in` is the drive: how far into its bends
// the signal is pushed. `out` is 1 / in, which gives the level back, so the
// drive changes the bending and not the loudness. `share` (0 to 1) scales
// what is linear in a part: a corner, a resonance, a coupling capacitor.
// With in and out both 0 the part is not there.
struct Heat {
  float in = 1.0f;
  float out = 1.0f;
  float share = 1.0f;

  // `drive` 0 to 256 (0 to +48 dB).
  static Heat at(float drive) {
    Heat heat;
    if (!(drive > kHeatFloor)) {
      heat.in = heat.out = heat.share = 0.0f;
      return heat;
    }
    heat.in = drive < 256.0f ? drive : 256.0f;
    heat.out = 1.0f / heat.in;
    heat.share = heat.in < 1.0f ? heat.in : 1.0f;
    return heat;
  }

  // The same heat with the drive and the share scaled: a part that a place
  // of the desk fades out (0) or hits harder (1.5 is 3.5 dB more).
  Heat times(float scale) const { return scale == 1.0f ? *this : at(in * scale); }

  bool none() const { return in == 0.0f; }
};

// A part's heat: its drive, and apart from it the share of what is linear.
inline Heat heat_at(float drive, float share) {
  Heat heat = Heat::at(drive);
  heat.share = heat.in > 0.0f ? min(share, 1.0f) : 0.0f;
  return heat;
}

// A part's heat: the drive and the share, each as far as the place has it.
inline Heat part_of(const Heat& all, float part, float drive = 1.0f) {
  Heat heat = Heat::at(all.in * part * drive);
  heat.share = heat.in == 0.0f ? 0.0f : all.share * min(part, 1.0f);
  return heat;
}

// The Amount knob, smoothed with the house's 5 ms. 0 is no desk; 1 is the
// circuit as its figures describe it; over 1 it is run hotter by that factor
// (2 is 6 dB more drive at the same level). Between 0 and 1 a second
// harmonic falls with the amount and a third with its square, as they do
// when a real desk is run cooler. A device whose knob goes from 0 to 1 and
// wants room above its figures passes 1.5 or 2 times the knob.
// Cost: a compare a sample, and a divide while it moves.
class Amount {
 public:
  void init(float sample_rate) { smooth_.set_time(0.005f, sample_rate); }
  void set(float amount, bool primed) { smooth_.set(clamp(amount, 0.0f, 256.0f), primed); }
  Heat tick() {
    const float before = smooth_.value;
    if (smooth_.next() != before || heat_.in != smooth_.value) heat_ = Heat::at(smooth_.value);
    return heat_;
  }
  // Nothing is added and nothing is on its way to be.
  bool none() const { return smooth_.value == 0.0f && smooth_.target == 0.0f; }

 private:
  Smoother smooth_;
  Heat heat_;
};

}  // namespace kit
}  // namespace livemix
