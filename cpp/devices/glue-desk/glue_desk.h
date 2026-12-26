#pragma once

// Glue Desk: a strip, a group or the sum of a big mixing desk of integrated
// amplifiers and voltage-controlled faders, with a compressor in every channel
// and one on the bus that makes one record of a mix.
//
//   in > low cut > four bands > fader > leak > [ amplifiers at twice the rate ] > level
//                          |      ^ ^
//                          |      | +-- the ground it stands on, lifted by what the amplifiers draw
//                          +--> compressor: the channel's or the bus's
//
// The compressors are told in holds.h, the fader and what bends in cell.h, the
// equaliser in bands.h. This file joins them and smooths what a hand moves.
//
//   channel   the compressor that grabs, one line amplifier
//   group     the bus compressor on smaller stores, so quicker; the adding amplifier and a line amplifier
//   sum       the bus compressor with a small capacitor in front of its
//             detector, so that a kick alone does not pull a whole mix down;
//             the adding amplifier, hit harder; the ground gives the most
//
// `gain` is how far the level in the desk stands over the level at the input.
// It goes to whatever listens or bends and out again behind it, and never
// through the clean path. `amount` scales the same: at none the output is the
// equaliser's, 31 samples late, bit for bit, and costs next to nothing.

#include <initializer_list>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "bands.h"
#include "cell.h"
#include "holds.h"
#include "params.gen.h"
#include "together.h"

namespace livemix {

class GlueDesk : public kit::DeviceBase<glue_desk::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;  // latencySamples in device.json
  enum Meter { kReduction, kGiven, kLevel, kTurn, kKept, kBent, kDeepBy };  // in the order of device.json

  void init(float sample_rate) {
    using namespace glue_desk;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate(), clock = sr / kClock;
    low_cut_.init(sr, clock);
    for (Band& band : band_) band.init(sr, clock);
    bus_hold_.init(sr);
    channel_hold_.init(sr);
    cell_.init(sr);
    together_.init(sr, Together::kLowsHz, Together::kMiddleHz, Together::kHighsHz);
    leak_.init(sr);
    leak_.set(-78.0f, 2500.0f);
    twice_.init();
    amplifiers_.init(2.0f * sr);
    places_.init(sr);
    amount_.set_time(0.014f, sr);
    gain_.set_time(0.008f, sr);
    output_.set_time(0.008f, sr);
    for (kit::Smoother* knob : {&threshold_, &ratio_, &attack_, &release_, &auto_}) knob->set_time(0.01f, clock);
    makeup_.set_time(0.016f, sr / glue_desk::kStep);
    blend_.set_time(0.02f, clock);
    const auto pole = [sr](float hz) { return 1.0f - std::exp(-kit::kTwoPi * hz / sr); };
    ear_group_ = pole(kEarGroupHz);
    ear_sum_ = pole(kEarSumHz);
    fall_ = kit::time_to_coeff(0.15f, sr / glue_desk::kStep);
    hiss_of_ = 0;
    hold_ = static_cast<int>(kHoldSeconds * sr);
    had_bus_ = had_strip_ = had_sum_ = -1.0f;
    for (int id = 0; id < kNumParams; ++id) apply(id, false);
    rest();
    stand();
    turn();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id, primed() && !resting_);
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (resting_ && still_ && !input_present(frames)) {
      silence_output(frames);
      return;
    }
    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      l = sane(l);
      r = sane(r);
      const bool sounding = l != 0.0f || r != 0.0f;
      if (resting_) {
        if (!sounding) {
          let_go();
          out_left_[i] = out_right_[i] = 0.0f;
          continue;
        }
        wake();
      }
      tick(&l, &r, sounding);
      out_left_[i] = l;
      out_right_[i] = r;
      const bool quiet = !sounding && std::fabs(l) < kit::IdleGate::kFloor && std::fabs(r) < kit::IdleGate::kFloor;
      quiet_ = quiet ? quiet_ + 1 : 0;
      if (quiet_ >= hold_) rest();
    }
  }

  // The compressor's dB, negative while it holds. For the display: the dB by
  // which the fader has given way by itself; the level in the desk; what the
  // level is turned by in all, with what is given back; how many of the
  // compressor's dB a long passage has left there, which go only slowly; and
  // the share of the wave that the amplifiers bend away.
  float meter(int index) const {
    if (index >= kDeepBy) return together_.turned(index - kDeepBy);
    switch (index) {
      case kReduction: return held_ == 0.0f ? 0.0f : -present_ * held_;
      case kGiven: return present_ * cell_.given();
      case kLevel: return kit::max(kit::gain_to_db(level_), -60.0f);
      case kTurn: return makeup_.value - present_ * (held_ + cell_.given());
      case kKept: {
        const float bus = places_.now().bus;
        return present_ * kit::min(kit::lerp(channel_hold_.kept(), bus_hold_.kept(), bus), held_);
      }
      case kBent: return fed_ > 1.0e-4f ? kit::min(added_ / fed_, 1.0f) : 0.0f;
      default: return 0.0f;
    }
  }

  // For the harness and the display: the equaliser at `hz`, in dB.
  float equaliser_db(float hz) const {
    float db = low_cut_.db_at(hz);
    for (const glue_desk::Band& band : band_) db += band.db_at(hz);
    return db;
  }
  bool asleep() const { return resting_; }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { together_.hold_still(); }

 private:
  static constexpr int kClock = 32;
  static constexpr int kWarm = 64;                   // what the way to twice the rate has to hear before it is used
  static constexpr float kHoldSeconds = 0.35f;       // a silence longer than the way through
  static constexpr float kEarGroupHz = 25.0f, kEarSumHz = 65.0f;
  static constexpr float kGroupSize = 0.7f;         // of the bus compressor's stores
  static constexpr float kGroupDrive = 0.85f, kSumDrive = 1.2f;  // the adding amplifier
  // How far the ground gives, by place: one strip, one bus, all of it.
  static constexpr float kGround[3] = {0.8f, 1.1f, 1.3f};
  // The second harmonic of the cell, as a share of a square: at a gain of
  // one, for each dB the cell is off it, and for each dB the fader stands down.
  static constexpr float kEvenTrace = 0.003f, kEvenHeld = 0.0018f, kEvenFader = 0.0004f, kEvenMost = 0.045f;
  static constexpr float kEvenBus = 0.45f;           // the bus's cells are picked by hand

  static constexpr float kLoudAtHome = -8.6f;        // dB, the peaks of a loud passage of a mix at home
  static constexpr float kGivenBack = 0.5f;

  enum { kLowBand, kLowMidBand, kHighMidBand, kHighBand, kBands };

  // A knob followed sample by sample through two poles, so that it neither
  // starts nor stops with a corner.
  struct Follow {
    kit::Smoother first, last;
    float value = 0.0f;
    void set_time(float seconds, float rate) {
      first.set_time(0.6f * seconds, rate);
      last.set_time(0.6f * seconds, rate);
    }
    void set(float to, bool moving) {
      first.set(to, moving);
      if (!moving) last.snap(to), value = to;
    }
    float next() {
      last.set_target(first.next());
      return value = last.next();
    }
    bool settled() const { return first.settled() && last.value == first.target; }
  };

  // A number a desk can be sent, or silence for a fault upstream.
  static float sane(float x) { return std::fabs(x) <= 100.0f ? x : 0.0f; }

  void apply(int id, bool moving) {
    using namespace glue_desk;
    const float value = param(id);
    const int choice = static_cast<int>(value + 0.5f);
    switch (id) {
      case kPlace: places_.set(choice, moving); together_.set_place(choice); set_hiss(moving); break;
      case kStrip: turn_strip(choice, moving); set_hiss(moving); break;
      case kGain: gain_.set(kit::db_to_gain(value), moving); set_makeup(moving); break;
      case kAmount: amount_.set(value, moving); set_makeup(moving); break;
      case kLowCut: low_cut_.set_hz(value); break;
      case kLow: band_[kLowBand].set_db(value); break;
      case kLowAt: band_[kLowBand].set_hz(value); break;
      case kLowMid: band_[kLowMidBand].set_db(value); break;
      case kLowMidAt: band_[kLowMidBand].set_hz(value); break;
      case kLowMidWidth: band_[kLowMidBand].set_width(value); break;
      case kHighMid: band_[kHighMidBand].set_db(value); break;
      case kHighMidAt: band_[kHighMidBand].set_hz(value); break;
      case kHighMidWidth: band_[kHighMidBand].set_width(value); break;
      case kHigh: band_[kHighBand].set_db(value); break;
      case kHighAt: band_[kHighBand].set_hz(value); break;
      case kEnds:
        band_[kLowBand].set_shape(choice ? Shape::kBell : Shape::kLowShelf);
        band_[kHighBand].set_shape(choice ? Shape::kBell : Shape::kHighShelf);
        break;
      case kThreshold: threshold_.set(value, moving); set_makeup(moving); break;
      case kRatio: ratio_.set(std::log2(value), moving); set_makeup(moving); break;
      case kAttack: attack_.set(std::log2(value), moving); break;
      case kRelease: release_.set(std::log2(value), moving); break;
      case kAuto: auto_.set(value, moving); break;
      case kMakeup: set_makeup(moving); break;
      case kHiss: set_hiss(moving); break;
      case kOutput: output_.set(kit::db_to_gain(value), moving); break;
      default: break;
    }
    moved_ = turning_ = true;
  }

  // The knob, and what the compressor would take from a loud moment at home.
  // What it takes because Gain or Amount sends more in is given back whole, so
  // that Gain turns the hold up and not the level down. What it takes because
  // Threshold stands low is given back in part, or what is soft would leap out.
  void set_makeup(bool moving) {
    using namespace glue_desk;
    const float amount = param(kAmount), over = kLoudAtHome - param(kThreshold);
    const float drive = param(kGain) + kit::gain_to_db(kit::max(amount, 1.0e-4f));
    const float alone = kit::max(0.0f, over + kit::min(drive, 0.0f)), pushed = kit::max(0.0f, over + drive);
    makeup_.set(kit::min(amount, 1.0f) * param(kMakeup) + (kGivenBack * alone + pushed - alone) * (1.0f - 1.0f / param(kRatio)), moving);
  }

  // Every strip, every place and either side has a noise of its own. Were it one
  // noise, that of forty strips would add up as one sound and stand in the
  // middle. A new one opens by itself within 30 ms.
  void own_hiss() {
    const auto strip = static_cast<int>(param(glue_desk::kStrip) + 0.5f), place = static_cast<int>(param(glue_desk::kPlace) + 0.5f);
    const uint64_t own = 8ull * kit::strip_tolerance(strip).seed + 2ull * static_cast<uint64_t>(place);
    if (own == hiss_of_) return;
    hiss_of_ = own;
    for (int s = 0; s < 2; ++s) hiss_[s].init(sample_rate(), kHissSeed + own + static_cast<uint64_t>(s));
  }

  // From -94 dBFS, a desk in good order, to -54, one with a fault. A bus has
  // the noise of all that is tied to it.
  void set_hiss(bool moving) {
    own_hiss();
    const float hiss = param(glue_desk::kHiss);
    const float bus = param(glue_desk::kPlace) > 0.5f ? 5.0f : 0.0f;
    for (kit::Hiss& side : hiss_) side.set(hiss > 0.0f ? kit::lerp(-94.0f, -54.0f, hiss) + bus : -120.0f, 2.5f, moving);
  }

  // --- rest ----------------------------------------------------------------------------------

  // The sound is over. Only the compressors go on, letting go of what they hold.
  void rest() {
    resting_ = true;
    still_ = false;
    quiet_ = 0;
    low_cut_.snap();
    for (glue_desk::Band& band : band_) band.snap();
    leak_.reset();
    ear_ = kit::Two{};
    rest_amplifiers();
    for (float(&side)[kLatency] : late_)
      for (float& value : side) value = 0.0f;
    late_at_ = 0;
    warm_ = kWarm;  // a silence is what its filters hold
    level_ = 0.0f;
    for (int id = 0; id < glue_desk::kNumParams; ++id) apply(id, false);
  }
  void rest_amplifiers() {
    twice_.reset();
    amplifiers_.reset();
    together_.reset();
    fed_ = added_ = 0.0f;
  }
  void stand() {
    bus_hold_.reset();
    channel_hold_.reset();
    cell_.reset();
    held_ = 0.0f;
    steps_ = 0;
    peak_ = 0.0f;
    power_ = kit::Two{};
    still_ = true;
  }
  // Four times as soon as under a sound: what is played after a stop is not to
  // be held for what was played before it.
  void let_go() {
    if (still_) return;
    if (++steps_ < glue_desk::kStep / 4) return;
    if (moved_) turn_holds();
    step_holds();
    cell_.land();
    if (bus_hold_.rested() && channel_hold_.rested() && cell_.rested()) stand();
  }
  void wake() {
    turn();
    if (still_) cell_.stand(makeup_.value);
    resting_ = still_ = false;
    together_.reset();
    clock_.reset(kClock);
    moved_ = turning_ = true;
    even_now_ = even_step_ = 0.0f;
  }

  // --- the control clock ---------------------------------------------------------------------

  void turn_strip(int number, bool moving) {
    const kit::StripTolerance next = kit::strip_tolerance(number);
    for (int s = 0; s < 2; ++s) from_[s] = own_[s], to_[s] = next.side[s];
    blend_.snap(moving ? 0.0f : 1.0f);
    blend_.set_target(1.0f);
    if (!moving) land_strip();
  }
  void land_strip() {
    for (int s = 0; s < 2; ++s) own_[s] = to_[s];
    amplifiers_.set(own_[0], own_[1]);
    amplifiers_.set_back(kBackHz, 2.0f * sample_rate());
    turning_ = true;
  }
  static kit::SideTolerance between(const kit::SideTolerance& a, const kit::SideTolerance& b, float t) {
    kit::SideTolerance out;
    out.gain = kit::lerp(a.gain, b.gain, t);
    out.low_corner = kit::lerp(a.low_corner, b.low_corner, t);
    out.high_corner = kit::lerp(a.high_corner, b.high_corner, t);
    out.rail = kit::lerp(a.rail, b.rail, t);
    out.knee = kit::lerp(a.knee, b.knee, t);
    out.bias = kit::lerp(a.bias, b.bias, t);
    return out;
  }

  void turn_holds() {
    moved_ = false;
    glue_desk::HoldSettings to;
    to.threshold = threshold_.value;
    to.ratio = std::exp2(ratio_.value);
    to.attack = 0.001f * std::exp2(attack_.value);
    to.release = std::exp2(release_.value);
    to.self = auto_.value;
    channel_hold_.set(to);
    // A group's stores are smaller than the sum's.
    const float size = kit::lerp(1.0f, kGroupSize, places_.now().strip);
    to.attack *= size;
    to.release *= size;
    bus_hold_.set(to);
  }

  void control() {
    if (blend_.remaining > 0) {
      const float t = blend_.next();
      for (int s = 0; s < 2; ++s) own_[s] = between(from_[s], to_[s], t);
      if (blend_.remaining == 0) {
        land_strip();
      } else {
        amplifiers_.set(own_[0], own_[1]);
        turning_ = true;
      }
    }
    for (kit::Smoother* knob : {&threshold_, &ratio_, &attack_, &release_, &auto_}) {
      if (knob->settled()) continue;
      knob->next();
      moved_ = true;
    }
    if (moved_) turn_holds();
    const float share = kit::min(amount_.value, 1.0f);
    const float low = kit::lerp(1.0f, own_[0].low_corner, share), high = kit::lerp(1.0f, own_[0].high_corner, share);
    low_cut_.move(low, kClock);
    band_[kLowBand].move(low);
    band_[kLowMidBand].move(low);
    band_[kHighMidBand].move(high);
    band_[kHighBand].move(high);
  }

  // --- every kStep samples -------------------------------------------------------------------

  void step_holds() {
    steps_ = 0;
    const kit::PlaceParts& at = places_.now();
    const float power = static_cast<float>(power_[0] > power_[1] ? power_[0] : power_[1]) * (1.0f / glue_desk::kStep);
    float held = 0.0f;
    if (at.bus > 0.0f) {
      bus_hold_.step(peak_ * drive_);
      held += at.bus * bus_hold_.held();
    } else if (!bus_hold_.rested()) {
      bus_hold_.reset();
    }
    if (at.bus < 1.0f) {
      channel_hold_.step(power * drive_ * drive_);
      held += (1.0f - at.bus) * channel_hold_.held();
    } else if (!channel_hold_.rested()) {
      channel_hold_.reset();
    }
    held_ = held;
    makeup_.next();
    cell_.step(held, makeup_.value, present_, ground_);
    // How far the cell is off a gain of one, and what that costs it.
    const float off = held + cell_.given() + makeup_.value;
    const float even = kit::min(kEvenTrace + kEvenHeld * off + even_fader_, kEvenMost);
    even_step_ = (present_ * kit::lerp(1.0f, kEvenBus, at.bus) * even - even_now_) * (1.0f / glue_desk::kStep);
    level_ = kit::max(peak_ * drive_, settle_to_zero(level_ * fall_));
    float fed, added;
    amplifiers_.take_bent(&fed, &added);
    fed_ = kit::max(fed, settle_to_zero(fed_ * fall_));
    added_ = kit::max(added, settle_to_zero(added_ * fall_));
    peak_ = 0.0f;
    power_ = kit::Two{};
  }

  // --- a sample ------------------------------------------------------------------------------

  // A part's heat: its drive, and apart from it the share of what is linear.
  static kit::Heat heat_at(float drive, float share) {
    kit::Heat heat = kit::Heat::at(drive);
    heat.share = heat.in > 0.0f ? kit::min(share, 1.0f) : 0.0f;
    return heat;
  }

  // What is followed sample by sample, while any of it moves.
  void turn() {
    const kit::PlaceParts& at = places_.tick();
    const float amount = amount_.next(), gain = gain_.next();
    output_.next();
    turning_ = !(amount_.settled() && gain_.settled() && output_.settled()) || at.bus != had_bus_ || at.strip != had_strip_;
    had_bus_ = at.bus;
    had_strip_ = at.strip;
    drive_ = amount * gain;
    share_ = kit::min(amount, 1.0f);
    present_ = kit::min(4.0f * amount, 1.0f);
    // strip and bus tell the three places apart: 1 0, 1 1, 0 1.
    const float sum = 1.0f - at.strip;
    line_ = heat_at(drive_ * at.strip, share_ * at.strip);
    adder_ = heat_at(drive_ * at.sum * kit::lerp(kGroupDrive, kSumDrive, sum), share_ * at.sum);
    leaking_ = heat_at(share_ * at.sum, share_ * at.sum);
    ear_pole_ = kit::lerp(ear_group_, ear_sum_, sum);
    ground_ = kit::lerp(kit::lerp(kGround[0], kGround[1], at.bus), kGround[2], sum);
    if (sum != had_sum_) had_sum_ = sum, moved_ = true;
    even_fader_ = kEvenFader * std::fabs(kit::gain_to_db(kit::max(gain, 0.01f)));
    for (int s = 0; s < 2; ++s) side_gain_[s] = 1.0f + share_ * (own_[s].gain - 1.0f);
  }

  void tick(float* left, float* right, bool sounding) {
    if (clock_.tick()) control();
    if (turning_) turn();
    low_cut_.process(left, right);
    for (glue_desk::Band& band : band_) band.process(left, right);

    const float late[2] = {late_[0][late_at_], late_[1][late_at_]};
    late_[0][late_at_] = *left;
    late_[1][late_at_] = *right;
    if (++late_at_ == kLatency) late_at_ = 0;

    if (drive_ == 0.0f) {
      clean(left, right, late);
    } else if (warm_ < kWarm) {
      // On the way out of none: the clean sound, while the filters fill up behind it.
      twice_.process(left, right, [](float*, float*) {});
      ++warm_;
      *left = late[0];
      *right = late[1];
    } else {
      desk(left, right);
    }
    const float level = output_.value;
    *left = (*left * side_gain_[0] + share_ * hiss_[0].process(sounding)) * level;
    *right = (*right * side_gain_[1] + share_ * hiss_[1].process(sounding)) * level;
  }

  void clean(float* left, float* right, const float* late) {
    if (warm_ > 0) {
      rest_amplifiers();
      leak_.reset();
      stand();
      still_ = false;
      warm_ = 0;
    }
    makeup_.set(makeup_.first.target, false);
    even_now_ = even_step_ = 0.0f;
    *left = late[0];
    *right = late[1];
  }

  void desk(float* left, float* right) {
    // The detectors hear what goes into the cell.
    const kit::Two x = {*left, *right};
    power_ += x * x;
    ear_ += static_cast<double>(ear_pole_) * (x - ear_);
    const kit::Two heard = kit::size_of(x - ear_);
    peak_ = kit::max(peak_, static_cast<float>(heard[0] > heard[1] ? heard[0] : heard[1]));

    cell_.process(left, right, drive_);
    if (++steps_ >= glue_desk::kStep) step_holds();
    leak_.process(left, right, leaking_);
    const double drive = drive_;
    twice_.process(left, right, [&](float* a, float* b) {
      even_now_ += 0.5f * even_step_;
      amplifiers_.process(a, b, line_, adder_, drive, even_now_);
    });
    together_.process(left, right, share_, drive_);
  }

  static constexpr float kBackHz = 6000.0f;
  static constexpr uint64_t kHissSeed = 0x61E500000000ull;

  glue_desk::LowCut low_cut_;
  glue_desk::Band band_[kBands];
  glue_desk::BusHold bus_hold_;
  glue_desk::ChannelHold channel_hold_;
  glue_desk::FaderCell cell_;
  kit::Character<glue_desk::Together> together_;
  glue_desk::Amplifiers amplifiers_;
  kit::Bleed leak_;
  kit::Twice twice_;
  kit::Places places_;
  kit::Hiss hiss_[2];
  uint64_t hiss_of_ = 0;  // the strip and the place whose noise it is; none is 0
  kit::ControlClock clock_;

  Follow amount_, gain_, output_;
  Follow makeup_;
  kit::Smoother threshold_, ratio_, attack_, release_, auto_;
  kit::SideTolerance own_[2], from_[2], to_[2];  // the strip's two sides, and between which two strips
  kit::LinearRamp blend_;

  // Worked out when something moves.
  float drive_ = 1.0f, share_ = 1.0f, present_ = 1.0f, ground_ = 1.0f, even_fader_ = 0.0f;
  float ear_group_ = 0.0f, ear_sum_ = 0.0f, ear_pole_ = 0.0f, fall_ = 0.0f;
  float side_gain_[2] = {1.0f, 1.0f};
  float had_bus_ = -1.0f, had_strip_ = -1.0f, had_sum_ = -1.0f;
  kit::Heat line_, adder_, leaking_;

  // What was heard since the last step, and what it came to.
  float peak_ = 0.0f, held_ = 0.0f, level_ = 0.0f;
  float fed_ = 0.0f, added_ = 0.0f;  // for the reading alone
  kit::Two power_ = {}, ear_ = {};
  float even_now_ = 0.0f, even_step_ = 0.0f;
  int steps_ = 0;

  float late_[2][kLatency] = {};
  int late_at_ = 0, warm_ = kWarm;
  bool resting_ = true, still_ = true, moved_ = true, turning_ = true;
  int quiet_ = 0, hold_ = 1;
};

}  // namespace livemix
