#pragma once

// The mixer built round the deck: what its small amplifiers bend, and the
// one small supply they all hang on.

#include "../../kit/desk.h"
#include "tape.h"

namespace livemix {
namespace cassette_desk_dsp {

// A cheap amplifier has its feedback across a small capacitor, so towards the
// top it hands on more and more by itself, and what clips is the lows and the
// middle. This parts the two: the stage works on what is under the corner and
// what it changed is added to the whole. The highs ride over it unbent. But
// an amplifier that stands at its rail for a part of each wave has nothing
// left for them in that time, so on average they are let down by as much as
// the lows are cut, as a gain and not as a bend.
//
// The gain of the input is set by one resistor to ground with a capacitor in
// series, and it is bought with speed. So the further it is turned up, the
// higher the corner under which the capacitor lets the gain fall back to one,
// and the lower the corner over which the amplifier cannot follow: 4 Hz and
// far past hearing with no gain, 100 Hz and 10 kHz at the top. That is why
// such an input gets tighter and boxier as it is made to crunch, where the
// adding amplifier, whose gain stands still, stays full.
class SmallAmp {
 public:
  void init(float rate) {
    pole_ = 1.0 - std::exp(-kit::kTwoPi * 2200.0f / (2.0f * rate));
    turn_ = kit::kPi / (2.0f * rate);
    set_gain(1.0f);
    stage_.init(2.0f * rate);
    peaks_.init(rate);
    level_.set_times(0.003f, 0.07f, rate);
    reset();
  }
  void reset() {
    peaks_.reset();
    level_.reset(0.0);
    empty();
    left_ = kit::two(0.0);
  }
  // The same, but for the level, which goes on falling by itself.
  void empty() {
    stage_.reset();
    held_ = under_ = slow_ = kit::Two{};
  }
  // The input's own two corners, for how far its gain is up, 1 for none.
  void set_gain(float gain) {
    const float up = kit::max(gain, 1.0f);
    const float low = std::tan(turn_ * kUnderHz * up), top = std::tan(kit::min(turn_ * kOverHz / up, 1.4f));
    under_pole_ = low / (1.0f + low);
    slow_pole_ = top / (1.0f + top);
    thin_ = 1.0 - 1.0 / up;
    // The upper corner comes into hearing from here on.
    slowed_ = kit::clamp((up - 2.0f) * 0.25f, 0.0f, 1.0f);
  }
  void set(const kit::StageSpec& left, const kit::StageSpec& right) { stage_.set(left, right); }
  void tick() { peaks_.tick(); }

  // Once a sample: what comes, times the drive. `rail` is where it stops.
  void listen(kit::Two driven, double rail) {
    const kit::Two over = level_.take(kit::under(peaks_.take(kit::size_of(driven)), kit::two(64.0))) / rail;
    left_ = 1.0 / kit::root_of(1.0 + 0.7 * over * over) - 1.0;
  }
  bool rest() {
    if (level_.value()[0] + level_.value()[1] == 0.0) return true;
    listen(kit::Two{}, 1.0);
    return false;
  }
  // What the rail leaves of the level, on average over a wave.
  kit::Two kept(float share) const { return 1.0 + static_cast<double>(share) * left_; }

  // Twice a sample, in place.
  void process(float* left, float* right, const kit::Heat& heat) {
    kit::Two x = {*left, *right};
    if (thin_ > 0.0) {
      const double share = heat.share;
      const kit::Two rise = under_pole_ * (x - under_), under = under_ + rise;
      under_ = settled(under + rise);
      x = x - share * thin_ * under;
      const kit::Two way = slow_pole_ * (x - slow_), slow = slow_ + way;
      slow_ = settled(slow + way);
      x += share * slowed_ * (slow - x);
      *left = static_cast<float>(x[0]);
      *right = static_cast<float>(x[1]);
    }
    held_ += pole_ * (x - held_);
    held_ = settled(held_);
    const float low_left = static_cast<float>(held_[0]), low_right = static_cast<float>(held_[1]);
    float l = low_left, r = low_right;
    stage_.process(&l, &r, heat);
    const kit::Two let_down = static_cast<double>(heat.share) * left_ * (x - held_);
    *left += l - low_left + static_cast<float>(let_down[0]);
    *right += r - low_right + static_cast<float>(let_down[1]);
  }

 private:
  static constexpr float kUnderHz = 3.5f;
  static constexpr float kOverHz = 320000.0f;
  static kit::Two settled(kit::Two x) { return kit::size_of(x) < 1.0e-15 ? kit::two(0.0) : x; }

  kit::Stage stage_;
  Peaks peaks_;
  Follower level_;
  float turn_ = 1.0e-5f;
  double pole_ = 0.1, under_pole_ = 0.0, slow_pole_ = 1.0, thin_ = 0.0, slowed_ = 0.0;
  kit::Two held_ = {}, left_ = {}, under_ = {}, slow_ = {};
};

// A box that runs from a wall plug: every amplifier of the output hangs on
// one small supply. When a mix is loud it gives way within 15 ms, for both
// sides at once, and it is filled again in a third of a second. The output
// goes with it, so the mix leans and nothing bends sooner for it.
class SmallSupply {
 public:
  void init(float rate) {
    peaks_.init(rate);
    load_.set_times(0.015f, 0.3f, rate);
    reset();
  }
  void reset() {
    peaks_.reset();
    load_.reset(0.0);
    gain_ = 1.0;
  }
  void tick() { peaks_.tick(); }
  // `give` is what is lost with both sides at 0 dBFS, as 1 / (1 + 0.8 give).
  float process(float left, float right, float drive, float give) {
    const kit::Two size = kit::under(kit::size_of(kit::Two{left, right} * static_cast<double>(drive)), kit::two(3.0));
    const kit::Two drawn = load_.take(peaks_.take(size));
    const double both = 0.5 * (drawn[0] + drawn[1]);
    gain_ = 1.0 / (1.0 + give * both * both / (both + 0.25));
    return static_cast<float>(gain_);
  }
  bool rest() {
    if (load_.value()[0] + load_.value()[1] == 0.0) return true;
    process(0.0f, 0.0f, 0.0f, 0.0f);
    return false;
  }
  float gain() const { return static_cast<float>(gain_); }

 private:
  Peaks peaks_;
  Follower load_;
  double gain_ = 1.0;
};

// Two high cuts of 12 dB an octave in a row, for a top that begins at 15 kHz.
// The kit's own high cut is solved at its corner, and with that so near half
// the rate it stands up in front of it, 1 dB at 44.1 kHz. This one has the
// same poles and is solved at 12.5 kHz: at 10 kHz the level is within 0.3 dB
// of the circuit's at every rate.
class TopCut {
 public:
  void init(float rate) {
    rate_ = rate;
    fresh_ = true;
    reset();
  }
  void reset() {
    for (kit::Two& v : of_) v = kit::Two{};
  }
  void snap() { fresh_ = true; }

  // Lands in kTick samples, or at once after snap.
  void set(float hz) {
    // Two poles of a Butterworth cut, where they are in time. A corner past
    // the band keeps them inside it, and its level goes on up to flat.
    const double corner = kit::kTwoPi * static_cast<double>(hz) / rate_;
    const double turn = corner < 3.0 ? corner : 3.0;
    const double decay = std::exp(-kit::kSqrtHalf * turn);
    const double a1 = -2.0 * decay * std::cos(kit::kSqrtHalf * turn), a2 = decay * decay;
    const double at_zero = 1.0 + a1 + a2, at_top = 1.0 - a1 + a2;
    const auto level2 = [corner](double w) {
      const double f = w / corner;
      return 1.0 / (1.0 + f * f * f * f);
    };
    // The zeros, from the level at 0 Hz, at 12.5 kHz and at half the rate.
    const double w = kit::kTwoPi * 12500.0 / rate_, sine = std::sin(0.5 * w);
    const double p1 = sine * sine, p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double b0 = at_zero * at_zero, a1_2 = at_top * at_top, b1 = a1_2 * level2(kit::kPi);
    const double b2 = (level2(w) * (b0 * p0 + a1_2 * p1 - 4.0 * a2 * p2) - b0 * p0 - b1 * p1) / p2;
    const double top = std::sqrt(b1), half = 0.5 * (at_zero + top), inside = half * half + b2;
    const double n0 = 0.5 * (half + std::sqrt(inside > 0.0 ? inside : 0.0)), n2 = -b2 / (4.0 * n0);
    // As a state-variable section: its corner, its width, and how much there
    // is of the input, of the band and of the lows.
    const double g = std::sqrt(at_zero / at_top), k = 2.0 * g * (1.0 - a2) / at_zero;
    const double high = top / at_top, middle = 2.0 * g * (n0 - n2) / at_zero;
    Set next;
    next.v[0] = 1.0 / (1.0 + g * (g + k));
    next.v[1] = g * next.v[0];
    next.v[2] = g * next.v[1];
    next.v[3] = high;
    next.v[4] = middle - high * k;
    next.v[5] = 1.0 - high;
    aim(next);
  }
  void flat() {
    Set next = aim_;
    next.v[3] = 1.0, next.v[4] = next.v[5] = 0.0;
    aim(next);
  }
  void process(float* left, float* right) {
    if (left_ > 0) {
      for (int i = 0; i < 6; ++i) now_.v[i] += step_.v[i];
      if (--left_ == 0) now_ = aim_;
    }
    kit::Two x = {*left, *right};
    for (int i = 0; i < 4; i += 2) {
      const kit::Two v3 = x - of_[i + 1];
      const kit::Two v1 = now_.v[0] * of_[i] + now_.v[1] * v3;
      const kit::Two v2 = of_[i + 1] + now_.v[1] * of_[i] + now_.v[2] * v3;
      of_[i] = 2.0 * v1 - of_[i];
      of_[i + 1] = 2.0 * v2 - of_[i + 1];
      const auto still = of_[i] * of_[i] + of_[i + 1] * of_[i + 1] < 1.0e-30;
      of_[i] = still ? kit::two(0.0) : of_[i];
      of_[i + 1] = still ? kit::two(0.0) : of_[i + 1];
      x = now_.v[3] * x + now_.v[4] * v1 + now_.v[5] * v2;
    }
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

 private:
  struct Set {
    double v[6] = {0.0, 0.0, 0.0, 1.0, 0.0, 0.0};
  };
  void aim(const Set& next) {
    aim_ = next;
    left_ = fresh_ ? 1 : kTick;
    fresh_ = false;
    for (int i = 0; i < 6; ++i) step_.v[i] = (next.v[i] - now_.v[i]) / left_;
  }
  float rate_ = 48000.0f;
  Set now_, aim_, step_;
  int left_ = 0;
  bool fresh_ = true;
  kit::Two of_[4] = {};
};

// What the tape and its head let through, without any of its moods: the bump
// where a whole wave fits the head, the slope under it, and the top that goes
// where a wave gets as short as the gap. Every pass over the tape does all of
// it again, and so many times over are its decibels.
class Band {
 public:
  void init(float rate) {
    for (kit::Curve& c : curve_) c.init(rate);
    top_.init(rate);
    reset();
  }
  void reset() {
    for (kit::Section& s : of_) s.reset();
    top_.reset();
  }
  void snap() {
    for (kit::Curve& c : curve_) c.snap();
    top_.snap();
  }
  // `fast` 0 to 1; `times` is how many passes, with a fade in it: 0 is flat.
  // `low` and `high` are this strip's own errors.
  void set(float fast, float times, float low, float high) {
    if (!(times > 0.0f)) {
      for (kit::Curve& c : curve_) c.flat();
      top_.flat();
      return;
    }
    // A wave of 6 cm: 45 Hz past the head at the slow speed, 90 at the fast.
    const float bump = kit::lerp(1.0f, 0.8f, fast) * kBump * std::sqrt(times) * kit::min(1.0f, std::sqrt(times));
    curve_[0].bell(45.0f * std::exp2(fast) * low, bump, 0.85f);
    curve_[1].low_cut(28.0f * low * std::sqrt(std::sqrt(times)), 0.8f);
    // Two cuts in a row, set so that 3 dB for each pass are gone at `top`, and
    // a little more for each copy of a copy: more of that at the fast speed,
    // whose top is the longer one.
    const float top = kSlowTop * std::exp2(fast * kFasterTop) * high;
    const float lost = std::pow(10.0f, 0.15f * times * (1.0f + (0.02f + 0.05f * fast) * kit::max(times - 1.0f, 0.0f))) - 1.0f;
    const float at = top / std::sqrt(std::sqrt(lost));
    top_.set(at);
  }
  void process(float* left, float* right) {
    for (int i = 0; i < 2; ++i) {
      curve_[i].tick();
      of_[i].process(left, right, curve_[i]);
    }
    top_.process(left, right);
  }

 private:
  static constexpr float kBump = 1.8f;
  static constexpr float kSlowTop = 8200.0f;  // 3 dB down after one pass
  static constexpr float kFasterTop = 0.96f;  // and 15 kHz at the fast speed, with all that lies behind

  kit::Curve curve_[2];
  kit::Section of_[2];
  TopCut top_;
};

}  // namespace cassette_desk_dsp
}  // namespace livemix
