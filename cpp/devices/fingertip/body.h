#pragma once

// What the material is mounted on. All fingers on one material press the same
// body: thirty-two resonances at places of their own, which stay where they
// are while the notes move over them. So each note has its own colour, and a
// shaken finger flickers in level and tone as its harmonics pass over them.

#include "parts.h"

namespace livemix {
namespace fingertip {

class Body {
 public:
  static constexpr int kModes = 32;
  enum Kind : int { kWood = 0, kBox, kChest, kFrame, kShell };

  void begin(int kind) {
    kind_ = kind;
    kit::Rng rng;
    rng.seed(0x51DEu + 977u * static_cast<uint32_t>(kind));
    for (int i = 0; i < 6; ++i) rng.next_u32();
    for (int k = 0; k < kModes; ++k) {
      jitter_[k] = 0.32f * rng.bipolar();
      weight_[k] = 0.6f + 0.8f * rng.uniform();
      side_[k] = ((k >> 1) & 1 ? 1.0f : -1.0f) * (0.35f + 0.65f * rng.uniform());
    }
    clear();
  }
  void clear() {
    modes_.clear();
    awake_ = false;
  }
  bool awake() const { return awake_; }
  void wake() { awake_ = true; }

  // `size` from a small body to a large one, `ring` its answer.
  void aim(float size, float ring, float width, float sr) {
    const Spec& s = kSpecs[kind_];
    const float scale = std::exp2(0.95f - 1.9f * size);
    const float seconds = s.seconds * std::exp2(-1.6f + 4.2f * ring);
    // A body that rings longer is louder at its resonances; most of that is
    // taken back.
    const float loud = s.wet * std::pow(ring_ref(ring), 0.45f) * (0.35f + 1.3f * ring);
    const float top = 0.42f * sr;
    for (int k = 0; k < kModes; ++k) {
      const float x = (static_cast<float>(k) + 0.5f + jitter_[k]) * (1.0f / kModes);
      float hz = s.low * std::pow(s.high / s.low, x);
      float weight = weight_[k];
      if (k < 6) {
        hz = s.first[k];
        weight = s.first_weight[k];
      }
      hz *= scale;
      const float life = seconds / (0.55f + hz * (1.0f / 900.0f));
      const float length = modes_.set(k, kit::min(hz, top), life, sr);
      const float heard = hz < top ? 1.0f / (1.0f + std::pow(hz / (s.centre * std::sqrt(scale)), 2.0f)) : 0.0f;
      in_[k] = (1.0f - length) * 2.0f;
      at_[k] = kit::kTwoPi * kit::min(hz, top) / sr;
      narrow_[k] = 1.0f / (1.0f - length);
      const float pan = width * side_[k];
      left_[k] = loud * weight * heard * std::sqrt(0.5f * (1.0f - pan)) * 1.4f;
      right_[k] = loud * weight * heard * std::sqrt(0.5f * (1.0f + pan)) * 1.4f;
      mid_[k] = 0.5f * (left_[k] + right_[k]);
    }
    sr_ = sr;
    float sum = 0.0f;
    for (int i = 0; i < 12; ++i) sum += answer(70.0f * std::exp2(0.42f * static_cast<float>(i)), 1.0f);
    usual_ = sum * (1.0f / 12.0f);
  }

  // Who knows an instrument leans a little less on the notes it is loud on and
  // more on the ones it swallows. What to give a note of `hz` for that, heard
  // from `near`: the finger itself over its body.
  float evened(float hz, float near) const {
    const float loud = (answer(hz, near) + 0.35f * answer(2.0f * hz, near) + 0.2f * answer(3.0f * hz, near)) * (1.0f / 1.55f);
    return kit::clamp(std::pow(usual_ / kit::max(loud, 1.0e-6f), 0.42f), 0.4f, 2.2f);
  }

  void render(const float* in, int n, float* left, float* right) {
    for (int i = 0; i < n; ++i) {
      const F4 x = {in[i], in[i], in[i], in[i]};
      F4 l = {0.0f, 0.0f, 0.0f, 0.0f}, r = l;
      for (int k = 0; k < kModes; k += 4) {
        const F4 c = load(modes_.turn_re + k), s = load(modes_.turn_im + k);
        const F4 re = load(modes_.re + k), im = load(modes_.im + k);
        const F4 next = re * c - im * s + x * load(in_ + k);
        store(modes_.im + k, re * s + im * c);
        store(modes_.re + k, next);
        // Each resonance answers in step with what drives it, so they colour
        // the sound beside them and never take a note away.
        l += next * load(left_ + k);
        r += next * load(right_ + k);
      }
      left[i] += total(l);
      right[i] += total(r);
    }
  }
  // Once a chunk: false when it has rung out.
  void settle(bool fed) { awake_ = modes_.settle() > 0.0f || fed; }

  float direct() const { return kSpecs[kind_].direct; }

 private:
  // The power of a steady tone after the body, with the sound beside it.
  float answer(float hz, float near) const {
    const float w = kit::kTwoPi * kit::min(hz, 0.4f * sr_) / sr_;
    const F4 one = {1.0f, 1.0f, 1.0f, 1.0f}, tone = {w, w, w, w};
    F4 re = {0.0f, 0.0f, 0.0f, 0.0f}, im = re;
    for (int k = 0; k < kModes; k += 4) {
      const F4 x = (tone - load(at_ + k)) * load(narrow_ + k);
      const F4 part = load(mid_ + k) / (one + x * x);
      re += part;
      im += part * x;
    }
    const float a = total(re) + 0.707f * direct() * near, b = total(im);
    return a * a + b * b;
  }
  static float ring_ref(float ring) { return std::exp2(-1.0f + 2.2f * ring); }
  struct Spec {
    float low, high, centre, seconds, wet, direct;
    float first[6], first_weight[6];
  };
  static constexpr Spec kSpecs[5] = {
      // A wooden pipe and what holds it.
      {190.0f, 6200.0f, 1900.0f, 0.045f, 0.55f, 0.72f, {150, 243, 355, 520, 690, 905}, {0.7f, 0.9f, 1.0f, 0.9f, 1.0f, 0.9f}},
      // A wooden box: its air, its plates, and the bridge that carries the high notes.
      {150.0f, 5200.0f, 1450.0f, 0.070f, 1.0f, 0.50f, {97, 176, 222, 291, 368, 447}, {0.75f, 0.8f, 0.85f, 0.8f, 0.9f, 1.0f}},
      // Chest, nose and skull.
      {260.0f, 5200.0f, 1500.0f, 0.030f, 0.45f, 0.85f, {128, 212, 330, 610, 980, 1420}, {0.8f, 0.8f, 0.7f, 0.8f, 0.7f, 0.6f}},
      // The frame glass and steel stand in.
      {220.0f, 8200.0f, 2600.0f, 0.110f, 0.75f, 0.80f, {164, 277, 402, 588, 811, 1090}, {0.8f, 0.8f, 0.9f, 1.0f, 1.0f, 1.0f}},
      // A shell under a skin.
      {110.0f, 4600.0f, 1300.0f, 0.060f, 0.75f, 0.78f, {82, 131, 187, 262, 377, 540}, {1.1f, 1.1f, 1.0f, 0.9f, 0.9f, 0.8f}},
  };

  Modes<kModes> modes_;
  alignas(16) float in_[kModes] = {};
  alignas(16) float left_[kModes] = {};
  alignas(16) float right_[kModes] = {};
  alignas(16) float at_[kModes] = {};
  alignas(16) float narrow_[kModes] = {};
  alignas(16) float mid_[kModes] = {};
  float sr_ = 48000.0f, usual_ = 1.0f;
  float jitter_[kModes] = {}, weight_[kModes] = {}, side_[kModes] = {};
  int kind_ = 0;
  bool awake_ = false;
};

}  // namespace fingertip
}  // namespace livemix
