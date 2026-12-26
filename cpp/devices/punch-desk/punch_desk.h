#pragma once

// Punch Desk: a mixing desk of small, quick amplifiers on one supply, with
// output iron. The front of a stroke comes through whole; then the supply
// gives way, slowly, and the body after it is held and thickens.
//
//   in -> three bands -> [ x what the supply has left -> clean way ----------------------+-> ] -> ring -> level
//                              |                    |                                    |
//                              |                    +-> lows and middle -> strip's       |
//                              +-- one supply            amplifier -> adding amplifier   |
//                                                        -> output iron: what they add --+
//
// The bracket runs at twice the rate. Which parts a place has: a channel its
// strip's amplifier, and iron at under half the drive; a group both
// amplifiers; the sum the adding one, hit 2 dB harder, with the iron at full
// drive.
// The causes are told in amplifier.h and bands.h; this file joins them, and
// smooths what a hand moves.
//
// Everything a part adds is scaled by `amount`, so at none the output is the
// input, 31 samples late, bit for bit, and a desk at none costs next to
// nothing. `gain` goes into the drive of the parts and out of it again, so
// it never passes through the clean path either.

#include <initializer_list>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "amplifier.h"
#include "bands.h"
#include "front.h"
#include "params.gen.h"

namespace livemix {

class PunchDesk : public kit::DeviceBase<punch_desk::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;

  void init(float rate) {
    using namespace punch_desk;
    init_base(rate, kParamMin, kParamMax, kParamDefault);
    const float sr = sample_rate(), twice = 2.0f * sr;
    clock_.reset(kClock);
    for (Band& band : band_) band.init(sr, sr / kClock);
    supply_.init(sr);
    twice_.init();
    strip_.init(twice);
    bus_.init(twice);
    iron_.init(twice);
    ring_.init(sr);
    middle_.init(twice);
    front_.init(sr, punch_desk::Front::kLowsHz, punch_desk::Front::kMiddleHz, punch_desk::Front::kHighsHz);
    places_.init(sr);
    for (kit::Smoother* knob : {&amount_, &gain_, &snap_, &step_up_, &winding_, &output_}) {
      knob->set_time(kSmoothingSeconds, sr);
    }
    output_.set_time(0.008f, sr);  // it may turn a loud tone up by 48 dB
    blend_.set_time(0.02f, sr / kClock);
    level_fall_ = kit::time_to_coeff(0.12f, sr);
    for (int id = 0; id < kNumParams; ++id) apply(id);
    settle();
    hiss_of_ = 0;
    own_hiss();
    idle_.reset(sr, 3.6f);  // as long as the front remembers a passage
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(input_present(frames))) {
      silence_output(frames);
      asleep_ = true;
      return;
    }
    if (asleep_) settle();  // knobs turned in a silence are where they are
    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      l = guarded(l);
      r = guarded(r);
      const bool sounding = l != 0.0f || r != 0.0f;
      if (clock_.tick()) control();
      for (punch_desk::Band& band : band_) band.process(&l, &r);
      desk(&l, &r);
      const float level = output_.next();
      out_left_[i] = (l * side_gain_[0] + share_ * hiss_[0].process(sounding)) * level;
      out_right_[i] = (r * side_gain_[1] + share_ * hiss_[1].process(sounding)) * level;
    }
    idle_.settle(output_peak(frames), frames);
  }

  // For the display: how far the supply has given way, in dB (0 to 14); and
  // of a moment ago, how full the output iron's core was (1 is full), how
  // near the lows and the middle came to the amplifier's rails (1 is there),
  // what a front was given on top, in dB, and how high the ring stood. The
  // turn is what the supply and its regulator leave of the level now, in dB.
  float meter(int index) const {
    if (index >= 6) return front_.turned(index - 6);
    if (idle_.asleep()) return 0.0f;
    switch (index) {
      case 0: return -kit::gain_to_db(supply_.left());
      case 1: return core_;
      case 2: return kit::gain_to_db(supply_.whole());
      case 3: return lean_;
      case 4: return kit::gain_to_db(1.0f + lift_);
      case 5: return height_;
      default: return 0.0f;
    }
  }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { front_.hold_still(); }

 private:
  static constexpr int kClock = 32;
  // After a rest the way to twice the rate has to hear the sound again
  // before it can be used: as long as its filters are.
  static constexpr int kWarm = 64;
  // Drives of the parts against the amount: the adding stage of the sum, and
  // the iron of a channel. kRails: how much nearer the rails come as the supply
  // gives way. kFirst: what a full reservoir gives a front on top.
  static constexpr float kSumDrive = 1.25f;
  static constexpr float kGroupDrive = 0.66f;
  static constexpr float kChannelIron = 0.4f;
  static constexpr float kRails = 8.0f;
  static constexpr float kFirst = 0.55f;
  static constexpr float kLift = 0.55f;  // of what the passage takes: see Supply

  static float guarded(float x) {
    if (x > -64.0f && x < 64.0f) return x;
    return x >= 64.0f ? 64.0f : (x <= -64.0f ? -64.0f : 0.0f);
  }

  void apply(int id) {
    using namespace punch_desk;
    const float value = param(id);
    const int choice = static_cast<int>(value + 0.5f);
    switch (id) {
      case kPlace:
        places_.set(choice, primed());
        front_.set_place(choice);
        own_hiss();
        break;
      case kStrip:
        turn_strip(choice);
        own_hiss();
        break;
      case kGain: gain_.set(kit::db_to_gain(value), primed()); break;
      case kAmount: amount_.set(value, primed()); break;
      case kLow: band_[0].set_db(value); break;
      case kLowAt: band_[0].set_hz(kLowHz[kit::clamp_int(choice, 0, kPlacesOfBand - 1)]); break;
      case kMiddle: band_[1].set_db(value); break;
      case kMiddleAt: band_[1].set_hz(kMiddleHz[kit::clamp_int(choice, 0, kPlacesOfBand - 1)]); break;
      case kHigh: band_[2].set_db(value); break;
      case kHighAt: band_[2].set_hz(kHighHz[kit::clamp_int(choice, 0, kPlacesOfBand - 1)]); break;
      case kShelves:
        band_[0].set_shape(choice ? Shape::kLowShelf : Shape::kBell);
        band_[2].set_shape(choice ? Shape::kHighShelf : Shape::kBell);
        break;
      case kSnap: snap_.set(value, primed()); break;
      // 2 at half way and 12 dB more at the top.
      case kIron:
        step_up_.set(8.0f * value * value, primed());
        winding_.set(value, primed());
        break;
      case kHiss: set_hiss(primed()); break;
      case kOutput: output_.set(kit::db_to_gain(value), primed()); break;
      default: break;
    }
  }

  // From -92 dBFS, a clean desk's, to -52, one with a fault. None is none.
  void set_hiss(bool glide) {
    const float hiss = param(punch_desk::kHiss);
    for (kit::Hiss& side : hiss_) side.set(hiss > 0.0f ? kit::lerp(-92.0f, -52.0f, hiss) : -120.0f, 1.5f, glide);
  }

  // A noise of its own for each side of this strip at this place.
  void own_hiss() {
    const kit::StripTolerance own = kit::strip_tolerance(static_cast<int>(param(punch_desk::kStrip) + 0.5f));
    const int place = static_cast<int>(param(punch_desk::kPlace) + 0.5f);
    if (hiss_of_ == kit::hiss_seed(own, place, 0)) return;
    hiss_of_ = kit::hiss_seed(own, place, 0);
    for (int c = 0; c < 2; ++c) hiss_[c].init(sample_rate(), kit::hiss_seed(own, place, c));
    set_hiss(false);
  }

  void turn_strip(int number) {
    const kit::StripTolerance next = kit::strip_tolerance(number);
    for (int s = 0; s < 2; ++s) {
      from_[s] = own_[s];
      to_[s] = next.side[s];
    }
    blend_.snap(0.0f);
    blend_.set_target(1.0f);
    if (!primed()) land_strip();
  }
  void land_strip() {
    blend_.snap(1.0f);
    for (int s = 0; s < 2; ++s) own_[s] = to_[s];
    turned_ = true;
  }

  // Everything where it is aimed at, and nothing sounding on: at the start
  // and after a sleep, when there is nothing left to hear of it.
  void settle() {
    asleep_ = false;
    clock_.reset(kClock);
    for (kit::Smoother* knob : {&amount_, &gain_, &snap_, &step_up_, &winding_, &output_}) knob->snap(knob->target);
    places_.set(static_cast<int>(param(punch_desk::kPlace) + 0.5f), false);
    for (punch_desk::Band& band : band_) band.snap();
    land_strip();
    supply_.reset();
    rest_desk();
    for (float(&side)[kLatency] : late_)
      for (float& value : side) value = 0.0f;
    late_at_ = 0;
    warm_ = kWarm;  // a silence is what its filters hold
    drive_ = -1.0f;
  }
  void rest_desk() {
    twice_.reset();
    strip_.reset();
    bus_.reset();
    iron_.reset();
    ring_.reset();
    middle_.reset();
    front_.reset();
    core_ = lean_ = lift_ = height_ = 0.0f;
  }

  // Every kClock samples: what costs a square root or an exponential.
  void control() {
    if (blend_.remaining > 0) {
      const float t = blend_.next();
      for (int s = 0; s < 2; ++s) own_[s] = between(from_[s], to_[s], t);
      turned_ = true;
    }
    for (int b = 0; b < 3; ++b) {
      const bool low = b == 0;
      band_[b].move(low ? own_[0].low_corner : own_[0].high_corner, low ? own_[1].low_corner : own_[1].high_corner, turned_);
    }
    // Driven far past its rails the amplifier is a fuzz, and is kept from
    // folding back at the price of a little top.
    const float drive = amount_.value * gain_.value;
    const float guard = drive > 1.0f ? kit::clamp((kit::gain_to_db(drive) - 6.0f) / 12.0f, 0.0f, 1.0f) : 0.0f;
    if (turned_ || guard != guard_) {
      guard_ = guard;
      const kit::StageSpec left = punch_desk::amplifier_of(own_[0], guard);
      const kit::StageSpec right = punch_desk::amplifier_of(own_[1], guard);
      strip_.set(left, right);
      kit::SumSpec sum;
      sum.bleed_db = -78.0f;
      sum.bleed_corner = 2500.0f;
      bus_.set(sum, left, right);
    }
    if (turned_ || winding_.value != wound_) {
      wound_ = winding_.value;
      iron_.set(own_[0].bend(punch_desk::output_iron(wound_)), own_[1].bend(punch_desk::output_iron(wound_)));
      ring_.set(own_[0].high_corner, own_[1].high_corner, wound_);
    }
    if (turned_) drive_ = -1.0f;  // the gains of the sides are worked out again
    turned_ = false;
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

  // A part's heat: its drive, and apart from it the share of what is linear.
  static kit::Heat heat_at(float drive, float share) {
    kit::Heat heat = kit::Heat::at(drive);
    heat.share = heat.in > 0.0f ? kit::min(share, 1.0f) : 0.0f;
    return heat;
  }
  // Rails that come nearer: the same size meets more of the bend.
  static kit::Heat nearer(kit::Heat heat, float by) {
    heat.in *= by;
    heat.out /= by;
    return heat;
  }

  // The desk itself, both sides in place, kLatency samples late.
  void desk(float* left, float* right) {
    float late[2] = {late_[0][late_at_], late_[1][late_at_]};
    late_[0][late_at_] = *left;
    late_[1][late_at_] = *right;
    if (++late_at_ == kLatency) late_at_ = 0;

    if (amount_.value == 0.0f && warm_ < kWarm) {
      // At rest, or on the way out of it: the clean sound, while the filters
      // fill up behind it.
      if (amount_.target > 0.0f) {
        twice_.process(left, right, [](float*, float*) {});
        ++warm_;
      } else if (warm_ > 0) {
        twice_.reset();
        warm_ = 0;
      }
      gain_.next(), snap_.next(), step_up_.next(), winding_.next(), places_.tick();
      *left = late[0];
      *right = late[1];
      return;
    }

    const float amount = amount_.next();
    if (amount == 0.0f && amount_.target == 0.0f) {
      rest_desk();
      supply_.reset();
      warm_ = 0;
      share_ = 0.0f;
      side_gain_[0] = side_gain_[1] = 1.0f;
      drive_ = -1.0f;
      gain_.next(), snap_.next(), step_up_.next(), winding_.next(), places_.tick();
      *left = late[0];
      *right = late[1];
      return;
    }
    const float drive = amount * gain_.next();
    const float step_up = step_up_.next();
    const float snap = snap_.next(), winding = winding_.next();
    const kit::PlaceParts& at = places_.tick();
    if (drive != drive_ || step_up != stepped_ || at.strip != had_.strip || at.sum != had_.sum || at.output != had_.output) {
      drive_ = drive;
      stepped_ = step_up;
      had_ = at;
      share_ = kit::min(amount, 1.0f);
      // Behind a strip's amplifier the adding one is hit less hard than that.
      const float adding = at.sum * kit::lerp(kSumDrive, kGroupDrive, at.strip);
      loudest_ = kit::max(at.strip, adding) * drive;
      // Each place has a supply of its own: a channel's is quick, the group's
      // feeds two amplifiers and gives way furthest, the sum's is large.
      depth_ = kit::lerp(1.0f, kit::lerp(0.55f, 1.55f, at.strip), at.sum);
      supply_.rest(kit::lerp(0.075f, kit::lerp(0.18f, 0.12f, at.strip), at.sum));
      strip_heat_ = heat_at(drive * at.strip, share_ * at.strip);
      sum_heat_ = heat_at(drive * adding, share_ * at.sum);
      // What is linear in the iron is there as soon as the iron is: half a low
      // corner would be a dip, not a gentler one.
      const float whole = kit::min(4.0f * kit::min(amount, step_up), 1.0f);
      const float hit = kit::lerp(kChannelIron, 1.0f, 2.0f * at.output - 1.0f);
      iron_heat_ = heat_at(drive * hit * step_up, whole);
      // Nearest to the stick in a channel; a whole mix needs less of it.
      ring_share_ = share_ * whole * kit::lerp(1.2f, 0.6f, 2.0f * at.output - 1.0f);
      for (int s = 0; s < 2; ++s) side_gain_[s] = 1.0f + share_ * (own_[s].gain - 1.0f);
    }

    // What the supply has left turns the whole down first. The rails come
    // nearer with it, so a body that has given way is still the thicker.
    const float size = 0.5f * (std::fabs(*left) + std::fabs(*right));
    supply_.tick(size * loudest_, share_ * depth_ * (0.3f + snap * (1.4f + 0.9f * snap)), kLift);
    const float gone = 1.0f - supply_.left(), near = kRails * gone * gone, by = 1.0f + near / (1.0f + 0.3f * near);
    const float lift = kFirst * snap * supply_.front();
    const float whole = supply_.whole() * (1.0f + lift);
    *left *= whole;
    *right *= whole;
    const kit::Heat strip = nearer(strip_heat_, by), sum = nearer(sum_heat_, by);
    // A trace of the ring is always there; a front lets it free, up to twice
    // what went in.
    const float free = snap * (0.66f + 1.0f * snap) * (0.3f + 1.4f * winding) * supply_.front();
    const float height = ring_share_ * (winding * (0.055f + 0.15f * winding * winding) + free / (1.0f + 0.6f * free));
    float most = 0.0f;
    twice_.process(left, right, [&](float* a, float* b) {
      const float low[2] = {middle_.process(0, *a), middle_.process(1, *b)};
      most = kit::max(most, kit::max(std::fabs(low[0]), std::fabs(low[1])));
      float bent[2] = {low[0], low[1]};
      strip_.process(&bent[0], &bent[1], strip);
      bus_.process(&bent[0], &bent[1], sum);
      iron_.process(&bent[0], &bent[1], iron_heat_);
      *a += middle_.added(0, bent[0] - low[0]);
      *b += middle_.added(1, bent[1] - low[1]);
    });
    ring_.process(left, right, height);
    front_.process(left, right, share_, drive);
    const float full = kit::max(std::fabs(iron_.flux(0)), std::fabs(iron_.flux(1)));
    remember(&core_, full);
    remember(&lean_, most * loudest_ * by / punch_desk::kRail);
    remember(&lift_, lift);
    remember(&height_, height);
  }

  // The highest of a moment ago, for a reading.
  void remember(float* kept, float now) const { *kept = now > *kept ? now : settle_to_zero(*kept * level_fall_); }

  kit::ControlClock clock_;
  punch_desk::Band band_[3];
  punch_desk::Supply supply_;
  kit::Twice twice_;
  kit::Stage strip_;
  kit::SumBus bus_;
  kit::Iron iron_;
  punch_desk::Ring ring_;
  punch_desk::Middle middle_;
  kit::Character<punch_desk::Front> front_;
  kit::Places places_;
  kit::Hiss hiss_[2];
  uint64_t hiss_of_ = 0;
  kit::IdleGate idle_;

  kit::Smoother amount_, gain_, snap_, step_up_, winding_, output_;
  kit::SideTolerance own_[2], from_[2], to_[2];  // the strip's two sides, and between which two strips
  kit::LinearRamp blend_;
  bool turned_ = true, asleep_ = false;

  float late_[2][kLatency] = {};
  int late_at_ = 0, warm_ = kWarm;

  // Worked out when something moves.
  float drive_ = -1.0f, stepped_ = 0.0f, guard_ = -1.0f, wound_ = -1.0f, loudest_ = 1.0f, depth_ = 1.0f;
  float share_ = 1.0f, ring_share_ = 1.0f;
  float side_gain_[2] = {1.0f, 1.0f};
  kit::PlaceParts had_ = kit::parts_of(0);
  kit::Heat strip_heat_, sum_heat_, iron_heat_;

  float core_ = 0.0f, lean_ = 0.0f, lift_ = 0.0f, height_ = 0.0f, level_fall_ = 0.0f;
};

}  // namespace livemix
