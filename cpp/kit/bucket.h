#pragma once

#include "filters.h"
#include "math.h"
#include "smooth.h"

namespace livemix {
namespace kit {

// A bucket line: a row of capacitors that hand a sound on, one to the next, at
// every beat of a clock. The number of stages is fixed, so the delay is set by
// the clock alone, and all that is peculiar to such a line follows from that:
//
//   delay = stages / (2 clock)      1024 stages: 5 ms at 102 kHz, 40 ms at 12.8 kHz
//
// - It darkens as it gets longer. The clock takes one sample of the sound a
//   beat, so nothing near half of it may go in or come out: a low-pass before
//   and one after, 24 dB an octave together, sit at a third of the clock or at
//   `set_tone`, whichever is lower.
// - A change of the clock moves everything already in the line. The delay is
//   not a place that is read but the time a sound took to get through, so a
//   clock that jumps bends the pitch for as long as the line is, and slides to
//   the new delay with no click. A slow oscillator on the clock gives a vibrato
//   whose depth falls off once it turns within one passage.
// - The sound bends going in, softly and not the same both ways (`set_bend`).
// - A passage costs a little level (`set_loss`).
// - It hisses, and below about 20 kHz its clock is heard through the filter
//   after it (`set_noise`). Both can be none.
//
// Use, for an ensemble of three lines that hear the same sound:
//
//   BucketLine<4096, 3> line;               // room for 4092 samples of delay
//   line.prepare(sample_rate, 32);          // clocks glide over 32 samples
//   line.set_stages(1024);
//   ...
//   if (clock.tick()) {                     // every 32 samples
//     for (int t = 0; t < 3; ++t) line.set_delay(t, 0.006f + 0.001f * swing(t));
//   }
//   line.process(x);
//   left = line.tap(0) + 0.7f * line.tap(1);
//   right = line.tap(2) + 0.7f * line.tap(1);
//
// Each tap is a line with a clock of its own. What they have in common is what
// goes in: one filter before, set for the slowest of them, one bend and one
// memory. For a loop, feed `x + feedback * line.tap(0)`. The bend holds a loop
// of any gain: at 0.5 nothing in the line goes far over 1.9. With no bend a
// loop has to stay under 1.
//
// Levels: the bend begins near 1. Rate: the sample rate itself, not twice it;
// the filter before leaves little that the bend could fold. The filters add
// 0.4 / corner to the delay: 0.04 ms at 10 kHz.
//
// What is not modelled: the steps between one beat and the next, which put
// the sound a second time around the clock, turned over. Filters as low as
// these leave little of it.
//
// Cost a sample in WebAssembly on the machine it was built on: about 45 ns with
// one tap, 0.2 % of real time at 48 kHz, and 25 ns more for each further tap.
template <int Size, int Taps = 1>
class BucketLine {
 public:
  static_assert((Size & (Size - 1)) == 0 && Size >= 16, "BucketLine size must be a power of two");

  // Everything as new: 1024 stages, 5 ms, and each setting below as it says it
  // is unless set. `seed` sets the hiss: another for each line that sounds
  // beside this one.
  void prepare(float sample_rate, int glide_samples = 32, uint32_t seed = 1) {
    SineTable::init();
    rate_ = sample_rate;
    seed_ = seed;
    for (Tap& tap : taps_) tap.pace.length = glide_samples < 1 ? 1 : glide_samples;
    bend_.set_time(0.005f, sample_rate);
    keep_.set_time(0.005f, sample_rate);
    hiss_.set_time(0.005f, sample_rate);
    block_.set_cutoff(8.0f, sample_rate);
    reset();
    set_stages(1024);
    set_delay(0.005f);
    set_tone(10000.0f);
    set_bend(0.5f);
    set_loss(0.5f);
    set_noise(0.0f);
  }

  // Empties the line and starts its hiss again. The settings stay, and those
  // made between here and the next sample are taken at once.
  void reset() {
    running_ = false;
    rng_.seed(seed_ * 2654435761u + 1u);
    for (float& value : sound_) value = 0.0f;
    before_.reset();
    block_.reset();
    bend_.snap(bend_.target);
    keep_.snap(keep_.target);
    hiss_.snap(hiss_.target);
    for (Tap& tap : taps_) {
      tap.pace.snap(tap.pace.target);
      tap.after.reset();
      tap.out = 0.0f;
    }
    write_ = 0;
    count_ = 0;
  }

  // 512 to 4096. More stages: a faster clock for the same delay, so brighter.
  void set_stages(int stages) {
    half_stages_ = static_cast<uint32_t>(clamp_int(stages, 512, 4096) / 2);
  }

  // The delay of one tap, or of all, in seconds: from 2 samples to Size - 4.
  void set_delay(int tap, float seconds) { taps_[tap].pace.set(1.0f / taken(seconds), running_); }
  void set_delay(float seconds) {
    for (int t = 0; t < Taps; ++t) set_delay(t, seconds);
  }

  // The highest corner the two filters take, in Hz. 10 kHz unless set.
  void set_tone(float hz) { tone_ = hz > 20.0f ? hz : 20.0f; }

  // How far the sound is pushed into the bend, 0 (straight) to 1. At 0.5, as it
  // is unless set, a sine of 0.5 has 1.5 % of second harmonic and 0.7 % of third.
  void set_bend(float amount) {
    bend_.set(max(1.2f * (amount > 0.0f ? min(amount, 1.0f) : 0.0f), 1.0e-3f), running_);
  }

  // What a passage costs, in dB, 0 to 40. 0.5 unless set.
  void set_loss(float decibels) {
    keep_.set(db_to_gain(-(decibels > 0.0f ? min(decibels, 40.0f) : 0.0f)), running_);
  }

  // The RMS level of the hiss before the filter after the line, the same at
  // every rate, and of the clock's own tone where that can be heard. 0 unless set.
  void set_noise(float level) { hiss_.set(level > 0.0f ? min(level, 1.0f) : 0.0f, running_); }

  // One sample in; gives the first tap, and `tap(t)` has them all.
  float process(float x) {
    if (!running_) start();
    if (count_ == 0) set_filters();
    if (++count_ == kFilterTicks) count_ = 0;

    const float pushed = bend_.next();
    const float bent = fast_tanh(before_.lowpass(x) * pushed);
    sound_[write_] = block_.process(bent / (pushed * (1.0f + kLean * bent)));
    const float keep = keep_.next();
    const float hiss = hiss_.next();
    for (int t = 0; t < Taps; ++t) {
      Tap& tap = taps_[t];
      const float pace = tap.pace.next();
      tap.passed += static_cast<uint32_t>(pace * kPassage);
      clock_[t][write_] = tap.passed;
      float y = keep * arriving(tap, clock_[t]);
      if (hiss > 0.0f) y += hiss * noise(tap, pace);
      tap.out = tap.after.lowpass(y);
    }
    write_ = (write_ + 1) & kMask;
    return taps_[0].out;
  }

  float tap(int t) const { return taps_[t].out; }

  // The clock of a tap and the corner of its filter as they are now, in Hz.
  float clock_hz(int t) const {
    return taps_[t].pace.value * rate_ * static_cast<float>(half_stages_);
  }
  float corner_hz(int t) const { return taps_[t].corner; }

 private:
  static constexpr int kMask = Size - 1;
  static constexpr float kPassage = 1073741824.0f;  // one passage of the line: 2^30
  static constexpr uint32_t kWhole = 1u << 30;
  static constexpr int kFilterTicks = 16;
  static constexpr float kShare = 1.0f / 3.0f;  // the filters' corner, of the clock
  static constexpr float kLean = 0.1f;          // how much sooner one side bends

  // How far the clock has moved the sound is counted in passages, as whole
  // numbers that run over and start again: sums stay exact for ever.
  struct Tap {
    LinearRamp pace;      // passages a sample: 1 / the delay in samples
    uint32_t passed = 0;  // passages so far
    int place = 0;        // of the sample that arrives now, in `sound_`
    Svf after;
    float corner = 0.0f;
    float out = 0.0f;
  };

  float taken(float seconds) const {
    const float samples = seconds * rate_;
    return samples > 2.0f ? min(samples, static_cast<float>(Size - 4)) : 2.0f;
  }

  // As if every clock had been running at its pace for ever.
  void start() {
    for (int t = 0; t < Taps; ++t) {
      Tap& tap = taps_[t];
      const uint32_t pace = static_cast<uint32_t>(tap.pace.value * kPassage);
      tap.passed = 0;
      for (int i = 0; i < Size; ++i) {
        clock_[t][(write_ - 1 - i) & kMask] = 0u - pace * static_cast<uint32_t>(i);
      }
      tap.place = (write_ - static_cast<int>(1.0f / tap.pace.value) - 2) & kMask;
      tap.corner = 0.0f;
    }
    running_ = true;
  }

  // What went in one passage ago. The place only ever moves forward, on the
  // whole by one a sample.
  float arriving(Tap& tap, const uint32_t* clock) const {
    const uint32_t then = tap.passed - kWhole;
    int place = tap.place;
    while (static_cast<int32_t>(clock[(place + 1) & kMask] - then) <= 0) place = (place + 1) & kMask;
    tap.place = place;
    const uint32_t from = clock[place];
    const float part =
        static_cast<float>(then - from) / static_cast<float>(clock[(place + 1) & kMask] - from);
    return hermite(sound_[(place - 1) & kMask], sound_[place], sound_[(place + 1) & kMask],
                   sound_[(place + 2) & kMask], part);
  }

  float noise(const Tap& tap, float pace) {
    const float hiss = 1.7320508f * std::sqrt(rate_ * (1.0f / 48000.0f)) * rng_.bipolar();
    // The clock's tone, faded in below the top of what can be heard.
    const float turns = pace * static_cast<float>(half_stages_);
    const float heard = clamp((0.45f - turns) * 20.0f, 0.0f, 1.0f);
    if (heard == 0.0f) return hiss;
    const uint32_t phase = (tap.passed * half_stages_) & (kWhole - 1u);
    return hiss + 1.4142f * heard * SineTable::lookup(static_cast<float>(phase) * (1.0f / kPassage));
  }

  // The filters follow the clocks every 16 samples, a quarter of the way.
  void set_filters() {
    float lowest = 0.45f * rate_;
    bool moved = false;
    for (int t = 0; t < Taps; ++t) {
      Tap& tap = taps_[t];
      const float aim = min(min(tone_, kShare * clock_hz(t)), 0.45f * rate_);
      if (tap.corner != aim) {
        const float away = aim - tap.corner;
        const bool there = tap.corner == 0.0f || (away < 1.0e-3f * aim && away > -1.0e-3f * aim);
        tap.corner = there ? aim : tap.corner + 0.25f * away;
        tap.after.set(tap.corner, 0.5412f, rate_);
        moved = true;
      }
      lowest = min(lowest, tap.corner);
    }
    // The two are the halves of one filter with a flat top.
    if (moved) before_.set(lowest, 1.3066f, rate_);
  }

  float rate_ = 48000.0f;
  uint32_t seed_ = 1;
  uint32_t half_stages_ = 512;
  float tone_ = 10000.0f;
  bool running_ = false;
  int write_ = 0;
  int count_ = 0;
  LinearRamp bend_;
  LinearRamp keep_;
  LinearRamp hiss_;
  Svf before_;
  DcBlocker block_;
  Rng rng_;
  Tap taps_[Taps];
  float sound_[Size] = {};
  uint32_t clock_[Taps][Size] = {};
};

}  // namespace kit
}  // namespace livemix
