#pragma once

// The three oscillators of Three Waves, and how they wander.

#include "../../kit/kit.h"

namespace livemix {
namespace three_waves {

enum Wave : int { kTriangle = 0, kSharpTriangle, kSaw, kSquare, kWidePulse, kNarrowPulse, kWaves };

// What came out of the drawer for one oscillator. No two are the same, and none
// is what the drawing asks for.
struct Parts {
  float bulge;  // how far the capacitor's straight climb is bowed, share of its height
  float fold;   // how far off the middle the saw is folded into a triangle
  float duty;   // what is added to the width of a pulse
  float seed;   // where in its cycle it stood when the power came on
};

constexpr Parts kDrawer[3] = {
    {0.030f, 0.009f, -0.011f, 0.13f},
    {-0.018f, -0.014f, 0.016f, 0.61f},
    {0.044f, 0.019f, 0.007f, 0.37f},
};

// One oscillator as it is built: a capacitor is filled by the current of the
// key and emptied at once, which is the saw. Everything else is made of that
// saw by simple means that are never quite right:
//
// - The climb is slightly bowed, since the current gives way as it goes.
// - The triangle is the saw folded over at its middle. The fold is a little off
//   it, and where the saw falls back a small step is left: a thin edge some
//   40 dB down that a true triangle has not.
// - The sharp triangle is that one and the saw through two resistors.
// - The pulses are the saw held against a voltage: near 49, 25 and 9 parts of a
//   hundred, each with its error.
//
// Edges and corners are band-limited by their residuals over two samples. It
// runs at twice the rate, so what these leave lies over the audible band. A
// change of wave fades over a few milliseconds.
class Oscillator {
 public:
  void init(const Parts& parts, float rate) {
    parts_ = parts;
    phase_ = parts.seed;
    fade_step_ = 1.0f / (0.006f * rate);
    snap_wave(kSaw);
  }

  void snap_wave(int wave) {
    wave_ = before_ = wave;
    fade_ = 1.0f;
  }

  void set_wave(int wave) {
    if (wave == wave_) return;
    before_ = wave_;
    wave_ = wave;
    fade_ = 0.0f;
  }

  void push_on(float cycles) { phase_ += cycles, phase_ -= static_cast<double>(static_cast<int>(phase_)); }

  // The next sample, in +-1, evened out so that all waves are about as loud.
  float next(float increment) {
    phase_ += increment;
    if (phase_ >= 1.0) phase_ -= 1.0;
    const float t = static_cast<float>(phase_);
    float y = shape(wave_, t, increment);
    if (fade_ < 1.0f) {
      y = y * fade_ + shape(before_, t, increment) * (1.0f - fade_);
      fade_ += fade_step_;
    }
    return y;
  }

  // What the wave is for whoever is bent by it: a pulse only ever goes up from
  // none, so that it trills between the note and one above it.
  float bending(float y) const { return wave_ >= kSquare ? 0.5f * y / kEven[wave_] + kWidth[wave_] + parts_.duty : y; }

 private:
  static constexpr float kEven[kWaves] = {1.12f, 1.12f, 1.0f, 0.68f, 0.80f, 1.10f};
  static constexpr float kWidth[kWaves] = {0.5f, 0.5f, 0.5f, 0.49f, 0.25f, 0.09f};

  float shape(int wave, float t, float dt) const {
    switch (wave) {
      case kTriangle:
        return kEven[wave] * triangle(t, dt);
      case kSharpTriangle:
        return kEven[wave] * (0.62f * triangle(t, dt) + 0.42f * saw(t, dt));
      case kSaw:
        return kEven[wave] * saw(t, dt);
      default: {
        const float width = kWidth[wave] + parts_.duty;
        const float after = t >= width ? t - width : t - width + 1.0f;
        // Less what it stands off the middle by.
        return kEven[wave] * ((t < width ? 1.0f : -1.0f) + step(t, dt) - step(after, dt) - (2.0f * width - 1.0f));
      }
    }
  }

  float saw(float t, float dt) const {
    return 2.0f * t - 1.0f + parts_.bulge * (4.0f * t * (1.0f - t) - 0.6666667f) - step(t, dt);
  }

  float triangle(float t, float dt) const {
    const float d = parts_.fold;
    const float x = 2.0f * t - 1.0f + d;
    const float top = 0.5f - 0.5f * d;
    const float past = t >= top ? t - top : t - top + 1.0f;
    return 1.0f - 2.0f * (x < 0.0f ? -x : x) + 2.0f * d * step(t, dt) + 8.0f * dt * (corner(t, dt) - corner(past, dt));
  }

  // What a step up of 2 at phase 0 lacks to be one that a sample can hold.
  static float step(float t, float dt) {
    if (t < dt) {
      t /= dt;
      return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
      t = (t - 1.0f) / dt;
      return t * t + t + t + 1.0f;
    }
    return 0.0f;
  }

  // The same for a corner.
  static float corner(float t, float dt) {
    if (t < dt) {
      t = 1.0f - t / dt;
      return t * t * t * (1.0f / 6.0f);
    }
    if (t > 1.0f - dt) {
      t = (t - 1.0f) / dt + 1.0f;
      return t * t * t * (1.0f / 6.0f);
    }
    return 0.0f;
  }

  Parts parts_ = kDrawer[0];
  double phase_ = 0.0;
  float fade_ = 1.0f;
  float fade_step_ = 0.001f;
  int wave_ = kSaw;
  int before_ = kSaw;
};

// Slow noise: a value pulled about by chance and drawn back to none, smoothed
// once more so that nothing in it is quick. Its spread is about 1.
class Wander {
 public:
  // `back` is the time in seconds it takes to find its way back.
  void init(uint32_t seed, float back, float ticks_a_second) {
    rng_.seed(seed);
    keep_ = std::exp(-1.0f / (back * ticks_a_second));
    kick_ = 1.35f * std::sqrt(1.0f - keep_ * keep_);
    ease_ = 1.0f - std::exp(-4.0f / (back * ticks_a_second));
    raw_ = 0.6f * rng_.gaussian();
    value_ = raw_;
  }

  float next() {
    raw_ = keep_ * raw_ + kick_ * rng_.gaussian();
    value_ += ease_ * (raw_ - value_);
    return value_;
  }
  float now() const { return value_; }

 private:
  kit::Rng rng_;
  float keep_ = 0.0f, kick_ = 0.0f, ease_ = 0.0f, raw_ = 0.0f, value_ = 0.0f;
};

}  // namespace three_waves
}  // namespace livemix
