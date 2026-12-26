#pragma once

#include "instrument.h"

namespace livemix {
namespace bowed {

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
  static constexpr int kModes = Instrument::kCoupled;

  void init(const Instrument& is, float rate) {
    is_ = &is;
    rate_ = rate;
    for (int k = 0; k < kModes; ++k) {
      modes_.set(k, is.coupled_hz[k], is.coupled_q[k], rate);
      hz_[k] = is.coupled_hz[k];
      ease_[k] = is.coupled_ease[k];
    }
    modes_.silence();
    speed_ = 0.0f;
    set_wolf(0.0f);
  }

  // The same under a smaller box.
  void set_box(float smaller) {
    for (int k = 0; k < kModes; ++k) {
      hz_[k] = is_->coupled_hz[k] * smaller;
      modes_.set(k, hz_[k], is_->coupled_q[k], rate_);
    }
    sum_up();
  }

  // From a bridge that hardly gives at the body's main note to one that gives
  // as much as the string does.
  void set_wolf(float amount) {
    ease_[is_->wolf] = is_->wolf_tame + is_->wolf_wild * amount * amount;
    sum_up();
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
    float re = is_->stiff, im = 0.0f;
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
  // How far the bridge goes at once for what pulls at it, all the resonances together.
  void sum_up() {
    give_ = is_->stiff;
    for (int k = 0; k < kModes; ++k) give_ += ease_[k] * modes_.damp[k] * modes_.a2[k];
  }

  const Instrument* is_ = nullptr;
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

  void init(const Instrument& is, float rate) {
    is_ = &is;
    for (int w = 0; w < is.woods; ++w) grow(is, w, rate);
    wood_ = -1;
    choose(0);
    dim_ = 1.0f;
    dims_ = 0.0f;
    silence();
  }

  // Another box under the same strings. What swings in it goes on swinging.
  void choose(int wood) {
    wood = clamp_int(wood, 0, is_->woods - 1);
    if (wood == wood_) return;
    wood_ = wanted_ = wood;
    const Kind& of = kinds_[wood];
    for (int k = 0; k < kModes; ++k) {
      modes_.a1[k] = of.a1[k];
      modes_.a2[k] = of.a2[k];
      modes_.a3[k] = of.a3[k];
      left_[k] = of.left[k];
      right_[k] = of.right[k];
      moves_[k] = of.moves[k];
    }
  }
  float smaller() const { return is_->wood[wood_].smaller; }

  // The same while it sounds, over some hundredths of a second.
  void turn_to(int wood) { wanted_ = clamp_int(wood, 0, is_->woods - 1); }
  // A change that was under way when all fell still is over.
  bool arrive() {
    const bool other = wanted_ != wood_;
    choose(wanted_);
    dim_ = 1.0f;
    dims_ = 0.0f;
    return other;
  }
  // Called once a control step; true when the other box has come.
  bool turns(float rate) {
    const float step = 1.0f / (0.015f * rate);
    dims_ = wanted_ != wood_ ? -step : (dim_ < 1.0f ? step : 0.0f);
    if (dim_ > 0.0f || wanted_ == wood_) return false;
    choose(wanted_);
    dims_ = step;
    return true;
  }

  // How strongly the wood answers a bowed note of `hz`, all its partials
  // together: a player hears that and gives a dull note more bow.
  float answer(float hz) const {
    const float at = clamp(12.0f * std::log2(hz / is_->heard_from), 0.0f, static_cast<float>(kHeard) - 1.01f);
    const int i = static_cast<int>(at);
    const float* heard = kinds_[wood_].heard;
    return heard[i] + (heard[i + 1] - heard[i]) * (at - static_cast<float>(i));
  }

  // What is left after that, in dB: every semitone from the lowest string up, played
  // and measured on the finished instrument. A player has learnt it as well.
  float learnt(float hz) const {
    const float at = clamp(12.0f * std::log2(hz / is_->learnt_hz), 0.0f, static_cast<float>(is_->learnt_count) - 1.01f);
    const int i = static_cast<int>(at);
    const float* known = is_->wood[wood_].learnt;
    return known[i] + (known[i + 1] - known[i]) * (at - static_cast<float>(i));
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
    *left = (l[0] + l[1] + l[2] + l[3]) * dim_;
    *right = (r[0] + r[1] + r[2] + r[3]) * dim_;
    dim_ = clamp(dim_ + dims_, 0.0f, 1.0f);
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
    stand_still();
  }
  // The player stands as at the beginning, whatever still swings in the wood.
  void stand_still() {
    turn_ = 0;
    for (int k = 0; k < kModes; ++k) {
      goes_[k] = sway_[k] = 0.0f;
      now_left_[k] = left_[k];
      now_right_[k] = right_[k];
    }
  }

 private:
  const Instrument* is_ = nullptr;
  static constexpr int kHeard = 74;

  // One box, as it is made: everything of it that does not move.
  struct Kind {
    float a1[kModes] = {}, a2[kModes] = {}, a3[kModes] = {}, damp[kModes] = {}, hz[kModes] = {};
    float left[kModes] = {}, right[kModes] = {}, moves[kModes] = {}, heard[kHeard] = {};
  };

  void grow(const Instrument& is, int w, float rate) {
    const Instrument::Wood& wood = is.wood[w];
    Kind& of = kinds_[w];
    Rng rng;
    rng.seed(wood.grown);
    float hz = is.low_hz[is.lows - 1] * wood.smaller;
    for (int k = 0; k < kModes; ++k) {
      float q, gain;
      if (k < is.lows) {
        hz = is.low_hz[k] * wood.smaller;
        q = is.low_q + is.low_q_more * static_cast<float>(k);
        gain = db_to_gain(shape(wood, hz)) / q;
      } else {
        const float space = is.space + is.space_more * hz;
        hz += space * (1.0f + 0.75f * rng.bipolar());
        q = is.crowd_q + is.crowd_q_loose * rng.uniform() + is.crowd_q_more * hz;
        // As many as lie under one another make the level, not the one alone.
        const float crowd = hz / (q * space);
        gain = db_to_gain(shape(wood, hz) + is.crowd_uneven * rng.bipolar()) / (q * std::sqrt(max(crowd, 0.3f)));
      }
      const bool there = hz < 0.42f * rate;
      // Low down a box this size throws everywhere alike; higher up each part of
      // the top throws its own way.
      const float wide = clamp((hz - is.beams_from) / is.beams_over, 0.0f, 1.0f) * 0.65f;
      const float side = wide * rng.bipolar();
      // The low ones swing against their neighbours, so that they help between two
      // peaks and the valleys stay shallow. In the crowd it is as it falls.
      const float sign = k < is.lows ? ((k & 1) ? -1.0f : 1.0f) : (rng.uniform() < 0.5f ? -1.0f : 1.0f);
      of.hz[k] = there ? hz : 1000.0f;
      modes_.set(k, of.hz[k], q, rate);
      of.a1[k] = modes_.a1[k];
      of.a2[k] = modes_.a2[k];
      of.a3[k] = modes_.a3[k];
      of.damp[k] = modes_.damp[k];
      of.left[k] = there ? sign * gain * (1.0f + side) : 0.0f;
      of.right[k] = there ? sign * gain * (1.0f - side) : 0.0f;
      of.moves[k] = clamp((hz - is.sways_from) / is.sways_over, is.sways_least, 1.0f);
    }
    for (int i = 0; i < kHeard; ++i) of.heard[i] = measure(of, is.heard_from * std::exp2(static_cast<float>(i) / 12.0f));
  }

  // The outline of it all, in dB.
  float shape(const Instrument::Wood& wood, float hz) const {
    const float* at = is_->outline_hz;
    const float* db = is_->outline_db;
    const float low = 1.0f / (1.0f + (hz / is_->tilts_low) * (hz / is_->tilts_low));
    const float high = 1.0f - 1.0f / (1.0f + (hz / is_->tilts_high) * (hz / is_->tilts_high));
    const float tilt = wood.low * low + wood.high * high + wood.middle * (1.0f - low - high);
    if (hz <= at[0]) return db[0] + tilt;
    for (int i = 1; i < Instrument::kOutline; ++i) {
      if (hz < at[i]) return db[i - 1] + (db[i] - db[i - 1]) * std::log2(hz / at[i - 1]) / std::log2(at[i] / at[i - 1]) + tilt;
    }
    return db[Instrument::kOutline - 1] + tilt;
  }

  float measure(const Kind& of, float hz) const {
    float sum = 0.0f;
    for (int n = 1; n <= 24 && static_cast<float>(n) * hz < is_->heard_to; ++n) {
      const float f = static_cast<float>(n) * hz;
      float re = 0.0f, im = 0.0f;
      for (int k = 0; k < kModes; ++k) {
        const float x = (f / of.hz[k] - of.hz[k] / f) / of.damp[k];
        const float d = 0.5f * (of.left[k] + of.right[k]) / (of.damp[k] * (1.0f + x * x));
        re += d;
        im -= d * x;
      }
      sum += (re * re + im * im) / (static_cast<float>(n) * std::sqrt(static_cast<float>(n)));
    }
    return std::sqrt(sum);
  }

  Kind kinds_[Instrument::kMostWoods];
  int wood_ = -1, wanted_ = 0;
  float dim_ = 1.0f, dims_ = 0.0f;  // while one box gives way to another
  Modes<kModes> modes_;
  float left_[kModes] = {}, right_[kModes] = {}, now_left_[kModes] = {}, now_right_[kModes] = {};
  float moves_[kModes] = {}, goes_[kModes] = {}, sway_[kModes] = {};
  int turn_ = 0;
};

// The room it is played in: wood on the floor, a few steps across.
class Room {
 public:
  static constexpr int kLines = 8;

  void init(const Instrument& is, float rate) {
    rate_ = rate;
    edge_hz_ = is.room_edge;
    static constexpr float ms[kLines] = {11.3f, 14.9f, 18.1f, 22.7f, 26.3f, 31.1f, 35.9f, 41.7f};
    for (int k = 0; k < kLines; ++k) {
      lines_[k].clear();
      lengths_[k] = static_cast<int>(ms[k] * is.room * 0.001f * rate) | 1;
      dull_[k] = 0.0f;
    }
    early_.clear();
    static constexpr float left[kEarly] = {7.1f, 12.9f, 19.7f, 29.3f};
    static constexpr float right[kEarly] = {8.9f, 11.3f, 22.1f, 26.9f};
    for (int k = 0; k < kEarly; ++k) {
      early_left_[k] = static_cast<int>(left[k] * is.room * 0.001f * rate);
      early_right_[k] = static_cast<int>(right[k] * is.room * 0.001f * rate);
    }
    low_cut_.set_cutoff(is.room_low, rate);
    low_cut_.reset();
    set_size(0.0f);
  }

  void set_size(float amount) {
    const float seconds = 0.3f + 1.1f * amount * std::sqrt(amount);
    for (int k = 0; k < kLines; ++k) keep_[k] = rt60_gain(static_cast<float>(lengths_[k]), seconds, rate_);
    dull_a_ = std::exp(-kTwoPi * (edge_hz_ - 600.0f * amount) / rate_);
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
  // The longest way round is 47 ms in the largest room, and at 192 kHz that is 8967 samples.
  DelayLine<16384> lines_[kLines];
  DelayLine<8192> early_;
  int lengths_[kLines] = {}, early_left_[kEarly] = {}, early_right_[kEarly] = {};
  float keep_[kLines] = {}, dull_[kLines] = {}, dull_a_ = 0.5f, rate_ = 48000.0f, edge_hz_ = 3000.0f;
  DcBlocker low_cut_;
};

}  // namespace bowed
}  // namespace livemix
