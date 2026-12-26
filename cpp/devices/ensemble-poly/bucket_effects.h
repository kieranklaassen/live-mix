#pragma once

// The three effects at the end of the instrument. They are three ways to wire
// one bucket line (kit/bucket.h), as a panel with three buttons and a single
// row of capacitors behind it would have them:
//
//   Chorus    one line of 5 ms, swept by a slow triangle. It is added to the
//             sound on the left and taken away from it on the right, so it is
//             wide in a room and gone when the two sides are added up.
//   Phase     one line so short that it is a comb with a few teeth, swept
//             slowly with its end fed back into its start. A
//             second line follows it on the right. Nearly in the middle, and
//             it stays when the sides are added up.
//   Ensemble  three lines and nothing beside them, each swept by a slow and a
//             quick oscillator, a third of a turn apart from the next. What
//             one line adds to the pitch the two others take away, so the
//             pitch stands still in the middle and the sides differ.
//
// `amount` is how much of it is heard and how far it moves, and at none the
// sound goes through untouched. A change of effect fades the lines out, wires
// them anew and fades them in.

#include "../../kit/bucket.h"
#include "../../kit/kit.h"

namespace livemix {
namespace ensemble_poly_detail {

class BucketEffects {
 public:
  enum Kind : int { kNone = 0, kChorus, kPhase, kEnsemble };

  void prepare(float sample_rate, int control_samples) {
    rate_ = sample_rate;
    control_seconds_ = static_cast<float>(control_samples) / sample_rate;
    line_.prepare(sample_rate, control_samples, 0x5EA7u);
    line_.set_stages(1024);
    line_.set_bend(0.15f);
    amount_.set_time(0.012f, sample_rate / static_cast<float>(control_samples));
    for (kit::LinearRamp& gain : gain_) {
      gain.length = control_samples;
      gain.snap(0.0f);
    }
    for (kit::OnePole& low : low_) {
      low.reset();
      low.set_cutoff(170.0f, sample_rate);
    }
    for (kit::OnePole& dull : dull_) {
      dull.reset();
      dull.set_cutoff(1500.0f, sample_rate);
    }
    kind_ = wanted_ = kNone;
    fade_ = 0.0f;
    wait_ = 0.0f;
    slow_ = 0.0f;
    quick_ = 0.0f;
  }

  void set(int kind, float amount) {
    wanted_ = kind;
    amount_.set_target(amount);
  }

  // Before the first note after a sleep: what was set is there already.
  void wake() {
    line_.reset();
    for (kit::OnePole& low : low_) low.reset();
    for (kit::OnePole& dull : dull_) dull.reset();
    amount_.snap(amount_.target);
    kind_ = wanted_;
    fade_ = 1.0f;
    wait_ = 0.0f;
    wire();
    control();
    for (kit::LinearRamp& gain : gain_) gain.snap(gain.target);
  }

  // Once a control period.
  void control() {
    const float amount = amount_.next();
    if (kind_ != wanted_) {
      if (fade_ > 0.0f) {
        fade_ = kit::max(fade_ - control_seconds_ * (1.0f / kFadeSeconds), 0.0f);
        wait_ = kFillSeconds;
      } else if (wait_ > 0.0f) {
        wait_ -= control_seconds_;  // until the last of it has rung out
      } else {
        kind_ = wanted_;
        wait_ = kFillSeconds;
        wire();
      }
    } else if (wait_ > 0.0f) {
      wait_ -= control_seconds_;  // the line still holds what the last wiring put in
    } else if (fade_ < 1.0f) {
      fade_ = kit::min(fade_ + control_seconds_ * (1.0f / kFadeSeconds), 1.0f);
    }
    switch (kind_) {
      case kChorus: chorus(amount); break;
      case kPhase: phase(amount); break;
      case kEnsemble: ensemble(amount); break;
      default: aim(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f); break;
    }
  }

  void process(float x, float* left, float* right) {
    const float dry = gain_[kDry].next() * x;
    if (kind_ == kNone) {  // nothing is wired: the line stands still
      *left = *right = dry;
      return;
    }
    const float into = into_ * x + gain_[kBack].next() * line_.tap(0);
    line_.process(into);
    const float a = line_.tap(0) * out_of_;
    const float b = line_.tap(1) * out_of_;
    const float c = line_.tap(2) * out_of_;
    const float middle = gain_[kMiddle].next() * b;
    const float near = gain_[kNear].next();
    const float wet_left = near * a + middle;
    const float wet_right =
        gain_[kTurned].next() * a + gain_[kFarRight].next() * b + near * c * keeps_c_ + middle;
    // Chorus and phase leave the bottom to the voices, which stand in the middle.
    const float thin = gain_[kThin].next();
    // What the buckets of an ensemble lose of the top is made up for after them,
    // and a little more: that is the bow in it.
    const float bow = gain_[kBow].next();
    *left = dry + wet_left - thin * low_[0].lowpass(wet_left) + bow * (wet_left - dull_[0].lowpass(wet_left));
    *right = dry + wet_right - thin * low_[1].lowpass(wet_right) + bow * (wet_right - dull_[1].lowpass(wet_right));
  }

  // Where the slow sweep is, 0 to 1, for a display.
  float sweep() const { return slow_; }
  int kind() const { return kind_; }

 private:
  // The lines are fed low, where the buckets are straight: a chord comes out of
  // them as the chord that went in.
  static constexpr float kInto = 0.4f;
  static constexpr float kFadeSeconds = 0.018f;
  static constexpr float kFillSeconds = 0.012f;

  static float triangle(float turns) {
    turns -= std::floor(turns);
    return turns < 0.5f ? 4.0f * turns - 1.0f : 3.0f - 4.0f * turns;
  }

  void turn(float slow_hz, float quick_hz) {
    slow_ += slow_hz * control_seconds_;
    quick_ += quick_hz * control_seconds_;
    slow_ -= std::floor(slow_);
    quick_ -= std::floor(quick_);
  }

  // What holds for as long as an effect is wired. Phase wants a quick clock.
  void wire() {
    for (kit::OnePole& low : low_) low.reset();
    line_.set_stages(kind_ == kPhase ? 512 : 1024);
    line_.set_tone(kind_ == kPhase ? 12000.0f : kind_ == kChorus ? 9000.0f : 7500.0f);
    // Phase feeds itself, so less goes in.
    into_ = kind_ == kPhase ? 0.6f * kInto : kInto;
    out_of_ = 1.0f / into_;
    keeps_c_ = kind_ == kEnsemble ? 1.0f : 0.0f;
  }

  void chorus(float amount) {
    turn(0.42f + 0.4f * amount, 0.0f);
    const float swing = (0.5f + 1.9f * amount) * triangle(slow_);
    line_.set_delay(0.001f * (5.2f + swing));
    const float wet = heard() * std::sqrt(amount) * 0.7f;
    const float whole = 1.0f / std::sqrt(1.0f + 0.8f * wet * wet);
    aim(whole, 0.0f, wet * whole, -wet * whole, 0.0f, 0.0f, 0.85f);
  }

  void phase(float amount) {
    turn(0.11f + 0.16f * amount, 0.0f);
    // In octaves, so that it spends as long among the low teeth as the high.
    const float reach = 0.8f + 0.4f * amount;
    const float here = triangle(slow_), there = triangle(slow_ - 0.035f);
    line_.set_delay(0, 0.00042f * std::exp2(reach * here));
    line_.set_delay(1, 0.00042f * std::exp2(reach * there));
    line_.set_delay(2, 0.00042f);
    // What comes round is as large as it must be to leave nothing at a notch.
    const float round = 0.12f + 0.46f * amount;
    const float wet = heard() * std::sqrt(amount) * (1.0f + round);
    const float whole = 1.0f / (1.0f + 0.95f * wet);
    aim(whole, heard() * round, wet * whole, 0.0f, 0.0f, wet * whole, 0.0f);
  }

  void ensemble(float amount) {
    turn(0.59f, 6.1f);
    const float slow = 0.3f + 0.5f * amount;  // ms
    const float quick = 0.03f + 0.075f * amount;
    for (int t = 0; t < 3; ++t) {
      const float third = static_cast<float>(t) * (1.0f / 3.0f);
      const float swing = slow * kit::SineTable::lookup(slow_ + third) +
                          quick * kit::SineTable::lookup(quick_ + third);
      line_.set_delay(t, 0.001f * (6.4f + swing));
    }
    // Amount moves the players apart. At first all are heard through the middle
    // line; then each side gets one of its own, and the middle one only holds
    // them together: no partial can go out on a side, and none stands turned
    // over for long. The bottom is alike in all three and stays in the middle.
    const float cross = 0.25f * kit::min(amount * (1.0f / 0.15f), 1.0f) * heard();
    const float wet = kit::SineTable::lookup(cross);
    const float dry = kit::SineTable::cos_lookup(cross);
    const float own = 0.96f * kit::SineTable::lookup(0.25f * amount);
    aim(dry, 0.0f, own * wet, 0.0f, (1.0f + 0.14f * amount - own) * wet, 0.0f, 0.0f, 1.1f * amount);
  }

  void aim(float dry, float back, float near, float turned, float middle,
           float far_right, float thin, float bow = 0.0f) {
    const float to[kGains] = {dry, back, near, turned, middle, far_right, thin, bow};
    for (int i = 0; i < kGains; ++i) gain_[i].set_target(to[i]);
  }

  // The fade with its corners rounded.
  float heard() const { return fade_ * fade_ * (3.0f - 2.0f * fade_); }

  // Gains from the sound and from the three taps to the two sides.
  enum Gain : int {
    kDry = 0,
    kBack,      // first tap to where the line begins
    kNear,      // first tap to the left; third to the right, where there are three
    kTurned,    // first tap to the right
    kMiddle,    // second tap to both
    kFarRight,  // second tap to the right alone
    kThin,      // how much of the lows is taken off what comes out of the lines
    kBow,       // how much more of the top
    kGains,
  };

  kit::BucketLine<2048, 3> line_;
  kit::OnePole low_[2];
  kit::OnePole dull_[2];
  kit::Smoother amount_;
  kit::LinearRamp gain_[kGains];
  float rate_ = 48000.0f;
  float control_seconds_ = 0.001f;
  int kind_ = kNone;
  int wanted_ = kNone;
  float keeps_c_ = 0.0f;
  float into_ = kInto;
  float out_of_ = 1.0f / kInto;
  float fade_ = 0.0f;  // how much of the wiring is heard while it changes
  float wait_ = 0.0f;
  float slow_ = 0.0f;
  float quick_ = 0.0f;
};

}  // namespace ensemble_poly_detail
}  // namespace livemix
