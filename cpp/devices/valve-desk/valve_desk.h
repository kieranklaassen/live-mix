#pragma once

// Valve Desk: a channel, a group or the sum of a mixer in which every stage
// is a valve.
//
//   in ─► twice the rate ─► input valve ─► passive equaliser ─► sliding valve ─►
//         fader's valve ─► adding valve ─► × supply ─► output iron ─►
//         back to the rate ─► × output ─► + hiss ─► out
//
// It gives way before it bends. Two things take a loud sound down as a whole,
// with nothing added to it: the sliding valve in some milliseconds and the
// supply in some more. The valves around them have room to spare, so what
// they add stays far under the sound and falls away with its order.
//
// - A place has only the stages a real desk has there. A channel is its input
//   valve, its equaliser and the valve that makes up for the fader, and hands
//   its sound on without iron. A group adds up, so it has the adding valve
//   and a light transformer behind the fader's; the sum is the adding valve
//   and the same transformer, worked harder.
// - The drive into the valves is Gain times Amount, and the level is given
//   back after each stage (kit::Heat), so both change what the valves do and
//   not how loud a clean sound is. With Amount at none every stage hands on
//   its input bit for bit and what is left is the equaliser.
// - The valves (kit::Stage) are round from the first volt on and lopsided, so
//   the second harmonic leads and grows by 6 dB with each 6 dB of level.
//   Glow is how lopsided. A peak that makes the grid conduct shifts the bias
//   of the stage, which comes back in 100 ms.
// - They bend the lows and the low middle and leave the top as it is
//   (valve_desk_dsp::Load): two high notes at once make no low third one. A
//   group and the sum carry many sounds, so there they have less of the
//   second harmonic than in a channel, and lower down.
// - Soften is the sliding valve (glow.h): it takes peaks down by up to 14 dB
//   without bending them, comes back slowly, and is rounder the more it holds.
// - Sag is the supply (glow.h) that both sides share: 1.5 dB at the
//   sum with the knob in the middle and 5 dB full up, half of that where only
//   one strip hangs on it.
// - The equaliser stands between two valves and at every place, as a passive
//   one has to, so what it lifts is what the next valve bends. The lows are a
//   circuit with two pots (passive_lows.h); the air is a bell whose width is
//   its own, or, turned down, a shelf that closes the top.
// - No two strips are alike: the number gives each side its own small errors
//   in gain, corners, rails and bias (kit::strip_tolerance).
// - Hiss is there while something plays and is none at rest.

#include <initializer_list>

#include "../../kit/kit.h"
#include "../../kit/desk.h"
#include "glow.h"
#include "params.gen.h"
#include "passive_lows.h"

namespace livemix {

class ValveDesk : public kit::DeviceBase<valve_desk::kNumParams> {
 public:
  // What the manifest reports as latencySamples.
  static constexpr int kLatency = kit::Twice::kLatency;

  void init(float sample_rate) {
    using namespace valve_desk;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    const float twice = 2.0f * sr;
    for (kit::Smoother* s : {&drive_, &share_, &slide_, &lift_, &give_, &output_, &own_gain_[0], &own_gain_[1]})
      s->set_time(kSmoothingSeconds, sr);
    for (kit::Smoother* s : {&boost_, &cut_, &low_at_, &air_, &air_at_, &air_wide_, &glow_, &where_})
      s->set_time(kGlideSeconds, sr / kControlPeriod);
    places_.init(sr);
    twice_.init();
    input_.init(twice);
    fader_.init(twice);
    adding_.init(twice);
    input_load_.init(twice);
    load_.init(twice);
    bleed_.init(twice);
    bleed_.set(-64.0f, 1200.0f);
    iron_.init(twice);
    lows_.init(twice);
    for (kit::Curve& curve : air_curve_) curve.init(twice);
    air_of_.reset();
    air_on_ = hissing_ = false;
    sliding_.init(twice);
    supply_.init(sr);
    tolerance_ = kit::strip_tolerance(static_cast<int>(kParamDefault[kStrip]));
    for (int c = 0; c < 2; ++c) hiss_[c].init(sr, kHissSeed + static_cast<uint64_t>(c));
    clock_.reset(kControlPeriod);
    idle_.reset(sr, kHoldSeconds);
    for (int id = 0; id < kNumParams; ++id) apply(id);
    settle();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void process(int frames) {
    frames = begin_block(frames);
    const bool was_asleep = idle_.asleep();
    if (!idle_.wake(input_present(frames))) {
      silence_output(frames);
      if (!resting_) clear();
      sliding_.rest(2 * frames);
      supply_.rest(frames);
      return;
    }
    // Whatever was turned while nothing sounded is there at once.
    if (was_asleep) settle();
    resting_ = false;

    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      l = guard(l);
      r = guard(r);
      const bool sounding = l != 0.0f || r != 0.0f;
      if (clock_.tick()) control();
      heats();

      const float sag = supply_.process(l, r, all_.in, give_.next() * all_.share);
      const double slide = slide_.next() * all_.share, edge = kEdge;
      twice_.process(&l, &r, [&](float* a, float* b) {
        float low, right_low;
        if (at_input_.in != 0.0f) {
          input_load_.take(a, b, &low, &right_low);
          input_.process(&low, &right_low, at_input_);
          input_load_.give(low, right_low, a, b);
        }
        if (!lows_.at_rest()) lows_.process(a, b);
        if (air_on_) {
          air_curve_[0].tick();
          air_curve_[1].tick();
          air_of_.process(a, b, air_curve_[0], air_curve_[1]);
        }
        if (all_.in != 0.0f) sliding_.process(a, b, all_, slide, edge);
        if (all_.in != 0.0f) {
          if (at_sum_.in != 0.0f) bleed_.process(a, b, at_sum_);
          load_.take(a, b, &low, &right_low);
          fader_.process(&low, &right_low, at_fader_);
          adding_.process(&low, &right_low, at_sum_);
          load_.give(low, right_low, a, b);
        }
        *a *= sag;
        *b *= sag;
        iron_.process(a, b, at_iron_);
      });

      const float output = output_.next() * (1.0f + all_.share * lift_.next());
      l *= output * (1.0f + all_.share * own_gain_[0].next());
      r *= output * (1.0f + all_.share * own_gain_[1].next());
      if (hissing_) {
        const float level = output_.value * all_.share;
        l += level * hiss_[0].process(sounding);
        r += level * hiss_[1].process(sounding);
      }
      out_left_[i] = l;
      out_right_[i] = r;
    }
    idle_.settle(output_peak(frames), frames);
  }

  // 0: by how much the sliding valves hold the sound down now, in dB, the
  // side that is held more. 1: by how much the supply gives way, in dB. Both
  // are 0 at rest.
  float meter(int index) const {
    if (idle_.asleep()) return 0.0f;
    if (index == 0) return -kit::gain_to_db(kit::min(sliding_.gain(0), sliding_.gain(1)));
    if (index == 1) return -kit::gain_to_db(supply_.gain());
    return 0.0f;
  }

 private:
  static constexpr int kControlPeriod = 32;
  static constexpr float kGlideSeconds = 0.02f;
  // Longer than the iron takes to let its flux go.
  static constexpr float kHoldSeconds = 2.0f;
  static constexpr float kCeiling = 16.0f;
  static constexpr uint64_t kHissSeed = 0x6A09E667F3BCC908ull;
  // How much of the highs goes with the gain of the sliding valve.
  static constexpr double kEdge = 1.1;
  // The input valve has more room than the others: it is the one the gain
  // stands in front of.
  static constexpr float kInputDrive = 0.7f;

  static float guard(float x) {
    if (x >= -kCeiling && x <= kCeiling) return x;
    return x > kCeiling ? kCeiling : (x < -kCeiling ? -kCeiling : 0.0f);
  }
  static float low_hz(int choice) { return choice == 0 ? 30.0f : choice == 1 ? 60.0f : 100.0f; }
  static float air_hz(int choice) { return choice == 0 ? 8000.0f : choice == 1 ? 12000.0f : 16000.0f; }

  // A part's heat: the drive and the share, each as far as the place has it.
  static kit::Heat part_of(const kit::Heat& all, float part, float drive = 1.0f) {
    kit::Heat heat = kit::Heat::at(all.in * part * drive);
    heat.share = heat.in == 0.0f ? 0.0f : all.share * kit::min(part, 1.0f);
    return heat;
  }

  void apply(int id) {
    using namespace valve_desk;
    switch (id) {
      case kPlace:
        places_.set(static_cast<int>(param(kPlace) + 0.5f), primed());
        where_.set(param(kPlace) > 1.5f ? 1.0f : (param(kPlace) > 0.5f ? 0.5f : 0.0f), primed());
        break;
      case kStrip:
        tolerance_ = kit::strip_tolerance(static_cast<int>(param(kStrip) + 0.5f));
        for (int c = 0; c < 2; ++c) own_gain_[c].set(tolerance_.side[c].gain - 1.0f, primed());
        break;
      case kGain:
      case kAmount:
        drive_.set(param(kAmount) * kit::db_to_gain(param(kGain)), primed());
        share_.set(kit::min(param(kAmount), 1.0f), primed());
        break;
      case kGlow: glow_.set(param(kGlow), primed()); break;
      case kSoften: {
        const float slide = kSlideMost * param(kSoften) * param(kSoften);
        slide_.set(slide, primed());
        // What strokes cost a piece of music at home level on average, so
        // that it keeps its level and what is quiet comes forward.
        lift_.set(kit::db_to_gain(kLiftDb * slide) - 1.0f, primed());
        break;
      }
      case kLowBoost: boost_.set(param(kLowBoost), primed()); break;
      case kLowCut: cut_.set(param(kLowCut), primed()); break;
      case kLowAt: low_at_.set(std::log2(low_hz(static_cast<int>(param(kLowAt) + 0.5f))), primed()); break;
      case kAir: air_.set(param(kAir), primed()); break;
      case kAirAt: air_at_.set(std::log2(air_hz(static_cast<int>(param(kAirAt) + 0.5f))), primed()); break;
      case kAirWidth: air_wide_.set(param(kAirWidth), primed()); break;
      case kSag: give_.set(give_of(), primed()); break;
      case kHiss: {
        const float hiss = param(kHiss);
        // As the knob's square, from none to -58 dBFS.
        const float db = hiss > 0.0f ? -58.0f + 40.0f * std::log10(hiss) : -120.0f;
        for (kit::Hiss& side : hiss_) side.set(db, -4.0f, primed());
        if (hiss > 0.0f) hissing_ = true;
        break;
      }
      case kOutput: output_.set(kit::db_to_gain(param(kOutput)), primed()); break;
      default: break;
    }
    turned_ = true;
  }

  // How far the supply gives way: whole at the sum, half of it for a channel.
  float give_of() const {
    const float sag = param(valve_desk::kSag);
    return kGiveMost * sag * sag * (0.5f + 0.5f * where_.value);
  }

  // Everything where it is wanted, at once.
  void settle() {
    for (kit::Smoother* s : {&boost_, &cut_, &low_at_, &air_, &air_at_, &air_wide_, &glow_, &where_, &drive_, &share_,
                             &slide_, &lift_, &give_, &output_, &own_gain_[0], &own_gain_[1]})
      s->snap(s->target);
    places_.set(static_cast<int>(param(valve_desk::kPlace) + 0.5f), false);
    give_.snap(give_of());
    for (kit::Curve& curve : air_curve_) curve.snap();
    turned_ = true;
    known_drive_ = -1.0f;
    clock_.reset(kControlPeriod);
  }

  // The stages empty; the charge of the bias and the supply goes on leaving
  // by itself (rest).
  void clear() {
    twice_.reset();
    input_.reset();
    fader_.reset();
    adding_.reset();
    input_load_.reset();
    load_.reset();
    bleed_.reset();
    iron_.reset();
    lows_.reset();
    air_of_.reset();
    for (kit::Hiss& side : hiss_) side.reset();
    resting_ = true;
  }

  // Every 32 samples while something moves: the pots, and what the valves are.
  void control() {
    if (!turned_) return;
    bool moving = false;
    for (kit::Smoother* s : {&boost_, &cut_, &low_at_, &air_, &air_at_, &air_wide_, &glow_, &where_}) {
      s->next();
      moving = moving || !s->settled();
    }
    const kit::SideTolerance& left = tolerance_.side[0];
    const kit::SideTolerance& right = tolerance_.side[1];
    lows_.set(boost_.value, cut_.value, std::exp2(low_at_.value), left.low_corner, right.low_corner);

    const float hz = std::exp2(air_at_.value);
    // Kept in the path while it stands at none until the glide there is over.
    const bool air = air_.value != 0.0f || !air_.settled();
    if (air && !air_on_) air_of_.reset();
    for (int c = 0; c < 2; ++c) {
      const float own = hz * tolerance_.side[c].high_corner;
      if (air_.value > 0.0f) {
        air_curve_[c].bell(own, air_.value, 1.8f * std::exp2(-2.6f * air_wide_.value));
      } else {
        air_curve_[c].high_shelf(own, air_.value, 0.5f);
      }
    }
    if (air) {
      air_on_ = true;
    } else if (!moving) {
      air_on_ = false;
      air_of_.reset();
    }

    // Round from the first volt on, with all the room the curve can have: the
    // sliding valve and the supply give way long before these do.
    const float at_sum = where_.value;
    const float lop = std::pow(glow_.value, 1.3f);
    kit::StageSpec valve;
    valve.up = 2.75f - 0.4f * lop, valve.down = 2.75f + 0.3f * lop, valve.knee = 1.0f;
    valve.shift = 1.0f, valve.conduct = 0.35f, valve.recover = 0.1f;
    // The two stages of a place share the second harmonic between them. On
    // many sounds at once it is their difference tones as well, so a group and
    // the sum have less of it than a channel, and lower down.
    kit::StageSpec first = valve, adding = valve;
    valve.second = 0.032f * lop * (1.0f - 0.4f * kit::min(2.0f * at_sum, 1.0f));
    first.second = 0.032f * lop, first.shift = 0.6f;
    adding.second = 0.03f * lop, adding.shift = 0.5f, adding.recover = 0.14f, adding.conduct = 0.4f;
    fader_.set(left.bend(valve), right.bend(valve));
    input_.set(left.bend(first), right.bend(first));
    adding_.set(left.bend(adding), right.bend(adding));
    input_load_.set(1600.0f);
    load_.set(1600.0f - 700.0f * kit::min(2.0f * at_sum, 1.0f));
    kit::IronSpec iron = kit::nickel_iron(0.35f);
    iron.lag = 0.0003f, iron.soft = 0.8f;  // a core with a gap in it: it fills slowly
    iron_.set(left.bend(iron), right.bend(iron));

    // The valves of the sum have larger capacitors: they let a stroke's front
    // through and lean on the mix more slowly.
    sliding_.set_times(0.01f * (1.0f + 0.8f * at_sum), param(valve_desk::kRecovery) * (1.0f + at_sum));
    give_.set(give_of(), true);
    turned_ = moving;
  }

  // How hot each part runs, worked out again only when something moves.
  void heats() {
    const float drive = drive_.next(), share = share_.next();
    const kit::PlaceParts& at = places_.tick();
    if (drive == known_drive_ && share == known_share_ && at.input == known_.input && at.sum == known_.sum &&
        at.strip == known_.strip) {
      return;
    }
    known_drive_ = drive, known_share_ = share, known_ = at;
    all_ = kit::Heat::at(drive);
    all_.share = all_.in == 0.0f ? 0.0f : share;
    at_input_ = part_of(all_, at.input, kInputDrive);
    at_fader_ = part_of(all_, at.strip);
    at_sum_ = part_of(all_, at.sum);
    // A channel has no iron of its own; the sum's is worked harder.
    at_iron_ = part_of(all_, kit::max(0.0f, 2.0f * at.output - 1.0f), kIronDrive);
  }

  static constexpr float kSlideMost = 12.0f;
  static constexpr float kLiftDb = 0.28f;  // for each unit of slide: 0.3 dB with Soften where it stands at first
  static constexpr float kIronDrive = 1.2f;
  static constexpr float kGiveMost = 0.76f;  // 4.9 dB; 1.5 dB with the knob in the middle

  kit::Smoother drive_, share_, slide_, lift_, give_, output_, own_gain_[2];
  kit::Smoother boost_, cut_, low_at_, air_, air_at_, air_wide_, glow_, where_;
  kit::Places places_;
  kit::PlaceParts known_ = {};
  float known_drive_ = -1.0f, known_share_ = -1.0f;
  kit::Heat all_, at_input_, at_fader_, at_sum_, at_iron_;

  kit::Twice twice_;
  kit::Stage input_, fader_, adding_;
  valve_desk_dsp::Load input_load_, load_;
  kit::Bleed bleed_;
  kit::Iron iron_;
  valve_desk_dsp::PassiveLows lows_;
  kit::Curve air_curve_[2];
  kit::Section air_of_;
  valve_desk_dsp::SlidingValve sliding_;
  valve_desk_dsp::Supply supply_;
  kit::StripTolerance tolerance_;
  kit::Hiss hiss_[2];
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  bool air_on_ = false, hissing_ = false, turned_ = true, resting_ = true;
};

}  // namespace livemix
