#pragma once

#include "../../kit/kit.h"

namespace livemix {
namespace solo_cello {

using namespace kit;

// A row of resonances that are all struck by the same thing. Each is a mass on a
// spring; what is read is how fast it moves.
template <int N>
struct Modes {
  float a1[N] = {}, a2[N] = {}, a3[N] = {}, damp[N] = {};
  float s1[N] = {}, s2[N] = {};

  void set(int k, float hz, float q, float rate) {
    const float g = std::tan(kPi * min(hz, 0.45f * rate) / rate);
    damp[k] = 1.0f / q;
    a1[k] = 1.0f / (1.0f + g * (g + damp[k]));
    a2[k] = g * a1[k];
    a3[k] = g * a2[k];
  }
  void silence() {
    for (int k = 0; k < N; ++k) s1[k] = s2[k] = 0.0f;
  }
  // What is far under hearing is nothing: now and then is enough.
  void settle() {
    for (int k = 0; k < N; ++k) {
      if (s1[k] < 1.0e-15f && s1[k] > -1.0e-15f) s1[k] = 0.0f;
      if (s2[k] < 1.0e-15f && s2[k] > -1.0e-15f) s2[k] = 0.0f;
    }
  }
};

// The bridge, where all four strings stand on one body. It gives way a little to
// what pulls at it, and each string feels the others through that. The body's
// low resonances are part of it both ways: they are moved by the strings and
// they move them. Where one of them is as easy to move as the string itself,
// string and wood pass the note to and fro: that is the wolf.
class Bridge {
 public:
  static constexpr int kModes = 8;
  static constexpr int kWolf = 2;

  void init(float rate) {
    rate_ = rate;
    static constexpr float hz[kModes] = {97.0f, 138.0f, 174.0f, 219.0f, 292.0f, 368.0f, 455.0f, 570.0f};
    static constexpr float q[kModes] = {14.0f, 18.0f, 60.0f, 26.0f, 26.0f, 28.0f, 30.0f, 30.0f};
    static constexpr float ease[kModes] = {0.008f, 0.004f, 0.0f, 0.014f, 0.010f, 0.012f, 0.011f, 0.009f};
    for (int k = 0; k < kModes; ++k) {
      modes_.set(k, hz[k], q[k], rate);
      hz_[k] = hz[k];
      ease_[k] = ease[k];
    }
    modes_.silence();
    speed_ = 0.0f;
    set_wolf(0.0f);
  }

  // From a bridge that hardly gives at the body's main note to one that gives
  // as much as the string does.
  void set_wolf(float amount) {
    ease_[kWolf] = 0.002f + 0.19f * amount * amount;
    give_ = kStiff;
    for (int k = 0; k < kModes; ++k) give_ += ease_[k] * modes_.damp[k] * modes_.a2[k];
  }

  // The bridge's speed for this sample. `pull` is twice the arriving waves times
  // their strings' impedances and `load` the sum of the impedances. No sample is
  // waited: the two are solved together, so the bridge never gives back more
  // than it was given.
  float move(float pull, float load) {
    float waiting[kModes];
    for (int k = 0; k < kModes; ++k) {
      waiting[k] = ease_[k] * modes_.damp[k] * (modes_.a1[k] * modes_.s1[k] - modes_.a2[k] * modes_.s2[k]);
    }
    float sum = 0.0f;
    for (int k = 0; k < kModes; ++k) sum += waiting[k];
    speed_ = (sum + give_ * pull) / (1.0f + give_ * load);
    force_ = pull - load * speed_;
    for (int k = 0; k < kModes; ++k) {
      const float d = force_ - modes_.s2[k];
      const float v1 = modes_.a1[k] * modes_.s1[k] + modes_.a2[k] * d;
      const float v2 = modes_.s2[k] + modes_.a2[k] * modes_.s1[k] + modes_.a3[k] * d;
      modes_.s1[k] = 2.0f * v1 - modes_.s1[k];
      modes_.s2[k] = 2.0f * v2 - modes_.s2[k];
    }
    return speed_;
  }

  // How far the bridge turns the phase of a wave of `hz` that a string of
  // `impedance` sends it, in seconds of delay: a finger allows for it.
  float lag(float hz, float impedance) const {
    // Admittance of the resonances at hz.
    float re = kStiff, im = 0.0f;
    for (int k = 0; k < kModes; ++k) {
      const float x = (hz / hz_[k] - hz_[k] / hz) / modes_.damp[k];
      const float d = ease_[k] / (1.0f + x * x);
      re += d;
      im -= d * x;
    }
    // The wave comes back as (2 Z Y / (1 + Z Y) - 1) of itself.
    const float a = 1.0f + impedance * re, b = impedance * im;
    const float m = 1.0f / (a * a + b * b);
    const float back_re = 1.0f - 2.0f * ((impedance * re) * a + (impedance * im) * b) * m;
    const float back_im = -2.0f * ((impedance * im) * a - (impedance * re) * b) * m;
    return -std::atan2(back_im, back_re) / (kTwoPi * hz);
  }

  void settle() { modes_.settle(); }
  void silence() {
    modes_.silence();
    speed_ = 0.0f;
  }

 private:
  static constexpr float kStiff = 0.004f;
  Modes<kModes> modes_;
  float hz_[kModes] = {}, ease_[kModes] = {};
  float rate_ = 96000.0f, give_ = 0.0f, speed_ = 0.0f, force_ = 0.0f;
};

// The wood and the air inside it, as they are heard in front of the instrument.
// Low down a few broad resonances, each with a name among makers; above six
// hundred a crowd of narrow ones, unevenly spaced, some thirty cycles apart and
// some thirty wide, each with a strength, a swing and a side of its own. No two
// partials of a note meet the same slope there, so when the finger rolls one of
// them swells while its neighbour sinks, and that is what makes wood alive.
class Body {
 public:
  static constexpr int kModes = 160;
  static constexpr int kLow = 11;

  void init(float rate) {
    static constexpr float low[kLow] = {97.0f, 138.0f, 174.0f, 204.0f, 238.0f, 283.0f, 340.0f, 402.0f, 470.0f, 540.0f, 596.0f};
    Rng rng;
    rng.seed(0x0CE110u);
    float hz = low[kLow - 1];
    for (int k = 0; k < kModes; ++k) {
      float q, gain;
      if (k < kLow) {
        hz = low[k];
        q = 9.0f + 1.4f * static_cast<float>(k);
        gain = db_to_gain(shape(hz)) / q;
      } else {
        const float space = 9.0f + 0.0125f * hz;
        hz += space * (1.0f + 0.75f * rng.bipolar());
        q = 34.0f + 14.0f * rng.uniform() + 0.004f * hz;
        // As many as lie under one another make the level, not the one alone.
        const float crowd = hz / (q * space);
        gain = db_to_gain(shape(hz) + 3.0f * rng.bipolar()) / (q * std::sqrt(max(crowd, 0.3f)));
      }
      const bool there = hz < 0.42f * rate;
      // Low down a box this size throws everywhere alike; higher up each part of
      // the top throws its own way.
      const float wide = clamp((hz - 250.0f) / 1500.0f, 0.0f, 1.0f) * 0.65f;
      const float side = wide * rng.bipolar();
      // The low ones swing against their neighbours, so that they help between two
      // peaks and the valleys stay shallow. In the crowd it is as it falls.
      const float sign = k < kLow ? ((k & 1) ? -1.0f : 1.0f) : (rng.uniform() < 0.5f ? -1.0f : 1.0f);
      hz_[k] = there ? hz : 1000.0f;
      modes_.set(k, hz_[k], q, rate);
      left_[k] = there ? sign * gain * (1.0f + side) : 0.0f;
      right_[k] = there ? sign * gain * (1.0f - side) : 0.0f;
      moves_[k] = clamp((hz - 130.0f) / 480.0f, 0.1f, 1.0f);
    }
    for (int i = 0; i < kHeard; ++i) heard_[i] = measure(kLowest * std::exp2(static_cast<float>(i) / 12.0f));
    silence();
  }

  // How strongly the wood answers a bowed note of `hz`, all its partials
  // together: a player hears that and gives a dull note more bow.
  float answer(float hz) const {
    const float at = clamp(12.0f * std::log2(hz / kLowest), 0.0f, static_cast<float>(kHeard) - 1.01f);
    const int i = static_cast<int>(at);
    return heard_[i] + (heard_[i + 1] - heard_[i]) * (at - static_cast<float>(i));
  }

  // What is left after that, in dB: every semitone from the open C up, played
  // and measured on the finished instrument. A player has learnt it as well.
  static float learnt(float hz) {
    const float at = clamp(12.0f * std::log2(hz / 65.406f), 0.0f, static_cast<float>(kLearnt) - 1.01f);
    const int i = static_cast<int>(at);
    return kKnown[i] + (kKnown[i + 1] - kKnown[i]) * (at - static_cast<float>(i));
  }

  // Nobody plays without moving, and the wood throws each resonance another way:
  // every one of them comes and goes by itself, over some tenths of a second.
  // Called once a control step of `dt` seconds.
  void sway(float amount, float dt, Rng& rng) {
    // A step for one of them, now one in a few and now a neighbour far off.
    if ((++turn_ & 1) == 0) goes_[(turn_ * 37 >> 1) % kModes] = clamp(rng.gaussian(), -2.0f, 1.5f);
    const float k = min(1.0f, dt * 8.0f);
    for (int m = 0; m < kModes; ++m) {
      sway_[m] += (goes_[m] - sway_[m]) * k;
      const float g = 1.0f + amount * moves_[m] * sway_[m];
      now_left_[m] = left_[m] * g;
      now_right_[m] = right_[m] * g;
    }
  }

  void process(float x, float* left, float* right) {
    float l[4] = {}, r[4] = {};
    for (int k = 0; k < kModes; k += 4) {
      for (int j = 0; j < 4; ++j) {
        const float d = x - modes_.s2[k + j];
        const float v1 = modes_.a1[k + j] * modes_.s1[k + j] + modes_.a2[k + j] * d;
        const float v2 = modes_.s2[k + j] + modes_.a2[k + j] * modes_.s1[k + j] + modes_.a3[k + j] * d;
        modes_.s1[k + j] = 2.0f * v1 - modes_.s1[k + j];
        modes_.s2[k + j] = 2.0f * v2 - modes_.s2[k + j];
        l[j] += v1 * now_left_[k + j];
        r[j] += v1 * now_right_[k + j];
      }
    }
    *left = l[0] + l[1] + l[2] + l[3];
    *right = r[0] + r[1] + r[2] + r[3];
  }

  // For a picture: how strongly the resonances swing now, those from `from` up
  // to `to` together, as loud as they are heard.
  float swings(int from, int to) const {
    float sum = 0.0f;
    for (int k = from; k < to; ++k) {
      const float gain = left_[k] * left_[k] + right_[k] * right_[k];
      sum += 0.5f * gain * (modes_.s1[k] * modes_.s1[k] + modes_.s2[k] * modes_.s2[k]);
    }
    return std::sqrt(sum);
  }

  void settle() { modes_.settle(); }
  void silence() {
    modes_.silence();
    turn_ = 0;
    for (int k = 0; k < kModes; ++k) {
      goes_[k] = sway_[k] = 0.0f;
      now_left_[k] = left_[k];
      now_right_[k] = right_[k];
    }
  }

 private:
  static constexpr int kLearnt = 49;
  static constexpr float kKnown[kLearnt] = {
      -6.0f, -2.2f, -4.1f, -1.7f, -2.3f, -1.3f, -2.4f, -1.9f, -0.8f, -1.7f, -0.1f, -2.1f,
      -4.5f, -1.1f, -1.9f, -0.7f, -1.4f, 0.5f, -1.4f, -1.9f, 0.4f, -1.7f, 2.0f, 0.6f,
      -2.1f, -0.4f, -1.1f, 1.5f, 0.1f, 1.0f, 0.5f, 0.1f, 1.5f, -0.0f, 3.3f, 1.1f,
      -0.9f, 1.1f, 2.1f, 4.3f, 1.9f, 4.6f, 3.0f, 3.0f, 3.5f, -1.6f, 3.5f, 5.4f,
      2.3f};
  static constexpr int kHeard = 74;
  static constexpr float kLowest = 60.0f;

  // The outline of it all, in dB: a box too small for the lowest notes, a plain
  // up to two and a half thousand with the bridge's own hill at its end, and a
  // steep fall behind it.
  static float shape(float hz) {
    static constexpr int kPoints = 14;
    static constexpr float at[kPoints] = {60.0f, 97.0f, 138.0f, 204.0f, 300.0f, 450.0f, 600.0f, 800.0f, 1100.0f, 1500.0f, 2100.0f, 2700.0f, 3600.0f, 5200.0f};
    static constexpr float db[kPoints] = {-44.0f, -9.0f, -6.0f, 0.0f, 1.0f, 0.0f, -2.0f, -3.0f, -3.0f, -0.5f, 5.5f, 1.0f, -8.5f, -20.5f};
    if (hz <= at[0]) return db[0];
    for (int i = 1; i < kPoints; ++i) {
      if (hz < at[i]) return db[i - 1] + (db[i] - db[i - 1]) * std::log2(hz / at[i - 1]) / std::log2(at[i] / at[i - 1]);
    }
    return db[kPoints - 1];
  }

  float measure(float hz) const {
    float sum = 0.0f;
    for (int n = 1; n <= 24 && static_cast<float>(n) * hz < 4500.0f; ++n) {
      const float f = static_cast<float>(n) * hz;
      float re = 0.0f, im = 0.0f;
      for (int k = 0; k < kModes; ++k) {
        const float x = (f / hz_[k] - hz_[k] / f) / modes_.damp[k];
        const float d = 0.5f * (left_[k] + right_[k]) / (modes_.damp[k] * (1.0f + x * x));
        re += d;
        im -= d * x;
      }
      sum += (re * re + im * im) / (static_cast<float>(n) * std::sqrt(static_cast<float>(n)));
    }
    return std::sqrt(sum);
  }

  Modes<kModes> modes_;
  float left_[kModes] = {}, right_[kModes] = {}, now_left_[kModes] = {}, now_right_[kModes] = {};
  float hz_[kModes] = {}, moves_[kModes] = {}, goes_[kModes] = {}, sway_[kModes] = {};
  float heard_[kHeard] = {};
  int turn_ = 0;
};

// The room it is played in: wood on the floor, a few steps across.
class Room {
 public:
  static constexpr int kLines = 8;

  void init(float rate) {
    rate_ = rate;
    static constexpr float ms[kLines] = {11.3f, 14.9f, 18.1f, 22.7f, 26.3f, 31.1f, 35.9f, 41.7f};
    for (int k = 0; k < kLines; ++k) {
      lines_[k].clear();
      lengths_[k] = static_cast<int>(ms[k] * 0.001f * rate) | 1;
      dull_[k] = 0.0f;
    }
    early_.clear();
    static constexpr float left[kEarly] = {7.1f, 12.9f, 19.7f, 29.3f};
    static constexpr float right[kEarly] = {8.9f, 11.3f, 22.1f, 26.9f};
    for (int k = 0; k < kEarly; ++k) {
      early_left_[k] = static_cast<int>(left[k] * 0.001f * rate);
      early_right_[k] = static_cast<int>(right[k] * 0.001f * rate);
    }
    low_cut_.set_cutoff(140.0f, rate);
    low_cut_.reset();
    set_size(0.0f);
  }

  void set_size(float amount) {
    const float seconds = 0.3f + 1.1f * amount * std::sqrt(amount);
    for (int k = 0; k < kLines; ++k) keep_[k] = rt60_gain(static_cast<float>(lengths_[k]), seconds, rate_);
    dull_a_ = std::exp(-kTwoPi * (3000.0f - 600.0f * amount) / rate_);
  }

  void process(float left, float right, float* out_left, float* out_right) {
    const float x = low_cut_.process(0.5f * (left + right));
    early_.write(x);
    float el = 0.0f, er = 0.0f;
    static constexpr float g[kEarly] = {0.42f, 0.34f, 0.27f, 0.2f};
    for (int k = 0; k < kEarly; ++k) {
      el += g[k] * early_.read(early_left_[k]);
      er += g[k] * early_.read(early_right_[k]);
    }
    float v[kLines];
    for (int k = 0; k < kLines; ++k) v[k] = lines_[k].read(lengths_[k]) * keep_[k];
    for (int k = 0; k < kLines; ++k) v[k] = dull_[k] = flush_denormal(v[k] + (dull_[k] - v[k]) * dull_a_);
    const float tl = v[0] - v[2] + v[4] - v[6], tr = v[1] - v[3] + v[5] - v[7];
    householder<kLines>(v);
    const float in = 0.35f * x + 0.25f * (el + er);
    for (int k = 0; k < kLines; ++k) lines_[k].write(flush_denormal(v[k] + (k & 1 ? -in : in)));
    *out_left = el + 0.8f * tl;
    *out_right = er + 0.8f * tr;
  }

  void silence() {
    for (int k = 0; k < kLines; ++k) {
      lines_[k].clear();
      dull_[k] = 0.0f;
    }
    early_.clear();
    low_cut_.reset();
  }

 private:
  static constexpr int kEarly = 4;
  DelayLine<8192> lines_[kLines];
  DelayLine<8192> early_;
  int lengths_[kLines] = {}, early_left_[kEarly] = {}, early_right_[kEarly] = {};
  float keep_[kLines] = {}, dull_[kLines] = {}, dull_a_ = 0.5f, rate_ = 48000.0f;
  DcBlocker low_cut_;
};

}  // namespace solo_cello
}  // namespace livemix
