#pragma once

// Iron Desk: a strip, a group or the sum of a mixing desk whose amplifiers are
// transistors in class A between two pieces of iron, with an equaliser of
// coils.
//
//   channel   input iron > coils > pair > output iron (at half its work)
//   group     coils > resistor bus > pair > output iron
//   sum       coils > resistor bus > output iron (at the whole of it)
//
// Everything runs at twice the rate in kit::Twice, whose way back carries
// only what the chain changed, so that with Amount at none and the equaliser
// at rest the output is the input, 31 samples late. Gain drives into the
// desk and is given back behind it.

#include <initializer_list>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "amplifier.h"
#include "coils.h"
#include "params.gen.h"

namespace livemix {

class IronDesk : public kit::DeviceBase<iron_desk::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;
  enum Meter { kLevel, kFlux, kCoil };  // in the order of device.json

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
    coils_.init(rate);
    input_.init(2.0f * rate);
    load_.init(2.0f * rate);
    bus_.init(2.0f * rate);
    pair_.init(2.0f * rate);
    out_.init(2.0f * rate);
    // The longest silence inside: the way there and back of kit::Twice, and
    // the slow swing of a coupling capacitor through nought.
    idle_.reset(rate, 0.25f);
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
      const float iron = iron_.next();
      const kit::Heat first = heat.times(at.input * iron), strip = heat.times(at.strip),
                      sum = heat.times(at.sum), last = iron_desk::work_of(heat, at.output * iron);
      const float gain = gain_.next();
      const float back = give_back(gain) * output_.next();
      coils_.tick();

      float left = in[0] * gain, right = in[1] * gain;
      twice_.process(&left, &right, [&](float* a, float* b) {
        input_.process(a, b, first);
        coils_.process(a, b, heat);
        amplify(a, b, sum, strip);
        out_.process(a, b, last);
      });

      const float size = kit::max(std::fabs(left), std::fabs(right));
      level_ = size > level_ ? size : flush_denormal(level_ - level_ * level_fall_);
      out_left_[i] = left * back * (1.0f + heat.share * own_[0].next()) + hiss_[0].process(sounding);
      out_right_[i] = right * back * (1.0f + heat.share * own_[1].next()) + hiss_[1].process(sounding);
    }
    idle_.settle(output_peak(frames), frames);
  }

  // What the display draws: the peak behind the iron over home, how full the
  // core at the output is, how far the coil of the middle gives way.
  float meter(int index) const {
    using namespace iron_desk;
    if (asleep_) return index == kLevel ? kQuiet : 0.0f;
    switch (index) {
      case kLevel: return kit::max(kQuiet, kit::gain_to_db(level_ / kit::kHome));
      case kFlux: return kit::min(out_.held(), 2.0f);
      case kCoil: return kit::min(coils_.given(), 1.0f);
      default: return 0.0f;
    }
  }

 private:
  static constexpr float kMost = 1000.0f;
  static constexpr float kQuiet = -60.0f;

  float give_back(float gain) {
    if (gain != gain_was_) {
      gain_was_ = gain;
      gain_back_ = 1.0f / gain;
    }
    return gain_back_;
  }

  // The bus and the pair behind it, bent by the current that the iron asks of
  // them. What does not bend passes as it came, to the last bit.
  void amplify(float* left, float* right, const kit::Heat& sum, const kit::Heat& strip) {
    if (sum.none() && strip.none()) {
      if (!cold_) {
        load_.reset();
        bus_.process(left, right, sum);
        pair_.process(left, right, strip);
        cold_ = true;
      }
      return;
    }
    cold_ = false;
    const kit::Two x = {*left, *right};
    const kit::Two current = load_.current(x);
    float a = static_cast<float>(current[0]), b = static_cast<float>(current[1]);
    const kit::Two before = {a, b};
    bus_.process(&a, &b, sum);
    pair_.process(&a, &b, strip);
    const kit::Two y = x + load_.volts(kit::Two{a, b} - before);
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  // Nothing sounds: every part forgets, every glide lands, and the noise
  // begins again from its seed, so that what comes next does not hang on how
  // long the silence was or in what blocks it was asked for.
  void rest() {
    twice_.reset();
    coils_.reset();
    input_.reset();
    load_.reset();
    bus_.reset();
    pair_.reset();
    out_.reset();
    level_ = 0.0f;
    for (kit::Smoother* smooth : {&gain_, &iron_, &output_, &own_[0], &own_[1]}) smooth->snap(smooth->target);
    amount_.set(param(iron_desk::kAmount), false);
    places_.set(place(), false);
    for (int s = 0; s < 2; ++s) hiss_[s].init(sample_rate(), hiss_seed_ + static_cast<uint32_t>(s));
    set_hiss(false);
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
        set_hiss(glide);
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
  // whole is a core a third as large: 10 dB more into it.
  static float iron_drive(float knob) { return std::pow(2.0f * knob, 1.7f); }

  void set_strip(bool glide) {
    using namespace iron_desk;
    const kit::StripTolerance own = kit::strip_tolerance(choice(kStrip));
    hiss_seed_ = own.seed;
    coils_.set_strip(own);
    input_.set(own.side[0].bend(input_iron()), own.side[1].bend(input_iron()));
    out_.set(own.side[0].bend(output_iron()), own.side[1].bend(output_iron()));
    pair_.set(own.side[0].bend(pair_of_transistors()), own.side[1].bend(pair_of_transistors()));
    const kit::SumSpec bus = resistor_bus();
    bus_.set(bus, own.side[0].bend(bus.stage), own.side[1].bend(bus.stage));
    for (int s = 0; s < 2; ++s) own_[s].set(own.side[s].gain - 1.0f, glide);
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
  kit::SumBus bus_;
  kit::Stage pair_;
  iron_desk::OutputIron out_;
  kit::Hiss hiss_[2];
  kit::IdleGate idle_;
  uint32_t hiss_seed_ = 1;
  float gain_was_ = 1.0f, gain_back_ = 1.0f;
  float level_ = 0.0f, level_fall_ = 0.0f;
  bool asleep_ = false, cold_ = true;
};

}  // namespace livemix
