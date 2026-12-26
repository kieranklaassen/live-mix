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
// they add stays far under the sound and falls away with its order. And it is
// warm by the way it gives way: the lows go down less than the rest and the
// highs more, so what is loud is full and round, and what is quiet is open.
//
// - A place has only the stages a real desk has there, and sliding valves of
//   its own (kChannel, kGroup, kSum). A channel is its input valve, its
//   equaliser and the valve that makes up for the fader, without iron: it
//   takes the point off one voice, lets it go soon, and has the most of the
//   octave. A group has the adding valve and a light transformer
//   behind the fader's: it lets a stroke's front through, holds what follows
//   further and for longer, and rounds it most. The sum is the adding valve
//   and the same transformer, worked harder: it leans slowly, keeps its lows
//   most, and works on the middle and the sides, so it opens as it leans.
// - The drive into the valves is Gain times Amount, and the level is given
//   back after each stage (kit::Heat), and after the sliding valve by what
//   music at home level loses there, so both change what the valves do and
//   not how loud a piece is. With Amount at none every stage hands on
//   its input bit for bit and what is left is the equaliser.
// - The valves (kit::Stage) are round from the first volt on and lopsided, so
//   the second harmonic leads and grows by 6 dB with each 6 dB of level.
//   A peak that makes the grid conduct shifts the bias of the stage, which
//   comes back in 100 ms. Glow is how lopsided they are, and how strong the
//   feedback at the sliding valve's cathode is: the octave, the fullness and
//   the roundness go up together.
// - They bend the lows and the low middle and leave the top as it is
//   (valve_desk_dsp::Load): two high notes at once make no low third one. A
//   group and the sum carry many sounds, so there they have less of the
//   second harmonic than in a channel, and lower down.
// - Soften is the sliding valve (glow.h): it takes peaks down by up to 14 dB
//   without bending them and comes back slowly.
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
#include "breath.h"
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
    using valve_desk_dsp::Breath;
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
    breath_.init(sr, Breath::kLowsHz, Breath::kMiddleHz, Breath::kHighsHz);
    tolerance_ = kit::strip_tolerance(static_cast<int>(kParamDefault[kStrip]));
    hiss_db_ = -120.0f;
    own_hiss(true);
    level_fall_ = std::exp(-1.0f / (0.12f * sr));
    lean_ = 0.0f;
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
      sliding_.rest(frames);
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
      const double slide = slide_.next() * all_.share;
      bool first = true;
      float most = 0.0f;
      twice_.process(&l, &r, [&](float* a, float* b) {
        float low, right_low;
        if (at_input_.in != 0.0f) {
          input_load_.take(a, b, &low, &right_low);
          most = larger(most, low, right_low, at_input_.in);
          input_.process(&low, &right_low, at_input_);
          input_load_.give(low, right_low, a, b);
        }
        if (!lows_.at_rest()) lows_.process(a, b);
        if (air_on_) {
          air_curve_[0].tick();
          air_curve_[1].tick();
          air_of_.process(a, b, air_curve_[0], air_curve_[1]);
        }
        if (all_.in == 0.0f) {
          if (first) sliding_.rest(1);
        } else {
          sliding_.process(a, b, all_, slide, first);
          if (at_sum_.in != 0.0f) bleed_.process(a, b, at_sum_);
          load_.take(a, b, &low, &right_low);
          most = larger(most, low, right_low, all_.in);
          fader_.process(&low, &right_low, at_fader_);
          adding_.process(&low, &right_low, at_sum_);
          load_.give(low, right_low, a, b);
        }
        first = false;
        *a *= sag;
        *b *= sag;
        iron_.process(a, b, at_iron_);
      });
      most *= 1.0f / kRail;
      lean_ = most > lean_ ? most : settle_to_zero(lean_ * level_fall_);

      breath_.process(&l, &r, all_.share, all_.in);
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
  // side that is held more. 1: by how much the supply gives way, in dB. 2: how
  // near the lows came to the rail of a valve a moment ago (1 is there; it
  // bends from the first volt on). All are 0 at rest.
  float meter(int index) const {
    if (index >= 3) return breath_.turned(index - 3);
    if (idle_.asleep()) return 0.0f;
    if (index == 0) return -kit::gain_to_db(kit::min(sliding_.gain(0), sliding_.gain(1)));
    if (index == 1) return -kit::gain_to_db(supply_.gain());
    return index == 2 ? lean_ : 0.0f;
  }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { breath_.hold_still(); }

 private:
  static constexpr int kControlPeriod = 32;
  static constexpr float kGlideSeconds = 0.02f;
  // Longer than the iron takes to let its flux go.
  static constexpr float kHoldSeconds = 2.0f;
  static constexpr float kCeiling = 16.0f;
  static constexpr uint64_t kHissSeed = 0x6A09E667F3BCC908ull;
  static constexpr float kHissTilt = -4.0f;
  // What the sliding valves of each place are: the fields in the order of
  // valve_desk_dsp::Lean.
  using Lean = valve_desk_dsp::Lean;
  static constexpr Lean kChannel = {0.0025, 0.011, 1.0, 1.0, 1.0, 0.7, 0.4, 0.35, 0.0};
  static constexpr Lean kGroup = {0.005, 0.008, 0.3, 1.8, 1.7, 0.6, 0.45, 0.6, 0.0};
  static constexpr double kGlowWarms = 2.2, kGlowRounds = 1.2;
  static constexpr Lean kSum = {0.006, 0.008, 0.6, 1.9, 2.2, 0.8, 0.25, 0.2, 1.0};
  // The input valve has more room than the others: it is the one the gain
  // stands in front of.
  static constexpr float kInputDrive = 0.7f;
  // Where a channel's valves stop, in full scale.
  static constexpr float kRail = 2.4f;

  static float guard(float x) {
    if (x >= -kCeiling && x <= kCeiling) return x;
    return x > kCeiling ? kCeiling : (x < -kCeiling ? -kCeiling : 0.0f);
  }
  // The most a valve was handed so far, for a reading.
  static float larger(float most, float left, float right, float in) {
    return kit::max(most, in * kit::max(std::fabs(left), std::fabs(right)));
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
        breath_.set_place(static_cast<int>(param(kPlace) + 0.5f));
        where_.set(param(kPlace) > 1.5f ? 1.0f : (param(kPlace) > 0.5f ? 0.5f : 0.0f), primed());
        break;
      case kStrip:
        tolerance_ = kit::strip_tolerance(static_cast<int>(param(kStrip) + 0.5f));
        for (int c = 0; c < 2; ++c) own_gain_[c].set(tolerance_.side[c].gain - 1.0f, primed());
        break;
      case kGain:
      case kAmount:
        drive_.set(drive_of(), primed());
        share_.set(kit::min(param(kAmount), 1.0f), primed());
        lift_.set(lift_of(), primed());
        break;
      case kGlow: glow_.set(param(kGlow), primed()); break;
      case kSoften:
        slide_.set(slide_of(), primed());
        lift_.set(lift_of(), primed());
        break;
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
        hiss_db_ = hiss > 0.0f ? -58.0f + 40.0f * std::log10(hiss) : -120.0f;
        for (kit::Hiss& side : hiss_) side.set(hiss_db_, kHissTilt, primed());
        if (hiss > 0.0f) hissing_ = true;
        break;
      }
      case kOutput: output_.set(kit::db_to_gain(param(kOutput)), primed()); break;
      default: break;
    }
    turned_ = true;
  }

  // Over the middle Amount runs the desk hotter by its square: 12 dB at the top.
  float drive_of() const {
    const float amount = param(valve_desk::kAmount);
    return (amount > 1.0f ? amount * amount : amount) * kit::db_to_gain(param(valve_desk::kGain));
  }
  float slide_of() const { return kSlideMost * param(valve_desk::kSoften) * param(valve_desk::kSoften); }
  // The valve that makes up for the sliding one, over none: what a piece of
  // music at home level loses there on average. So Gain and Soften change how
  // a sound is held and not how loud it is, and what is quiet comes forward.
  float lift_of() const {
    const float bias = slide_of() * kit::max(0.0f, kMusic * drive_of() - static_cast<float>(valve_desk_dsp::SlidingValve::kConduct));
    const float lift = (1.0f + bias) / (1.0f + static_cast<float>(valve_desk_dsp::SlidingValve::kLeast) * bias);
    return kit::min(lift, kLiftMost) - 1.0f;
  }

  // How far the supply gives way: whole at the sum, half of it for a channel.
  float give_of() const {
    const float sag = param(valve_desk::kSag);
    return kGiveMost * sag * sag * (0.5f + 0.5f * where_.value);
  }

  // Each side of each strip at each place hisses by itself: many alike would
  // add up as one and not as a crowd. A new one opens in 30 ms.
  void own_hiss(bool fresh) {
    const uint64_t own = 8u * static_cast<uint64_t>(tolerance_.seed) + 2u * static_cast<uint64_t>(param(valve_desk::kPlace) + 0.5f);
    if (!fresh && own == hiss_of_) return;
    hiss_of_ = own;
    for (int c = 0; c < 2; ++c) {
      hiss_[c].init(sample_rate(), kHissSeed + own + static_cast<uint64_t>(c));
      hiss_[c].set(hiss_db_, kHissTilt, false);
    }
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
    breath_.reset();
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
    lean_ = 0.0f;
    resting_ = true;
  }

  // Every 32 samples while something moves: the pots, and what the valves are.
  void control() {
    if (!turned_) return;
    own_hiss(false);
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
        // A slope that is halfway down an octave lower, so that it closes the
        // sound and not only what lies over it.
        air_curve_[c].high_shelf(0.5f * own, air_.value, 0.5f);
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
    const float lop = std::pow(glow_.value, 1.6f);
    kit::StageSpec valve;
    const float rail = kRail + 0.4f * kit::min(2.0f * at_sum, 1.0f);
    valve.up = rail - 0.3f * lop, valve.down = rail + 0.3f * lop, valve.knee = 1.0f;
    valve.shift = 1.0f, valve.conduct = 0.35f, valve.recover = 0.1f;
    // The two stages of a place share the second harmonic between them. On
    // many sounds at once it is their difference tones as well, so a group and
    // the sum have less of it than a channel, and lower down.
    kit::StageSpec first = valve, adding = valve;
    valve.second = 0.032f * lop * (1.0f - 0.4f * kit::min(2.0f * at_sum, 1.0f));
    first.second = 0.032f * lop, first.shift = 0.6f;
    adding.second = 0.03f * lop, adding.shift = 0.0f;  // a pair that pushes and pulls: its bias stays
    fader_.set(left.bend(valve), right.bend(valve));
    input_.set(left.bend(first), right.bend(first));
    adding_.set(left.bend(adding), right.bend(adding));
    input_load_.set(1300.0f);
    load_.set(1300.0f - 400.0f * kit::min(2.0f * at_sum, 1.0f));
    kit::IronSpec iron = kit::nickel_iron(0.35f);
    iron.lag = 0.00001f, iron.soft = 0.8f;  // a core with a gap in it: it fills slowly
    iron.ring_hz = 0.0f;  // the valve before it damps its resonance away
    iron_.set(left.bend(iron), right.bend(iron));

    Lean lean = at_sum < 0.5f ? Lean::between(kChannel, kGroup, 2.0 * at_sum) : Lean::between(kGroup, kSum, 2.0 * at_sum - 1.0);
    // A valve that glows brighter amplifies more, so the feedback at its
    // cathode is stronger, and so is all that follows from its going.
    lean.feedback *= kGlowWarms * glow_.value + 1.0 - 0.4 * kGlowWarms;
    lean.edge *= kGlowRounds * glow_.value + 1.0 - 0.4 * kGlowRounds;
    sliding_.set(lean, param(valve_desk::kRecovery));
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
  static constexpr float kLiftMost = 2.8f;  // 9 dB
  static constexpr float kMusic = 0.22f;  // where the strokes of music at home level hold the grid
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
  kit::Character<valve_desk_dsp::Breath> breath_;
  kit::StripTolerance tolerance_;
  kit::Hiss hiss_[2];
  uint64_t hiss_of_ = 0;
  float hiss_db_ = -120.0f;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  bool air_on_ = false, hissing_ = false, turned_ = true, resting_ = true;
  float lean_ = 0.0f, level_fall_ = 0.0f;
};

}  // namespace livemix
