#pragma once

// Iron Desk: a strip, a group or the sum of a mixing desk whose amplifiers are
// transistors in class A between two pieces of iron, with an equaliser of
// coils.
//
//   channel   equaliser > input iron > pair > output iron
//   group     equaliser > resistor bus > pair > output iron (harder)
//   sum       equaliser > resistor bus > output iron (hardest)
//
// What bends runs at twice the rate in kit::Twice, whose way back carries
// only what the chain changed, so that with Amount at none and the equaliser
// at rest the output is the input, 31 samples late. Gain drives into the
// desk and is given back behind it.

#include <initializer_list>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "amplifier.h"
#include "coils.h"
#include "params.gen.h"
#include "transformers.h"
#include "weight.h"

namespace livemix {

class IronDesk : public kit::DeviceBase<iron_desk::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;
  enum Meter { kLevel, kFlux, kCoil, kHeld, kForward, kRounded, kBent, kDeepBy };  // in the order of device.json

  void init(float sample_rate) {
    using namespace iron_desk;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float rate = this->sample_rate();
    twice_.init();
    amount_.init(rate);
    places_.init(rate);
    for (kit::Smoother* smooth : {&gain_, &iron_, &output_, &own_[0], &own_[1]}) {
      smooth->set_time(kSmoothingSeconds, rate);
    }
    // A jump of what drives a stage that bends is heard in the bending.
    gain_.set_time(0.012f, rate);
    iron_.set_time(0.012f, rate);
    coils_.init(rate);
    input_.init(2.0f * rate);
    load_.init(2.0f * rate);
    point_.init(2.0f * rate);
    bleed_.init(2.0f * rate);
    bleed_.set(iron_desk::kBusBleedDb, iron_desk::kBusBleedHz);
    bus_.init(2.0f * rate);
    pair_.init(2.0f * rate);
    out_.init(2.0f * rate);
    weight_.init(rate, Weight::kLowsHz, Weight::kMiddleHz, Weight::kHighsHz);
    // The longest silence inside: the way there and back of kit::Twice, and
    // the slow swing of a coupling capacitor through nought.
    idle_.reset(rate, 2.0f);  // as long as the iron remembers a low note
    level_fall_ = 1.0f / (0.12f * rate);
    asleep_ = false;
    for (int id = 0; id < kNumParams; ++id) apply(id);
    rest();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(input_present(frames))) {
      if (!asleep_) rest();
      silence_output(frames);
      return;
    }
    if (asleep_) weight_.reset();  // at the place it was turned to meanwhile
    asleep_ = false;
    for (int i = 0; i < frames; ++i) {
      float in[2];
      take_input(i, &in[0], &in[1]);
      for (float& x : in) {
        if (!(x > -kMost && x < kMost)) x = 0.0f;  // and what is no number
      }
      const bool sounding = in[0] != 0.0f || in[1] != 0.0f;

      const kit::Heat heat = amount_.tick();
      const kit::PlaceParts& at = places_.tick();
      share_out(heat, at, iron_.next());
      const float gain = gain_.next();
      const float back = give_back(gain, heat.share) * output_.next();

      float left = in[0] * gain, right = in[1] * gain;
      coils_.tick(&left, &right, heat);
      twice_.process(&left, &right, [&](float* a, float* b) {
        input_.process(a, b, first_);
        amplify(a, b, sum_, strip_);
        out_.process(a, b, last_);
      });

      weight_.process(&left, &right, heat.share, heat.in);

      const float size = kit::max(std::fabs(left), std::fabs(right));
      remember(&level_, size);
      remember(&rounded_, static_cast<float>(point_.lost()));
      remember(&fed_, 0.0f);
      remember(&added_, 0.0f);
      turned_ = static_cast<float>(point_.gain()) * gain * gain_back_;
      out_left_[i] = left * back * (1.0f + heat.share * own_[0].next()) + hiss_[0].process(sounding);
      out_right_[i] = right * back * (1.0f + heat.share * own_[1].next()) + hiss_[1].process(sounding);
    }
    idle_.settle(output_peak(frames), frames);
  }

  // What the display draws: the peak behind the iron over home, how full the
  // core at the output is, how far the coil of the middle gives way; what the
  // pair has the level turned to, with what is given back for it; how far the
  // middle stands out of that and how much of the top is lost, as shares; and
  // the share of the wave that the pair bends away.
  float meter(int index) const {
    using namespace iron_desk;
    if (index >= kDeepBy) return weight_.turned(index - kDeepBy);
    if (asleep_) return index == kLevel ? kQuiet : 0.0f;
    switch (index) {
      case kLevel: return kit::max(kQuiet, kit::gain_to_db(level_ / kit::kHome));
      case kFlux: return kit::min(out_.held(), 2.0f);
      case kCoil: return kit::min(coils_.given(), CoilBell::kMost);
      case kHeld: return kit::gain_to_db(turned_);
      case kForward: return static_cast<float>(point_.middle());
      case kRounded: return rounded_;
      case kBent: return fed_ > 1.0e-4f ? kit::min(added_ / fed_, 1.0f) : 0.0f;
      default: return 0.0f;
    }
  }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { weight_.hold_still(); }

 private:
  static constexpr float kMost = 1000.0f;
  static constexpr float kQuiet = -60.0f;
  static constexpr float kSetBy = 0.15f;  // the peak of a sound at home by which the fader is set
  static constexpr float kGivenBack = 0.6f;  // how much of what is held of it, in decibels

  // What drove into the desk is given back behind it, and with it most of what
  // the desk holds of a sound at home that is driven so. The gain changes how
  // the desk sounds and little of how loud it is; and what is far louder than
  // home stays held. A bus is given back less: there the lows that bloom make up
  // for the rest.
  float give_back(float gain, float share) {
    if (gain != gain_was_ || drive_ != drive_was_) {
      gain_was_ = gain;
      drive_was_ = drive_;
      const float swing = kSetBy * kit::min(drive_, 1.0f);
      const float held = iron_desk::WorkingPoint::gain_at(swing * gain) / iron_desk::WorkingPoint::gain_at(swing);
      const float most = kGivenBack * (1.0f - 0.7f * at_was_.sum);
      gain_back_ = std::pow(1.0f + share * (held - 1.0f), -most) / gain;
    }
    return gain_back_;
  }

  // How hot each part runs: worked out again only while something moves.
  void share_out(const kit::Heat& heat, const kit::PlaceParts& at, float iron) {
    if (heat.in == heat_was_ && iron == iron_was_ && at.input == at_was_.input && at.sum == at_was_.sum &&
        at.strip == at_was_.strip) {
      return;
    }
    heat_was_ = heat.in;
    iron_was_ = iron;
    at_was_ = at;
    first_ = heat.times(at.input * iron);
    // A group and the sum carry many, and run cooler than a channel. The two
    // pairs of a group share the bending.
    strip_ = heat.times(at.strip * (1.0f - 0.65f * at.sum));
    sum_ = heat.times(at.sum * (0.7f - 0.25f * at.strip));
    drive_ = heat.in * (1.0f - at.sum * (0.2f - 0.1f * at.strip));
    last_ = iron_desk::work_of(heat, (0.4f + 0.6f * at.output) * iron);
  }

  // The bus and the pair behind it, bent by the current that the iron asks of
  // them. What does not bend passes as it came, to the last bit.
  void amplify(float* left, float* right, const kit::Heat& sum, const kit::Heat& strip) {
    if (sum.none() && strip.none()) {
      if (!cold_) {
        load_.reset();
        point_.reset();
        bus_.process(left, right, sum);
        pair_.process(left, right, strip);
        cold_ = true;
      }
      return;
    }
    cold_ = false;
    bleed_.process(left, right, sum);
    const kit::Two x = {*left, *right};
    const kit::Two current = load_.current(x);
    const kit::Two held = point_.process(x, current, drive_, kit::max(sum.share, strip.share));
    if (point_.looked()) load_.still();
    const kit::Two before = current * point_.gain();
    float a = static_cast<float>(before[0]), b = static_cast<float>(before[1]);
    const kit::Two into = {a, b};
    bus_.process(&a, &b, sum);
    pair_.process(&a, &b, strip);
    const kit::Two added = kit::Two{a, b} - into;
    fed_ = kit::max(fed_, most_of(into));
    added_ = kit::max(added_, most_of(added));
    const kit::Two y = held + load_.volts(added);
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  static float most_of(const kit::Two& x) {
    const kit::Two size = kit::size_of(x);
    return static_cast<float>(size[0] > size[1] ? size[0] : size[1]);
  }
  // The highest of a moment ago, for a reading.
  void remember(float* kept, float now) const { *kept = now > *kept ? now : flush_denormal(*kept - *kept * level_fall_); }

  // Nothing sounds: every part forgets, every glide lands, and the noise
  // begins again from its seed, so that what comes next does not hang on how
  // long the silence was or in what blocks it was asked for.
  void rest() {
    twice_.reset();
    coils_.reset();
    input_.reset();
    load_.reset();
    point_.reset();
    bleed_.reset();
    bus_.reset();
    pair_.reset();
    out_.reset();
    weight_.set_place(place());
    weight_.reset();
    level_ = rounded_ = fed_ = added_ = 0.0f;
    turned_ = 1.0f;
    for (kit::Smoother* smooth : {&gain_, &iron_, &output_, &own_[0], &own_[1]}) smooth->snap(smooth->target);
    amount_.set(param(iron_desk::kAmount), false);
    places_.set(place(), false);
    hiss_of_ = 0;
    own_hiss();
    asleep_ = true;
  }

  int choice(int id) const { return static_cast<int>(param(id) + 0.5f); }
  int place() const { return choice(iron_desk::kPlace); }

  void apply(int id) {
    using namespace iron_desk;
    const bool glide = primed() && !asleep_;
    switch (id) {
      case kPlace:
        places_.set(place(), glide);
        weight_.set_place(place());
        set_hiss(glide);
        own_hiss();
        break;
      case kStrip: set_strip(glide); break;
      case kGain: gain_.set(kit::db_to_gain(param(kGain)), glide); break;
      case kAmount: amount_.set(param(kAmount), glide); break;
      case kLowCut: coils_.set_low_cut(choice(kLowCut), glide); break;
      case kLow: coils_.set_low(param(kLow), glide); break;
      case kLowAt: coils_.set_low_at(choice(kLowAt), glide); break;
      case kMiddle: coils_.set_middle(param(kMiddle), glide); break;
      case kMiddleAt: coils_.set_middle_at(choice(kMiddleAt), glide); break;
      case kHigh: coils_.set_high(param(kHigh), glide); break;
      case kIron: iron_.set(iron_drive(param(kIron)), glide); break;
      case kHiss: set_hiss(glide); break;
      case kOutput: output_.set(kit::db_to_gain(param(kOutput)), glide); break;
      default: break;
    }
  }

  // None is no iron at all, the middle is the desk as it was built, and the
  // whole is a core a quarter as large: 12 dB more into it.
  static float iron_drive(float knob) {
    return knob <= 0.5f ? 2.0f * knob : std::exp2(4.0f * (knob - 0.5f));
  }

  void set_strip(bool glide) {
    using namespace iron_desk;
    const kit::StripTolerance own = kit::strip_tolerance(choice(kStrip));
    coils_.set_strip(own);
    input_.set(own.side[0].bend(input_iron()), own.side[1].bend(input_iron()));
    out_.set(own.side[0].bend(output_iron()), own.side[1].bend(output_iron()));
    pair_.set(own.side[0].bend(pair_of_transistors()), own.side[1].bend(pair_of_transistors()));
    bus_.set(own.side[0].bend(bus_pair()), own.side[1].bend(bus_pair()));
    for (int s = 0; s < 2; ++s) own_[s].set(own.side[s].gain - 1.0f, glide);
    own_hiss();
  }

  // A noise of its own for each side of this strip at this place.
  void own_hiss() {
    const kit::StripTolerance own = kit::strip_tolerance(choice(iron_desk::kStrip));
    if (hiss_of_ == kit::hiss_seed(own, place(), 0)) return;
    hiss_of_ = kit::hiss_seed(own, place(), 0);
    for (int s = 0; s < 2; ++s) hiss_[s].init(sample_rate(), kit::hiss_seed(own, place(), s));
    set_hiss(false);
  }

  // A pair of transistors hisses a little darkly, and behind the resistors of
  // a bus it has to lift what they lose.
  void set_hiss(bool glide) {
    const float knob = param(iron_desk::kHiss);
    const float more = place() == kit::kPlaceChannel ? 0.0f : (place() == kit::kPlaceGroup ? 3.0f : 5.0f);
    const float db = knob > 0.0f ? -92.0f + 34.0f * knob + more + 8.0f * kit::min(0.0f, std::log2(20.0f * knob)) : -120.0f;
    for (kit::Hiss& side : hiss_) side.set(db, -2.0f, glide);
  }

  kit::Twice twice_;
  kit::Amount amount_;
  kit::Places places_;
  kit::Smoother gain_, iron_, output_, own_[2];
  iron_desk::Coils coils_;
  kit::Iron input_;
  iron_desk::Load load_;
  iron_desk::WorkingPoint point_;
  kit::Bleed bleed_;
  kit::Stage bus_;
  kit::Stage pair_;
  iron_desk::OutputIron out_;
  kit::Character<iron_desk::Weight> weight_;
  kit::Hiss hiss_[2];
  kit::IdleGate idle_;
  uint64_t hiss_of_ = 0;
  kit::Heat first_, strip_, sum_, last_;
  kit::PlaceParts at_was_ = {};
  float drive_ = 0.0f;  // how hard the working point is moved
  float heat_was_ = -1.0f, iron_was_ = -1.0f;
  float gain_was_ = 1.0f, drive_was_ = -1.0f, gain_back_ = 1.0f;
  float level_ = 0.0f, level_fall_ = 0.0f;
  float rounded_ = 0.0f, fed_ = 0.0f, added_ = 0.0f, turned_ = 1.0f;  // for the readings alone
  bool asleep_ = false, cold_ = true;
};

}  // namespace livemix
