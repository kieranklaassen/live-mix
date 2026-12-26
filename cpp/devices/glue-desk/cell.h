#pragma once

// The voltage-controlled fader of the glue desk and the amplifiers behind it.
//
// The fader. A gain cell takes its gain from a small voltage: a few
// millivolts are a dB. That is why the compressors can work through it, and
// it is what this desk does when it is pushed. Four causes, in the order in
// which a rising level meets them:
//
//   1. The ground it stands on. The current of the amplifiers runs back
//      through the same thin copper from which the cell's control voltage is
//      measured. A loud passage lifts that ground by some millivolts, so all
//      faders sink by a dB or a few, together: slowly, for the current has to
//      charge the capacitors of the supply. The current is measured behind the
//      cell, so the harder it is pushed the less further it gives: a loud desk
//      stands firm at one level. The highs do not take part, for beside every
//      amplifier stands a small capacitor that feeds them on the spot.
//   2. What goes round it. Between the input and the output of a cell lie a
//      few picofarads, through which the top of the sound passes whatever the
//      gain is. Turned up nobody hears it; the further the cell is turned
//      down, by its ground or by a compressor, the more it is heard. So this
//      desk grows brighter the harder it holds.
//   3. The cell's own bend. Its two halves are matched for a gain of one, and
//      a second harmonic is trimmed away there but for a trace. Away from
//      there it comes back, in proportion to the dB.
//   4. The amplifier behind it: an integrated one, straight up to home level
//      and from there on along one long curve. By the time it is asked for
//      much the cell has given way, so it firms what is loud and never cuts it.

#include "../../kit/desk.h"
#include "holds.h"

namespace livemix {
namespace glue_desk {

using kit::Two;

// Runs at the device's rate, both sides in place.
class FaderCell {
 public:
  static constexpr float kRoundHz = 5200.0f;  // over this the top goes round
  static constexpr float kRound = 0.24f;      // how much of what the cell takes, far over it
  static constexpr float kDrawHz = 1800.0f;   // under this the amplifiers draw on the supply
  static constexpr float kGive = 5.4f;        // dB for each full scale of mean current
  static constexpr float kIdle = 0.24f;       // the current that costs nothing, mean, in full scale
  static constexpr float kGoSeconds = 0.022f, kComeSeconds = 0.38f;

  void init(float rate) {
    const double g = std::tan(3.14159265358979 * kRoundHz / rate);
    round_ = g / (1.0 + g);
    draw_ = 1.0f - std::exp(-kit::kTwoPi * kDrawHz / rate);
    const float step = kStep / rate;
    go_ = 1.0f - std::exp(-step / kGoSeconds);
    come_ = 1.0f - std::exp(-step / kComeSeconds);
    even_ = 1.0f - std::exp(-step / 0.009f);
    reset();
  }
  void reset() {
    under_ = Two{};
    current_[0] = current_[1] = drawn_ = charged_ = given_ = 0.0f;
    down_ = 1.0;
    stand(0.0f);
  }
  // Nothing is held: the cell stands at what is made up, from the first sample on.
  void stand(float made) {
    gain_ = made != 0.0f ? kit::db_to_gain(made) : 1.0;
    gain_step_ = down_step_ = 0.0;
  }
  // No sample comes: what the last step asked for is there at once.
  void land() {
    gain_ += kStep * gain_step_;
    down_ += kStep * down_step_;
    gain_step_ = down_step_ = 0.0;
  }

  // Every kStep samples: `held` dB from a compressor, `made` dB added behind it.
  // `share` is how much of the holding is there; `strength` how far the ground
  // of this place gives.
  void step(float held, float made, float share, float strength) {
    const float mean = drawn_ * (0.5f / kStep);
    drawn_ = 0.0f;
    // The amplifiers idle at a current that covers what is small.
    const float asked = mean * mean * mean / (mean * mean + kIdle * kIdle);
    charged_ += (asked - charged_) * (asked > charged_ ? go_ : come_);
    if (charged_ < 1.0e-6f && asked == 0.0f) charged_ = 0.0f;
    given_ += (kGive * strength * charged_ - given_) * even_;
    if (given_ < 1.0e-5f && charged_ == 0.0f) given_ = 0.0f;
    const float all = share * (held + given_);
    const double down = all > 0.0f ? kit::db_to_gain(-all) : 1.0;
    const double gain = made != 0.0f ? down * kit::db_to_gain(made) : down;
    down_step_ = (down - down_) * (1.0 / kStep);
    gain_step_ = (gain - gain_) * (1.0 / kStep);
    if (gain == 1.0 && std::fabs(gain_ - 1.0) < 1.0e-9) gain_ = down_ = 1.0, gain_step_ = down_step_ = 0.0;
  }

  // `drive` is the level in the desk over the level at the input.
  void process(float* left, float* right, float drive) {
    gain_ += gain_step_;
    down_ += down_step_;
    Two x = {*left, *right};
    const Two step = (x - under_) * round_;
    const Two low = under_ + step;
    under_ = low + step;
    under_ = kit::size_of(under_) < 1.0e-15 ? Two{} : under_;
    if (gain_ != 1.0 || down_ != 1.0) {
      const double over = down_ > 1.0e-9 ? gain_ / down_ : 1.0;
      x = gain_ * x + (kRound * (1.0 - down_) * over) * (x - low);
      *left = static_cast<float>(x[0]);
      *right = static_cast<float>(x[1]);
    }
    for (int s = 0; s < 2; ++s) {
      current_[s] = settle_to_zero(current_[s] + (static_cast<float>(x[s]) * drive - current_[s]) * draw_);
      drawn_ += std::fabs(current_[s]);
    }
  }

  float given() const { return given_; }
  bool rested() const { return charged_ == 0.0f && given_ == 0.0f; }

 private:
  double round_ = 0.0, gain_ = 1.0, down_ = 1.0, gain_step_ = 0.0, down_step_ = 0.0;
  float draw_ = 0.0f, go_ = 0.0f, come_ = 0.0f, even_ = 0.0f;
  float current_[2] = {}, drawn_ = 0.0f, charged_ = 0.0f, given_ = 0.0f;
  Two under_ = {};
};

// The line amplifier behind the fader: a wire at home, and from there one long
// bend to a rail 24 dB over it, with matched halves.
inline kit::StageSpec line_amplifier() {
  kit::StageSpec spec;
  spec.up = 2.2f, spec.down = 2.14f, spec.knee = 0.95f;
  spec.second = 0.0006f;
  return spec;
}
// The one that adds a bus up, with more to do and more room.
inline kit::StageSpec adding_amplifier() {
  kit::StageSpec spec;
  spec.up = 2.5f, spec.down = 2.47f, spec.knee = 0.95f;
  spec.second = 0.0003f;
  return spec;
}

// What bends, at twice the device's rate. The amplifiers' own small
// capacitors feed what lies over kTopHz, so the lows and the middle go through
// the curves and the top passes beside them; only what the curves add comes
// back.
class Amplifiers {
 public:
  static constexpr float kTopHz = 2300.0f;
  static constexpr double kSupply = 2.8;  // +9 dBFS: from here on, to twice that at the most

  void init(float rate) {
    top_ = 1.0 - std::exp(-kit::kTwoPi * kTopHz / rate);
    line_.init(rate);
    adder_.init(rate);
    reset();
  }
  void reset() {
    low_ = back_ = fed_ = added_ = Two{};
    line_.reset();
    adder_.reset();
  }
  void set(const kit::SideTolerance& left, const kit::SideTolerance& right) {
    line_.set(own(line_amplifier(), left), own(line_amplifier(), right));
    adder_.set(own(adding_amplifier(), left), own(adding_amplifier(), right));
  }

  // `even` is the cell's second harmonic: the share of a square at full scale.
  void process(float* left, float* right, const kit::Heat& line, const kit::Heat& adder, double drive, double even) {
    const Two x = {*left, *right};
    low_ += top_ * (x - low_);
    low_ = kit::size_of(low_) < 1.0e-15 ? Two{} : low_;
    const Two v = low_ * drive, square = v * v;
    const Two in = low_ + even * square / ((1.0 + 0.5 * square) * drive);
    float l = static_cast<float>(in[0]), r = static_cast<float>(in[1]);
    adder_.process(&l, &r, adder);
    line_.process(&l, &r, line);
    // What the curves made over the top is short-circuited by the same capacitors.
    back_ += top_back_ * (Two{l, r} - low_ - back_);
    back_ = kit::size_of(back_) < 1.0e-15 ? Two{} : back_;
    Two y = x + back_;
    const Two in_size = kit::size_of(x), back_size = kit::size_of(back_);
    fed_ = in_size > fed_ ? in_size : fed_;
    added_ = back_size > added_ ? back_size : added_;
    // What the supply can give at all. Only what is wildly loud comes near it.
    const Two size = kit::size_of(y) * drive;
    if (size[0] > kSupply || size[1] > kSupply) {
      const Two past = (size - kSupply) * (1.0 / kSupply);
      const Two most = kSupply * (1.0 + past / kit::root_of(1.0 + past * past)) / drive;
      y = size > kSupply ? (y < 0.0 ? -most : most) : y;
    }
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }
  void set_back(float hz, float rate) { top_back_ = 1.0 - std::exp(-kit::kTwoPi * hz / rate); }

  // For a reading: the largest that came in since the last time, and the
  // largest that the curves made of it beyond that, either side.
  void take_bent(float* fed, float* added) {
    *fed = static_cast<float>(fed_[0] > fed_[1] ? fed_[0] : fed_[1]);
    *added = static_cast<float>(added_[0] > added_[1] ? added_[0] : added_[1]);
    fed_ = added_ = Two{};
  }

 private:
  // The halves are matched: of a strip's stray bias next to nothing is left.
  static kit::StageSpec own(kit::StageSpec spec, const kit::SideTolerance& side) {
    const float second = spec.second;
    spec = side.bend(spec);
    spec.knee = kit::min(spec.knee, 0.95f);  // every strip is a wire at home
    spec.second = second + 0.05f * side.bias;
    return spec;
  }

  double top_ = 0.0, top_back_ = 1.0;
  Two low_ = {}, back_ = {};
  Two fed_ = {}, added_ = {};  // for the reading alone
  kit::Stage line_, adder_;
};

}  // namespace glue_desk
}  // namespace livemix
