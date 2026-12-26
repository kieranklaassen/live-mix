#pragma once

// What makes the sound of Ribbon before the pedal: two oscillators that can
// bend each other, a round filter of two poles, and an input that warms.
//
// An oscillator of this kind charges a capacitor at one speed and empties it at
// another. Equal speeds are a triangle, and the faster it empties the nearer it
// is to a saw. Shape is where in the cycle it turns over, so everything between
// the two is a wave of its own, with overtones that come and go on the way.
//
// Each sample is the mean of the wave over the stretch of phase the sample
// covers, worked out from the integral of the wave. That holds whatever the
// phase does, also when the other oscillator pushes it backwards, and it puts
// what would fold back at a very low level at four times the sample rate.

#include "../../kit/kit.h"

namespace livemix {
namespace ribbon {

class RampOsc {
 public:
  void reset(double phase) {
    phase_ = phase;
    bent_ = phase;
  }
  double phase() const { return phase_; }

  void advance(double increment) {
    phase_ += increment;
    if (phase_ >= 1.0) {
      phase_ -= 1.0;
      bent_ -= 1.0;
    }
  }

  // The wave with its phase pushed by `push` cycles. `turn` is where it turns
  // over, 0.5 a triangle, towards 1 a saw.
  float wave(double push, double turn) {
    const double to = phase_ + push;
    const double from = bent_;
    bent_ = to;
    const double way = to - from;
    if (way < 1.0e-7 && way > -1.0e-7) return static_cast<float>(height(to - std::floor(to), turn));
    return static_cast<float>((area(to, turn) - area(from, turn)) / way);
  }

 private:
  static double height(double t, double turn) {
    return t < turn ? 2.0 * t / turn - 1.0 : 1.0 - 2.0 * (t - turn) / (1.0 - turn);
  }
  // The integral of the wave from the start of its cycle. A whole cycle is 0.
  static double area(double t, double turn) {
    t -= std::floor(t);
    if (t < turn) return t * (t / turn - 1.0);
    const double past = t - turn;
    return past * (1.0 - past / (1.0 - turn));
  }

  double phase_ = 0.0, bent_ = 0.0;
};

// A state-variable low-pass whose resonance tires: the louder it rings the more
// it is damped, so a peak stays round and a whistle does not run away.
class RoundFilter {
 public:
  void reset() { one_ = two_ = band_ = 0.0f; }

  // `g` is the tangent of the corner, `damping` one over its sharpness.
  float process(float x, float g, float damping) {
    const float k = damping + kTires * band_ * band_;
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float v3 = x - two_;
    const float v1 = a1 * (one_ + g * v3);
    const float v2 = two_ + g * v1;
    one_ = flush_denormal(2.0f * v1 - one_);
    two_ = flush_denormal(2.0f * v2 - two_);
    band_ = v1;
    return v2;
  }

 private:
  static constexpr float kTires = 0.02f;
  float one_ = 0.0f, two_ = 0.0f, band_ = 0.0f;
};

// One stage of a valve amplifier, as far as it is heard. It gives way before it
// bends: a loud note draws its supply down within a few hundredths of a second,
// so most of what it holds back it holds back by its gain, and the supply takes
// its time to come up again. What the valve bends beyond that it bends over a
// long way and more on one side than on the other, only in the lows and the
// middle, as the coil behind it lets nothing else through. While it is played
// loud its bias slides, so a long loud note grows fuller than it began.
class WarmStage {
 public:
  void reset() {
    slid_ = drawn_ = low_ = 0.0f;
    set(0.0f, 0.0f);
  }
  void set_rate(float inner_rate) {
    slide_in_ = 1.0f - kit::time_to_coeff(0.09f, inner_rate);
    slide_out_ = 1.0f - kit::time_to_coeff(0.35f, inner_rate);
    draw_in_ = 1.0f - kit::time_to_coeff(0.018f, inner_rate);
    draw_out_ = 1.0f - kit::time_to_coeff(0.24f, inner_rate);
    coil_ = 1.0f - std::exp(-kit::kTwoPi * 1900.0f / inner_rate);
  }

  // It gets there in so many samples, none for at once.
  void set(float warmth, float samples) {
    const float drive = kLeast * std::exp2(4.6f * warmth), lean = 0.34f * warmth;
    // The level a note of middling touch had is the level it keeps.
    const float middling = 0.42f, stands = kit::fast_tanh(lean * (0.4f + 1.5f * middling));
    const float after = (1.0f + kGives * drive * middling) / (drive * (1.0f - stands * stands));
    if (samples < 1.0f) drive_ = drive, lean_ = lean, after_ = after;
    const float part = samples < 1.0f ? 0.0f : 1.0f / samples;
    drive_step_ = (drive - drive_) * part;
    lean_step_ = (lean - lean_) * part;
    after_step_ = (after - after_) * part;
  }

  float process(float x) {
    drive_ += drive_step_;
    lean_ += lean_step_;
    after_ += after_step_;
    const float size = x < 0.0f ? -x : x;
    slid_ = flush_denormal(slid_ + (size - slid_) * (size > slid_ ? slide_in_ : slide_out_));
    drawn_ = flush_denormal(drawn_ + (size - drawn_) * (size > drawn_ ? draw_in_ : draw_out_));
    const float push = drive_ / (1.0f + kGives * drive_ * drawn_);
    low_ = flush_denormal(low_ + (x - low_) * coil_);
    const float bias = lean_ * (0.4f + 1.5f * slid_);
    const float stands = kit::fast_tanh(bias);
    const float deep = low_ * push;
    const float bent = kit::fast_tanh(deep + bias) - stands - deep * (1.0f - stands * stands);
    return after_ * (x * push * (1.0f - stands * stands) + bent);
  }

 private:
  static constexpr float kLeast = 0.16f, kGives = 1.0f;
  float drive_ = 0.2f, lean_ = 0.0f, after_ = 1.0f;
  float drive_step_ = 0.0f, lean_step_ = 0.0f, after_step_ = 0.0f;
  float slid_ = 0.0f, slide_in_ = 0.001f, slide_out_ = 0.001f;
  float drawn_ = 0.0f, draw_in_ = 0.001f, draw_out_ = 0.001f;
  float low_ = 0.0f, coil_ = 0.1f;
};

}  // namespace ribbon
}  // namespace livemix
