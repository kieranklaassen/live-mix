#pragma once

// The drive of the Channel Strip: three amplifiers in a row, turned up one
// after the other by one knob, and made to give way before they bend.
//
//   sound ─► lows eased ─► lean ─►[ 2x: warm ─► firm ─► fuzz ─► level, top ]─► lows back ─► out
//
// - Lean is the supply they share. The harder they are driven the more it
//   gives, so a loud passage is first held and only then bent: over 15 ms,
//   and back in 160. A hit's front goes into the curve, what follows sits
//   down under it.
// - Warm bends from the first bit of the knob, over its whole way. Harmonics
//   chooses how: leaning to one side it makes the second harmonic, even on
//   both sides the third. Only what lies low goes into the bend: up to 380
//   Hz for the second, so that a bass and a voice thicken and a chord does
//   not get the difference of its notes for dirt, up to 1500 for the third.
// - Firm comes in at a quarter of the knob, a second gentle curve behind the
//   first, on what lies under 2 kHz.
// - Fuzz comes in towards the half and takes everything. Its bias moves under
//   it: a loud note pushes it shut and it opens again as the note dies.
//
// Highs therefore ride over a bent low as they do in iron, and are bent
// themselves only at the far end of the knob. No curve has a corner: each
// begins to give at the first volt.
//
// The knob raises what goes into each and each gives that gain back, so a
// quiet sound passes at its level and the ceiling of each stage falls
// instead: the last one's by 36 dB. What the bending takes from a sound of
// ordinary level is worked out from the three curves and given back, so the
// knob changes the sound and hardly the loudness.
//
// A shelf eases the lows before, by up to 12 dB as the knob goes up, and its
// exact inverse gives them back after: weight without mud. An amplifier with
// more gain has less width, so at the far end the top closes, to 6.5 kHz.
//
// Last comes iron, all of it from a little under the middle of the knob, and
// Harmonics says of which kind. Leaning to one side it swells the lows by up
// to 3 dB and rounds the top; bent alike on both sides it is as much leaner
// below and stays open. That is most of what the first part of the knob is
// heard by: the bending there is far too small to hear by itself.
//
// With the knob at nothing the output is the input, bit for bit, kLatency
// samples late.
//
// It is the dearest part: compiled for the browser the whole strip takes 1.1 %
// of the time at rest, 2 with the drive as it comes and 3.6 with it full up.

#include "../../kit/desk.h"
#include "../../kit/kit.h"

namespace livemix {
namespace channel_strip {

class DriveStages {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;
  // The sine whose level the knob keeps, at its peak: -12 dBFS up to the
  // middle, and down to -19 at the end, where a sound's softer parts come up
  // to meet the loud ones and it is those that say how loud it seems.
  static float kept(float drive) { return 0.25f * std::exp2(-1.2f * kit::max((drive - 0.4f) / 0.6f, 0.0f)); }

  void init(float rate) {
    rate_ = rate;
    ease_.init(rate);
    give_.init(rate);
    twice_.init();
    go_ = 1.0f - kit::time_to_coeff(0.010f, rate);
    come_ = 1.0f - kit::time_to_coeff(0.16f, rate);
    for (kit::Stage& stage : stages_) stage.init(2.0f * rate);
    now_ = to_ = step_ = Set();
    drawn_drive_ = drawn_harmonics_ = -1.0f;
    reset();
  }

  void reset() {
    twice_.reset();
    for (kit::Stage& stage : stages_) stage.reset();
    ease_of_.reset();
    give_of_.reset();
    top_ = body_ = low_warm_ = low_firm_ = kit::Two{};
    load_ = slow_load_ = 0.0f;
    lean_ = 1.0f;
  }

  // The gain into each stage. 0 is a stage that is not there.
  static void gains(float drive, float out[3]) {
    const float second = kit::max((drive - 0.25f) / 0.75f, 0.0f);
    const float third = kit::max((drive - 0.42f) / 0.58f, 0.0f);
    out[0] = 9.0f * drive * std::sqrt(drive);
    out[1] = 18.0f * second * second;
    out[2] = 0.0584f * (std::exp(7.0f * third) - 1.0f);
  }

  static kit::StageSpec warm(float harmonics) {
    kit::StageSpec spec;
    spec.up = 1.7f, spec.down = 2.0f - 0.3f * harmonics, spec.knee = 1.0f;
    spec.second = 0.04f * (1.0f - harmonics), spec.third = 0.012f * harmonics;
    return spec;
  }
  static kit::StageSpec firm(float harmonics) {
    kit::StageSpec spec;
    spec.up = 1.2f, spec.down = 1.6f - 0.4f * harmonics, spec.knee = 1.0f;
    spec.second = 0.03f * (1.0f - harmonics), spec.couple_hz = 5.0f;
    return spec;
  }
  static kit::StageSpec fuzz(float harmonics) {
    kit::StageSpec spec;
    spec.up = 0.8f, spec.down = 2.0f - 1.2f * harmonics, spec.knee = 1.0f;
    spec.shift = 0.6f - 0.5f * harmonics, spec.conduct = 0.6f, spec.recover = 0.09f;
    spec.couple_hz = 12.0f, spec.guard = 1.0f;
    return spec;
  }

  // How far the supply is down under a load: full scale at the curve
  // takes 3 dB, and each doubling after that 3 more.
  static float leaning(float load) { return 1.0f / std::sqrt(std::sqrt(1.0f + 2.6f * load * load)); }

  // Where to be `samples` from now; at_once lands now.
  void aim(float drive, float harmonics, int samples, bool at_once) {
    if (drive != drawn_drive_ || harmonics != drawn_harmonics_) {
      if (harmonics != drawn_harmonics_) {
        stages_[0].set(warm(harmonics));
        stages_[1].set(firm(harmonics));
        const float up_to = 380.0f * std::pow(1500.0f / 380.0f, harmonics);
        warm_pole_ = 1.0 - std::exp(-kit::kTwoPi * up_to / (2.0f * rate_));
        firm_pole_ = 1.0 - std::exp(-kit::kTwoPi * 2000.0f / (2.0f * rate_));
        stages_[2].set(fuzz(harmonics));
      }
      drawn_drive_ = drive;
      drawn_harmonics_ = harmonics;
      gains(drive, to_.in);
      to_.level = level_for(to_.in, kept(drive));
      const float far = kit::max((drive - 0.35f) / 0.65f, 0.0f);
      const float iron = iron_of(drive);
      const float round = 1.0f - harmonics;
      to_.cut = kit::max(kit::min(4.0f * far, 1.0f), 0.6f * iron * round);
      const float widest = 18000.0f - 7000.0f * round;
      const float corner = widest * std::pow((6500.0f + 1000.0f * harmonics - 1000.0f * round) / widest, far);
      to_.pole = 1.0f - std::exp(-kit::kTwoPi * corner / (2.0f * rate_));
      const float eased = 12.0f * kit::clamp((drive - 0.12f) / 0.6f, 0.0f, 1.0f);
      if (at_once) {
        ease_.snap();
        give_.snap();
      }
      ease_.low_shelf(kEasedHz, -eased);
      give_.low_shelf(kEasedHz, eased + kSwell * iron * (1.0f - 2.0f * harmonics));
    }
    if (at_once) now_ = to_;
    const float part = 1.0f / static_cast<float>(samples);
    for (int i = 0; i < 3; ++i) step_.in[i] = (to_.in[i] - now_.in[i]) * part;
    step_.level = (to_.level - now_.level) * part;
    step_.cut = (to_.cut - now_.cut) * part;
    step_.pole = (to_.pole - now_.pole) * part;
    moving_ = step_.in[0] != 0.0f || step_.level != 0.0f || step_.cut != 0.0f || step_.pole != 0.0f;
    if (!moving_) warm_up();
  }
  // The end of a stretch: exactly where it was to be.
  void land() { now_ = to_; }

  void process(float* left, float* right) {
    if (moving_) {
      for (int i = 0; i < 3; ++i) now_.in[i] += step_.in[i];
      now_.level += step_.level;
      now_.cut += step_.cut;
      now_.pole += step_.pole;
      warm_up();
    }
    ease_.tick();
    give_.tick();
    ease_of_.process(left, right, ease_);
    const kit::Two level = kit::two(now_.level), cut = kit::two(now_.cut), pole = kit::two(now_.pole);
    const bool plain = now_.in[0] == 0.0f;
    // The fuzz is faded in and out over its first steps: its bias outlasts
    // the knob, and would be heard to let go all at once.
    const float some = kit::min(4.0f * now_.in[2], 1.0f);
    const kit::Two there = kit::two(some * some * (3.0f - 2.0f * some));
    lean(left, right);
    twice_.process(left, right, [&](float* a, float* b) {
      if (plain) return;
      kit::Two x = {*a, *b};
      x = bend_under(x, &low_warm_, warm_pole_, stages_[0], heat_[0]);
      x = bend_under(x, &low_firm_, firm_pole_, stages_[1], heat_[1]);
      body_ += (x - body_) * pole;
      body_ = kit::size_of(body_) < 1.0e-15 ? kit::two(0.0) : body_;
      x += (body_ - x) * cut;
      *a = static_cast<float>(x[0]);
      *b = static_cast<float>(x[1]);
      stages_[2].process(a, b, heat_[2]);
      x += (kit::Two{*a, *b} - x) * there;
      top_ += (x - top_) * pole;
      top_ = kit::size_of(top_) < 1.0e-15 ? kit::two(0.0) : top_;
      const kit::Two y = (x + (top_ - x) * cut) * level;
      *a = static_cast<float>(y[0]);
      *b = static_cast<float>(y[1]);
    });
    give_of_.process(left, right, give_);
  }

  // What the drive gives back for a set of gains.
  float level_for(const float in[3], float peak) const {
    if (in[0] == 0.0f) return 1.0f;
    float sum = 0.0f, power = 0.0f;
    const float given = leaning(0.7f * peak * kit::max(in[0], kit::max(in[1], in[2])));
    const int points = 32;
    for (int i = 0; i < points; ++i) {
      float x = given * peak * std::sin(kit::kTwoPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(points));
      for (int s = 0; s < 3; ++s) {
        if (in[s] > kit::kHeatFloor) x = stages_[s].curve().bent(0, x * in[s]) / in[s];
      }
      sum += x;
      power += x * x;
    }
    const float middle = sum / static_cast<float>(points);
    const float rms = std::sqrt(kit::max(power / static_cast<float>(points) - middle * middle, 1.0e-12f));
    return peak * kit::kSqrtHalf / rms;
  }

  // How far the supply gives way, in dB, 0 and down: for a display.
  float leans() const { return kit::gain_to_db(lean_); }
  // How far the last stage's bias stands off its rest: for a display.
  float bias() const { return kit::max(stages_[2].bias(0), stages_[2].bias(1)); }

 private:
  static constexpr float kEasedHz = 170.0f;
  static constexpr float kSwell = 3.0f;  // dB

  // How much of the iron is there: all of it from a little under the middle.
  static float iron_of(float drive) {
    const float t = kit::min(drive / 0.45f, 1.0f);
    return t * (2.0f - t);
  }

  struct Set {
    float in[3] = {0.0f, 0.0f, 0.0f};
    float level = 1.0f, cut = 0.0f, pole = 1.0f;
  };

  // The supply: what the hardest driven stage draws, twice smoothed, so it
  // follows the loudness and never the wave.
  void lean(float* left, float* right) {
    const float l = *left < 0.0f ? -*left : *left, r = *right < 0.0f ? -*right : *right;
    const float drawn = kit::max(l, r) * kit::max(now_.in[0], kit::max(now_.in[1], now_.in[2]));
    load_ = flush_denormal(load_ + (drawn - load_) * (drawn > load_ ? go_ : come_));
    slow_load_ = flush_denormal(slow_load_ + (load_ - slow_load_) * go_);
    if (slow_load_ == 0.0f) {
      lean_ = 1.0f;
      return;
    }
    lean_ = leaning(slow_load_);
    *left *= lean_;
    *right *= lean_;
  }

  // A stage that bends only what lies under a corner: what it adds to the
  // lows is added to the whole.
  static kit::Two bend_under(kit::Two x, kit::Two* low, double pole, kit::Stage& stage, const kit::Heat& heat) {
    *low += (x - *low) * pole;
    *low = kit::size_of(*low) < 1.0e-15 ? kit::two(0.0) : *low;
    if (heat.none()) return x;
    float a = static_cast<float>((*low)[0]), b = static_cast<float>((*low)[1]);
    const kit::Two was = {a, b};
    stage.process(&a, &b, heat);
    return x + (kit::Two{a, b} - was);
  }

  void warm_up() {
    for (int i = 0; i < 3; ++i) {
      if (heat_[i].in != now_.in[i]) heat_[i] = kit::Heat::at(now_.in[i]);
    }
  }

  float rate_ = 48000.0f;
  kit::Curve ease_, give_;
  kit::Section ease_of_, give_of_;
  kit::Twice twice_;
  kit::Stage stages_[3];
  kit::Heat heat_[3];
  kit::Two low_warm_ = {}, low_firm_ = {}, body_ = {}, top_ = {};
  double warm_pole_ = 0.1, firm_pole_ = 0.1;
  float load_ = 0.0f, slow_load_ = 0.0f, lean_ = 1.0f, go_ = 0.01f, come_ = 0.001f;
  Set now_, to_, step_;
  float drawn_drive_ = -1.0f, drawn_harmonics_ = -1.0f;
  bool moving_ = false;
};

}  // namespace channel_strip
}  // namespace livemix
