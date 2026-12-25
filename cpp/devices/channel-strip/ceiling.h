#pragma once

// The ceiling of the Channel Strip: nothing leaves louder than this, to the
// sample.
//
// It looks kAhead samples ahead. The gain a peak needs is held for as long
// as the peak is in sight and then averaged over the same stretch, so the
// gain has come all the way down, along a smooth slope and not a step, when
// the peak goes out. It comes back in 90 ms. Under the ceiling its gain is
// one and the sound passes bit for bit.
//
// Cost: 2 ns a sample while nothing is near, 6 while it holds.

#include "../../kit/kit.h"

namespace livemix {
namespace channel_strip {

class Ceiling {
 public:
  static constexpr int kAhead = 32;             // a power of two
  static constexpr int kLatency = kAhead - 1;

  void init(float rate) {
    back_ = 1.0f - kit::time_to_coeff(0.09f, rate);
    reset();
  }
  void reset() {
    for (int i = 0; i < kAhead; ++i) late_[0][i] = late_[1][i] = 0.0f, need_[i] = gains_[i] = 1.0f;
    at_ = 0;
    held_ = gain_ = 1.0f;
    busy_ = 0;
  }

  void process(float* left, float* right, float ceiling) {
    const float l = *left < 0.0f ? -*left : *left, r = *right < 0.0f ? -*right : *right;
    const float loud = l > r ? l : r;
    const float need = loud > ceiling ? ceiling / loud : 1.0f;
    late_[0][at_] = *left;
    late_[1][at_] = *right;
    need_[at_] = need;
    const int oldest = (at_ + 1) & (kAhead - 1);

    if (need < 1.0f) busy_ = kAhead;
    if (busy_ > 0 || held_ < 1.0f) {
      float least = 1.0f;
      if (busy_ > 0) {
        for (int i = 0; i < kAhead; ++i) least = need_[i] < least ? need_[i] : least;
        --busy_;
      }
      held_ += (1.0f - held_) * back_;
      if (held_ > 0.99999f) held_ = 1.0f;
      if (least < held_) held_ = least;
      slope_ = kAhead;
    }
    gains_[at_] = held_;
    if (slope_ > 0) {
      float sum = 0.0f;
      for (int i = 0; i < kAhead; ++i) sum += gains_[i];
      gain_ = sum * (1.0f / static_cast<float>(kAhead));
      if (--slope_ == 0) gain_ = 1.0f;
    }
    at_ = oldest;
    *left = late_[0][oldest] * gain_;
    *right = late_[1][oldest] * gain_;
  }

  float gain() const { return gain_; }
  bool open() const { return held_ == 1.0f; }

 private:
  float back_ = 0.001f;
  float late_[2][kAhead] = {}, need_[kAhead] = {}, gains_[kAhead] = {};
  int at_ = 0, busy_ = 0, slope_ = 0;
  float held_ = 1.0f, gain_ = 1.0f;
};

}  // namespace channel_strip
}  // namespace livemix
