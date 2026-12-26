#pragma once

// A surface that rings where the finger is: glass or steel that is rubbed,
// wood, skin or a plate that is struck and then pressed. It is a row of modes,
// all of them held by the one contact, and dry friction or a blow at that
// contact is all that moves them.
//
// - Glass. Back: a bowl rubbed at its rim, whose modes stand as the squares
//   of their number. Front: a steel blade, whose modes lie closer. A wet finger
//   is a poor grip: the friction feeds the lowest mode, which grows until it
//   moves as fast as the finger, and nothing louder can come of it.
// - Skin. Back: a wooden bar, middle: a skin over a kettle, front: a metal
//   plate. A blow lasts as long as two soft bodies stay together: shorter the
//   harder it is and the harder the fingertip. What it lasts longer than a
//   mode takes to swing, that mode does not hear. Then the finger stays and
//   rubs, and lets go.

#include "parts.h"

namespace livemix {
namespace fingertip {

class Surface {
 public:
  static constexpr int kModes = 16;

  void begin(uint32_t seed) {
    modes_.clear();
    for (int k = 0; k < kModes; ++k) out_[k] = 0.0f;
    noise_.seed(seed);
    grain_low_ = grain_high_ = low_ = 0.0f;
    blow_at_ = blow_long_ = 0;
  }

  void aim(const Touch& t, bool struck, float sr) {
    const float keep = kit::clamp(std::pow(t.hz * (1.0f / 220.0f), -0.35f), 0.35f, 1.8f);  // small things ring shorter
    // Past some seconds a surface under a hand rings no longer, whatever it is.
    const float ring = t.ring / (1.0f + 0.6f * t.ring);
    const float own = ring * (struck ? kit::lerp(1.6f, 4.2f, t.front) : 5.6f - 3.6f * t.front);
    // The finger damps what it lies on; left alone it rings on.
    const float seconds = keep * (t.down ? kit::max(struck ? 0.55f * own : 1.9f * ring, struck ? 0.3f : 0.6f) : own);
    const float top = kit::min(12000.0f, 0.43f * sr);
    const float slow = 48000.0f / sr;
    const float fall = struck ? kit::lerp(1.1f, 0.35f, t.front) : t.down ? 1.5f : 0.45f;
    const float hold = struck ? 0.0030f : 0.0042f;  // how much one touch moves the modes
    const float reach = kit::lerp(1.6f, 0.35f, t.tip) * (1.3f - 0.6f * t.front);  // a broad tip lies over the short modes
    // Pressed, a surface bends where it is held, and the short modes speak.
    // A nail hears more of them than flesh does.
    const float over = std::exp2((struck ? 1.8f : 2.6f) * (t.press - 0.55f) + (struck ? 0.0f : 0.5f * (1.0f - t.front) + 2.6f * (t.tip - 0.3f)) + (struck ? 5.0f * t.front - 3.2f - 0.8f * t.front * t.front * t.front * t.front : 5.6f * t.front - 3.6f - 1.6f * t.front * t.front * t.front * t.front));
    for (int k = 0; k < kModes; ++k) {
      const float n = static_cast<float>(k);
      const float ratio = ratio_of(struck, k, t.front);
      const float hz = t.hz * ratio;
      const float heard = kit::clamp((top - hz) * (1.0f / 3000.0f), 0.0f, 1.0f);
      modes_.set(k, kit::min(hz, top), seconds / (1.0f + fall * (ratio - 1.0f)), sr);
      const float grip = heard * std::exp(-0.12f * reach * (ratio - 1.0f)) * (k == 0 ? 1.0f : struck ? 0.72f : 0.55f - 0.35f * t.front);
      // What rubs lies still on the short modes and hardly takes them along; a
      // blow reaches them all. The lowest has to win, or the note is another.
      const float rubs = struck && k > 0 ? grip * (1.0f - 0.65f * t.front) : grip;
      const float moves = hold * slow * std::sqrt(kit::min(t.hz * (1.0f / 110.0f), 4.0f));
      hold_[k] = rubs;
      push_[k] = moves * rubs;
      hit_[k] = moves * grip;
      const float loud = heard * (struck ? 1.0f / (1.0f + 0.25f * n) : (k == 0 ? 1.0f : 0.9f + 0.22f * t.front * n)) * (k == 0 ? 1.0f : over);
      out_step_[k] = (loud - out_[k]) * kPerChunk;
      if (t.first) {
        out_[k] = loud;
        out_step_[k] = 0.0f;
      }
    }
    // Wood hardly sings under a finger; a skin does, and a plate.
    const float held = 0.08f + 0.92f * t.front * std::sqrt(t.front);
    const float speed = (struck ? 0.95f * kit::min(1.5f * t.press + 0.2f, 1.0f) * held : 1.0f) * t.level;
    // Let go, the finger lifts and does not brake what it has set going.
    const float lifted = t.down ? 1.0f : t.reach;
    const float drawn = t.down ? speed : speed / kit::max(t.reach, 0.05f);
    speed_.aim(drawn, t.first);
    // A finger that comes back to a surface that has fallen still grips it
    // more firmly until it sings again.
    woken_ = t.first ? 1.0f : woken_ + (t.level - woken_) * kit::min(static_cast<float>(kChunk) / (0.16f * sr), 1.0f);
    const float bite = t.down ? 1.0f + (struck ? 4.0f : 2.0f) * kit::clamp(1.0f - 1.3f * woken_ / kit::max(t.level, 1.0e-4f), 0.0f, 1.0f) : 1.0f;
    press_.aim(bite * drawn * lifted * lifted * (1.05f + 2.3f * t.press) * (struck ? 1.0f : 1.0f - 0.55f * t.front * t.front), t.first);
    edge_ = 1.0e-5f + speed * kit::lerp(0.5f, 0.14f, t.tip * (0.4f + 0.6f * t.press));
    const float wide = std::sqrt(sr / 48000.0f);
    // No fingertip is quite even, and that is what wakes a surface that lies still.
    grain_ = (t.air * (0.15f + 0.85f * t.air) * (struck ? 1.2f : 0.8f) + kUneven) * wide;
    // Thin steel sends out its short waves far better than a bowl does.
    flash_.aim(5.0f * t.front * t.front, t.first);
    even_.aim(struck ? 1.5f / (1.0f + (5.5f + 3.0f * t.front * t.front) * t.front * t.front) : 1.1f / (1.0f + 1.6f * t.front * t.front * t.front * t.front), t.first);
    thin_ = 1.0f - pole_of(1100.0f + t.hz, sr);
    grain_pole_ = pole_of(700.0f + 2600.0f * t.tip, sr);
    // The skin of the finger is heard as it moves, over whatever it moves on.
    brush_.aim(kBrush * t.air * t.air * t.air * t.air * t.level * wide, t.first);
    rub_ = (struck ? 0.10f : 0.16f) * (0.35f + 1.1f * t.press) * (0.2f + 4.5f * t.front * t.front);
    float moved = 0.0f;
    for (int k = 0; k < kModes; ++k) moved += hold_[k] * push_[k];
    yield_ = 1.0f / kit::max(moved, 1.0e-5f);
    if (t.strike > 0.0f) land(t, struck, sr);
  }

  void render(int n, float* out, float* feed) {
    for (int i = 0; i < n; ++i) {
      F4 there = {0.0f, 0.0f, 0.0f, 0.0f};
      for (int k = 0; k < kModes; k += 4) {
        const F4 c = load(modes_.turn_re + k), s = load(modes_.turn_im + k);
        const F4 re = load(modes_.re + k), im = load(modes_.im + k);
        const F4 next = re * c - im * s;
        store(modes_.im + k, re * s + im * c);
        store(modes_.re + k, next);
        there += next * load(hold_ + k);
      }
      const float white = noise_.bipolar();
      grain_low_ = white + (grain_low_ - white) * grain_pole_;
      const float speed = speed_.next();
      const float press = kit::max(press_.next() * (1.0f + grain_ * grain_low_), 0.0f);
      // The contact pulls as hard as dry friction does at this speed, and never
      // harder than it takes to carry the surface along with it.
      const float apart = speed - total(there);
      const float fast = std::fabs(apart);
      const float drag = press * (Friction::kSliding + (Friction::kStatic - Friction::kSliding) * edge_ / (edge_ + fast));
      const float force = std::copysign(kit::min(drag, fast * yield_), apart);
      float blow = 0.0f;
      if (blow_at_ < blow_long_) {
        blow = blow_size_ * (0.5f - 0.5f * kit::SineTable::cos_lookup(static_cast<float>(blow_at_) * blow_step_));
        ++blow_at_;
      }
      const F4 given = {force, force, force, force}, struck = {blow, blow, blow, blow};
      F4 heard = {0.0f, 0.0f, 0.0f, 0.0f};
      for (int k = 0; k < kModes; k += 4) {
        const F4 re = load(modes_.re + k) + given * load(push_ + k) + struck * load(hit_ + k);
        store(modes_.re + k, re);
        const F4 gain = load(out_ + k) + load(out_step_ + k);
        store(out_ + k, gain);
        heard += re * gain;
      }
      grain_high_ = flush_denormal(force + (grain_high_ - force) * 0.998f);
      const float contact = (force - grain_high_) * rub_ + blow * thud_;
      const float rung = total(heard);
      low_ = flush_denormal(low_ + (rung - low_) * thin_);
      const float x = rung + flash_.next() * (rung - low_);
      const float even = even_.next();
      out[i] = even * (x + 0.6f * contact) + brush_.next() * (white - grain_low_);
      feed[i] = even * (0.5f * x + 3.0f * contact);
    }
  }

  float settle() { return modes_.settle(); }

 private:
  // Where the modes stand, over the lowest.
  static float ratio_of(bool struck, int k, float front) {
    static const float kBowl[kModes] = {1.0f, 2.02f, 3.01f, 4.6f, 6.4f, 8.5f, 10.9f, 13.5f, 16.4f, 19.6f, 23.0f, 26.7f, 30.7f, 35.0f, 39.6f, 44.5f};
    static const float kBlade[kModes] = {1.0f, 1.5f, 2.0f, 2.99f, 3.75f, 4.52f, 5.3f, 6.1f, 6.95f, 7.8f, 8.7f, 9.65f, 10.6f, 11.6f, 12.7f, 13.8f};
    static const float kBar[kModes] = {1.0f, 3.98f, 9.6f, 10.5f, 16.5f, 18.0f, 24.0f, 26.0f, 30.0f, 33.0f, 37.0f, 41.0f, 45.0f, 50.0f, 55.0f, 60.0f};
    static const float kSkin[kModes] = {1.0f, 1.504f, 1.99f, 2.44f, 2.61f, 2.89f, 3.2f, 3.48f, 3.76f, 4.03f, 4.4f, 4.75f, 5.1f, 5.6f, 6.1f, 6.7f};
    static const float kPlate[kModes] = {1.0f, 2.0f, 2.99f, 3.51f, 4.02f, 5.4f, 6.03f, 6.8f, 8.1f, 8.93f, 10.2f, 11.6f, 12.9f, 14.7f, 16.6f, 18.8f};
    if (!struck) return kBowl[k] * std::pow(kBlade[k] / kBowl[k], front);
    if (front < 0.5f) return kBar[k] * std::pow(kSkin[k] / kBar[k], 2.0f * front);
    return kSkin[k] * std::pow(kPlate[k] / kSkin[k], 2.0f * front - 1.0f);
  }

  void land(const Touch& t, bool struck, float sr) {
    // Two soft bodies stay together for a time that falls a little with the
    // speed they meet at, and more with how small the thing is that is struck.
    // `swings`: how often the lowest mode turns while they touch.
    const float swings = 1.35f * std::exp2(-4.4f * t.tip) * (struck ? 1.0f : 1.6f) *
                         std::pow(kit::max(t.strike, 0.02f), -0.45f) * std::pow(t.hz * (1.0f / 220.0f), 0.3f);
    blow_long_ = kit::clamp_int(static_cast<int>(swings / t.hz * sr), 6, 1 << 15);
    blow_step_ = 1.0f / static_cast<float>(blow_long_);
    blow_at_ = 0;
    // A rounded blow gives a mode the less the longer it lasts beside the
    // mode's own swing. The lowest gets the speed of the blow all the same.
    const float took = kit::max(taken(static_cast<float>(blow_long_) / sr * t.hz), 0.08f);
    const float size = (struck ? 0.5f * std::pow(t.hz * (1.0f / 220.0f), -0.14f) : 0.1f) * loudness_of(t.strike) * t.share;
    blow_size_ = 2.0f * size / (push_[0] * static_cast<float>(blow_long_) * took);
    // The knock itself, before anything rings.
    thud_ = struck ? 0.05f * size / kit::max(blow_size_, 1.0e-9f) : 0.0f;
  }
  // What a mode that turns `x` times during a raised cosine takes of it.
  static float taken(float x) {
    if (std::fabs(x - 1.0f) < 0.02f) return 0.5f;
    if (x < 0.02f) return 1.0f;
    const float angle = kit::kPi * x;
    return std::fabs(std::sin(angle) / (angle * (1.0f - x * x)));
  }
  static float loudness_of(float strike) { return 0.1f + 0.9f * std::pow(strike, 1.35f); }

  Modes<kModes> modes_;
  alignas(16) float hold_[kModes] = {};
  alignas(16) float push_[kModes] = {};
  alignas(16) float hit_[kModes] = {};
  alignas(16) float out_[kModes] = {};
  alignas(16) float out_step_[kModes] = {};
  kit::Rng noise_;
  static constexpr float kBrush = 0.22f, kUneven = 0.006f;
  Line speed_, press_, flash_, even_, brush_;
  float edge_ = 0.1f, grain_ = 0.0f, grain_pole_ = 0.0f, grain_low_ = 0.0f, grain_high_ = 0.0f, rub_ = 0.0f, thud_ = 0.0f, yield_ = 1.0f;
  float low_ = 0.0f, thin_ = 0.1f;
  float woken_ = 0.0f;
  int blow_at_ = 0, blow_long_ = 0;
  float blow_step_ = 0.0f, blow_size_ = 0.0f;
};

}  // namespace fingertip
}  // namespace livemix
