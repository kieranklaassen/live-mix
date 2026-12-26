#pragma once

// The one oscillator of Step Line and all that is taken from it.
//
//   ramp ──► saw                       a capacitor charged to a point and emptied
//     ├────► comparator ──► pulse      high while the ramp is over a threshold
//     └────► flip-flop ─► flip-flop    a square one octave down, one two down,
//                                      and where both are high and the ramp
//                                      is low a thin pulse
//
// All of it is one phase, so nothing beats: the parts add up to one wave whose
// edges fall together. Edges are smoothed by a cubic B-spline over two ticks
// each way, which at twice the sample rate keeps what folds back out of the
// way up to the top of the keyboard.

#include <cmath>
#include <cstdint>

#include "../../kit/math.h"

namespace livemix {
namespace step_line_parts {

// What smoothing adds to a unit rising step at t = 0; t in ticks, nothing
// outside (-2, 2).
inline float edge(float t) {
  if (t <= -2.0f || t >= 2.0f) return 0.0f;
  const float a = t < 0.0f ? -t : t;
  float r;
  if (a >= 1.0f) {
    const float u = (2.0f - a) * (2.0f - a);
    r = u * u * (1.0f / 24.0f);
  } else {
    const float a2 = a * a;
    r = 0.5f - a * (2.0f / 3.0f) + a2 * a * (1.0f / 3.0f) - a2 * a2 * 0.125f;
  }
  return t < 0.0f ? r : -r;
}

struct SubShapes {
  // The four cycles of the ramp that one turn of the slowest divider lasts,
  // each shape with no steady part left in it.
  static constexpr float kShape[3][4] = {
      {1.0f, -1.0f, 1.0f, -1.0f},   // one octave down
      {1.0f, 1.0f, -1.0f, -1.0f},   // two octaves down
      {-0.3f, -0.3f, -0.3f, -0.3f},  // two down and thin: high for the first half of the
  };                                 // first cycle alone, by kThin
  static constexpr float kThin = 2.4f;
};

class SplitOsc {
 public:
  void reset() {
    phase_ = 0.0;
    cycle_ = 0;
  }

  struct Levels {
    float saw, pulse;
    float sub[4];  // the sub's height in each of its four cycles
    float thin;    // and what the first half of the first one has on top
  };

  // One tick: `step` in cycles a tick, `width` the share of a cycle the pulse
  // is high.
  float next(double step, float width, const Levels& level) {
    phase_ += step;
    if (phase_ >= 1.0) {
      phase_ -= 1.0;
      cycle_ = (cycle_ + 1) & 3;
    }
    const float p = static_cast<float>(phase_);
    const float inc = static_cast<float>(step);
    // The ramp's current falls off by a few hundredths as it climbs.
    const float ramp = 2.0f * p - 1.0f;
    float saw = ramp - kSag * (ramp * ramp - 1.0f / 3.0f);
    // The pulse is high at the top of the ramp, so it falls where the ramp does.
    const float w = kit::max(width, 2.5f * inc);
    const float turn = 1.0f - w;
    float pulse = (p >= turn ? 1.0f : -1.0f) - (2.0f * w - 1.0f);
    // What the thin pulse adds is high from the first cycle's start to its middle.
    float sub = level.sub[cycle_] + (cycle_ == 0 && p < 0.5f ? level.thin : 0.0f);

    const float reach = 2.0f * inc;
    if (p < reach) {
      const float e = edge(p / inc);
      saw -= 2.0f * e;
      pulse -= 2.0f * e;
      sub += (level.sub[cycle_] - level.sub[(cycle_ + 3) & 3] + (cycle_ == 0 ? level.thin : 0.0f)) * e;
    } else if (p > 1.0f - reach) {
      const float e = edge((p - 1.0f) / inc);
      saw -= 2.0f * e;
      pulse -= 2.0f * e;
      sub += (level.sub[(cycle_ + 1) & 3] - level.sub[cycle_] + (cycle_ == 3 ? level.thin : 0.0f)) * e;
    }
    if (cycle_ == 0 && p - 0.5f < reach && p - 0.5f > -reach) sub -= level.thin * edge((p - 0.5f) / inc);
    float from = p - turn;
    if (from < -0.5f) from += 1.0f;
    if (from < reach && from > -reach) pulse += 2.0f * edge(from / inc);
    return level.saw * saw + level.pulse * pulse + sub;
  }

 private:
  static constexpr float kSag = 0.04f;
  double phase_ = 0.0;
  int cycle_ = 0;
};

constexpr float kMixerLows = 260.0f;  // Hz: what is under it loads the mixer
constexpr float kIntoFilter = 0.6f;   // from the mixer on: the filter's stages bend on edges from about 1

// An amplifier with a transformer's manners. It gives way first: what passes
// pulls its supply down over a fiftieth of a second and lets go of it over a
// quarter, so a loud stretch is held and its wave is left alone. The supply has
// a capacitor of its own behind it, or it would follow each turn of a low note
// and bend it that way. Only then does it bend, over a long way and with no
// corner anywhere, and it bends what is low: the part that fills the iron falls
// 6 dB with every octave over `low_hz`, so low notes thicken, high ones pass,
// and the edges of the wave are never what is bent. A lean to one side gives
// the second harmonic, which stays over the third.
class GentleStage {
 public:
  // The two of this instrument: where the four are added, and at the way out.
  void init_mixer(float rate) { init(rate, kMixerLows, 3.2f, 0.75f); }
  void init_last(float rate) { init(rate, 320.0f, 3.0f, 0.6f); }

  // `room`: the level at which the lows are bent by 3 dB. `sag`: how far a
  // level of 1 pulls the gain down.
  void init(float rate, float low_hz, float room, float sag) {
    low_share_ = 1.0f - std::exp(-kit::kTwoPi * low_hz / rate);
    one_over_room_ = 1.0f / room;
    room_ = room;
    sag_ = sag;
    pull_ = 1.0f - kit::time_to_coeff(0.01f, rate);
    let_ = 1.0f - kit::time_to_coeff(0.24f, rate);
    even_ = 1.0f - kit::time_to_coeff(0.014f, rate);
    rest_ = kLean / std::sqrt(1.0f + kLean * kLean);
    slope_ = 1.0f / ((1.0f + kLean * kLean) * std::sqrt(1.0f + kLean * kLean));
    reset();
  }
  // `load`: what it has been carrying before the first sample is heard.
  void reset(float load = 0.0f) {
    low_ = 0.0f;
    load_ = supply_ = load;
  }

  float process(float x) {
    low_ = flush_denormal(low_ + low_share_ * (x - low_));
    const float size = low_ < 0.0f ? -low_ : low_;
    load_ = flush_denormal(load_ + (size > load_ ? pull_ : let_) * (size - load_));
    supply_ = flush_denormal(supply_ + even_ * (load_ - supply_));
    const float gain = 1.0f / (1.0f + sag_ * supply_);
    const float u = low_ * gain * one_over_room_ + kLean;
    const float bent = (u / std::sqrt(1.0f + u * u) - rest_) - (u - kLean) * slope_;
    return x * gain + bent * room_;
  }

 private:
  static constexpr float kLean = 0.095f;
  float low_share_ = 0.1f, one_over_room_ = 1.0f, room_ = 1.0f, sag_ = 0.0f;
  float pull_ = 0.0f, let_ = 0.0f, even_ = 0.0f, rest_ = 0.0f, slope_ = 1.0f;
  float low_ = 0.0f, load_ = 0.0f, supply_ = 0.0f;
};

// The envelope: one capacitor that is charged through one resistor and
// emptied through another. It is never emptied by a new key, so a note struck
// into the end of the last starts from what is left. Beside it stands the
// plain gate, the same rise and the same fall with no way down between.
class Contour {
 public:
  enum Stage : int { kIdle = 0, kRise, kFall, kLetGo };

  void init(float rate) {
    rate_ = rate;
    decay_s_ = release_s_ = -1.0f;
    reset();
  }
  void reset() {
    stage_ = kIdle;
    level_ = gate_ = 0.0f;
    peak_ = 1.0f;
  }

  void strike(float attack_s) {
    set_rise(attack_s);
    peak_ = 1.0f;
    stage_ = kRise;
  }
  // A key that is pressed while another is down charges it again by a share of
  // what is missing.
  void lean(float attack_s, float share) {
    set_rise(attack_s);
    peak_ = level_ + (1.0f - level_) * share;
    stage_ = kRise;
  }
  void let_go() {
    if (stage_ != kIdle) stage_ = kLetGo;
  }

  // Times to a thousandth of the way. Called on the control clock.
  void set_falls(float decay_s, float sustain, float release_s) {
    sustain_ = sustain;
    if (decay_s != decay_s_) {
      decay_s_ = decay_s;
      decay_ = std::exp(-kThousandth / kit::max(1.0f, decay_s * rate_));
    }
    if (release_s != release_s_) {
      release_s_ = release_s;
      release_ = std::exp(-kThousandth / kit::max(1.0f, release_s * rate_));
    }
  }

  void next() {
    switch (stage_) {
      case kRise:
        level_ += rise_ * (kAim - level_);
        gate_ = kit::min(gate_ + rise_ * (kAim - gate_), 1.0f);
        if (level_ >= peak_) {
          level_ = peak_;
          stage_ = kFall;
        }
        break;
      case kFall:
        level_ = sustain_ + (level_ - sustain_) * decay_;
        if (level_ < 1.0e-6f) level_ = 0.0f;
        gate_ = kit::min(gate_ + rise_ * (kAim - gate_), 1.0f);
        break;
      case kLetGo:
        level_ *= release_;
        gate_ *= release_;
        if (level_ < kSilent && gate_ < kSilent) {
          level_ = gate_ = 0.0f;
          stage_ = kIdle;
        }
        break;
      default:
        break;
    }
  }

  bool active() const { return stage_ != kIdle; }
  bool held() const { return stage_ == kRise || stage_ == kFall; }
  float level() const { return level_; }
  float gate() const { return gate_; }

 private:
  static constexpr float kAim = 1.3f;  // what it is charged towards, and stopped at 1
  static constexpr float kThousandth = 6.907755279f;
  static constexpr float kSilent = 3.0e-6f;

  void set_rise(float attack_s) {
    rise_ = 1.0f - std::exp(std::log((kAim - 1.0f) / kAim) / kit::max(1.0f, attack_s * rate_));
  }

  float rate_ = 48000.0f;
  int stage_ = kIdle;
  float level_ = 0.0f, gate_ = 0.0f, peak_ = 1.0f;
  float rise_ = 0.01f, sustain_ = 0.5f, decay_ = 0.999f, release_ = 0.99f;
  float decay_s_ = -1.0f, release_s_ = -1.0f;
};

}  // namespace step_line_parts
}  // namespace livemix
