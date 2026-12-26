#pragma once

// A low cut or a high cut of 12 dB an octave whose corner can be lifted until
// it sings by itself. Part of the Channel Strip.
//
// Two integrators in a ring, with a damping between them. Peak takes the
// damping away: at none the corner has no bump (0.707), half way up it stands
// 8 dB over the sound, and near the top there is less than none, so the ring
// feeds itself and a tone starts at the corner.
//
// What holds that tone is what holds it in a circuit: the harder the ring
// swings, the more it is damped. The extra damping goes with the square of
// the swing, so a quiet sound is lifted by the whole peak, a loud one hardly,
// and the tone stops growing near -12 dBFS. It follows how far the ring
// swings over a few cycles, as a bias does, and not each wave: so a loud
// sound is let down and not bent, and a chord in the peak stays a chord. At
// no peak that term is gone and the filter is linear.
//
// At rest the filter is out: `share` is 0 and the sound passes bit for bit,
// phase and all. The first turn of the corner, or of Peak, brings it in.
//
// A ring that feeds itself would never be still. A second and a half after
// the last sound it is let go (`rest`), and is silent soon after.
//
// Both sides at once, at the device's rate, in the trapezoidal form: safe to
// retune at every sample. Cost: 14 ns a sample for both sides, 2 when out.

#include "../../kit/amount.h"
#include "../../kit/kit.h"

namespace livemix {
namespace channel_strip {

class SingingFilter {
 public:
  // The place on Peak where the damping is gone and the tone starts.
  static constexpr float kSings = 0.93f;
  static constexpr double kSwing = 0.6;  // sets how loud the tone stands

  void init(float rate, bool cuts_lows) {
    rate_ = rate;
    cuts_lows_ = cuts_lows;
    now_ = Set();
    reset();
  }
  void reset() { one_ = two_ = swing_ = lately_ = kit::Two{}; }

  // The damping for a Peak: twice the share of a cycle's swing that is lost.
  static double damping(float peak) {
    if (peak >= kSings) return -0.03 * (peak - kSings) / (1.0f - kSings);
    return 1.41421356 * std::pow(1.0f - peak / kSings, 1.6f);
  }

  // Where to be `samples` from now. `share` 0 to 1 is how much of the filter
  // is there; `rest` 0 to 1 lets a tone go. `at_once` lands now.
  void aim(float hz, float peak, float share, float rest, int samples, bool at_once) {
    if (share == 0.0f && now_.share == 0.0) {
      reset();
      now_ = step_ = Set();
      return;
    }
    const float held = kit::clamp(hz, 10.0f, 0.45f * rate_);
    Set next;
    next.g = std::tan(kit::kPi * held / rate_);
    next.k = damping(peak);
    // Let go: at least enough damping to lose 12 dB in a tenth of a second,
    // as the ring loses it from one sample to the next.
    const double still = 14.0 / rate_ * (1.0 + next.g * next.g) / next.g;
    if (rest > 0.0f && next.k < still) next.k += (still - next.k) * rest;
    next.swing = kSwing * peak * peak;
    next.up = 1.0 - std::exp(-0.05 * kit::kTwoPi * held / rate_);
    next.back = 1.0 - std::exp(-0.01 * kit::kTwoPi * held / rate_);
    next.lately = 1.0 - std::exp(-0.2 * kit::kTwoPi * held / rate_);
    next.share = share;
    if (at_once || now_.share == 0.0) {
      // From nothing only the share has a way to go.
      const double from = at_once ? next.share : 0.0;
      now_ = next;
      now_.share = from;
    }
    const double part = 1.0 / samples;
    step_.g = (next.g - now_.g) * part;
    step_.k = (next.k - now_.k) * part;
    step_.swing = (next.swing - now_.swing) * part;
    step_.share = (next.share - now_.share) * part;
    now_.up = next.up;
    now_.back = next.back;
    now_.lately = next.lately;
    aim_ = next;
  }
  // The end of a stretch of `samples`: exactly where it was to be.
  void land() {
    if (now_.share != 0.0 || step_.share != 0.0) now_ = aim_;
  }

  // What its own swing adds to the damping now, 0 and up: for a display.
  float held() const { return out() ? 0.0f : static_cast<float>(now_.swing * kit::max(static_cast<float>(swing_[0]), static_cast<float>(swing_[1]))); }

  bool out() const { return now_.share == 0.0 && step_.share == 0.0; }

  void process(float* left, float* right) {
    if (out()) return;
    now_.g += step_.g;
    now_.k += step_.k;
    now_.swing += step_.swing;
    now_.share += step_.share;
    const kit::Two x = {*left, *right};
    const kit::Two k = now_.k + now_.swing * swing_;
    const kit::Two a1 = 1.0 / (1.0 + now_.g * (now_.g + k));
    const kit::Two a2 = now_.g * a1;
    const kit::Two v3 = x - two_;
    const kit::Two band = a1 * one_ + a2 * v3;
    const kit::Two low = two_ + a2 * one_ + now_.g * a2 * v3;
    one_ = 2.0 * band - one_;
    two_ = 2.0 * low - two_;
    const auto still = one_ * one_ + two_ * two_ < 1.0e-24;
    one_ = still ? kit::two(0.0) : one_;
    two_ = still ? kit::two(0.0) : two_;
    // How far it swings, and not where it is in its swing: up over three
    // cycles, back over sixteen. When the sound stops all at once the ring
    // is let go sooner, or it would be damped to nothing under its own tone.
    const kit::Two square = still ? kit::two(0.0) : band * band;
    swing_ += (square - swing_) * (square > swing_ ? kit::two(now_.up) : kit::two(now_.back));
    lately_ += (square - lately_) * now_.lately;
    swing_ = kit::under(swing_, 6.0 * lately_);
    const kit::Two cut = cuts_lows_ ? x - k * band - low : low;
    const kit::Two y = x + now_.share * (cut - x);
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

 private:
  struct Set {
    double g = 0.0, k = 1.41421356, swing = 0.0, share = 0.0;
    double up = 0.0, back = 0.0, lately = 0.0;  // how fast the damping follows the swing
  };
  float rate_ = 48000.0f;
  bool cuts_lows_ = true;
  Set now_, aim_, step_;
  kit::Two one_ = {}, two_ = {};
  kit::Two swing_ = {}, lately_ = {};  // the square of the ring's swing
};

}  // namespace channel_strip
}  // namespace livemix
