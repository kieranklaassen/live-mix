#pragma once

// What every material of Fingertip is built from: the message a finger sends
// to what it touches, a piece of string or air that carries a wave, dry
// friction solved exactly, and a row of ringing modes.

#include "../../kit/kit.h"

// The rows of modes are vectors whether or not the build asks for them.
#if defined(__clang__) && defined(__wasm__) && !defined(__wasm_simd128__)
#pragma clang attribute push(__attribute__((target("simd128"))), apply_to = function)
#endif

namespace livemix {
namespace fingertip {

constexpr int kChunk = 64;           // samples between two looks at the hand
constexpr float kPerChunk = 1.0f / kChunk;
constexpr float kSixtyDb = 6.907755279f;

// What a finger does to the material over the next chunk.
struct Touch {
  float hz = 220.0f;     // where it stands, with what the ear has corrected
  float press = 0.5f;    // how hard: the colour of the touch, 0 to 1
  float loud = 0.5f;     // how loud a touch of that weight is, 0 to 1
  float reach = 1.0f;    // how far into its touch the finger is, 0 to 1
  float level = 0.5f;    // the two together: what moves the material now
  float front = 0.5f;    // from the back edge of the surface to the front
  float tip = 0.5f;      // from the flesh of the finger to its nail
  float air = 0.3f;      // breath, rosin, grain
  float ring = 1.0f;     // seconds the material rings once it is left alone
  float strike = 0.0f;   // over none on the chunk in which a finger lands
  float share = 1.0f;    // of the weight of a hand that lands with several fingers
  bool down = true;      // the finger is on the surface
  bool first = false;    // nothing sounded in this voice before
};

// A value that reaches its next place in a straight line over a chunk.
struct Line {
  float value = 0.0f;
  float step = 0.0f;
  void aim(float to, bool first) {
    if (first) value = to;
    step = (to - value) * kPerChunk;
  }
  float next() {
    value += step;
    return value;
  }
};

// A length of string or air. `read` before `write`: what comes out went in
// exactly `delay` samples ago, from 2 on, with a cubic between samples.
struct Wave {
  static constexpr int kSize = 8192;
  static constexpr int kMask = kSize - 1;
  float line[kSize] = {};
  int at = 0;

  void clear() {
    for (float& x : line) x = 0.0f;
    at = 0;
  }
  float read(float delay) const {
    const int whole = static_cast<int>(delay);
    const float t = delay - static_cast<float>(whole);
    const int i = at - whole;
    return kit::hermite(line[(i + 1) & kMask], line[i & kMask], line[(i - 1) & kMask], line[(i - 2) & kMask], t);
  }
  // The same place read twice, for a line that runs faster than its length changes.
  struct Tap {
    int whole;
    float a, b, c, d;
  };
  static Tap tap(float delay) {
    const int whole = static_cast<int>(delay);
    const float t = delay - static_cast<float>(whole), t2 = t * t, t3 = t2 * t;
    return {whole, 0.5f * (2.0f * t2 - t - t3), 1.0f - 2.5f * t2 + 1.5f * t3, 0.5f * (t + 4.0f * t2 - 3.0f * t3), 0.5f * (t3 - t2)};
  }
  float read(const Tap& p) const {
    const int i = at - p.whole;
    return p.a * line[(i + 1) & kMask] + p.b * line[i & kMask] + p.c * line[(i - 1) & kMask] + p.d * line[(i - 2) & kMask];
  }
  void write(float x) {
    line[at & kMask] = flush_denormal(x);
    at = (at + 1) & kMask;
  }
};
constexpr float kLongest = Wave::kSize - 8.0f;

// How late a one-pole low-pass of pole `a` is at `w` radians a sample.
inline float pole_delay(float a, float w) {
  return std::atan2(a * std::sin(w), 1.0f - a * std::cos(w)) / w;
}
inline float pole_of(float hz, float sr) { return std::exp(-kit::kTwoPi * kit::min(hz, 0.45f * sr) / sr); }
// How much of a sine at `w` such a low-pass lets through.
inline float pole_gain(float a, float w) {
  return (1.0f - a) / std::sqrt(kit::max(1.0f - 2.0f * a * std::cos(w) + a * a, 1.0e-12f));
}

// Dry friction between something that is drawn and something that rings. The
// force holds up to kStatic; once it slips it falls towards kSliding, and a
// slipping contact goes on slipping under a force that would have held it.
// That memory is what makes a bowed string sound flat when it is pressed.
struct Friction {
  static constexpr float kStatic = 0.8f;
  static constexpr float kSliding = 0.3f;
  bool slipping = false;

  // `apart`: how much faster the drawn thing goes than the ringing one would
  // by itself. `push`: the pressing force over twice the impedance. `edge`:
  // the speed over which the hold is lost. `grip`: how much more than that it
  // takes to break the hold. Gives what the ringing one gains.
  float solve(float apart, float push, float edge, float grip = 1.0f) {
    const float speed = std::fabs(apart);
    const float most = push * kStatic;
    if (!slipping) {
      if (speed <= most * grip) return apart;
      slipping = true;
    }
    const float b = edge - speed + push * kSliding;
    const float c = edge * (most - speed);
    const float square = b * b - 4.0f * c;
    const float slip = square > 0.0f ? 0.5f * (std::sqrt(square) - b) : 0.0f;
    if (!(slip > 0.0f)) {
      slipping = false;
      return apart;
    }
    return apart < 0.0f ? slip - speed : speed - slip;
  }
};

typedef float F4 __attribute__((vector_size(16)));
typedef float F4Alias __attribute__((vector_size(16), may_alias));
inline F4 load(const float* p) { return *reinterpret_cast<const F4Alias*>(p); }
inline void store(float* p, F4 v) { *reinterpret_cast<F4Alias*>(p) = v; }
inline float total(F4 v) { return (v[0] + v[1]) + (v[2] + v[3]); }

// Modes that ring by themselves: each a number turned and shrunk every sample.
template <int N>
struct Modes {
  static_assert(N % 4 == 0, "whole vectors");
  alignas(16) float turn_re[N] = {};
  alignas(16) float turn_im[N] = {};
  alignas(16) float re[N] = {};
  alignas(16) float im[N] = {};

  void clear() {
    for (int k = 0; k < N; ++k) re[k] = im[k] = 0.0f;
  }
  // Gives the shrink a sample.
  float set(int k, float hz, float seconds, float sr) {
    const float nepers = kSixtyDb / (kit::max(seconds, 0.002f) * sr);
    const float length = 1.0f / (1.0f + nepers + 0.5f * nepers * nepers);
    const float x = kit::min(kit::kPi * hz / sr, 1.4f);
    const float x2 = x * x;
    const float t = x * (945.0f - x2 * (105.0f - x2)) / (945.0f - x2 * (420.0f - 15.0f * x2));
    const float over = length / (1.0f + t * t);
    turn_re[k] = (1.0f - t * t) * over;
    turn_im[k] = 2.0f * t * over;
    return length;
  }
  // What has died away is made nothing. Gives the size of what is left.
  float settle() {
    float power = 0.0f;
    for (int k = 0; k < N; ++k) {
      const float size = re[k] * re[k] + im[k] * im[k];
      if (size < 1.0e-16f) re[k] = im[k] = 0.0f;
      else power += size;
    }
    return std::sqrt(power);
  }
};

}  // namespace fingertip
}  // namespace livemix

#if defined(__clang__) && defined(__wasm__) && !defined(__wasm_simd128__)
#pragma clang attribute pop
#endif
