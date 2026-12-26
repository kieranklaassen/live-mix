#pragma once

// The equaliser of this desk: coils and capacitors switched into the way of
// the amplifier, so that what is turned up here is what the pair behind it has
// to carry.
//
//   low cut   18 dB an octave: a coil between two capacitors
//   low       a shelf that dips over its corner before it lifts
//   high      a slow shelf at 12 kHz
//   middle    a coil and a capacitor in series: wide low down, narrower
//             higher up, and wider for a small move than for a large one
//
// All of it stands before the first iron, which so is not filled by what the
// cut takes away. None of it bends the wave, so it runs at the device's own
// rate.
//
// The coil of the middle gives way to what is loud: coil_bell.h.

#include <initializer_list>

#include "../../kit/desk.h"
#include "coil_bell.h"
#include "one_pole.h"

namespace livemix {
namespace iron_desk {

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

// The whole of it. A band at rest is not run.
class Coils {
 public:
  static constexpr int kEvery = 32;  // device samples between two looks at the knobs

  void init(float sample_rate) {
    const float looks = sample_rate / kEvery;
    for (Turn* turn : {&low_db_, &middle_db_, &high_db_}) turn->init(0.012f, looks), turn->set(0.0f, false);
    for (Turn* turn : {&cut_at_, &low_at_, &middle_at_}) turn->init(0.02f, looks);
    cut_share_.init(0.012f, looks), cut_share_.set(0.0f, false), cut_at_.set(std::log2(kLowCutHz[1]), false);
    set_low_cut(0, false), set_low_at(1, false), set_middle_at(2, false);
    rate_ = sample_rate;
    for (int s = 0; s < 2; ++s) {
      for (kit::Curve* curve : {&cut_two_[s], &low_[s], &high_[s]}) curve->init(sample_rate);
    }
    middle_.init(sample_rate);
    reset();
  }

  // Everything forgotten and every knob where it points.
  void reset() {
    for (Turn* turn : {&low_db_, &middle_db_, &high_db_, &cut_share_, &cut_at_, &low_at_, &middle_at_}) turn->land();
    for (kit::Section* section : {&cut_two_of_, &low_of_, &high_of_}) section->reset();
    cut_one_.reset();
    middle_.reset();
    for (int s = 0; s < 2; ++s) {
      for (kit::Curve* curve : {&cut_two_[s], &low_[s], &high_[s]}) curve->snap();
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

  // Once a device sample. `heat` is how hot the coil of the middle is run.
  void tick(float* left, float* right, const kit::Heat& heat) {
    if (clock_ == 0) look();
    if (++clock_ == kEvery) clock_ = 0;
    if (cut_on_) {
      const Two x = {*left, *right}, over = x - cut_one_.under(x);
      float a = static_cast<float>(over[0]), b = static_cast<float>(over[1]);
      run(cut_two_, &cut_two_of_, &a, &b);
      *left += cut_mix_ * (a - *left);
      *right += cut_mix_ * (b - *right);
      cut_mix_ += cut_step_;
    }
    if (low_on_) run(low_, &low_of_, left, right);
    if (high_on_) run(high_, &high_of_, left, right);
    if (middle_on_) middle_.process(left, right, heat);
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
        if (cut_fresh_) cut_two_[s].snap();
        cut_one_.set_side(s, hz * lows_off_[s], rate_);
        cut_two_[s].low_cut(hz * lows_off_[s], 1.0f);
      }
      cut_fresh_ = false;
    }
    cut_one_.still();
    // The share goes in straight lines from look to look.
    cut_mix_ = cut_share_.now();
    const bool cut_fades = cut_share_.moving();
    cut_step_ = cut_fades ? (cut_share_.next() - cut_mix_) * (1.0f / kEvery) : 0.0f;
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
    if (!stays(cut_mix_ > 0.0f, cut_fades, &cut_on_, &cut_last_)) cut_one_.reset(), cut_two_of_.reset();
    if (!stays(low_db_.now() != 0.0f, low_db_.moving(), &low_on_, &low_last_)) low_of_.reset();
    if (!stays(middle_db_.now() != 0.0f, middle_db_.moving(), &middle_on_, &middle_last_)) middle_.reset(), middle_.landed();
    if (!stays(high_db_.now() != 0.0f, high_db_.moving(), &high_on_, &high_last_)) high_of_.reset();
  }

  Turn low_db_, middle_db_, high_db_, cut_share_, cut_at_, low_at_, middle_at_;
  // [left or right]
  kit::Curve cut_two_[2], low_[2], high_[2];
  kit::Section cut_two_of_, low_of_, high_of_;
  OnePole cut_one_;
  CoilBell middle_;
  float rate_ = 48000.0f;
  float lows_off_[2] = {1.0f, 1.0f}, highs_off_[2] = {1.0f, 1.0f};
  bool fresh_ = true, cut_fresh_ = true;
  bool cut_on_ = false, low_on_ = false, middle_on_ = false, high_on_ = false;
  bool cut_last_ = false, low_last_ = false, middle_last_ = false, high_last_ = false;
  float cut_mix_ = 0.0f, cut_step_ = 0.0f;
  int clock_ = 0;
};

}  // namespace iron_desk
}  // namespace livemix
