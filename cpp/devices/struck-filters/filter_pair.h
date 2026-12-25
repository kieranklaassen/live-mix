#pragma once

// Eight drums side by side, each two filters that are struck together: the
// work of one sample at twice the rate, the same for every drum, written so
// that four drums are worked out at a time.
//
//   pulse ─┬► filter 1 ─ tap ─┬─► + ─► a stage that bends ─► left, right
//   noise ─┤     ▲│           │
//          │     ││ Shake     │
//          │     │▼           │
//          └► filter 2 ─ tap ─┘
//
// A filter here is two integrators in a loop, solved with the trapezoidal
// rule. What each holds is a charge, and the two charges squared and added
// are what the filter has to ring with. Written out, one step changes that
// sum by exactly -4·damping·band², whatever the tuning is and however it
// moves. So one filter may shake the other's tuning as hard and as fast as it
// likes: it moves the pitch and can never pump the ring up. Only a finger
// that presses feeds a filter, and that is held by its own measure of the
// charge.
//
// The damping is not one number. Beside the loss that sets the ring there is
// one that grows with the swing: a pair of diodes across the loop, open at
// the level of one stroke and firmly shut at three. Strokes piled on a ring
// that has not died settle there, and a hard one loses its first bloom
// sooner, with odd harmonics in it, than the ring that follows.

#include "../../kit/kit.h"

namespace livemix {
namespace struck_filters_bank {

constexpr int kDrums = 8;

// What moves smoothly between two ticks of the control clock, for each drum.
enum Glide : int {
  kG1 = 0,   // tan(w/2) of filter 1, at twice the rate
  kG2,       // of filter 2
  kLoss1,    // its damping times its g: the same at any tuning for one ring
  kLoss2,
  kShake12,  // how far filter 1 moves the tuning of filter 2, in parts of it
  kShake21,
  kSide2L,   // filter 2 beside filter 1, left and right
  kSide2R,
  kDrive,    // into the stage behind, less what it has given way
  kLean,     // how far that stage leans to one side
  kRest,     // what it gives at rest for that, taken off again
  kFat,      // what is made up behind it
  kOutL,     // out of it
  kOutR,
  kNoise1,   // the breath into filter 1
  kNoise2,
  kBare,     // the breath that passes the filters by
  kTick,     // how much of the stroke's own click does
  kFeed,     // what a pressing finger gives back, in the unit of the losses
  kHold,     // how much of the ring's own loss it makes good, 0..1
  kGlides
};

struct alignas(16) Bank {
  // The diodes: their part in proportion to the ring's own loss, so that a
  // long ring and a short one keep their length, and the part that shuts.
  static constexpr float kDiode = 0.8f;
  static constexpr float kShut = 0.012f;
  // One over the square of how far one filter may take the other's tuning.
  // It comes to that along a curve: a hard stop there would be heard.
  static constexpr float kShakeStop = 1.0f / (0.93f * 0.93f);

  // One over the square of where the listener over the pitch rounds off.
  static constexpr float kRound = 1.0f / (0.55f * 0.55f);

  float glide[kGlides][kDrums];
  float step[kGlides][kDrums];
  // Charges of the filters, and their last low and band outputs.
  float c1a[kDrums], c1b[kDrums], c2a[kDrums], c2b[kDrums];
  float low1[kDrums], band1[kDrums], low2[kDrums], band2[kDrums];
  // The stroke: where it is in its pulse, how fast it goes, its shape, its
  // height into each filter and past them.
  float phase[kDrums], pace[kDrums], sharp[kDrums];
  float push1[kDrums], push2[kDrums], click[kDrums];
  // A pulse cut off by the next one is let down instead of dropped.
  float left_over[kDrums];
  float pulse[kDrums];
  float coupled[kDrums];  // what the capacitor on the click's way holds
  // For the high tap: damping over g, held between ticks.
  float q1[kDrums], q2[kDrums];
  // One over the square of the swing a finger's feed aims at.
  float aim[kDrums];
  uint32_t dice[kDrums];
  float air[kDrums], dull[kDrums];
  // What of a drum goes into the stage: the lows, left and right, and what
  // comes back out of it, once more with the top taken off.
  float deep_left[kDrums], deep_right[kDrums], bent_left[kDrums], bent_right[kDrums];
  // The same for every drum, new each output sample.
  float tap_low = 1.0f, tap_band = 0.0f, tap_high = 0.0f;
  float tap_low_step = 0.0f, tap_band_step = 0.0f, tap_high_step = 0.0f;
  float air_coeff = 0.5f, dull_coeff = 0.1f, couple_coeff = 0.06f, deep_coeff = 0.08f, bent_coeff = 0.2f, let_down = 0.9f;

  void clear(int d) {
    for (int g = 0; g < kGlides; ++g) glide[g][d] = step[g][d] = 0.0f;
    c1a[d] = c1b[d] = c2a[d] = c2b[d] = 0.0f;
    low1[d] = band1[d] = low2[d] = band2[d] = 0.0f;
    phase[d] = 1.0f;
    pace[d] = 0.0f;
    sharp[d] = 0.0f;
    push1[d] = push2[d] = click[d] = 0.0f;
    left_over[d] = pulse[d] = coupled[d] = 0.0f;
    q1[d] = q2[d] = 0.0f;
    aim[d] = 1.0f;
    dice[d] = 0x9E3779B9u + static_cast<uint32_t>(d);
    air[d] = dull[d] = 0.0f;
    deep_left[d] = deep_right[d] = bent_left[d] = bent_right[d] = 0.0f;
  }

  float swing1(int d) const { return std::sqrt(c1a[d] * c1a[d] + c1b[d] * c1b[d]); }
  float swing2(int d) const { return std::sqrt(c2a[d] * c2a[d] + c2b[d] * c2b[d]); }

  // Once an output sample, before its two steps.
  void move() {
    tap_low += tap_low_step;
    tap_band += tap_band_step;
    tap_high += tap_high_step;
    for (int g = 0; g < kGlides; ++g) {
      for (int d = 0; d < kDrums; ++d) glide[g][d] += step[g][d];
    }
  }

  // One step at twice the rate: what all drums give, left and right.
  void run(float* left, float* right) {
    float p[kDrums], tick[kDrums], breath[kDrums];
    for (int d = 0; d < kDrums; ++d) {
      // The pulse: a bell, and leaning forward the harder the stroke. Both
      // shapes rise from nothing with no corner and reach 1.
      const float at = phase[d] < 1.0f ? phase[d] : 1.0f;
      const float to_go = 1.0f - at;
      const float bell = 16.0f * at * at * to_go * to_go;
      const float snap = 9.4814815f * at * to_go * to_go * to_go;
      left_over[d] *= let_down;
      p[d] = bell + (snap - bell) * sharp[d] + left_over[d];
      pulse[d] = p[d];
      coupled[d] += couple_coeff * (p[d] - coupled[d]);
      tick[d] = p[d] - coupled[d];
      phase[d] = at + pace[d];
    }
    for (int d = 0; d < kDrums; ++d) {
      uint32_t s = dice[d];
      s ^= s << 13;
      s ^= s >> 17;
      s ^= s << 5;
      dice[d] = s;
      const float white = static_cast<float>(static_cast<int32_t>(s)) * (1.0f / 2147483648.0f);
      air[d] += air_coeff * (white - air[d]);
      breath[d] = air[d];
      dull[d] += dull_coeff * (air[d] - dull[d]);
    }
    float mix_left[kDrums], mix_right[kDrums], bare[kDrums];
    for (int d = 0; d < kDrums; ++d) {
      const float x1 = push1[d] * p[d] + glide[kNoise1][d] * breath[d];
      const float x2 = push2[d] * p[d] + glide[kNoise2][d] * breath[d];
      float shake1 = glide[kShake21][d] * low2[d];
      float shake2 = glide[kShake12][d] * low1[d];
      shake1 /= std::sqrt(1.0f + shake1 * shake1 * kShakeStop);
      shake2 /= std::sqrt(1.0f + shake2 * shake2 * kShakeStop);
      const float g1 = glide[kG1][d] * (1.0f + shake1);
      const float g2 = glide[kG2][d] * (1.0f + shake2);
      // Losses, with the diodes'.
      const float sq1 = band1[d] * band1[d];
      const float sq2 = band2[d] * band2[d];
      const float own1 = glide[kLoss1][d] * (1.0f + kDiode * sq1) + glide[kG1][d] * kShut * sq1 * sq1;
      const float own2 = glide[kLoss2][d] * (1.0f + kDiode * sq2) + glide[kG2][d] * kShut * sq2 * sq2;
      // A finger that presses makes good what is lost, up to the swing it aims at.
      float lack1 = 1.0f - (sq1 + low1[d] * low1[d]) * aim[d];
      float lack2 = 1.0f - (sq2 + low2[d] * low2[d]) * aim[d];
      lack1 = lack1 > 0.0f ? lack1 : 0.0f;
      lack2 = lack2 > 0.0f ? lack2 : 0.0f;
      const float hold1 = glide[kHold][d] * (lack1 < 0.05f ? lack1 * 20.0f : 1.0f);
      const float hold2 = glide[kHold][d] * (lack2 < 0.05f ? lack2 * 20.0f : 1.0f);
      const float loss1 = own1 * (1.0f - hold1) - glide[kFeed][d] * lack1;
      const float loss2 = own2 * (1.0f - hold2) - glide[kFeed][d] * lack2;
      const float v1 = (c1a[d] + g1 * (x1 - c1b[d])) / (1.0f + loss1 + g1 * g1);
      const float w1 = c1b[d] + g1 * v1;
      const float v2 = (c2a[d] + g2 * (x2 - c2b[d])) / (1.0f + loss2 + g2 * g2);
      const float w2 = c2b[d] + g2 * v2;
      c1a[d] = 2.0f * v1 - c1a[d];
      c1b[d] = 2.0f * w1 - c1b[d];
      c2a[d] = 2.0f * v2 - c2a[d];
      c2b[d] = 2.0f * w2 - c2b[d];
      band1[d] = v1;
      low1[d] = w1;
      band2[d] = v2;
      low2[d] = w2;
      // Over its pitch a filter hands on the stroke itself, many times as high
      // as the ring it leaves: the listener there rounds it off.
      const float over1 = x1 - q1[d] * v1 - w1;
      const float over2 = x2 - q2[d] * v2 - w2;
      const float y1 = tap_low * w1 + tap_band * v1 + tap_high * over1 / std::sqrt(1.0f + kRound * over1 * over1);
      const float y2 = tap_low * w2 + tap_band * v2 + tap_high * over2 / std::sqrt(1.0f + kRound * over2 * over2);
      bare[d] = glide[kTick][d] * click[d] * tick[d] + glide[kBare][d] * dull[d];
      mix_left[d] = y1 + glide[kSide2L][d] * y2;
      mix_right[d] = y1 + glide[kSide2R][d] * y2;
    }
    // The stage behind. Only the lows go in: what is over them, the click and
    // the bare breath pass beside it. The curve is one over a root, with no
    // corner in it or in any of its slopes, and what it adds has its top
    // taken off once more.
    float out_left[kDrums], out_right[kDrums];
    for (int d = 0; d < kDrums; ++d) {
      deep_left[d] += deep_coeff * (mix_left[d] - deep_left[d]);
      deep_right[d] += deep_coeff * (mix_right[d] - deep_right[d]);
      const float a = glide[kDrive][d] * deep_left[d] + glide[kLean][d];
      const float b = glide[kDrive][d] * deep_right[d] + glide[kLean][d];
      const float bent_a = glide[kFat][d] * (a / std::sqrt(1.0f + a * a) - glide[kRest][d]) - deep_left[d];
      const float bent_b = glide[kFat][d] * (b / std::sqrt(1.0f + b * b) - glide[kRest][d]) - deep_right[d];
      bent_left[d] += bent_coeff * (bent_a - bent_left[d]);
      bent_right[d] += bent_coeff * (bent_b - bent_right[d]);
      out_left[d] = glide[kOutL][d] * (mix_left[d] + bare[d] + bent_left[d]);
      out_right[d] = glide[kOutR][d] * (mix_right[d] + bare[d] + bent_right[d]);
    }
    float l = 0.0f, r = 0.0f;
    for (int d = 0; d < kDrums; ++d) l += out_left[d];
    for (int d = 0; d < kDrums; ++d) r += out_right[d];
    *left = l;
    *right = r;
  }
};

}  // namespace struck_filters_bank
}  // namespace livemix
