#pragma once

// A throat. Folds that open and shut a slit send puffs of air into a tube of
// five resonances, and the place of the finger is the place of the tongue:
// at the back of the mouth it says oo, in the middle ah, at the front ee.
//
// - Light touch: the folds hardly meet. The puff is long and round, and air
//   leaks through all of it. Hard touch: they shut quickly and stay shut, and
//   the quick shutting is where the high harmonics come from.
// - Air is let through as far as the slit is open, so the breath comes in
//   puffs with the voice and not beside it.
// - A singer opens the mouth so that the first resonance is never under the
//   note, or a high note would have nothing to sound in.

#include "parts.h"

namespace livemix {
namespace fingertip {

class Throat {
 public:
  static constexpr int kFormants = 5;

  void begin(float turn, uint32_t seed) {
    turn_ = turn - std::floor(turn);
    for (int k = 0; k < kFormants; ++k) y1_[k] = y2_[k] = 0.0f;
    fold_low_ = noise_low_ = above_ = higher_ = 0.0f;
    uneven_ = 1.0f;
    noise_.seed(seed);
  }

  // `size` is the length of the tube: above one a longer, deeper one.
  void aim(const Touch& t, float size, float sr) {
    step_.aim(kit::min(t.hz / sr, 0.24f), t.first);
    open_.aim(kit::clamp(0.86f - 0.36f * t.press, 0.4f, 0.9f), t.first);
    level_.aim(t.level, t.first);
    // A voice at the back of the mouth is a covered one.
    const float hard = t.press * (0.6f + 0.8f * t.tip) * (0.45f + 0.55f * kit::min(2.4f * t.front, 1.0f));
    fold_pole_ = pole_of((120.0f + 0.7f * t.hz) * (1.0f + 1.6f * hard) + 9000.0f * hard * hard, sr);
    const float wide = std::sqrt(sr * (1.0f / 48000.0f));
    // Lips drawn back let out what rounded ones keep in.
    above_much_.aim(0.8f * std::exp2(4.0f * t.front + 2.0f * (t.press - 0.55f) + 3.0f * (t.tip - 0.3f)), t.first);
    lips_.aim(6.0f * t.front * std::sqrt(t.front), t.first);
    teeth_ = 0.02f * std::exp2(8.0f * t.front) + 1.2f * t.air * t.air;
    leak_ = t.air * (0.25f + 0.75f * t.air) * (1.25f - 0.75f * t.press) * wide * 1.1f;
    noise_pole_ = pole_of(3500.0f, sr);
    // The mouth, from the back to the front.
    static const float kFirst[6] = {290.0f, 420.0f, 640.0f, 700.0f, 480.0f, 300.0f};
    static const float kSecond[6] = {640.0f, 780.0f, 1040.0f, 1350.0f, 1800.0f, 2250.0f};
    static const float kThird[6] = {2450.0f, 2500.0f, 2600.0f, 2550.0f, 2650.0f, 3050.0f};
    const float at = kit::clamp(t.front, 0.0f, 1.0f) * 4.9999f;
    const int i = static_cast<int>(at);
    const float f = at - static_cast<float>(i);
    const float shorter = 1.0f / size;
    // Who sings out draws the upper resonances together, and there it carries.
    const float gather = kit::clamp(1.4f * t.press - 0.2f, 0.0f, 1.0f);
    float hz[kFormants] = {
        kit::lerp(kFirst[i], kFirst[i + 1], f) * shorter, kit::lerp(kSecond[i], kSecond[i + 1], f) * shorter,
        kit::lerp(kThird[i], kThird[i + 1], f) * shorter, kit::lerp(3500.0f, 3050.0f, gather) * shorter, kit::lerp(4400.0f, 3600.0f, gather) * shorter};
    hz[0] = kit::max(hz[0], 1.12f * t.hz);
    for (int k = 1; k < kFormants; ++k) hz[k] = kit::max(hz[k], hz[k - 1] * 1.12f + 120.0f);
    static const float kWide[kFormants] = {62.0f, 78.0f, 120.0f, 190.0f, 260.0f};
    // A tube that rings is a tube with hard walls.
    const float soft = kit::clamp(1.25f / std::sqrt(0.35f + 1.4f * kit::min(t.ring, 4.0f)), 0.42f, 1.9f);
    for (int k = 0; k < kFormants; ++k) {
      const float band = (kWide[k] + 0.035f * hz[k] + 0.06f * t.hz) * soft;
      const float r = std::exp(-kit::kPi * band / sr);
      const float at_hz = kit::min(hz[k], 0.42f * sr) / sr;
      const float c1 = 2.0f * r * kit::SineTable::cos_lookup(at_hz), c2 = -r * r;
      c1_[k].aim(c1, t.first);
      c2_[k].aim(c2, t.first);
    }
    // What the tube gives this note is taken back in the main, or the
    // loudness would jump about the keys and the vowels.
    const float cut = (120.0f + 0.7f * t.hz) * (1.0f + 1.6f * hard) + 9000.0f * hard * hard;
    float power = 0.0f;
    for (int n = 1; n <= 6; ++n) {
      const float f = static_cast<float>(n) * t.hz;
      float gain = 1.0f / (static_cast<float>(n * n) * (1.0f + f * f / (cut * cut)));
      for (int k = 0; k < 3; ++k) {
        const float x = f / hz[k], bent = 1.0f - x * x;
        const float band = (kWide[k] + 0.035f * hz[k] + 0.06f * t.hz) * soft / hz[k];
        gain /= bent * bent + x * x * band * band;
      }
      power += gain;
    }
    out_.aim(1.7f * std::pow(power, -0.42f), t.first);
  }

  void render(int n, float* out, float* feed) {
    for (int i = 0; i < n; ++i) {
      const float step = step_.next(), open = open_.next(), level = level_.next();
      turn_ += step;
      if (turn_ >= 1.0f) {
        turn_ -= 1.0f;
        // No two puffs are quite as strong.
        uneven_ = 1.0f + 0.03f * noise_.bipolar();
      }
      // The flow grows and is cut off: u = x^2 (1 - x), heard as its slope.
      float slope = 0.0f, slit = 0.0f;
      if (turn_ < open) {
        const float x = turn_ / open;
        slope = x * (2.0f - 3.0f * x);
        slit = 6.75f * x * x * (1.0f - x);
      }
      slope += shut(turn_ - open, step);
      slope *= uneven_;
      fold_low_ = flush_denormal(slope + (fold_low_ - slope) * fold_pole_);
      const float white = noise_.bipolar();
      noise_low_ = white + (noise_low_ - white) * noise_pole_;
      const float breath = (white - noise_low_ * 0.5f) * leak_ * (0.22f + slit);
      float x = (fold_low_ + breath) * level;
      for (int k = 0; k < kFormants; ++k) {
        const float c1 = c1_[k].next(), c2 = c2_[k].next();
        const float y = flush_denormal((1.0f - c1 - c2) * x + c1 * y1_[k] + c2 * y2_[k]);
        y2_[k] = y1_[k];
        y1_[k] = y;
        x = y;
      }
      // The resonances above the fifth, which a real tube has, are one gentle
      // lift of what the five let fall.
      const float bright = x + above_much_.next() * (x - above_);
      above_ = x;
      const float wide_open = bright + lips_.next() * (bright - higher_);
      higher_ = bright;
      // Some of the breath is made at the teeth, in front of all resonance.
      out[i] = (wide_open + teeth_ * (white - noise_low_) * leak_ * (0.3f + slit) * level) * out_.next();
      feed[i] = out[i];
    }
  }

 private:
  // The jump back to nothing as the folds shut, of height one, rounded to
  // the band: `t` turns after it (or before, when under none).
  static float shut(float t, float step) {
    if (t >= 0.0f && t < step) {
      const float x = t / step;
      return 0.5f * (x + x - x * x - 1.0f);
    }
    if (t < 0.0f && t > -step) {
      const float x = t / step;
      return 0.5f * (x * x + x + x + 1.0f);
    }
    return 0.0f;
  }

  kit::Rng noise_;
  Line above_much_, lips_, step_, open_, level_, out_, c1_[kFormants], c2_[kFormants];
  float y1_[kFormants] = {}, y2_[kFormants] = {};
  float turn_ = 0.0f, above_ = 0.0f, higher_ = 0.0f, teeth_ = 0.05f, fold_pole_ = 0.5f, fold_low_ = 0.0f, leak_ = 0.0f, noise_pole_ = 0.5f, noise_low_ = 0.0f, uneven_ = 1.0f;
};

}  // namespace fingertip
}  // namespace livemix
