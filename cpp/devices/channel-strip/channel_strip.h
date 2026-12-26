#pragma once

// Channel Strip: one channel for a sound or a whole mix, from hardly there to
// destroyed.
//
//   in ─ gain ─┬─► high-pass ─► low-pass ─► bass ─► presence ─► treble ─┬─► × squeeze ─┬─► drive ─┐
//              │      (each peaks until it sings)                       │      ▲       │          │
//              ├──────────────── Listen ────────────────────────────────┤──► ear       │          │
//              │                                                        │              │          │
//              └──────────────── Dry from ──────────────────────────────┴─ dry ─► + ◄──┘          │
//                                                                                 │ (31 late)     │
//                                    out ◄─ ceiling ◄─ output ◄─────────────────── + ◄────────────┘
//
// - The three feeds are one sound at three stages of its way: shaped, then
//   squashed, then driven. Each has a fader, and they add up as faders on a
//   desk do. The two short ways wait for the 31 samples that the drive needs
//   for running at twice the rate, so nothing combs: with the drive at none
//   the three are the same samples.
// - Every part is out while it stands at rest, and out means the input bit
//   for bit: the filters at the ends of their range, the equaliser at 0 dB,
//   the compressor over its threshold, the drive at none, the ceiling over
//   the sound. A strip at rest is a delay of 78 samples.
// - The equaliser's shelves and its bell are the kit's (kit/equaliser.h):
//   true to the top of the band, boost and cut mirrored. The bell is broad for a
//   small move and grips as it grows, from a width of two octaves to under one.
// - What the squeezer listens to is a choice: the shaped sound or the sound
//   as it came in, and either without its lows. It turns down the shaped
//   sound whichever it hears.
// - Whatever moves is worked out on a control clock, 3000 times a second,
//   and runs in straight lines between. Nothing depends on the host's block.
// - A quarter of a second after the last of it is under -140 dBFS and the
//   squeezer has let go, the strip rests: everything is cleared, the output
//   is exact zero, and knobs that are moved meanwhile land at once.
//
// The parts: singing_filter.h, squeeze.h, drive_stages.h, ceiling.h.

#include <initializer_list>
#include <utility>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "ceiling.h"
#include "drive_stages.h"
#include "params.gen.h"
#include "singing_filter.h"
#include "squeeze.h"

namespace livemix {

class ChannelStrip : public kit::DeviceBase<channel_strip::kNumParams> {
 public:
  // How far the squeezer hears ahead: as long as its own reading takes.
  static constexpr int kHears = 16;
  static constexpr int kLatency = kHears + channel_strip::DriveStages::kLatency + channel_strip::Ceiling::kLatency;

  void init(float sample_rate) {
    using namespace channel_strip;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    control_ = kit::clamp_int(static_cast<int>(sr / 3000.0f + 0.5f), 4, 64);
    const float control_rate = sr / static_cast<float>(control_);
    for (kit::Smoother* s : {&gain_, &gain_soft_, &dry_, &squashed_, &driven_, &output_, &output_soft_, &ceiling_to_, &before_,
                             &no_lows_, &as_it_came_})
      s->set_time(kSmoothingSeconds, sr);
    for (kit::Smoother* s : {&drive_, &drive_soft_, &harmonics_, &bass_, &presence_, &treble_, &high_peak_, &low_peak_})
      s->set_time(kSmoothingSeconds, control_rate);
    for (kit::Smoother* s : {&high_pass_, &low_pass_, &bass_at_, &presence_at_, &treble_at_})
      s->set_time(kCornerSeconds, control_rate);

    high_pass_of_.init(sr, true);
    low_pass_of_.init(sr, false);
    for (kit::Curve* curve : {&bass_curve_, &presence_curve_, &treble_curve_}) curve->init(sr);
    for (kit::Svf& ear : ear_) ear.set(kLowsHz, kit::kSqrtHalf, sr);
    squeeze_.init(sr);
    stages_.init(sr);
    roof_.init(sr);
    quiet_most_ = static_cast<int>(kQuietSeconds * sr);
    sing_hold_ = static_cast<int>(kSingSeconds * sr);
    let_go_step_ = 2.0f / control_rate;
    resting_ = false;
    for (int id = 0; id < kNumParams; ++id) apply(id);
    rest();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  // As "meters" in device.json has them. The first two and the last are 0 at
  // rest and negative while something is held down.
  float meter(int index) const {
    switch (index) {
      case 0: return resting_ ? 0.0f : -squeeze_.taking();
      case 1: return resting_ ? 0.0f : kit::gain_to_db(roof_.gain());
      case 2: return resting_ ? -100.0f : squeeze_.level();
      case 3: return resting_ ? 0.0f : stages_.bias();
      case 4: return high_pass_of_.held();
      case 5: return low_pass_of_.held();
      case 6: return resting_ ? 0.0f : stages_.leans();
      default: return 0.0f;
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (resting_ && !input_present(frames)) {
      silence_output(frames);
      return;
    }
    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      // What is no number is silence, and what is absurd is only loud.
      l = l > -kLoudest ? (l < kLoudest ? l : kLoudest) : (l <= -kLoudest ? -kLoudest : 0.0f);
      r = r > -kLoudest ? (r < kLoudest ? r : kLoudest) : (r <= -kLoudest ? -kLoudest : 0.0f);
      const float size = kit::max(l < 0.0f ? -l : l, r < 0.0f ? -r : r);
      if (size < kNothing) {
        if (resting_) {
          out_left_[i] = out_right_[i] = 0.0f;
          continue;
        }
        l = r = 0.0f;
      } else {
        resting_ = false;
      }
      since_ = size > kSound ? 0 : since_ + (since_ < sing_hold_ ? 1 : 0);
      if (++count_ >= control_) control(false);

      strip(&l, &r);
      out_left_[i] = l;
      out_right_[i] = r;

      const bool quiet = size < kNothing && l < kFloor && l > -kFloor && r < kFloor && r > -kFloor;
      quiet_ = quiet ? quiet_ + 1 : 0;
      if (quiet_ >= quiet_most_) {
        if (squeeze_.settled()) {
          rest();
        } else {
          quiet_ = quiet_most_;
        }
      }
    }
  }

 private:
  static constexpr float kCornerSeconds = 0.012f;
  static constexpr float kQuietSeconds = 0.25f;
  static constexpr float kSingSeconds = 1.5f;
  static constexpr float kLowsHz = 220.0f;
  static constexpr float kLoudest = 32.0f;
  static constexpr float kNothing = 1.0e-8f;  // -160 dBFS
  static constexpr float kSound = 1.0e-5f;    // -100 dBFS: enough to keep a filter singing
  static constexpr float kFloor = 1.0e-7f;    // -140 dBFS

  void strip(float* left, float* right) {
    gain_soft_.target = gain_.next();
    const float gain = gain_soft_.next();
    float l = *left * gain, r = *right * gain;
    float came_l = l, came_r = r;
    high_pass_of_.process(&l, &r);
    low_pass_of_.process(&l, &r);
    bass_curve_.tick();
    presence_curve_.tick();
    treble_curve_.tick();
    bass_of_.process(&l, &r, bass_curve_);
    presence_of_.process(&l, &r, presence_curve_);
    treble_of_.process(&l, &r, treble_curve_);

    const float before = before_.next(), no_lows = no_lows_.next();
    float hear_l = l + (came_l - l) * before, hear_r = r + (came_r - r) * before;
    hear_l += (ear_[0].highpass(hear_l) - hear_l) * no_lows;
    hear_r += (ear_[1].highpass(hear_r) - hear_r) * no_lows;
    const float squeeze = squeeze_.process(hear_l, hear_r);
    // The sound waits until the gain that was worked out from it is there.
    std::swap(ahead_[0][ahead_at_], l);
    std::swap(ahead_[1][ahead_at_], r);
    std::swap(ahead_[2][ahead_at_], came_l);
    std::swap(ahead_[3][ahead_at_], came_r);
    ahead_at_ = (ahead_at_ + 1) & (kHears - 1);

    // The two short ways wait together for the long one.
    const float dry = dry_.next(), squashed = squashed_.next(), came = as_it_came_.next();
    const float straight_l = l + (came_l - l) * came, straight_r = r + (came_r - r) * came;
    l *= squeeze;
    r *= squeeze;
    const float wait_l = late_[0][at_], wait_r = late_[1][at_];
    late_[0][at_] = straight_l * dry + l * squashed;
    late_[1][at_] = straight_r * dry + r * squashed;
    if (++at_ == channel_strip::DriveStages::kLatency) at_ = 0;

    stages_.process(&l, &r);
    const float driven = driven_.next();
    output_soft_.target = output_.next();
    const float output = output_soft_.next();
    l = (wait_l + l * driven) * output;
    r = (wait_r + r * driven) * output;
    roof_.process(&l, &r, ceiling_to_.next());
    *left = l;
    *right = r;
  }

  // How much of a filter is there: none at the end of its range with no peak.
  static float share_of(float octaves, float over, float peak) {
    const float by_corner = kit::clamp(octaves / over, 0.0f, 1.0f);
    const float by_peak = kit::clamp(peak * 12.0f, 0.0f, 1.0f);
    const float most = kit::max(by_corner, by_peak);
    return most * most * (3.0f - 2.0f * most);
  }

  void control(bool at_once) {
    using namespace channel_strip;
    count_ = 0;
    // A filter that sings is let go when there has been nothing to sing to.
    const float letting = since_ >= sing_hold_ ? kit::min(let_go_ + let_go_step_, 1.0f) : 0.0f;
    const bool filters = at_once || letting != let_go_ || !high_pass_.settled() || !low_pass_.settled() ||
                         !high_peak_.settled() || !low_peak_.settled();
    let_go_ = letting;
    high_pass_of_.land();
    low_pass_of_.land();
    if (filters || filters_moved_) {
      const float high = high_pass_.next(), high_peak = high_peak_.next();
      const float low = low_pass_.next(), low_peak = low_peak_.next();
      const float lowest = std::log2(kParamMin[kHighPass]), highest = std::log2(kParamMax[kLowPass]);
      high_pass_of_.aim(std::exp2(high), high_peak, share_of(high - lowest, 0.4f, high_peak), let_go_, control_,
                        at_once);
      low_pass_of_.aim(std::exp2(low), low_peak, share_of(highest - low, 0.4f, low_peak), let_go_, control_, at_once);
    }
    filters_moved_ = filters;

    // The curves glide by themselves over 64 samples.
    if (at_once || !bass_.settled() || !bass_at_.settled()) {
      if (at_once) bass_curve_.snap();
      bass_curve_.low_shelf(std::exp2(bass_at_.next()), bass_.next(), 0.62f);
    }
    if (at_once || !presence_.settled() || !presence_at_.settled()) {
      if (at_once) presence_curve_.snap();
      const float db = presence_.next();
      presence_curve_.bell(std::exp2(presence_at_.next()), db, kit::bell_q(2.0f, db, 12.0f, 1.0f));
    }
    if (at_once || !treble_.settled() || !treble_at_.settled()) {
      if (at_once) treble_curve_.snap();
      treble_curve_.high_shelf(std::exp2(treble_at_.next()), treble_.next(), 0.62f);
    }

    const bool drives = at_once || !drive_.settled() || !drive_soft_.settled() || !harmonics_.settled();
    stages_.land();
    if (drives || drives_moved_) {
      drive_soft_.target = drive_.next();
      stages_.aim(drive_soft_.next(), harmonics_.next(), control_, at_once);
    }
    drives_moved_ = drives;
  }

  // Nothing sounds: clear what is left, and let every knob land.
  void rest() {
    for (kit::Smoother* s : {&gain_, &dry_, &squashed_, &driven_, &output_, &ceiling_to_, &before_, &no_lows_,
                             &as_it_came_, &drive_, &harmonics_, &bass_, &presence_, &treble_, &high_peak_, &low_peak_,
                             &high_pass_, &low_pass_, &bass_at_, &presence_at_, &treble_at_})
      s->snap(s->target);
    // These three follow another, so that a throw starts as gently as it ends.
    gain_soft_.snap(gain_.value);
    output_soft_.snap(output_.value);
    drive_soft_.snap(drive_.value);
    high_pass_of_.reset();
    low_pass_of_.reset();
    bass_of_.reset();
    presence_of_.reset();
    treble_of_.reset();
    for (kit::Svf& ear : ear_) ear.reset();
    for (int i = 0; i < channel_strip::DriveStages::kLatency; ++i) late_[0][i] = late_[1][i] = 0.0f;
    at_ = 0;
    for (auto& line : ahead_)
      for (float& value : line) value = 0.0f;
    ahead_at_ = 0;
    squeeze_.rest();
    stages_.reset();
    roof_.reset();
    since_ = 0;
    let_go_ = 0.0f;
    quiet_ = 0;
    control(true);
    resting_ = true;
  }

  void apply(int id) {
    using namespace channel_strip;
    static constexpr float kBassAtHz[3] = {50.0f, 150.0f, 300.0f};
    static constexpr float kTrebleAtHz[3] = {5000.0f, 10000.0f, 15000.0f};
    const float value = param(id);
    const bool glide = primed() && !resting_;
    const int choice = static_cast<int>(value + 0.5f);
    switch (id) {
      case kGain: gain_.set(kit::db_to_gain(value), glide); break;
      case kHighPass: high_pass_.set(std::log2(value), glide); break;
      case kHighPeak: high_peak_.set(value, glide); break;
      case kLowPass: low_pass_.set(std::log2(value), glide); break;
      case kLowPeak: low_peak_.set(value, glide); break;
      case kBass: bass_.set(value, glide); break;
      case kBassAt: bass_at_.set(std::log2(kBassAtHz[choice]), glide); break;
      case kPresence: presence_.set(value, glide); break;
      case kPresenceAt: presence_at_.set(std::log2(value), glide); break;
      case kTreble: treble_.set(value, glide); break;
      case kTrebleAt: treble_at_.set(std::log2(kTrebleAtHz[choice]), glide); break;
      case kThreshold: squeeze_.set_threshold(value, glide); break;
      case kBehaviour: squeeze_.set_behaviour(value, glide); break;
      case kAttack: squeeze_.set_attack(value); break;
      case kRelease: squeeze_.set_release(value); break;
      case kListen:
        before_.set(choice >= 2 ? 1.0f : 0.0f, glide);
        no_lows_.set((choice & 1) != 0 ? 1.0f : 0.0f, glide);
        break;
      case kDrive: drive_.set(value, glide); break;
      case kHarmonics: harmonics_.set(value, glide); break;
      case kDryFrom: as_it_came_.set(value, glide); break;
      case kDryFeed: dry_.set(value, glide); break;
      case kSquashedFeed: squashed_.set(value, glide); break;
      case kDrivenFeed: driven_.set(value, glide); break;
      case kOutput: output_.set(kit::db_to_gain(value), glide); break;
      case kCeiling: ceiling_to_.set(kit::db_to_gain(value), glide); break;
      default: break;
    }
    // A strip at rest has nothing to glide under: the next sound finds it so.
    if (resting_) rest();
  }

  channel_strip::SingingFilter high_pass_of_, low_pass_of_;
  kit::Curve bass_curve_, presence_curve_, treble_curve_;
  kit::Section bass_of_, presence_of_, treble_of_;
  kit::Svf ear_[2];
  channel_strip::Squeeze squeeze_;
  channel_strip::DriveStages stages_;
  channel_strip::Ceiling roof_;
  float late_[2][channel_strip::DriveStages::kLatency] = {};
  int at_ = 0;
  float ahead_[4][kHears] = {};  // shaped and as it came, both sides
  int ahead_at_ = 0;

  // Smoothed at each sample, then at each control tick.
  kit::Smoother gain_, gain_soft_, dry_, squashed_, driven_, output_, output_soft_, ceiling_to_, before_, no_lows_,
      as_it_came_;
  kit::Smoother drive_, drive_soft_, harmonics_, bass_, presence_, treble_, high_peak_, low_peak_;
  kit::Smoother high_pass_, low_pass_, bass_at_, presence_at_, treble_at_;  // the logarithm of a corner

  int control_ = 16, count_ = 0;
  bool filters_moved_ = false, drives_moved_ = false;
  float let_go_ = 0.0f, let_go_step_ = 0.0f;
  int since_ = 0, sing_hold_ = 72000;    // samples since the last sound
  int quiet_ = 0, quiet_most_ = 12000;   // samples of nothing at both ends
  bool resting_ = true;
};

}  // namespace livemix
