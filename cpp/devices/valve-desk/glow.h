#pragma once

// What makes a valve desk lean back before it bends: a valve whose bias
// follows what it carries, a supply that gives way when all of them draw at
// once, and what of a sound a valve has to work for at all.

#include "../../kit/amount.h"
#include "../../kit/math.h"

namespace livemix {
namespace valve_desk_dsp {

// A pair of valves whose grids are wound wide in the middle and close at the
// ends. Such a valve has no one gain: the further its grid is driven below
// the cathode, the fewer of its windings still let current through, and the
// less it amplifies. Nothing bends in that; it is a gain that slides.
//
// What drives the grid down is the sound itself. A peak over `kConduct` makes
// the grid conduct, which charges its capacitor in a few milliseconds, and
// the resistor beside it lets the charge go in `recovery`. A second, larger
// capacitor at the cathode follows the first slowly, so a sound that was loud
// for a while comes back later than one stroke does. Hence the three things
// this is there for: a peak is taken down softly, the body after it is held
// lower and rises again, and the longer it was loud the slower.
//
// A valve driven down has a higher resistance too, and with the capacitance
// of what hangs on it that takes the edge off the highs: the lower the gain,
// the rounder. At rest nothing of this is there and the output is the input.
class SlidingValve {
 public:
  // The grid conducts from here, 7 dB over the peak of a sine at home level
  // (-18 dBFS): at home it is still, and only strokes reach it.
  static constexpr double kConduct = 0.28;
  // Never less than this share of the gain: 14 dB down, with every winding shut.
  static constexpr double kLeast = 0.2;
  // What drives the grid can give no more current than this, however wild
  // the sound is.
  static constexpr double kMostPast = 6.0;

  void init(float rate) {
    rate_ = rate;
    round_ = 1.0 - std::exp(-kit::kTwoPi * 6500.0f / rate);
    set_times(0.004f, 0.16f);
    reset();
  }
  void reset() {
    grid_ = cathode_ = low_ = kit::Two{};
    gain_ = kit::two(1.0);
  }

  void set_times(float charge, float recovery) {
    charge_ = 1.0 / (charge * rate_);
    leak_ = 1.0 / (recovery * rate_);
    slow_ = 1.0 / (kSlower * recovery * rate_);
  }

  // `slide` is how fast the gain falls with the bias (0: an evenly wound
  // grid, which never slides), `edge` how much of the highs goes with it.
  void process(float* left, float* right, const kit::Heat& heat, double slide, double edge) {
    const kit::Two x = {*left, *right};
    kit::Two past = kit::over(kit::size_of(x) * static_cast<double>(heat.in) - kConduct - grid_, kit::two(0.0));
    past = past < kMostPast ? past : kit::two(kMostPast);
    move(past);
    const kit::Two own = kFast * grid_ + (1.0 - kFast) * cathode_;
    // The pair shares part of its cathode resistor, so each side feels some
    // of the other's bias and the picture stays where it is.
    const kit::Two bias = slide * ((1.0 - kShared) * own + kShared * kit::Two{own[1], own[0]});
    gain_ = (1.0 + kLeast * bias) / (1.0 + bias);
    kit::Two y = x * gain_;
    low_ += round_ * (y - low_);
    low_ = kit::size_of(low_) < 1.0e-15 ? kit::two(0.0) : low_;
    y -= edge * (1.0 - gain_) * (y - low_);
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  // Goes on letting go of the charge while the device sleeps.
  void rest(int samples) {
    for (int i = 0; i < samples && grid_[0] + grid_[1] + cathode_[0] + cathode_[1] > 0.0; ++i) move(kit::Two{});
    low_ = kit::Two{};
    gain_ = kit::two(1.0);
  }

  float gain(int side) const { return static_cast<float>(gain_[side]); }

 private:
  static constexpr double kFast = 0.65;
  static constexpr double kSlower = 4.0;
  static constexpr double kShared = 0.35;

  void move(kit::Two past) {
    grid_ += past * charge_ - grid_ * leak_;
    cathode_ += (grid_ - cathode_) * slow_;
    // A ten-thousandth of a bias is no bias.
    grid_ = grid_ > 1.0e-5 ? grid_ : kit::two(0.0);
    cathode_ = cathode_ + grid_ > 1.0e-5 ? cathode_ : kit::two(0.0);
  }

  double rate_ = 96000.0, charge_ = 0.0, leak_ = 0.0, slow_ = 0.0, round_ = 0.0;
  kit::Two grid_ = {}, cathode_ = {}, low_ = {}, gain_ = {1.0, 1.0};
};

// The supply behind every valve of a place. Up to home level the valves draw
// what they draw at rest, one half of each wave giving back what the other
// took; over it they cut off for a part of the wave and draw more. What both
// sides draw together pulls the supply down within 15 ms, and the rectifier
// fills it again in a third of a second. A valve's output and the rail it
// stops at both go with the supply, so the whole of what comes after is lower
// by the same amount and nothing bends sooner for it: the mix breathes as one.
// Once a sample of the device.
class Supply {
 public:
  void init(float rate) {
    go_ = 1.0f / (0.015f * rate);
    come_ = 1.0f / (0.33f * rate);
    reset();
  }
  void reset() {
    load_ = 0.0f;
    gain_ = 1.0f;
  }
  // `give` is what the supply loses with both sides at full scale: 0.19 is
  // 1.5 dB. It never gives more.
  float process(float left, float right, float drive, float give) {
    const float l = left < 0.0f ? -left : left, r = right < 0.0f ? -right : right;
    move(kit::clamp(0.75f * (drive * (l + r) - 2.0f * kFree), 0.0f, 1.0f));
    gain_ = 1.0f / (1.0f + give * load_);
    return gain_;
  }
  void rest(int samples) {
    for (int i = 0; i < samples && load_ > 0.0f; ++i) move(0.0f);
    gain_ = 1.0f;
  }
  float gain() const { return gain_; }

 private:
  static constexpr float kFree = 0.12f;  // a sine at home level

  void move(float drawn) {
    load_ += (drawn - load_) * (drawn > load_ ? go_ : come_);
    if (load_ < 1.0e-5f) load_ = 0.0f;
  }
  float go_ = 0.0f, come_ = 0.0f, load_ = 0.0f, gain_ = 1.0f;
};

// What bends in a valve is the current it has to give, and what hangs on it
// here is a winding: its impedance rises with the frequency, so the lows and
// the low middle draw their current and the highs next to none. This parts
// the two. The stages work on what `take` hands them; what they changed is
// added to the whole by `give`, and the top of the sound is never bent at all.
class Load {
 public:
  void init(float rate) {
    rate_ = rate;
    set(1600.0f);
    reset();
  }
  void reset() { held_ = was_ = kit::Two{}; }
  // Over `hz` the current falls by 6 dB an octave.
  void set(float hz) { pole_ = 1.0 - std::exp(-kit::kTwoPi * hz / rate_); }

  void take(const float* left, const float* right, float* low_left, float* low_right) {
    held_ += pole_ * (kit::Two{*left, *right} - held_);
    held_ = kit::size_of(held_) < 1.0e-15 ? kit::two(0.0) : held_;
    *low_left = static_cast<float>(held_[0]);
    *low_right = static_cast<float>(held_[1]);
    was_ = kit::Two{*low_left, *low_right};
  }
  void give(float low_left, float low_right, float* left, float* right) const {
    *left += low_left - static_cast<float>(was_[0]);
    *right += low_right - static_cast<float>(was_[1]);
  }

 private:
  double rate_ = 96000.0, pole_ = 0.1;
  kit::Two held_ = {}, was_ = {};
};

}  // namespace valve_desk_dsp
}  // namespace livemix
