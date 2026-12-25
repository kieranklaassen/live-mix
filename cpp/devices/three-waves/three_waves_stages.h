#pragma once

// The circuits of Three Waves beside its oscillators and its filter: the mixer
// that is pushed, the contour, and what stands behind the filter.

#include <cstring>

#include "../../kit/four_pole.h"
#include "../../kit/kit.h"

namespace livemix {
namespace three_waves {

inline float bent(float v) {
  const kit::four_pole::Share share = kit::four_pole::tanh_share(v);
  return v * share.over / share.under;
}

// 2 to the x within 0.01 cents, for what is bent at the full rate.
inline float two_to(float x) {
  x = kit::clamp(x, -30.0f, 30.0f);
  const int whole = static_cast<int>(x + 64.0f) - 64;
  const float f = (x - static_cast<float>(whole)) * 0.69314718f;
  const float part =
      1.0f + f * (1.0f + f * (0.5f + f * (0.16666667f + f * (0.04166667f + f * (0.0083333f + f * 0.00147f)))));
  const uint32_t bits = static_cast<uint32_t>(whole + 127) << 23;
  float power;
  std::memcpy(&power, &bits, sizeof power);
  return part * power;
}

// A pole that takes away what is slower than its corner.
class Coupling {
 public:
  void init(float hz, float rate) {
    pull_ = 1.0f - std::exp(-kit::kTwoPi * hz / rate);
    held_ = 0.0f;
  }
  void clear() { held_ = 0.0f; }
  float process(float x) {
    held_ = flush_denormal(held_ + pull_ * (x - held_));
    return x - held_;
  }

 private:
  float pull_ = 0.0f, held_ = 0.0f;
};

// What a stage bends: the lows and the middle. The part of the sound under some
// 1.4 kHz goes through the curve, and what the curve does to it is added to the
// sound, whose top goes by as it came. So a pushed sound gets fatter and not
// fizzier: no two overtones up there rub against each other. The curve is a tanh
// that stands `lean` off its middle, and has no corner anywhere.
class SoftBend {
 public:
  void init(float rate) {
    pull_ = 1.0f - std::exp(-kit::kTwoPi * kBendsUnder / rate);
    low_ = 0.0f;
  }
  void clear() { low_ = 0.0f; }
  float process(float x, float lean) {
    low_ = flush_denormal(low_ + pull_ * (x - low_));
    // The slope at rest is 1 wherever it stands.
    const float rest = bent(lean);
    return x - low_ + (bent(low_ + lean) - rest) / (1.0f - rest * rest);
  }

 private:
  static constexpr float kBendsUnder = 1400.0f;
  float pull_ = 0.0f, low_ = 0.0f;
};

// The mixer: two transistor stages one after the other that take the sum of the
// oscillators, and an input more, which has the output of the whole instrument
// on it once it is pushed far.
//
// It gives way before it bends. What comes in charges a capacitor at the foot of
// the stage, over 14 ms, and takes its working point down with it, so the stage
// amplifies less, and finds its way back in 190 ms. A start comes through whole
// and the note settles under it. Most of what a push adds is held that way: the
// wave itself is only rounded, the first stage more on the one side (a second
// harmonic), the next one evenly. The note that comes next finds the stage where
// this one left it.
class Mixer {
 public:
  void init(float rate) {
    charge_ = 1.0f - kit::time_to_coeff(0.014f, rate);
    leak_ = 1.0f - kit::time_to_coeff(0.190f, rate);
    first_.init(rate);
    second_.init(rate);
    out_.init(9.0f, rate);
    clear();
  }
  void clear() {
    held_ = 0.0f;
    first_.clear();
    second_.clear();
    out_.clear();
  }

  // How far the working point is down: 0 at rest, about 1 for a sound of 1.
  float held() const { return held_; }

  float process(float x) {
    const float size = x < 0.0f ? -x : x;
    held_ = flush_denormal(held_ + (size > held_ ? charge_ : leak_) * (size - held_));
    const float given = x / (1.0f + kGives * held_);
    const float one = first_.process(given, kLean + kLeans * kit::min(held_, 2.0f));
    return out_.process(second_.process(kNext * one, 0.03f));
  }

 private:
  static constexpr float kGives = 0.30f;
  static constexpr float kLean = 0.20f;
  static constexpr float kLeans = 0.12f;
  static constexpr float kNext = 1.1f;
  SoftBend first_, second_;
  Coupling out_;
  float charge_ = 0.0f, leak_ = 0.0f, held_ = 0.0f;
};

// A contour of three controls: attack, decay and sustain. A capacitor is filled
// towards a voltage over the top and let go at the top, falls to the sustain, and
// once the key is up it goes on falling to none through the same resistor. So
// the release is the decay. A new strike starts from what is left in it.
class Contour {
 public:
  void set(float attack, float decay, float sustain, float rate) {
    rise_ = 1.0f - std::exp(-kToTop / kit::max(attack * rate, 1.0f));
    fall_ = std::exp(-kInDecay / kit::max(decay * rate, 1.0f));
    sustain_ = sustain;
  }
  void clear() {
    level_ = 0.0f;
    rising_ = held_ = false;
  }
  void strike() { rising_ = held_ = true; }
  void let_go() { rising_ = held_ = false; }

  float next() {
    if (rising_) {
      level_ += rise_ * (kOver - level_);
      if (level_ >= 1.0f) level_ = 1.0f, rising_ = false;
      return level_;
    }
    const float to = held_ ? sustain_ : 0.0f;
    level_ = to + (level_ - to) * fall_;
    if (to == 0.0f && level_ < kNone) level_ = 0.0f;
    return level_;
  }

  float now() const { return level_; }
  bool over() const { return level_ == 0.0f && !rising_ && !(held_ && sustain_ > 0.0f); }

 private:
  static constexpr float kOver = 1.35f;
  static constexpr float kToTop = 1.3499f;   // log(1.35 / 0.35): the attack is the time to the top
  static constexpr float kInDecay = 4.6052f;  // 40 dB of its way in the time of the decay
  static constexpr float kNone = 1.0e-5f;
  float rise_ = 1.0f, fall_ = 0.0f, sustain_ = 1.0f, level_ = 0.0f;
  bool rising_ = false, held_ = false;
};

// A value that is told now and then where to go, eases there, and moves in a
// straight line between two ticks.
class Eased {
 public:
  void snap(float v) { now_ = eased_ = v, step_ = 0.0f; }
  void tick(float to, float ease, float share) {
    eased_ += ease * (to - eased_);
    if (std::fabs(to - eased_) < 1.0e-6f * std::fabs(to) + 1.0e-9f) eased_ = to;
    step_ = (eased_ - now_) * share;
  }
  float next() { return now_ += step_; }
  float now() const { return now_; }

 private:
  float now_ = 0.0f, eased_ = 0.0f, step_ = 0.0f;
};

}  // namespace three_waves
}  // namespace livemix
