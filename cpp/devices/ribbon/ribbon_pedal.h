#pragma once

// The pedal, the speaker and the strings behind it of Ribbon.
//
// The pedal writes what it hears into a line and reads it back at another
// speed. Reading faster than it writes, it runs out of past; reading slower, it
// falls behind; so every few hundredths of a second it has to jump, and it
// fades from the old place to the new. Before it jumps it looks for the place
// where the wave is most like the one it leaves, and how well it hits that is
// the grain: with none the join is all but unheard, with much of it the pedal
// jumps beside the wave and flutters. It misses to both sides alike and makes
// each miss good at the next jump, so the interval stays true.
//
// Two readers jump at different moments, one for each ear.

#include "../../kit/kit.h"

namespace livemix {
namespace ribbon {

class ShiftPedal {
 public:
  void reset(float sample_rate) {
    sample_rate_ = sample_rate;
    line_.clear();
    for (kit::Svf& pole : dark_in_) pole.reset();
    base_ = kDelaySeconds * sample_rate;
    window_ = kWindowSeconds * sample_rate;
    for (int side = 0; side < 2; ++side) {
      readers_[side] = Reader();
      readers_[side].at = base_ + window_ * (side == 0 ? 0.25f : 0.7f);
      dark_out_[side].reset();
      dark_out_[side].set_cutoff(7500.0f, sample_rate);
    }
    rng_.seed(0x9EDA1001u);
    set(1.0f, 0.0f, 100.0f);
  }

  // Once a tick: how much faster it reads, how badly it jumps, and how long a
  // cycle of what it hears is, in samples.
  void set(float ratio, float grain, float period) {
    ratio_ = ratio;
    grain_ = grain;
    period_ = kit::clamp(period, 2.0f, 0.075f * sample_rate_);
    // What reading faster would lift over the top is taken out before.
    const float corner = kit::min(9000.0f, 0.36f * sample_rate_ / kit::max(1.0f, ratio));
    dark_in_[0].set(corner, 0.54f, sample_rate_);
    dark_in_[1].set(corner, 1.31f, sample_rate_);
    // A tone far up is louder to the ear than the same tone below.
    level_ = std::pow(ratio, ratio > 1.0f ? -0.36f : -0.16f);
  }

  void process(float x, float* left, float* right) {
    line_.write(dark_in_[1].lowpass(dark_in_[0].lowpass(x)));
    float out[2];
    for (int side = 0; side < 2; ++side) out[side] = dark_out_[side].lowpass(read(side)) * level_;
    *left = out[0];
    *right = out[1];
  }

  // Longer than it holds on to a sound.
  static constexpr float kHoldSeconds = 0.16f;

 private:
  static constexpr int kSize = 32768;
  static constexpr float kDelaySeconds = 0.005f;
  static constexpr float kWindowSeconds = 0.034f;
  static constexpr float kFadeSeconds = 0.009f;

  static constexpr int kPoints = 24;

  struct Reader {
    float at = 100.0f;    // how far behind the write it reads
    float next = 100.0f;  // where it fades to
    float fade = 0.0f, fade_step = 0.0f;
    float missed = 0.0f;  // how far its last jump fell beside the wave
    bool jumping = false;
    // Where it would read, had it not missed.
    float meant() const { return (jumping ? next : at) - missed; }
  };

  float read(int side) {
    Reader& reader = readers_[side];
    const float slip = 1.0f - ratio_;
    reader.at = kit::clamp(reader.at + slip, 2.0f, line_.max_delay());
    if (reader.jumping) {
      reader.next = kit::clamp(reader.next + slip, 2.0f, line_.max_delay());
    } else {
      const float fade = fade_samples();
      const bool runs_out = slip < 0.0f && reader.at < base_ - slip * fade;
      const bool falls_behind = slip > 0.0f && reader.at > base_ + window_;
      if (runs_out || falls_behind) jump(side, runs_out, fade);
    }
    const float now = line_.read_hermite(reader.at);
    if (!reader.jumping) return now;
    const float then = line_.read_hermite(reader.next);
    reader.fade += reader.fade_step;
    if (reader.fade >= 1.0f) {
      reader.at = reader.next;
      reader.jumping = false;
      return then;
    }
    const float t = reader.fade * reader.fade * (3.0f - 2.0f * reader.fade);
    return now + (then - now) * t;
  }

  // Far up it runs out sooner than a whole fade takes.
  float fade_samples() const {
    const float slip = kit::max(std::fabs(1.0f - ratio_), 1.0e-3f);
    return kit::min(kFadeSeconds * sample_rate_, 0.62f * window_ / slip);
  }

  struct Search {
    float model;     // the place whose wave is looked for
    float from;      // where the lags are counted from
    float room;      // no lag is longer
    float sign;      // back in time or forward
    float best = 0.0f, least = 1.0e30f;
  };

  void jump(int side, bool back, float fade) {
    Reader& reader = readers_[side];
    Search search;
    search.from = reader.at - reader.missed;
    // The right ear goes by what the left one hears, so the two never
    // drift against each other and one speaker plays both.
    search.model = side == 0 ? search.from : readers_[0].meant();
    search.room = back ? line_.max_delay() - reader.at - 2.0f * window_ : reader.at - base_;
    search.sign = back ? 1.0f : -1.0f;
    // Whole cycles, as many as come nearest to the window.
    int first = static_cast<int>(0.72f * window_ / period_);
    if (first < 1) first = 1;
    int last = static_cast<int>((back ? 1.35f : 1.0f) * window_ / period_);
    if (last < first) last = first;
    if (last > first + 11) last = first + 11;
    for (int n = first; n <= last; ++n) try_lag(&search, static_cast<float>(n) * period_);
    if (search.best > 0.0f) {
      // The note was elsewhere when this was written: look round about.
      float centre = search.best;
      for (int k = -9; k <= 10; ++k) {
        if (k != 0) try_lag(&search, centre + static_cast<float>(k) * 0.05f * period_);
      }
      centre = search.best;
      for (int k = -4; k <= 4; ++k) {
        if (k != 0) try_lag(&search, centre + static_cast<float>(k) * 0.01f * period_);
      }
    } else {
      search.best = kit::clamp(period_, 8.0f, kit::max(8.0f, search.room));
    }
    // A miss is made good at the next jump, so the phase does not walk off.
    reader.missed = period_ * 0.38f * grain_ * std::sqrt(grain_) * rng_.bipolar();
    reader.next = kit::max(2.0f, search.from + search.sign * search.best + reader.missed);
    reader.fade = 0.0f;
    reader.fade_step = 1.0f / kit::max(8.0f, fade * (1.0f - 0.6f * grain_));
    reader.jumping = true;
  }

  // How unlike the wave there is to the one looked for, over a cycle and a half.
  void try_lag(Search* search, float lag) const {
    if (lag < 4.0f || lag > search->room) return;
    const float step = kit::max(1.0f, 1.5f * period_ * (1.0f / kPoints));
    const float there = search->from + search->sign * lag;
    float sum = 0.0f;
    for (int i = 0; i < kPoints; ++i) {
      const float behind = static_cast<float>(i) * step;
      sum += std::fabs(line_.read_linear(search->model + behind) - line_.read_linear(there + behind));
    }
    if (sum < search->least) {
      search->least = sum;
      search->best = lag;
    }
  }

  kit::DelayLine<kSize> line_;
  kit::Svf dark_in_[2];
  kit::OnePole dark_out_[2];
  Reader readers_[2];
  kit::Rng rng_;
  float sample_rate_ = 48000.0f, base_ = 240.0f, window_ = 1600.0f;
  float ratio_ = 1.0f, grain_ = 0.0f, period_ = 100.0f, level_ = 1.0f;
};

// A cone of paper in a box without a back. Under its own lowest note it gives
// way, above that it speaks evenly, where its rim begins to swing by itself it
// sings, and higher up it is too heavy to follow. The two sides are two cones,
// and no two of those swing alike.
class Speaker {
 public:
  void reset(float sample_rate) {
    for (int side = 0; side < 2; ++side) {
      floor_[side].reset();
      floor_[side].set_cutoff(60.0f, sample_rate);
      rim_[side].reset();
      rim_[side].set(side == 0 ? 2300.0f : 2700.0f, 1.9f, sample_rate);
      top_[side].reset();
      top_[side].set(side == 0 ? 4100.0f : 4500.0f, 0.7f, sample_rate);
    }
  }
  float process(int side, float x) {
    const float y = floor_[side].highpass(x);
    return top_[side].lowpass(y + kSings * rim_[side].bandpass(y));
  }

 private:
  static constexpr float kSings = 0.9f;
  kit::OnePole floor_[2];
  kit::Svf rim_[2], top_[2];
};

// Strings stretched over the speaker, tuned by ear to the notes that were
// played last. Nothing strikes them: the air does, and only where the melody
// stands on their pitch for a while. So a line leaves the chord of its own
// notes behind, in its own tuning, and a slide leaves nothing.
class SpeakerStrings {
 public:
  static constexpr int kStrings = 8;
  static constexpr int kPartials = 4;
  static constexpr int kModes = kStrings * kPartials;

  void reset(float sample_rate) {
    sample_rate_ = sample_rate;
    count_ = 0;
    for (int s = 0; s < kStrings; ++s) {
      pitch_[s] = waiting_[s] = -100.0;
      stamp_[s] = 0;
      damped_[s] = 0;
      const float pan = 0.75f * (s % 2 == 0 ? -1.0f : 1.0f) * (0.4f + 0.6f * static_cast<float>(s) / (kStrings - 1));
      kit::pan_gains(pan, &pan_left_[s], &pan_right_[s]);
    }
    for (int m = 0; m < kModes; ++m) re_[m] = im_[m] = turn_re_[m] = turn_im_[m] = in_[m] = 0.0f;
    alive_ = false;
  }

  // A string for this note, unless one has it: the one that was tuned longest ago.
  void tune(double pitch) {
    int choice = 0;
    for (int s = 0; s < kStrings; ++s) {
      if (std::fabs(waiting_[s] - pitch) < 0.008) {
        stamp_[s] = ++count_;
        return;
      }
      if (stamp_[s] < stamp_[choice]) choice = s;
    }
    stamp_[choice] = ++count_;
    waiting_[choice] = pitch;
    if (pitch_[choice] < -50.0) {
      set(choice);
      return;
    }
    // A hand stops the string before it turns the peg.
    damped_[choice] = 1;
    for (int p = 0; p < kPartials; ++p) {
      const int m = choice * kPartials + p;
      const float stop = kit::time_to_coeff(0.012f, sample_rate_) / kit::max(1.0e-6f, size(m));
      turn_re_[m] *= stop;
      turn_im_[m] *= stop;
      in_[m] = 0.0f;
    }
  }

  // Once a tick. `strung` is false when the control is at none and nothing goes in.
  void tick(int samples) {
    bool any = false;
    for (int s = 0; s < kStrings; ++s) {
      if (damped_[s] > 0) {
        damped_[s] += samples;
        if (static_cast<float>(damped_[s]) > 0.1f * sample_rate_) set(s);
      }
      for (int p = 0; p < kPartials; ++p) {
        const int m = s * kPartials + p;
        if (std::fabs(re_[m]) + std::fabs(im_[m]) < 1.0e-7f) {
          re_[m] = im_[m] = 0.0f;
        } else {
          any = true;
        }
      }
    }
    alive_ = any;
  }

  void process(float x, float* left, float* right) {
    float l = 0.0f, r = 0.0f;
    for (int s = 0; s < kStrings; ++s) {
      float sum = 0.0f;
      for (int p = 0; p < kPartials; ++p) {
        const int m = s * kPartials + p;
        const float re = re_[m] * turn_re_[m] - im_[m] * turn_im_[m] + x * in_[m];
        im_[m] = re_[m] * turn_im_[m] + im_[m] * turn_re_[m];
        re_[m] = re;
        sum += re;
      }
      l += sum * pan_left_[s];
      r += sum * pan_right_[s];
    }
    *left = l;
    *right = r;
  }

  bool alive() const { return alive_; }

 private:
  float size(int m) const { return std::sqrt(turn_re_[m] * turn_re_[m] + turn_im_[m] * turn_im_[m]); }

  void set(int s) {
    pitch_[s] = waiting_[s];
    damped_[s] = 0;
    const float hz = static_cast<float>(std::exp2(pitch_[s]));
    for (int p = 0; p < kPartials; ++p) {
      const int m = s * kPartials + p;
      const float number = static_cast<float>(p + 1);
      const float at = hz * number;
      re_[m] = im_[m] = 0.0f;
      if (at > 5200.0f || at < 30.0f) {
        turn_re_[m] = turn_im_[m] = in_[m] = 0.0f;
        continue;
      }
      // Seconds to fall 60 dB: short above, longer below, and overtones sooner.
      const float seconds = 3.4f * std::pow(at * (1.0f / 220.0f), -0.45f) / std::sqrt(number);
      const float radius = std::exp(-6.9078f / (seconds * sample_rate_));
      turn_re_[m] = radius * std::cos(kit::kTwoPi * at / sample_rate_);
      turn_im_[m] = radius * std::sin(kit::kTwoPi * at / sample_rate_);
      // A string that rings long is also slow to start: what it takes from a
      // passing note goes by how long the note stays.
      in_[m] = 12.0f / sample_rate_;
    }
  }

  float re_[kModes] = {}, im_[kModes] = {}, turn_re_[kModes] = {}, turn_im_[kModes] = {}, in_[kModes] = {};
  float pan_left_[kStrings] = {}, pan_right_[kStrings] = {};
  double pitch_[kStrings] = {}, waiting_[kStrings] = {};
  uint32_t stamp_[kStrings] = {}, count_ = 0;
  int damped_[kStrings] = {};
  float sample_rate_ = 48000.0f;
  bool alive_ = false;
};

}  // namespace ribbon
}  // namespace livemix
