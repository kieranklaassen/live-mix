#pragma once

// Four voices side by side: an oscillator, the mixer, the filter and the
// amplifier of each, worked together so that the vector instructions can take
// them. All of it runs at the inner rate, twice the sample rate up to 64 kHz.
//
//   one count ─┬─► saw ───┐
//              ├─► pulse ─┼─► mixer (bends a little, one way more than the
//              └─► sub ───┘   other) ─► capacitor ─► four-pole filter ─► level
//
// - One count for each voice. It is a whole number that runs over once in
//   four cycles of the note, so the square one or two octaves down is read
//   from the same bits as the wave above it and can never move against it.
// - The oscillator never stops. A new note only gives it another pitch, and
//   what a key does is open the amplifier, so two notes never start alike and
//   a voice that is taken from one note for another has no edge in it.
// - The saw is a capacitor filled through a resistor: it rises a little faster
//   at its start than at its end (kBow).
// - Edges are rounded over four ticks (the sum of a cubic spline), which at
//   twice the rate leaves nothing that folds back into hearing.
// - Nothing in a voice has a corner. The mixer gives way along one smooth curve
//   and the filter is fed below where its stages run out, so a voice gets
//   thicker with what is put into it, and never hard.

#include "../../kit/kit.h"
#include "../../kit/four_pole.h"

namespace livemix {
namespace ensemble_poly_detail {

// How much of each source goes into the mixer: the same for every voice.
struct Mixer {
  float saw = 0.0f;
  float pulse = 0.0f;
  float sub = 0.0f;
  int sub_shift = 1;     // octaves down: 1 or 2
  // The pulse on its way to the mixer: as it is, and what a resistor and a
  // capacitor hold of it. A square is all held, a thin pulse is what they miss.
  float sharp = 1.0f;
  float held = 0.0f;
  float corner = 1.0f;  // how far the capacitor follows in a tick
};

class VoiceBank {
 public:
  static constexpr int kLanes = 4;

  void prepare(float inner_rate, int glide_ticks) {
    inner_rate_ = inner_rate;
    glide_ = glide_ticks;
    // The capacitor between mixer and filter: nothing under 12 Hz passes.
    drain_ = kit::kTwoPi * 12.0f / inner_rate;
    wire_share_ = 1.0f - std::exp(-kit::kTwoPi * 11000.0f / inner_rate);
    poles_.prepare(inner_rate, glide_ticks);
    for (int n = 0; n < kLanes; ++n) {
      count_[n] = 0;
      charge_[n] = held_[n] = wire_[n] = 0.0f;
      width_[n] = 0.5f;
      width_step_[n] = 0.0f;
      amp_[n] = amp_step_[n] = 0.0f;
      set_pitch(n, 110.0f);
      poles_.set(n, 500.0f, 0.0f);
    }
    // The filters take where they stand only as they run: one tick of silence,
    // so that the first note finds them alike every time.
    const float nothing[kLanes] = {};
    float out[kLanes];
    poles_.process(nothing, out);
  }

  void set_phase(int lane, float turns) {
    count_[lane] = static_cast<uint32_t>(turns * 4294967040.0f);
  }

  void set_pitch(int lane, float hz) {
    hz = kit::clamp(hz, 4.0f, 0.2f * inner_rate_);
    const float cycles = hz / inner_rate_;
    step_[lane] = static_cast<uint32_t>(static_cast<double>(cycles) * 1073741824.0);
    turn_[lane] = cycles;
    per_turn_[lane] = 1.0f / cycles;
  }

  // The pulse's width, reached in a straight line over the next control period.
  void set_width(int lane, float width, bool at_once) {
    if (at_once) width_[lane] = width;
    width_step_[lane] = (width - width_[lane]) / static_cast<float>(glide_);
  }

  void set_filter(int lane, float hz, float resonance) { poles_.set(lane, hz, resonance); }

  // The amplifier's level at the end of this sample, `ticks` ticks from here.
  void set_level(int lane, float level, float per_tick) {
    amp_step_[lane] = (level - amp_[lane]) * per_tick;
  }

  // One tick: the sum of the four voices.
  float tick(const Mixer& mixer) {
    float in[kLanes], out[kLanes];
    const int shift = 2 - mixer.sub_shift;
    const float down = mixer.sub_shift == 1 ? 2.0f : 4.0f;
#if defined(__clang__) && defined(__wasm_simd128__)
#pragma clang loop vectorize(enable) interleave(disable)
#endif
    for (int n = 0; n < kLanes; ++n) {
      count_[n] += step_[n];
      const float phase = part_of(count_[n] << 2);
      const float beneath = part_of(count_[n] << shift);
      const float per = per_turn_[n];
      const float per_below = per * down;
      const float width = width_[n] + width_step_[n];
      width_[n] = width;

      const float top = step_at(phase, per);
      const float saw = 2.0f * phase - 1.0f - top + kBow * (4.0f * phase * (1.0f - phase) - 2.0f / 3.0f);

      const float after = phase - width;
      const float since = after < 0.0f ? after + 1.0f : after;
      const float square = (after < 0.0f ? 1.0f : -1.0f) + top - step_at(since, per);
      const float pulse = square - (2.0f * width - 1.0f);
      const float held = held_[n] + mixer.corner * (pulse - held_[n]);
      held_[n] = held;

      const float half = beneath - 0.5f;
      const float since_half = half < 0.0f ? half + 1.0f : half;
      const float sub = (half < 0.0f ? 1.0f : -1.0f) + step_at(beneath, per_below) -
                        step_at(since_half, per_below);

      const float mixed = mixer.saw * saw + mixer.pulse * (mixer.sharp * pulse + mixer.held * held) + mixer.sub * sub;
      // The mixer's transistor: straight in the middle, less and less of what
      // comes in towards its ends, one way a little sooner than the other.
      const float given = mixed / std::sqrt(1.0f + kGives * mixed * mixed);
      const float bent = given + kLean * given * given;
      const float charge = charge_[n] + drain_ * (bent - charge_[n]);
      charge_[n] = charge;
      // The wire to the filter has some capacity: the steepest part of an edge
      // is gone before the stages, which would be late for it, can bend it.
      const float arrives = wire_[n] + wire_share_ * (bent - charge - wire_[n]);
      wire_[n] = arrives;
      in[n] = kInto * arrives;
    }
    poles_.process(in, out);
    float sum = 0.0f;
    for (int n = 0; n < kLanes; ++n) {
      amp_[n] += amp_step_[n];
      out[n] *= amp_[n] * (1.0f / kInto);
    }
    for (int n = 0; n < kLanes; ++n) sum += out[n];
    return sum;
  }

 private:
  static constexpr float kBow = 0.07f;
  static constexpr float kGives = 0.35f;
  static constexpr float kLean = 0.03f;
  static constexpr float kInto = 0.4f;  // how far the filter's stages are driven

  static float part_of(uint32_t count) {
    return static_cast<float>(static_cast<int32_t>(count >> 8)) * (1.0f / 16777216.0f);
  }

  // What is missing from a sudden step of 2 to make it a rounded one: `t` is
  // the part of a turn since it, `per` one over what a tick is of a turn. The
  // step is spread over four ticks as the area under a cubic spline.
  static float step_at(float t, float per) {
    const float u = (t < 0.5f ? t : 1.0f - t) * per;
    const float in = -1.0f + u * (4.0f / 3.0f + u * u * (-2.0f / 3.0f + 0.25f * u));
    const float rest = u < 2.0f ? 2.0f - u : 0.0f;
    const float square = rest * rest;
    const float out = (-1.0f / 12.0f) * square * square;
    const float missing = u < 1.0f ? in : out;
    return t < 0.5f ? missing : -missing;
  }

  float inner_rate_ = 96000.0f;
  float drain_ = 0.001f;
  float wire_share_ = 0.5f;
  int glide_ = 32;
  uint32_t count_[kLanes] = {};
  uint32_t step_[kLanes] = {};
  float turn_[kLanes] = {};
  float per_turn_[kLanes] = {};
  float width_[kLanes] = {};
  float width_step_[kLanes] = {};
  float charge_[kLanes] = {};
  float held_[kLanes] = {};
  float wire_[kLanes] = {};
  float amp_[kLanes] = {};
  float amp_step_[kLanes] = {};
  kit::BitingPoles<kLanes> poles_;
};

}  // namespace ensemble_poly_detail
}  // namespace livemix
