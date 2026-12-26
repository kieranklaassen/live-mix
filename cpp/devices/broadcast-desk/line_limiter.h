#pragma once

// The limiter of a broadcast line, one gain for both sides: it guards what
// comes after it and is meant to be forgotten.
//
//   in ──► gain cell ──┬──► out
//             ▲        │        (then the make-up)
//             │        └──► the louder side's peak ──► over the threshold,
//             │                                         times (ratio - 1)
//             └── fast store ◄── attack ◄──────────────────┘
//                    │  ▲
//                    ▼  │ what it goes back to
//                 slow store
//
// It listens to its own output, as the old ones do. From that come, without
// being written anywhere: a ratio that is one more than the gain of the loop,
// fronts that pass before the loop has closed, and an attack that is quicker
// the higher the ratio is set.
//
// The store that holds the gain down is two capacitors. A short peak fills
// only the first, which runs out in the release time. A long loud passage
// fills the second as well, and then the first runs out only to a share of
// that, and the rest comes back four times more slowly. So a stroke is over
// soon, and a mix that leaned on the limiter rises again like a breath.
//
// The rectifier in front of the store charges it on both halves of the wave
// and stands for kStandSeconds after each, so between two peaks of a low note
// nothing runs out and the gain follows how loud it is and not its wave.
//
// The gain cell is a pair of diodes, which bend a trace of third harmonic
// into what they turn down: none at rest, about 0.5 % when it works hard.
//
// The amplifier behind it makes up for half of what the limiter would take
// from a loud moment at home (kMakeUpDb under full scale, as it is sent in).
// Half, because it knows only the knobs and not the sound: a dense mix stays
// about where it was, and a soft voice does not leap out.
//
// Runs at the rate of the chain it stands in; the loop is worked out every
// kStep samples, each time from the largest peak since the last, by one
// implicit step, so it is stable at every ratio. While nothing comes near the
// threshold it costs a comparison.

#include <cmath>

#include "../../kit/math.h"

namespace livemix {
namespace broadcast {

class LineLimiter {
 public:
  static constexpr int kStep = 8;
  static constexpr float kKneeDb = 6.0f;

  void init(float rate) {
    rate_ = rate > 1000.0f ? rate : 96000.0f;
    set(0.0f, 10.0f, 0.004f, 0.4f, 1.0f, 0.0f);
    make_ = 1.0f;
    reset();
  }

  void reset() {
    fast_ = slow_ = 0.0f;
    peak_ = 0.0f;
    gain_ = 1.0f;
    slope_ = 0.0f;
    make_ = make_to_;
    make_slope_ = 0.0f;
    count_ = 0;
    standing_ = 0;
  }

  // `reach` 0 to 36: the threshold, in dB under full scale; at 0 it is off, and
  // it comes in over the first two dB. `ratio` 1.5 to 20. `attack` and
  // `release` in seconds. `share` 0 to 1: how much of the loop is there. A
  // control clock may call it as often as it likes; it clears nothing.
  // `sent` is the gain into the desk in dB, for the make-up.
  void set(float reach, float ratio, float attack, float release, float share, float sent) {
    threshold_ = -reach;
    loop_ = (ratio - 1.0f) * kit::clamp(0.5f * reach, 0.0f, 1.0f) * kit::clamp(share, 0.0f, 1.0f);
    // Under a tenth it lets go of what it holds, however slow its release.
    held_ = kit::clamp(10.0f * share, 0.0f, 1.0f);
    begins_ = kit::db_to_gain(threshold_ - 0.5f * kKneeDb);
    const float over = kit::max(0.0f, kMakeUpDb + sent - threshold_);
    make_to_ = kit::db_to_gain(0.5f * over * loop_ / (1.0f + loop_));
    const float step = static_cast<float>(kStep) / rate_;
    // The loop shortens its own attack: the store's is this much longer, so
    // that the times given are those at a ratio of 10.
    attack_ = step / (attack * 10.0f);
    release_ = 1.0f - std::exp(-step / release);
    // The two stores run out together: the slow one by what stands between them.
    slow_release_ = 1.0f - std::exp(-step / (4.0f * (1.0f - kSlowShare) * release));
    slow_attack_ = 1.0f - std::exp(-step / kFillSeconds);
    stands_ = static_cast<int>(kStandSeconds / step);
  }

  // Both sides, in place.
  void process(float* left, float* right) {
    if (loop_ == 0.0f && fast_ == 0.0f && gain_ == 1.0f && make_ == 1.0f && make_to_ == 1.0f) return;
    gain_ += slope_;
    if (gain_ != 1.0f) {
      const float bend = kCell * (1.0f - gain_);
      *left = cell(*left * gain_, bend);
      *right = cell(*right * gain_, bend);
    }
    const float l = std::fabs(*left), r = std::fabs(*right);
    peak_ = kit::max(peak_, kit::max(l, r));
    make_ += make_slope_;
    if (make_ != 1.0f) {
      *left *= make_;
      *right *= make_;
    }
    if (++count_ >= kStep) work();
  }

  // How far it turns down now, in dB: 0 or more.
  float reduction() const { return held_ * fast_; }
  // What it makes of the level now, with what makes it good again.
  float gain() const { return gain_ * make_; }

 private:
  static constexpr float kFillSeconds = 1.2f;    // how long a passage takes to fill the slow store
  static constexpr float kStandSeconds = 0.008f; // half a turn of 60 Hz
  static constexpr float kSlowShare = 0.45f;     // what the slow store holds the fast one at
  static constexpr float kMakeUpDb = -8.0f;
  static constexpr float kCell = 0.03f;
  static constexpr float kRestDb = 1.0e-3f;

  static float cell(float x, float bend) { return x - bend * x * kit::min(x * x, 1.0f); }

  void work() {
    count_ = 0;
    if (std::fabs(make_ - make_to_) < 1.0e-6f) make_ = make_to_;
    make_slope_ = (make_to_ - make_) * (1.0f / kStep);
    const float peak = peak_;
    peak_ = 0.0f;
    if (fast_ == 0.0f && peak < begins_) {
      slow_ -= slow_ * slow_release_;
      settle(1.0f);
      return;
    }
    // What stands over the threshold at the output, through a soft knee.
    const float over = kit::gain_to_db(peak) - threshold_;
    float past = 0.0f, steep = 0.0f;
    if (over >= 0.5f * kKneeDb) {
      past = over, steep = 1.0f;
    } else if (over > -0.5f * kKneeDb) {
      const float in = over + 0.5f * kKneeDb;
      past = in * in * (0.5f / kKneeDb), steep = in * (1.0f / kKneeDb);
    }
    const float wanted = loop_ * past;
    if (wanted > fast_) {
      fast_ += attack_ * (wanted - fast_) / (1.0f + attack_ * (1.0f + loop_ * steep));
      standing_ = stands_;
    } else if (standing_ > 0) {
      --standing_;
    } else {
      const float floor = kit::min(kSlowShare * slow_, fast_);
      fast_ += (kit::max(floor, wanted) - fast_) * release_;
    }
    slow_ += (fast_ - slow_) * (fast_ > slow_ ? slow_attack_ : slow_release_);
    if (fast_ < kRestDb && wanted == 0.0f && slow_ < 2.0f * kRestDb) fast_ = slow_ = 0.0f;
    settle(fast_ == 0.0f ? 1.0f : kit::db_to_gain(-held_ * fast_));
  }

  // The gain walks there in a straight line until the next step.
  void settle(float target) {
    if (target == 1.0f && std::fabs(gain_ - 1.0f) < 1.0e-6f) gain_ = 1.0f;
    slope_ = (target - gain_) * (1.0f / kStep);
  }

  float rate_ = 96000.0f;
  float threshold_ = 0.0f, begins_ = 1.0f, loop_ = 0.0f, held_ = 1.0f;
  float attack_ = 0.0f, release_ = 0.0f, slow_release_ = 0.0f, slow_attack_ = 0.0f;
  float fast_ = 0.0f, slow_ = 0.0f;  // the two stores, dB of reduction
  float peak_ = 0.0f, gain_ = 1.0f, slope_ = 0.0f;
  float make_ = 1.0f, make_to_ = 1.0f, make_slope_ = 0.0f;
  int count_ = 0, standing_ = 0, stands_ = 0;
};

}  // namespace broadcast
}  // namespace livemix
