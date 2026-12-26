#pragma once

// The coil of the middle is wound on a small core. A large boost of a loud
// sound is a large current in it, and the core gives way: the coil loses
// inductance and takes on losses, so what is loud is boosted less, wider and a
// little higher. That follows the level of late and not the wave itself, so it
// holds a sound without roughening it. That is why it can be turned far.

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

// The width of the middle, as hz over the hertz between its two points of
// half the gain.
inline float middle_q(float hz, float db) { return kit::bell_q(kit::coil_q(0.95f, hz, 0.28f), db, 18.0f, 0.6f); }

// A coil, a capacitor and what resists them, in series. The voltage over the
// resistance is the band; a boost adds it, a cut takes it away from a wider
// one, so that a cut is the boost undone.
class CoilBell {
 public:
  // Where the coil has lost a third of its inductance: the level of what the
  // boost adds, in full scale, at 1 kHz. 1.25 is +2 dBFS.
  static constexpr float kFull = 1.25f;
  static constexpr float kMost = 3.0f;   // of its inductance, the most it loses
  static constexpr double kLoss = 0.6;   // how much of that turns into resistance
  static constexpr int kLook = 16;       // samples between two looks at the level
  static constexpr int kGlide = 32;      // and those a new setting takes

  void init(float rate) {
    rate_ = rate;
    come_ = 1.0f - std::exp(-kLook / (0.009f * rate));
    go_ = 1.0f - std::exp(-kLook / (0.16f * rate));
    reset();
  }
  void reset() {
    coil_ = capacitor_ = heard_ = warm_ = warmer_ = Two{};
    slow_ = 0.0f;
    clock_ = 0;
    snap();
  }
  // The next set lands at once.
  void snap() { fresh_ = true, left_ = 0; }
  void landed() { fresh_ = false; }

  void set(int side, float hz, float db) {
    const double g = std::tan(kit::kPi * kit::min(hz, 0.4f * rate_) / rate_);
    const double root = std::exp(0.057564627 * std::fabs(static_cast<double>(db)));  // of the gain
    const double wide = 1.0 / (middle_q(hz, db) * root);
    const double gain = root * root;
    aim_.g[side] = g;
    aim_.resist[side] = db < 0.0f ? wide * gain : wide;
    aim_.add[side] = (db < 0.0f ? 1.0 / gain - 1.0 : gain - 1.0) * aim_.resist[side];
    // A coil for a low note has more turns, and the same current fills its
    // core sooner, but by the root only: it is a larger one too.
    aim_.fill[side] = 1.0 / (kFull * std::sqrt(hz * 0.001f));
    if (fresh_) {
      now_ = aim_;
      work_out();
      return;
    }
    left_ = kGlide;
    const double part = 1.0 / kGlide;
    step_.g[side] = (aim_.g[side] - now_.g[side]) * part;
    step_.resist[side] = (aim_.resist[side] - now_.resist[side]) * part;
    step_.add[side] = (aim_.add[side] - now_.add[side]) * part;
    step_.fill[side] = (aim_.fill[side] - now_.fill[side]) * part;
  }

  void process(float* left, float* right, const kit::Heat& heat) {
    Two x = {*left, *right};
    warm_ += warmer_;
    if (left_ > 0) {
      if (--left_ == 0) {
        now_ = aim_;
      } else {
        now_.g += step_.g, now_.resist += step_.resist, now_.add += step_.add, now_.fill += step_.fill;
      }
      work_out();
    } else {
      pull_ += pull_step_;
      share_ += share_step_;
    }
    const Two current = (coil_ + pull_ * (x - capacitor_)) * share_;
    heard_ += current * current;
    coil_ = 2.0 * current - coil_;
    capacitor_ += 2.0 * now_.g * current;
    x += now_.add * current;
    if (++clock_ == kLook) look(heat);
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

  // How far the coil gives way, in parts of its inductance.
  float given() const { return static_cast<float>(warm_[0]); }

 private:
  // The level of late: up in some ten milliseconds, back in a sixth of a
  // second. Both sides share it, so a boost does not lean to one. How much the
  // coil has lost goes with the current it carried and with what is added.
  void look(const kit::Heat& heat) {
    clock_ = 0;
    // A tail nobody hears ends here, before it runs into numbers that cost.
    const auto still = coil_ * coil_ + capacitor_ * capacitor_ < 1.0e-30;
    coil_ = still ? two(0.0) : coil_;
    capacitor_ = still ? two(0.0) : capacitor_;
    const Two bent = now_.add * now_.fill * static_cast<double>(heat.in);
    const Two powers = heard_ * bent * bent * (1.0 / kLook);
    const float power = static_cast<float>(powers[0] > powers[1] ? powers[0] : powers[1]);
    slow_ = flush_denormal(slow_ + (power - slow_) * (power > slow_ ? come_ : go_));
    heard_ = Two{};
    const Two next = two(kit::min(slow_, kMost));
    warmer_ = (next - warm_) * (1.0 / kLook);
    const Two pull = pull_of(next);
    pull_step_ = (pull - pull_) * (1.0 / kLook);
    share_step_ = (share_of(next, pull) - share_) * (1.0 / kLook);
  }
  // The coil's part of the way in the trapezoidal form, and the share of what
  // drives it that becomes current.
  Two pull_of(Two warm) const { return now_.g * (1.0 + warm); }
  Two share_of(Two warm, Two pull) const { return 1.0 / (1.0 + pull * (now_.resist * (1.0 + kLoss * warm) + now_.g)); }
  void work_out() {
    pull_ = pull_of(warm_);
    share_ = share_of(warm_, pull_);
    pull_step_ = share_step_ = Two{};
  }

  struct Parts {
    Two g = {}, resist = {1.0, 1.0}, add = {}, fill = {};
  };

  float rate_ = 48000.0f;
  Parts now_, aim_, step_;
  int left_ = 0;
  bool fresh_ = true;
  Two coil_ = {}, capacitor_ = {};
  Two pull_ = {}, share_ = {1.0, 1.0}, pull_step_ = {}, share_step_ = {};
  Two heard_ = {}, warm_ = {}, warmer_ = {};
  float slow_ = 0.0f, come_ = 0.0f, go_ = 0.0f;
  int clock_ = 0;
};

}  // namespace iron_desk
}  // namespace livemix
