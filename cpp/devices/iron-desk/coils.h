#pragma once

// The equaliser of this desk: coils and capacitors switched into the way of
// the amplifier, at twice the device's rate and inside its chain, so that
// what is turned up here is what the pair behind it has to carry.
//
//   low cut   18 dB an octave: a coil between two capacitors
//   low       a shelf that dips over its corner before it lifts
//   middle    a coil and a capacitor in series: wide low down, narrower
//             higher up, and wider for a small move than for a large one
//   high      a slow shelf at 12 kHz
//
// The coil of the middle is wound on a small core. A large boost of a loud
// sound is a large current in it, and the core gives way: the coil loses
// inductance and takes on losses, so what is loud is boosted less, wider and a
// little higher. Most of that follows the level of late and only a little the
// wave itself, so it holds a sound without roughening it. That is why it can
// be turned far.

#include <initializer_list>

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

constexpr float kLowHz[4] = {35.0f, 60.0f, 110.0f, 220.0f};
constexpr float kMiddleHz[6] = {360.0f, 700.0f, 1600.0f, 3200.0f, 4800.0f, 7200.0f};
constexpr float kLowCutHz[5] = {0.0f, 50.0f, 80.0f, 160.0f, 300.0f};
constexpr float kHighHz = 12000.0f;

// A number that a hand or a switch moves, looked at on a control clock: it
// covers 63 % of the way in `seconds` and then stands exactly.
class Turn {
 public:
  void init(float seconds, float looks_a_second) { smooth_.set_time(seconds, looks_a_second); }
  void set(float value, bool primed) { smooth_.set(value, primed); }
  void land() { smooth_.snap(smooth_.target); }
  bool moving() const { return !smooth_.settled(); }
  // Within a thousandth it is there: no glide worth hearing is left.
  float next() {
    smooth_.next();
    const float left = smooth_.target - smooth_.value;
    if (left < 0.001f && left > -0.001f) land();
    return smooth_.value;
  }
  float now() const { return smooth_.value; }
  float target() const { return smooth_.target; }

 private:
  kit::Smoother smooth_;
};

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
  static constexpr double kAtOnce = 0.05;                // of the loss, with the wave
  static constexpr float kSlowly = 1.0f, kMost = 3.0f;  // and with the level of late
  static constexpr double kLoss = 0.6;                   // how much of it is resistance
  static constexpr int kLook = 32;
  static constexpr int kGlide = 64;  // samples a new setting takes

  void init(float rate) {
    rate_ = rate;
    come_ = 1.0f - std::exp(-kLook / (0.009f * rate));
    go_ = 1.0f - std::exp(-kLook / (0.16f * rate));
    reset();
  }
  void reset() {
    coil_ = capacitor_ = current_ = Two{};
    heard_ = warm_ = warmer_ = Two{};
    held_ = slow_ = 0.0f;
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
    fall_ = 1.0f / (0.05f * rate_);
    if (fresh_) {
      now_ = aim_;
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
    if (left_ > 0) {
      if (--left_ == 0) {
        now_ = aim_;
      } else {
        now_.g += step_.g, now_.resist += step_.resist, now_.add += step_.add, now_.fill += step_.fill;
      }
    }
    // How much of its inductance the coil has lost to the current it carried
    // a moment ago, which goes with what the boost adds.
    const Two bent = current_ * now_.add * now_.fill * static_cast<double>(heat.in);
    const Two power = bent * bent;
    heard_ += power;
    if (++clock_ == kLook) look();
    warm_ += warmer_;
    const Two lost = kit::under(kAtOnce * power, two(0.5)) + warm_;
    const Two gl = now_.g * (1.0 + lost);
    const Two current = (coil_ + gl * (x - capacitor_)) / (1.0 + gl * (now_.resist * (1.0 + kLoss * warm_) + now_.g));
    const Two rise = now_.g * current;
    coil_ = settle(2.0 * current - coil_);
    capacitor_ = settle(capacitor_ + 2.0 * rise);
    current_ = current;
    x += now_.add * current;
    const float most = static_cast<float>(lost[0] > lost[1] ? lost[0] : lost[1]);
    held_ = most > held_ ? most : flush_denormal(held_ - held_ * fall_);
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

  // The most the coil has given way of late, in parts of its inductance.
  float given() const { return held_; }

 private:
  // The level of late: up in some ten milliseconds, back in a sixth of a
  // second. Both sides share it, so a boost does not lean to one.
  void look() {
    clock_ = 0;
    const float power = static_cast<float>(heard_[0] > heard_[1] ? heard_[0] : heard_[1]) * (1.0f / kLook);
    slow_ = flush_denormal(slow_ + (power - slow_) * (power > slow_ ? come_ : go_));
    heard_ = Two{};
    warmer_ = (two(kit::min(kSlowly * slow_, kMost)) - warm_) * (1.0 / kLook);
  }
  static Two settle(Two x) { return kit::size_of(x) < 1.0e-15 ? two(0.0) : x; }

  struct Parts {
    Two g = {}, resist = {1.0, 1.0}, add = {}, fill = {};
  };

  float rate_ = 96000.0f, fall_ = 0.0f, held_ = 0.0f;
  Parts now_, aim_, step_;
  int left_ = 0;
  bool fresh_ = true;
  Two coil_ = {}, capacitor_ = {}, current_ = {};
  Two heard_ = {}, warm_ = {}, warmer_ = {};
  float slow_ = 0.0f, come_ = 0.0f, go_ = 0.0f;
  int clock_ = 0;
};

// The whole of it. A band at rest is not run.
class Coils {
 public:
  static constexpr int kEvery = 32;  // device samples between two looks at the knobs

  void init(float sample_rate) {
    const float looks = sample_rate / kEvery, rate = 2.0f * sample_rate;
    for (Turn* turn : {&low_db_, &middle_db_, &high_db_}) turn->init(0.012f, looks), turn->set(0.0f, false);
    for (Turn* turn : {&cut_at_, &low_at_, &middle_at_}) turn->init(0.02f, looks);
    cut_share_.init(0.012f, looks), cut_share_.set(0.0f, false), cut_at_.set(std::log2(kLowCutHz[1]), false);
    set_low_cut(0, false), set_low_at(1, false), set_middle_at(2, false);
    for (int s = 0; s < 2; ++s) {
      for (kit::Curve* curve : {&cut_one_[s], &cut_two_[s], &low_[s], &high_[s]}) curve->init(rate);
    }
    middle_.init(rate);
    reset();
  }

  // Everything forgotten and every knob where it points.
  void reset() {
    for (Turn* turn : {&low_db_, &middle_db_, &high_db_, &cut_share_, &cut_at_, &low_at_, &middle_at_}) turn->land();
    for (kit::Section* section : {&cut_one_of_, &cut_two_of_, &low_of_, &high_of_}) section->reset();
    middle_.reset();
    for (int s = 0; s < 2; ++s) {
      for (kit::Curve* curve : {&cut_one_[s], &cut_two_[s], &low_[s], &high_[s]}) curve->snap();
    }
    fresh_ = true;
    clock_ = 0;
  }

  // Out of rest the cut stands at its corner at once and is faded in, so that
  // it does not sweep through what it is to leave alone.
  void set_low_cut(int at, bool primed) {
    cut_share_.set(at > 0 ? 1.0f : 0.0f, primed);
    if (at > 0) cut_at_.set(std::log2(kLowCutHz[at]), primed && cut_on_);
    if (at > 0 && !cut_on_) cut_fresh_ = true;
  }
  void set_low(float db, bool primed) { low_db_.set(db, primed); }
  void set_low_at(int at, bool primed) { low_at_.set(std::log2(kLowHz[at]), primed); }
  void set_middle(float db, bool primed) { middle_db_.set(db, primed); }
  void set_middle_at(int at, bool primed) { middle_at_.set(std::log2(kMiddleHz[at]), primed); }
  void set_high(float db, bool primed) { high_db_.set(db, primed); }
  void set_strip(const kit::StripTolerance& own) {
    for (int s = 0; s < 2; ++s) lows_off_[s] = own.side[s].low_corner, highs_off_[s] = own.side[s].high_corner;
    fresh_ = true;
  }

  // Once a device sample, before the two of process().
  void tick() {
    if (clock_ == 0) look();
    if (++clock_ == kEvery) clock_ = 0;
  }

  void process(float* left, float* right, const kit::Heat& heat) {
    if (cut_on_) {
      float a = *left, b = *right;
      run(cut_one_, &cut_one_of_, &a, &b);
      run(cut_two_, &cut_two_of_, &a, &b);
      *left += cut_mix_ * (a - *left);
      *right += cut_mix_ * (b - *right);
      cut_mix_ += cut_step_;
    }
    if (low_on_) run(low_, &low_of_, left, right);
    if (middle_on_) middle_.process(left, right, heat);
    if (high_on_) run(high_, &high_of_, left, right);
  }

  bool at_rest() const { return !(cut_on_ || low_on_ || middle_on_ || high_on_); }
  float given() const { return middle_on_ ? middle_.given() : 0.0f; }

 private:
  static void run(kit::Curve* curve, kit::Section* section, float* left, float* right) {
    curve[0].tick();
    curve[1].tick();
    section->process(left, right, curve[0], curve[1]);
  }

  // A band is taken out one look after its curve has come to rest, when the
  // glide to nothing is over, and its memory with it.
  static bool stays(bool wanted, bool moving, bool* on, bool* last) {
    const bool busy = wanted || moving;
    const bool was = *on;
    *on = busy || *last;
    *last = busy;
    return *on || was;
  }

  void look() {
    const bool cut_moves = cut_at_.moving() || fresh_;
    const bool low_moves = low_db_.moving() || low_at_.moving() || fresh_;
    const bool middle_moves = middle_db_.moving() || middle_at_.moving() || fresh_;
    const bool high_moves = high_db_.moving() || fresh_;
    if (cut_moves || cut_fresh_) {
      const float hz = std::exp2(cut_at_.next());
      for (int s = 0; s < 2; ++s) {
        if (cut_fresh_) cut_one_[s].snap(), cut_two_[s].snap();
        cut_one_[s].one_pole_low_cut(hz * lows_off_[s]);
        cut_two_[s].low_cut(hz * lows_off_[s], 1.0f);
      }
      cut_fresh_ = false;
    }
    // The share goes in straight lines from look to look.
    cut_mix_ = cut_share_.now();
    const bool cut_fades = cut_share_.moving();
    cut_step_ = cut_fades ? (cut_share_.next() - cut_mix_) * (0.5f / kEvery) : 0.0f;
    if (low_moves) {
      const float db = low_db_.next(), hz = std::exp2(low_at_.next());
      for (int s = 0; s < 2; ++s) {
        if (!low_on_) low_[s].snap();
        low_[s].low_shelf(hz * lows_off_[s], db, 1.05f);
      }
    }
    if (middle_moves) {
      const float db = middle_db_.next(), hz = std::exp2(middle_at_.next());
      for (int s = 0; s < 2; ++s) middle_.set(s, hz * (hz < 1000.0f ? lows_off_[s] : highs_off_[s]), db);
      middle_.landed();
    }
    if (high_moves) {
      const float db = high_db_.next();
      for (int s = 0; s < 2; ++s) high_[s].high_shelf(kHighHz * highs_off_[s], db, 0.6f);
    }
    fresh_ = false;
    if (!stays(cut_mix_ > 0.0f, cut_fades, &cut_on_, &cut_last_)) cut_one_of_.reset(), cut_two_of_.reset();
    if (!stays(low_db_.now() != 0.0f, low_db_.moving(), &low_on_, &low_last_)) low_of_.reset();
    if (!stays(middle_db_.now() != 0.0f, middle_db_.moving(), &middle_on_, &middle_last_)) middle_.reset(), middle_.landed();
    if (!stays(high_db_.now() != 0.0f, high_db_.moving(), &high_on_, &high_last_)) high_of_.reset();
  }

  Turn low_db_, middle_db_, high_db_, cut_share_, cut_at_, low_at_, middle_at_;
  // [left or right]
  kit::Curve cut_one_[2], cut_two_[2], low_[2], high_[2];
  kit::Section cut_one_of_, cut_two_of_, low_of_, high_of_;
  CoilBell middle_;
  float lows_off_[2] = {1.0f, 1.0f}, highs_off_[2] = {1.0f, 1.0f};
  bool fresh_ = true, cut_fresh_ = true;
  bool cut_on_ = false, low_on_ = false, middle_on_ = false, high_on_ = false;
  bool cut_last_ = false, low_last_ = false, middle_last_ = false, high_last_ = false;
  float cut_mix_ = 0.0f, cut_step_ = 0.0f;
  int clock_ = 0;
};

}  // namespace iron_desk
}  // namespace livemix
