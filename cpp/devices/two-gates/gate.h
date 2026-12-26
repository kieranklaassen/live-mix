#pragma once

// A gate made of light: a lamp that a stroke lights, a cell of cadmium
// sulphide that looks at it, and two of the cell's resistances in the path of
// the sound.
//
// The cell (`LightCell`). Light frees carriers in it, and with them it
// conducts. What makes such a gate sound like a skin or a piece of wood is how
// the carriers leave:
//
//   dn/dt = (light - n · (kDim + (1 - kDim) · n) - to the traps + from the traps) / kFree
//   dm/dt =  n · (1 - m) / fill  -  m / empty
//
// - n, the free carriers, 1 in full light. They find a partner the sooner the
//   more of them there are, so a bright cell falls quickly at first (3 ms) and
//   a dim one slowly (20 ms).
// - m, the share of the crystal's traps that hold a carrier. They fill while
//   the cell is lit, slowly, and give back what they hold in the dark, more
//   slowly still. That is the second, long part of the fall. A longer light
//   fills more of them, so its fall is longer; and a stroke that comes while
//   they are still full loses less to them, so it is brighter.
//
// Memory is how many traps there are and how long they hold.
//
// The circuit (`GateFilter`). Two such resistances R in a row, a capacitor from
// their middle to the output and one from the end to ground, a follower, and a
// resistor across the output:
//
//   in ── R ──┬── R ──┬──────► follower ──► out
//             │       ├── C2 ── ground        R  = 28 kΩ / n
//             └─ C1 ──│── out                 C1 = 1 nF,  C2 = 220 pF
//                     └── load ── ground
//
// By C1 / C2 the low-pass has a Q of 1.07, a small lift at its corner, and
// falls 12 dB an octave. Its corner is 12 kHz in full light and moves with n.
// The switch chooses the load:
//
//   Level   100 kΩ, capacitors taken out   the two R and the load are a divider: only the level moves
//   Tone    none                           only the corner moves: the lows ring on
//   Both    800 kΩ, capacitors doubled     the corner first, and as R comes near the load the level too
//
// It is solved with the trapezoidal rule at twice the sample rate.

#include <cmath>

#include "../../common/dsp_util.h"
#include "../../kit/math.h"

namespace livemix {
namespace two_gates {

struct LightCell {
  float n = 0.0f;  // what conducts, 1 in full light
  float m = 0.0f;  // the traps that are full, 0..1

  static constexpr float kFreeSeconds = 0.003f;
  static constexpr float kDim = 0.15f;
  static constexpr float kFillSeconds = 0.014f;
  static constexpr float kDark = 2.0e-6f;  // the gate passes less than -120 dB here

  // The rates, worked out from Memory (0..1) whenever it moves. `slow` is how
  // this cell differs from another one of its kind.
  struct Rates {
    float free = 0.0f, fill = 0.0f, empty = 0.0f, traps = 0.0f, lit = 1.0f, back = 0.0f;
    void set(float knob, float slow, float sample_rate) {
      const float memory = knob * (1.5f - 0.5f * knob);
      const float hold = 0.08f * std::exp2(4.3f * memory) * slow;
      free = 1.0f / (kFreeSeconds * slow * sample_rate);
      fill = 1.0f / (kFillSeconds * sample_rate);
      traps = 4.0f * memory;
      // Traps take what the light frees, so a cold cell with many of them is
      // dull and a warm one is not. The cell is made a little larger for them,
      // and no more: made large enough to hide it, a gate would open past
      // every overtone at the first stroke, and a second had none to add.
      lit = 1.0f + 0.1f * traps;
      // What a full trap gives back to the carriers: with many of them the
      // tail begins between a fiftieth and a sixth of full light.
      back = 0.046f * memory;
      // Part of what the traps give back they catch again before it finds a
      // partner. The rate makes up for that, so that `hold` is how long the
      // tail takes to fall to a third.
      empty = (1.0f / hold + back / ((kDim + traps) * kFillSeconds)) / sample_rate;
    }
  };

  void reset() {
    n = 0.0f;
    m = 0.0f;
  }
  float next(float light, const Rates& r) {
    const float open = 1.0f - m;
    n += r.free * (light * r.lit + r.back * m - n * (kDim + (1.0f - kDim) * n + r.traps * open));
    m += r.fill * kit::min(n, 1.0f) * open - r.empty * m;
    n = settle_to_zero(n);
    m = settle_to_zero(m);
    return n;
  }
  bool dark() const { return n < kDark; }
};

class GateFilter {
 public:
  enum Kind : int { kLevel = 0, kTone, kBoth, kKinds };
  // What the switch puts in the circuit. Turned, it glides from one to the other.
  struct Setting {
    float capacitors = 1.0f;  // how fast they charge against their full value
    float load = 0.0f;        // the load's conductance in units of a full light's
    float makeup = 1.0f;
  };
  static Setting setting(int kind) {
    switch (kind) {
      case kLevel:
        return {60.0f, kLit / 100.0e3f, 1.48f};
      case kTone:
        return {1.0f, 0.0f, 1.0f};
      default:
        return {0.5f, kLit / 800.0e3f, 1.05f};
    }
  }

  void init(float rate) {
    const float half = 0.5f / rate;
    charge1_ = half / (kLit * 1.0e-9f);
    charge2_ = half / (kLit * 220.0e-12f);
    reset();
  }
  void reset() {
    s1_ = 0.0f;
    s2_ = 0.0f;
  }

  float process(float x, float n, const Setting& set) {
    const float g1 = charge1_ * set.capacitors * n;
    const float g2 = charge2_ * set.capacitors * n;
    const float ga = 1.0f + charge2_ * set.capacitors * set.load;
    const float u1 = ((s1_ + g1 * x) * ga - g1 * s2_) / ((1.0f + 2.0f * g1) * ga + g1 * g2);
    const float u2 = (s2_ + g2 * u1) / ga;
    s1_ = flush_denormal(2.0f * u1 - s1_);
    s2_ = flush_denormal(2.0f * u2 - s2_);
    return u2 * set.makeup;
  }

 private:
  static constexpr float kLit = 28.0e3f;  // ohms in full light
  float charge1_ = 0.0f, charge2_ = 0.0f;
  float s1_ = 0.0f, s2_ = 0.0f;  // the charges, by the trapezoidal rule
};

// The lamp's voltage: up in Attack, on for Hold, down over Decay, or on at a
// share of the stroke while a key is held.
class Lamp {
 public:
  enum Stage : int { kOff = 0, kRise, kStay, kKeep, kFall };
  static constexpr float kKept = 0.72f;  // of the stroke, while a key holds the gate open

  struct Times {
    float rise = 1.0f, fall = 0.0f, settle = 0.0f, kept = kKept;
    int stay = 0;
  };

  void reset() {
    stage_ = kOff;
    level_ = 0.0f;
    left_ = 0;
  }
  void strike() { stage_ = kRise; }
  // Whether a key holds the gate open once the stroke is over.
  void keep(bool on) {
    keep_ = on;
    if (on && stage_ != kRise && stage_ != kStay) stage_ = kKeep;
    if (!on && stage_ == kKeep) stage_ = kFall;
  }
  void let_go() {
    if (stage_ != kOff) stage_ = kFall;
  }
  // Goes on from where a finger that is lifted had the lamp.
  void fall_from(float level) {
    if (level <= level_) return;
    level_ = level;
    if (stage_ == kOff) stage_ = kFall;
  }
  float next(const Times& t) {
    switch (stage_) {
      case kRise:
        level_ += t.rise;
        if (level_ >= 1.0f) {
          level_ = 1.0f;
          left_ = t.stay;
          stage_ = kStay;
        }
        break;
      case kStay:
        if (--left_ <= 0) stage_ = keep_ ? kKeep : kFall;
        break;
      case kKeep:
        level_ += (t.kept - level_) * t.settle;
        break;
      case kFall:
        level_ -= level_ * t.fall;
        if (level_ < 1.0e-3f) {
          level_ = 0.0f;
          stage_ = kOff;
        }
        break;
      default:
        break;
    }
    return level_;
  }
  bool on() const { return stage_ != kOff; }
  bool kept() const { return stage_ == kKeep; }
  float level() const { return level_; }

 private:
  int stage_ = kOff;
  float level_ = 0.0f;
  int left_ = 0;
  bool keep_ = false;
};

}  // namespace two_gates
}  // namespace livemix
