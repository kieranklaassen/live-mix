#pragma once

#include "string_section_lay.h"

namespace livemix {
namespace string_section {

// Where everybody sits, as two ears a few steps in front hear it: how much of each
// player comes to the left and to the right, and how much later from the back rows
// than from the front ones.
class Stage {
 public:
  static constexpr int kRing = 4096;

  void init(float rate) {
    rate_ = rate;
    silence();
    width_ = to_ = 0.7f;
    set_width(width_);
  }
  void silence() {
    for (int i = 0; i < kRing; ++i) left_[i] = right_[i] = far_left_[i] = far_right_[i] = 0.0f;
    write_ = 0;
  }
  // Nobody jumps to another chair: the groups move there within a few hundredths of a second.
  void go_to(float width, bool at_once) {
    to_ = width;
    if (at_once) set_width(width_ = to_);
  }
  void step() {
    if (width_ == to_) return;
    width_ += 0.12f * (to_ - width_);
    if (std::fabs(to_ - width_) < 0.002f) width_ = to_;
    set_width(width_);
  }
  void set_width(float width) {
    for (int g = 0; g < kGroups; ++g) {
      const Kind& kind = kKinds[g];
      for (int r = 0; r < kRowsOfGroup; ++r) {
        Seats& seats = seats_[g * kRowsOfGroup + r];
        float middle = 0.0f;
        for (int p = 0; p < 4; ++p) {
          // Two at a desk, the desks one behind the other.
          const float along = (static_cast<float>(p) - 1.5f) * (1.0f / 3.0f) * (r == 0 ? 1.0f : -1.0f) + (r == 0 ? -0.12f : 0.12f);
          const float pan = clamp((kind.pan + kind.spread * along) * width * 1.5f, -1.0f, 1.0f);
          middle += 0.25f * pan;
          float l, right;
          pan_gains(pan, &l, &right);
          const float deep = kind.back + 0.3f * static_cast<float>(r) + 0.05f * static_cast<float>(p);
          const float near = 1.0f - 0.16f * deep;
          seats.left[p] = l * near;
          seats.right[p] = right * near;
          // The room hears those behind as well as those in front.
          seats.far_left[p] = 0.35f + 0.65f * l;
          seats.far_right[p] = 0.35f + 0.65f * right;
        }
        const float back = (kind.back + 0.3f * static_cast<float>(r)) * 0.0065f;
        const float aside = width * (middle * 0.00003f + ((r + g) & 1 ? 0.00005f : -0.00005f));
        seats.late_left = static_cast<int>((back + 0.0006f + aside) * rate_);
        seats.late_right = static_cast<int>((back + 0.0006f - aside) * rate_);
      }
    }
  }
  // `n` samples of a row, from the place the stage has got to.
  void place(int row, int n, const Four* sound) {
    const Seats& s = seats_[row];
    for (int i = 0; i < n; ++i) {
      const Four x = sound[i];
      const Four l = x * s.left, r = x * s.right, fl = x * s.far_left, fr = x * s.far_right;
      left_[(write_ + i + s.late_left) & (kRing - 1)] += (l[0] + l[1]) + (l[2] + l[3]);
      right_[(write_ + i + s.late_right) & (kRing - 1)] += (r[0] + r[1]) + (r[2] + r[3]);
      far_left_[(write_ + i + s.late_right) & (kRing - 1)] += (fl[0] + fl[1]) + (fl[2] + fl[3]);
      far_right_[(write_ + i + s.late_left) & (kRing - 1)] += (fr[0] + fr[1]) + (fr[2] + fr[3]);
    }
  }
  void take(float* left, float* right, float* far_left, float* far_right) {
    *left = left_[write_];
    *right = right_[write_];
    *far_left = far_left_[write_];
    *far_right = far_right_[write_];
    left_[write_] = right_[write_] = far_left_[write_] = far_right_[write_] = 0.0f;
    write_ = (write_ + 1) & (kRing - 1);
  }

 private:
  struct Seats {
    Four left = {}, right = {}, far_left = {}, far_right = {};
    int late_left = 0, late_right = 0;
  };
  Seats seats_[kRowsInAll];
  float left_[kRing] = {}, right_[kRing] = {}, far_left_[kRing] = {}, far_right_[kRing] = {};
  float rate_ = 48000.0f, width_ = 0.7f, to_ = 0.7f;
  int write_ = 0;
};

// The room they play in: a wooden hall for a few dozen people, short and warm. Each
// side has first walls of its own, so what is wide above stays wide and the lows
// stay near the middle.
class Room {
 public:
  static constexpr int kLines = 8;

  void init(float rate) {
    rate_ = rate;
    static constexpr float ms[kLines] = {21.7f, 26.9f, 31.3f, 37.1f, 42.7f, 48.1f, 53.9f, 61.3f};
    for (int k = 0; k < kLines; ++k) lengths_[k] = static_cast<int>(ms[k] * 0.001f * rate) | 1;
    static constexpr float left[kEarly] = {9.7f, 17.3f, 26.1f, 38.9f}, right[kEarly] = {11.9f, 15.1f, 29.3f, 35.7f};
    for (int k = 0; k < kEarly; ++k) {
      left_at_[k] = static_cast<int>(left[k] * 0.001f * rate);
      right_at_[k] = static_cast<int>(right[k] * 0.001f * rate);
    }
    low_[0].set_cutoff(110.0f, rate);
    low_[1].set_cutoff(110.0f, rate);
    dull_a_ = std::exp(-kTwoPi * 3200.0f / rate);
    early_a_ = std::exp(-kTwoPi * 5200.0f / rate);
    silence();
    set_size(0.3f);
  }
  void set_size(float amount) {
    const float seconds = 0.6f + 1.2f * amount * std::sqrt(amount);
    for (int k = 0; k < 4; ++k) {
      keep_near_[k] = rt60_gain(static_cast<float>(lengths_[k]), seconds, rate_);
      keep_far_[k] = rt60_gain(static_cast<float>(lengths_[k + 4]), seconds, rate_);
    }
  }
  void silence() {
    for (int k = 0; k < kLines; ++k) lines_[k].clear();
    dull_near_ = dull_far_ = four(0.0f);
    early_[0].clear();
    early_[1].clear();
    low_[0].reset();
    low_[1].reset();
    soft_[0] = soft_[1] = 0.0f;
  }
  void process(float left, float right, float* out_left, float* out_right) {
    const float x = low_[0].process(left), y = low_[1].process(right);
    early_[0].write(x);
    early_[1].write(y);
    float el = 0.0f, er = 0.0f;
    static constexpr float g[kEarly] = {0.36f, 0.3f, 0.25f, 0.19f};
    for (int k = 0; k < kEarly; ++k) {
      el += g[k] * early_[k & 1].read(left_at_[k]);
      er += g[k] * early_[(k & 1) ^ 1].read(right_at_[k]);
    }
    soft_[0] = flush_denormal(el + (soft_[0] - el) * early_a_);
    soft_[1] = flush_denormal(er + (soft_[1] - er) * early_a_);
    el = soft_[0];
    er = soft_[1];
    // Eight lines, four at a time.
    Four near, far;
    for (int k = 0; k < 4; ++k) {
      near[k] = lines_[k].read(lengths_[k]);
      far[k] = lines_[k + 4].read(lengths_[k + 4]);
    }
    const Four tiny = four(1.0e-20f);
    near = near * keep_near_ + tiny;
    far = far * keep_far_ + tiny;
    near = dull_near_ = near + (dull_near_ - near) * four(dull_a_);
    far = dull_far_ = far + (dull_far_ - far) * four(dull_a_);
    const float tl = near[0] - near[2] + far[0] - far[2], tr = near[1] - near[3] + far[1] - far[3];
    const Four all = near + far;
    const Four part = four((all[0] + all[1] + all[2] + all[3]) * 0.25f);
    const float a = 0.3f * x + 0.3f * el, b = 0.3f * y + 0.3f * er;
    const Four in = {a, b, -a, -b};
    near += in - part;
    far += in - part;
    for (int k = 0; k < 4; ++k) {
      lines_[k].write(near[k]);
      lines_[k + 4].write(far[k]);
    }
    *out_left = el + 0.7f * tl;
    *out_right = er + 0.7f * tr;
  }

 private:
  static constexpr int kEarly = 4;
  DelayLine<16384> lines_[kLines];
  DelayLine<8192> early_[2];
  int lengths_[kLines] = {}, left_at_[kEarly] = {}, right_at_[kEarly] = {};
  Four keep_near_ = {}, keep_far_ = {}, dull_near_ = {}, dull_far_ = {};
  float soft_[2] = {}, dull_a_ = 0.5f, early_a_ = 0.5f, rate_ = 48000.0f;
  DcBlocker low_[2];
};

}  // namespace string_section
}  // namespace livemix
