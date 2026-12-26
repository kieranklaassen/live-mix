#pragma once

// A stopped pipe that is blown. At the back of the surface a jet of air
// crosses its mouth, as over the neck of a bottle: the jet is drawn in and out
// by the pipe and can give no more than there is of it, so the tone is round
// and most of what is heard beside it is air. At the front a reed sits on the
// mouth: a valve that the breath presses shut, with a mass of its own, letting
// through what a slit lets through (the flow goes with the square root of the
// pressure). Pressed hard it beats against its seat, and that is where its
// edge comes from. Between the two both feed the one pipe.

#include "parts.h"

namespace livemix {
namespace fingertip {

class Pipe {
 public:
  void begin(uint32_t seed) {
    air_.clear();
    low_ = flare_ = apart_low_ = noise_low_ = dc_x_ = dc_y_ = 0.0f;
    noise_.seed(seed);
  }

  void aim(const Touch& t, float sr) {
    const float w = kit::kTwoPi * t.hz / sr;
    const float period = sr / t.hz;
    const float x = kit::clamp((t.front - 0.3f) * (1.0f / 0.55f), 0.0f, 1.0f);
    const float reed = x * x * (3.0f - 2.0f * x);
    // A wide neck swallows all but the lowest; a narrow bore keeps them.
    const float open = t.hz * std::exp2(-1.05f + 1.95f * t.front + 2.9f * t.press) + 5200.0f * t.front * t.front * std::exp2(1.6f * (t.tip - 0.4f) + 2.2f * (t.press - 0.55f));
    const float pole = pole_of(open, sr);
    // A pipe with hard walls loses less at every turn.
    const float rings = kit::clamp(std::log2(kit::max(t.ring, 0.01f) * 16.7f) * (1.0f / 7.6f), 0.0f, 1.0f);
    const float loss = 1.0f - kit::lerp(0.1f, 0.04f, t.front) * std::exp2(0.8f * (0.82f - rings));
    const float reed_pole = pole_of(1900.0f + 5200.0f * t.tip + 0.5f * t.hz, sr);
    const float late = pole_delay(pole, w) + 0.85f * reed * reed * reed * pole_delay(reed_pole, w);
    delay_.aim(kit::clamp(0.5f * period - late, 2.0f, kLongest), t.first);
    pole_ = pole;
    loss_ = loss / kit::max(pole_gain(pole, w), 0.55f);
    loss_ = kit::min(loss_, 1.25f);
    reed_pole_ = reed_pole;
    reed_.aim(reed, t.first);
    // The jet: as much of it as there is breath, and it bends more sharply the
    // harder it is blown.
    jet_.aim(0.3f * t.reach, t.first);
    // The slightest breath that is heard at all is one that wakes the tone.
    const float needs = 1.12f / (loss_ * pole_gain(pole, w)) - 1.0f;
    bend_ = kit::max(0.3f + 0.25f * std::exp2(3.6f * t.press), needs) / kit::max(0.3f * t.reach, 1.0e-3f);
    // The reed: breath over what shuts it, and how much the slit lets through.
    blow_.aim((0.41f + 0.42f * t.press) * kit::min(t.reach * 3.0f, 1.0f), t.first);
    slit_ = 0.34f + 0.3f * t.press + 0.12f * t.tip;
    // A reed gives a smaller wave than a jet does.
    level_.aim(t.loud * (1.0f + 3.6f * reed), t.first);
    reach_.aim(t.reach, t.first);
    grain_ = t.air * (0.3f + 0.7f * t.air) * std::sqrt(sr / 48000.0f) * kit::lerp(0.5f, 0.12f, reed) + kEddies * std::sqrt(sr / 48000.0f);
    hiss_ = kit::lerp(0.85f, 0.1f, reed) * t.air * t.air * std::sqrt(sr / 48000.0f);
    noise_pole_ = pole_of(kit::clamp(2.2f * t.hz + 900.0f + 2500.0f * t.tip, 300.0f, 9000.0f), sr);
    flared_ = 1.0f - pole_of(2000.0f + t.hz, sr);
    dc_ = 1.0f - kit::kTwoPi * 0.25f * t.hz / sr;
  }

  void render(int n, float* out, float* feed) {
    for (int i = 0; i < n; ++i) {
      const float end = air_.read(delay_.next());
      low_ = flush_denormal(end + (low_ - end) * pole_);
      const float in = -low_ * loss_;
      const float white = noise_.bipolar();
      noise_low_ = white + (noise_low_ - white) * noise_pole_;
      const float loud = level_.next(), reach = reach_.next(), jet = jet_.next(), reed = reed_.next();
      // Air over the mouth.
      const float blown = in + jet * kit::fast_tanh(bend_ * in);
      // Air through the slit: opening by the reed's own slow answer.
      const float c = blow_.next() - 2.0f * in;
      const float slit = slit_ * kit::max(1.0f - kit::max(apart_low_, -0.3f), 0.0f);
      const float root = 0.5f * (std::sqrt(slit * slit + 4.0f * std::fabs(c)) - slit);
      const float flow = c < 0.0f ? -slit * root : slit * root;
      const float apart = c - flow;
      apart_low_ = flush_denormal(apart + (apart_low_ - apart) * reed_pole_);
      const float valve = in + flow;
      const float turbulence = noise_low_ * grain_ * (0.45f * reach * (3.4f - 2.4f * reach) + 0.4f * std::fabs(flow) * reed);
      const float away = kit::clamp(kit::lerp(blown, valve, reed) + turbulence, -4.0f, 4.0f);
      air_.write(away);
      // Out of the mouth comes the pressure there, out of the bell what does
      // not turn back.
      const float mouth = away + in;
      const float bell = (end - low_) * 1.5f + 0.5f * end;
      // A bell lets the short waves out and turns the long ones back.
      const float sharp = 2.6f * mouth + 2.4f * bell;
      flare_ += (sharp - flare_) * flared_;
      const float heard = (kit::lerp(1.25f * mouth, 0.8f * sharp + 5.5f * (sharp - flare_), reed) + hiss_ * noise_low_ * reach * (3.0f - 2.0f * reach)) * loud;
      dc_y_ = flush_denormal(heard - dc_x_ + dc_ * dc_y_);
      dc_x_ = heard;
      out[i] = dc_y_;
      feed[i] = dc_y_;
    }
  }

 private:
  // No breath is without eddies, and it is they that wake the pipe.
  static constexpr float kEddies = 0.004f;
  Wave air_;
  kit::Rng noise_;
  Line delay_, jet_, blow_, reed_, level_, reach_;
  float pole_ = 0.0f, loss_ = 0.9f, bend_ = 1.0f, slit_ = 0.3f, reed_pole_ = 0.0f, grain_ = 0.0f, hiss_ = 0.0f, noise_pole_ = 0.0f;
  float flare_ = 0.0f, flared_ = 0.1f, low_ = 0.0f, apart_low_ = 0.0f, noise_low_ = 0.0f, dc_ = 0.99f, dc_x_ = 0.0f, dc_y_ = 0.0f;
};

}  // namespace fingertip
}  // namespace livemix
