#pragma once

// The compressor of the Channel Strip: one gain for both sides, worked out in
// decibels ahead of the sound it turns down.
//
// The curve. Over the threshold the output rises by `slope` dB for each dB
// that comes in. Behaviour moves that slope along one line: 0.72 (easy, with
// a knee 18 dB wide), 0.12 half way (hard, a knee of 5), nothing a little
// after, and on to -1, where what comes in 10 dB louder goes out 10 dB
// softer than what lies at the threshold. There a hit ducks itself and
// swells up as it dies.
//
// The ear. The same resistor that slows the attack smooths what the detector
// reads. So a quick attack reads each peak, and a slow one the average over
// two fifths of its time: a drum's tip passes, a bass note does not. Both read
// a steady sine alike.
//
// It holds before it lets go. For the first part of the release, half of it
// and 28 ms at most, the highest level just read still counts: a wave between
// two of its peaks, or a chord between two of its beats, is as loud as at the
// peak. Without this a quick attack follows the beating of the notes and the
// gain itself makes dirt, 26 dB under a chord; with it the dirt is at 54.
//
// It is in no hurry over little. With less than 2 dB to go it takes its time,
// up to eight times what is set, so a sound that wavers does not shake the
// gain, and a hit is still met at once. On the way down the quickest attacks
// have none of this.
//
// The way back. Behind the capacitor that the gain follows lies a larger
// one, filled through it and slow to empty. After one hit the gain is back
// in the time set. After a long loud passage half of what was held comes
// back that fast, and the rest four times as slowly, so a dense mix is held
// and not pumped.
//
// What is lost is given back by a fixed gain, read off the curve for a sound
// of -12 dBFS: four fifths of what such a sound loses, and never so much that
// a sound at the threshold leaves over -8 dBFS.
//
// The dB arithmetic runs some 6000 times a second on its own clock, on the
// highest peak since the last time, and the gain is a straight line between.
// Cost: 6 ns a sample.

#include "../../kit/kit.h"

namespace livemix {
namespace channel_strip {

class Squeeze {
 public:
  void init(float rate) {
    period_ = kit::clamp_int(static_cast<int>(rate / 6000.0f + 0.5f), 1, 64);
    tick_rate_ = rate / static_cast<float>(period_);
    threshold_.set_time(0.005f, tick_rate_);
    behaviour_.set_time(0.005f, tick_rate_);
    rest();
  }

  // Nothing sounds: the gain is what the settings ask for, at once.
  void rest() {
    threshold_.snap(threshold_.target);
    behaviour_.snap(behaviour_.target);
    draw();
    power_ = 0.0f;
    loudest_ = sum_ = 0.0f;
    count_ = 0;
    held_ = store_ = 0.0f;
    level_ = highest_ = kFloorDb;
    for (float& top : tops_) top = kFloorDb;
    slot_at_ = in_slot_ = 0;
    gain_ = target_ = kit::db_to_gain(make_up_);
    step_ = 0.0f;
  }

  // Up to 0 dBFS, where the compressor is out: over the last 3 dB the
  // threshold runs away from any sound.
  void set_threshold(float db, bool glide) { threshold_.set(db + 5.0f * kit::max(db + 3.0f, 0.0f), glide); }
  void set_behaviour(float value, bool glide) { behaviour_.set(value, glide); }
  void set_attack(float ms) {
    // From peaks under half a millisecond to the average over 10.
    average_ = kit::clamp(std::log2(ms * 2.0f) / std::log2(20.0f), 0.0f, 1.0f);
    smooth_ = kit::time_to_coeff(average_ * 0.0004f * ms, tick_rate_);
    attack_ = 1.0f - kit::time_to_coeff(0.001f * ms, tick_rate_);
  }
  void set_release(float ms) {
    const float hold = kit::min(0.5f * ms, kLongestHoldMs);
    slot_ = kit::clamp_int(static_cast<int>(0.001f * hold * tick_rate_ / static_cast<float>(kSlots - 1) + 0.5f), 1, 4096);
    release_ = 1.0f - kit::time_to_coeff(0.001f * (ms - hold), tick_rate_);
    fill_ = 1.0f - kit::time_to_coeff(0.4f + 0.003f * ms, tick_rate_);
    empty_ = 1.0f - kit::time_to_coeff(0.004f * ms, tick_rate_);
  }

  // How the output rises with the input over the threshold, in dB for a dB.
  static float slope_of(float behaviour) {
    const float past = kit::max(behaviour - 0.5f, 0.0f);
    return 0.72f - 1.2f * behaviour - 2.08f * past * past;
  }
  static float knee_of(float behaviour) { return 3.0f + 15.0f * (1.0f - behaviour) * (1.0f - behaviour); }

  // The dB taken from a steady sound of `level` dBFS (a sine's peak).
  static float taken(float level, float threshold, float slope, float knee) {
    const float over = level - threshold;
    float into = over;
    if (2.0f * over <= -knee) return 0.0f;
    if (2.0f * over < knee) into = (over + 0.5f * knee) * (over + 0.5f * knee) / (2.0f * knee);
    // The part that turns down has an end: 54 dB, and upside down 36, so a
    // sound that stays loud is held low and not shut off.
    const float most = 54.0f + 18.0f * kit::min(slope, 0.0f), easy = 0.6f * most;
    const float asked = (1.0f - slope) * into;
    return asked < easy ? asked : easy + (most - easy) * kit::fast_tanh((asked - easy) / (most - easy));
  }
  static float make_up_of(float threshold, float slope, float knee) {
    const float lost = 0.8f * taken(kUsual, threshold, slope, knee);
    return kit::max(kit::min(lost, -8.0f - threshold), 0.0f);
  }

  // One sample of what it listens to; gives the gain for the sample beside it.
  float process(float left, float right) {
    const float l = left * left, r = right * right;
    const float power = l > r ? l : r;
    if (power > loudest_) loudest_ = power;
    sum_ += power;
    gain_ += step_;
    if (++count_ >= period_) tick();
    return gain_;
  }

  float taking() const { return held_; }   // dB, 0 and up
  float level() const { return level_; }   // dBFS as it reads it
  bool settled() const { return held_ < 0.02f; }

 private:
  static constexpr float kUsual = -12.0f;  // dBFS: the sound whose level is given back
  static constexpr float kFloorDb = -100.0f;
  static constexpr float kLongestHoldMs = 28.0f;
  static constexpr int kSlots = 8;

  void draw() {
    slope_ = slope_of(behaviour_.value);
    knee_ = knee_of(behaviour_.value);
    make_up_ = make_up_of(threshold_.value, slope_, knee_);
  }

  // How fast it goes with so many dB before it.
  static float pace(float gap) { return kit::min(0.12f + 0.2f * gap * gap, 1.0f); }

  // The highest level of the last while: a wave between two of its peaks, or
  // a chord between two of its beats, is as loud as at the peak.
  float hold_top(float level) {
    if (level > tops_[slot_at_]) tops_[slot_at_] = level;
    if (level > highest_) highest_ = level;
    if (++in_slot_ >= slot_) {
      in_slot_ = 0;
      slot_at_ = (slot_at_ + 1) & (kSlots - 1);
      tops_[slot_at_] = level;
      highest_ = level;
      for (const float top : tops_) highest_ = top > highest_ ? top : highest_;
    }
    return highest_;
  }

  void tick() {
    const float mean = 2.0f * sum_ / static_cast<float>(count_);
    const float read = kit::lerp(loudest_, mean, average_);
    power_ = flush_denormal(read + (power_ - read) * smooth_);
    loudest_ = sum_ = 0.0f;
    count_ = 0;
    level_ = power_ > 1.0e-10f ? 10.0f * std::log10(power_) : kFloorDb;

    if (!threshold_.settled() || !behaviour_.settled()) {
      threshold_.next();
      behaviour_.next();
      draw();
    }
    const float top = hold_top(level_);
    const float want = taken(top, threshold_.value, slope_, knee_);
    const float now = taken(kit::lerp(top, level_, average_), threshold_.value, slope_, knee_);
    if (now > held_) {
      held_ += (now - held_) * attack_ * kit::lerp(1.0f, pace(now - held_), average_);
    } else {
      const float floor = kit::min(kit::max(want, 0.5f * store_), held_);
      held_ += (floor - held_) * release_ * (want > 0.0f ? pace(held_ - floor) : 1.0f);
      if (held_ < 1.0e-6f) held_ = 0.0f;
    }
    store_ += (held_ - store_) * (held_ > store_ ? fill_ : empty_);
    if (store_ < 1.0e-6f) store_ = 0.0f;

    gain_ = target_;
    target_ = kit::db_to_gain(make_up_ - held_);
    step_ = (target_ - gain_) / static_cast<float>(period_);
  }

  int period_ = 8, count_ = 0;
  float tick_rate_ = 6000.0f;
  kit::Smoother threshold_, behaviour_;
  float slope_ = 0.5f, knee_ = 12.0f, make_up_ = 0.0f;
  float attack_ = 1.0f, release_ = 0.01f, fill_ = 0.0f, empty_ = 0.0f, average_ = 0.0f, smooth_ = 0.0f;
  float tops_[kSlots] = {}, highest_ = kFloorDb;
  int slot_ = 1, slot_at_ = 0, in_slot_ = 0;
  float power_ = 0.0f, loudest_ = 0.0f, sum_ = 0.0f;
  float held_ = 0.0f, store_ = 0.0f, level_ = kFloorDb;
  float gain_ = 1.0f, target_ = 1.0f, step_ = 0.0f;
};

}  // namespace channel_strip
}  // namespace livemix
