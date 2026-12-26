#pragma once

// Club Mixer: a channel, a group or the sum of a mixer that is played: three
// big knobs that take a part of the sound out and bring it back, a sweep that
// sings a little, and a push. Leaned on, its lows swell and the rest leans
// back round them, in time with the kick.
//
//   in -> push -> sweep -> isolator [ x what its three amplifiers hold ] ->
//         coil of the lows -> x booth limiter ->
//         twice the rate { clean way --------------------------+-> }
//                          fader's pair, or the two adding     |
//                          pairs, and light iron --------------+
//         -> x output -> + hiss -> out
//
// - The isolator (isolator.h) is one filter with the levels of a circuit of
//   three, and in the middle it is a wire, bit for bit.
// - Behind each of its knobs is an amplifier, and one transformer feeds the
//   three (amplifiers.h). A kick draws it down: the middle and the highs lean
//   back a little and are there again before the next one, and the coil the
//   lows go through rings up. What is held is worked into the gains of the
//   isolator, so holding bends nothing, turns no phase and costs next to
//   nothing.
// - The transistors bend late and over a long way, and only the lows and the
//   middle: a voice evenly to both sides, a bass with some of its octave.
//   Where channels are added the lows have their own pair and the middle its
//   own, so a deep bass puts no dirt on a voice.
// - The sum has a limiter for the booth: slow and shallow.
// - Which parts a place has: a channel the one pair of its fader; a group the
//   two adding pairs, what leaks across and a little of the iron; the sum the
//   same with the whole of the iron, and the booth's limiter.
// - The drive is Gain times Amount and the level is given back (kit::Heat),
//   with half of what the harder drive makes the amplifiers hold.
//   With Amount at none the input comes out 31 samples late, bit for bit, but
//   for the filters and the push.

#include <initializer_list>

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "amplifiers.h"
#include "crowd.h"
#include "isolator.h"
#include "params.gen.h"

namespace livemix {

class ClubMixer : public kit::DeviceBase<club_mixer::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;  // the manifest's latencySamples

  void init(float rate) {
    using namespace club_mixer;
    using club_mixer_dsp::Crowd;
    init_base(rate, kParamMin, kParamMax, kParamDefault);
    const float sr = sample_rate(), twice = 2.0f * sr;
    period_ = sr > 70000.0f ? 32 : 16;
    clock_.reset(period_);
    const float ticks = sr / static_cast<float>(period_);
    for (kit::Smoother* s : {&drive_, &share_, &push_, &output_, &own_gain_[0], &own_gain_[1]}) s->set_time(kSmoothingSeconds, sr);
    for (club_mixer_dsp::Hand& hand : hand_) hand.init(kHandSeconds, ticks);
    for (kit::Smoother& own : own_corner_) own.set_time(0.02f, ticks);
    places_.init(sr);
    sweep_.init(sr, period_);
    isolator_.init(sr, period_);
    amplifiers_.init(sr, period_);
    crowd_.init(sr, Crowd::kLowsHz, Crowd::kMiddleHz, Crowd::kHighsHz);
    booth_.init(sr, period_);
    coil_.init(sr, period_);
    way_.init();
    for (kit::Stage* stage : {&fader_, &lows_pair_, &middle_pair_}) stage->init(twice);
    body_.init(twice, kBodyHz);
    floor_.init(twice, 260.0f);
    bleed_.init(twice);
    bleed_.set(-66.0f, 1500.0f);
    iron_.init(twice);
    tolerance_ = kit::strip_tolerance(static_cast<int>(kParamDefault[kStrip]));
    hiss_of_ = 0;
    own_hiss();
    hissing_ = false;
    booth_cut_ = booth_step_ = 0.0f;
    loudest_ = most_bent_ = bent_ = 0.0f;
    bent_fall_ = std::exp(-1.0f / (0.12f * ticks));
    known_drive_ = -1.0f;
    idle_.reset(sr, kIdleSeconds);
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
      rest(frames);
      return;
    }
    if (was_asleep) settle();
    resting_ = false;
    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      l = guard(l);
      r = guard(r);
      const bool sounding = l != 0.0f || r != 0.0f;
      heats();
      if (clock_.tick()) control(false);

      const double push = push_.next();
      kit::Two x = {l * push, r * push};
      x = sweep_.process(x);
      if (!wired_) {
        x = isolator_.process(x);
        amplifiers_.hear(isolator_);
        if (!all_.none()) x = coil_.process(x);
      }
      booth_cut_ += booth_step_;
      x *= static_cast<double>(1.0f - booth_cut_);
      l = static_cast<float>(x[0]);
      r = static_cast<float>(x[1]);

      way_.process(&l, &r, all_.none(), [this](float* a, float* b) { circuit(a, b); });
      if (at_booth_ > 0.0f) booth_.hear(l, r);

      crowd_.process(&l, &r, all_.share, all_.in);

      back_ += back_step_;
      const float output = output_.next() * back_;
      l *= output * (1.0f + all_.share * own_gain_[0].next());
      r *= output * (1.0f + all_.share * own_gain_[1].next());
      if (hissing_) {
        const float level = output * all_.share;
        l += level * hiss_[0].process(sounding);
        r += level * hiss_[1].process(sounding);
      }
      out_left_[i] = l;
      out_right_[i] = r;
    }
    idle_.settle(output_peak(frames), frames);
  }

  // In dB, 0 at rest. 0: how far the sound is held back in all, by the part
  // that is held most and by the booth. 1, 2, 3: the lows, the middle and the
  // highs by themselves, for the display. 4: what the whole is turned by,
  // up for the drive and down for the booth. 5: how far the lows ring up.
  // 6: what the lamp adds to the damping of the sweep. 7, no dB: the share of
  // the wave the transistors bend away, at its most a moment ago.
  float meter(int index) const {
    if (index >= 8) return crowd_.turned(index - 8);
    if (idle_.asleep() || index < 0) return 0.0f;
    if (index == 0) return booth_.held() + kit::max(amplifiers_.held(0), kit::max(amplifiers_.held(1), amplifiers_.held(2)));
    if (index <= 3) return amplifiers_.held(index - 1);
    if (index == 4) return kit::gain_to_db(back_ * (1.0f - booth_cut_));
    if (index == 5) return all_.none() ? 0.0f : all_.share * amplifiers_.drawn();
    return index == 6 ? sweep_.damped() : bent_;
  }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { crowd_.hold_still(); }

 private:
  // What a hand holds.
  enum Held { kLowsKnob, kMiddleKnob, kHighsKnob, kLowAt, kHighAt, kSweepAt, kPeak, kHands };

  static constexpr float kHandSeconds = 0.009f;
  static constexpr float kIdleSeconds = 2.0f;  // longer than the iron takes to let its flux go
  static constexpr float kCeiling = 16.0f;
  static constexpr float kBodyHz = 2200.0f;

  static float guard(float x) {
    if (x >= -kCeiling && x <= kCeiling) return x;
    return x > kCeiling ? kCeiling : (x < -kCeiling ? -kCeiling : 0.0f);
  }

  // The law of a big knob: nothing at the bottom, 12 dB down half way there,
  // as it came in the middle, 9 dB up at the top.
  static double knob_gain(float place) {
    if (place == 0.0f) return 1.0;
    if (place > 0.0f) return std::exp2(place * 1.4948500216800942);
    const double left = 1.0 + place;
    return left > 0.0 ? left * left : 0.0;
  }

  static kit::Heat part_of(const kit::Heat& all, float part, float drive = 1.0f) {
    kit::Heat heat = kit::Heat::at(all.in * part * drive);
    heat.share = heat.in == 0.0f ? 0.0f : all.share * kit::min(part, 1.0f);
    return heat;
  }

  void apply(int id) {
    using namespace club_mixer;
    switch (id) {
      case kPlace:
        places_.set(static_cast<int>(param(kPlace) + 0.5f), primed());
        crowd_.set_place(static_cast<int>(param(kPlace) + 0.5f));
        own_hiss();
        break;
      case kStrip:
        tolerance_ = kit::strip_tolerance(static_cast<int>(param(kStrip) + 0.5f));
        for (int c = 0; c < 2; ++c) {
          const kit::SideTolerance& own = tolerance_.side[c];
          own_gain_[c].set(own.gain - 1.0f, primed());
          own_corner_[c].set(own.low_corner, primed());
          own_corner_[2 + c].set(own.high_corner, primed());
        }
        new_strip_ = true;
        own_hiss();
        break;
      case kGain:
      case kAmount:
        drive_.set(param(kAmount) * kit::db_to_gain(param(kGain)), primed());
        share_.set(kit::min(param(kAmount), 1.0f), primed());
        break;
      case kLows: hand_[kLowsKnob].set(param(kLows), primed()); break;
      case kMiddle: hand_[kMiddleKnob].set(param(kMiddle), primed()); break;
      case kHighs: hand_[kHighsKnob].set(param(kHighs), primed()); break;
      case kLowCorner: hand_[kLowAt].set(std::log2(param(kLowCorner)), primed()); break;
      case kHighCorner: hand_[kHighAt].set(std::log2(param(kHighCorner)), primed()); break;
      case kSweep: hand_[kSweepAt].set(param(kSweep), primed()); break;
      case kSweepPeak: hand_[kPeak].set(param(kSweepPeak), primed()); break;
      case kPush: push_.set(kit::db_to_gain(param(kPush)), primed()); break;
      case kHold: give_ = kMostGive * param(kHold); break;
      case kHiss: {
        set_hiss(primed());
        if (param(kHiss) > 0.0f) hissing_ = true;
        break;
      }
      case kOutput: output_.set(kit::db_to_gain(param(kOutput)), primed()); break;
      default: break;
    }
  }

  // As the knob's square, from none to -58 dBFS.
  void set_hiss(bool glide) {
    const float hiss = param(club_mixer::kHiss);
    const float db = hiss > 0.0f ? -58.0f + 40.0f * std::log10(hiss) : -120.0f;
    for (kit::Hiss& side : hiss_) side.set(db, -2.0f, glide);
  }
  // A noise of its own for each side of this strip at this place.
  void own_hiss() {
    const int place = static_cast<int>(param(club_mixer::kPlace) + 0.5f);
    if (hiss_of_ == kit::hiss_seed(tolerance_, place, 0)) return;
    hiss_of_ = kit::hiss_seed(tolerance_, place, 0);
    for (int c = 0; c < 2; ++c) hiss_[c].init(sample_rate(), kit::hiss_seed(tolerance_, place, c));
    set_hiss(false);
  }

  // Everything where it is wanted, at once: before the first sound, and for
  // what was turned while nothing sounded.
  void settle() {
    for (kit::Smoother* s : {&drive_, &share_, &push_, &output_, &own_gain_[0], &own_gain_[1]}) s->snap(s->target);
    for (kit::Smoother& own : own_corner_) own.snap(own.target);
    for (club_mixer_dsp::Hand& hand : hand_) hand.snap();
    places_.set(static_cast<int>(param(club_mixer::kPlace) + 0.5f), false);
    heats();
    crowd_.reset();
    sweep_.snap();
    control(true);
  }

  // The filters and stages empty.
  void clear() {
    sweep_.reset();
    isolator_.reset();
    coil_.reset();
    way_.reset();
    for (kit::Stage* stage : {&fader_, &lows_pair_, &middle_pair_}) stage->reset();
    body_.reset();
    floor_.reset();
    bleed_.reset();
    iron_.reset();
    loudest_ = most_bent_ = bent_ = 0.0f;
    for (kit::Hiss& side : hiss_) side.reset();
    resting_ = true;
  }

  // Asleep: the clock runs on and the supplies fill up again, so what comes
  // after a silence is the same at any size of block.
  void rest(int frames) {
    if (!resting_) clear();
    for (int i = clock_.counter == 0 ? 0 : period_ - clock_.counter; i < frames; i += period_) {
      if (amplifiers_.rested() && booth_.rested()) break;
      amplifiers_.tick(gain_, drive_db_, 0.0f, 0.0f);
      booth_.tick(drive_db_, 0.0f);
    }
    clock_.counter = (clock_.counter + frames) % period_;
  }

  // How much was bent away since the last tick of the loudest a moment ago,
  // for a reading.
  void remember_bend() {
    const float share = loudest_ > 1.0e-3f ? most_bent_ / loudest_ : 0.0f;
    bent_ = share > bent_ ? share : settle_to_zero(bent_ * bent_fall_);
    loudest_ = settle_to_zero(loudest_ * bent_fall_);
    most_bent_ = 0.0f;
  }

  // Each tick: the hands, what the amplifiers hold, and the filters from both.
  void control(bool now) {
    remember_bend();
    bool moving = now;
    for (club_mixer_dsp::Hand& hand : hand_) {
      if (hand.settled()) continue;
      hand.next();
      moving = true;
    }
    bool new_corners = now || !hand_[kLowAt].settled() || !hand_[kHighAt].settled() || corners_moved_;
    corners_moved_ = !hand_[kLowAt].settled() || !hand_[kHighAt].settled();
    for (kit::Smoother& own : own_corner_) {
      if (own.settled()) continue;
      own.next();
      new_corners = true;
    }
    if (new_corners) {
      const float low = std::exp2(hand_[kLowAt].value()), high = std::exp2(hand_[kHighAt].value());
      const float lows[2] = {low * own_corner_[0].value, low * own_corner_[1].value};
      const float highs[2] = {high * own_corner_[2].value, high * own_corner_[3].value};
      isolator_.corners(lows, highs);
      moving = true;
    }
    if (new_strip_) stages();
    sweep_.set(hand_[kSweepAt].value(), hand_[kPeak].value(), all_, own_corner_[2].value, own_corner_[3].value);

    // Run hot, the amplifiers hold more: part of that is given back at the end.
    const float back = kit::db_to_gain(kGiveBack * kit::min(give_, 1.0f) * all_.share * kit::clamp(drive_db_, 0.0f, 10.0f));
    back_step_ = now ? 0.0f : (back - back_) / static_cast<float>(period_);
    if (now) back_ = back;

    // What the amplifiers hold: a little less of it in a channel.
    const float give = all_.none() ? 0.0f : give_ * (0.85f + 0.15f * known_.sum);
    double gain[club_mixer_dsp::Amplifiers::kParts];
    if (!now) amplifiers_.tick(gain_, drive_db_, give, 0.6f + 0.4f * known_.sum);
    if (all_.none()) {
      coil_.reset();
    } else {
      coil_.set(amplifiers_.drawn(), all_.share, now);
    }
    if (now || moving || !amplifiers_.rested() || holding_) {
      holding_ = !amplifiers_.rested();
      for (int i = 0; i < club_mixer_dsp::Amplifiers::kParts; ++i) {
        const double knob = knob_gain(hand_[kLowsKnob + i].value());
        gain_[i] = static_cast<float>(knob);
        gain[i] = holding_ ? knob * std::exp2(-kOctave * all_.share * amplifiers_.held(i)) : knob;
      }
      const bool wire = gain[0] == 1.0 && gain[1] == 1.0 && gain[2] == 1.0;
      // It is taken out of the way one tick after it has become a wire.
      const bool idle = all_.none() && wire && (now || was_wire_);
      if (wired_ && !idle) isolator_.reset();
      wired_ = idle;
      was_wire_ = wire;
      isolator_.set(gain[0], gain[1], gain[2], now);
    } else if (was_wire_ && all_.none()) {
      wired_ = true;
    } else if (wired_ && !all_.none()) {
      isolator_.reset();
      wired_ = false;
    }

    if (!now) booth_.tick(drive_db_, at_booth_ > 0.0f ? give_ * at_booth_ : 0.0f);
    const float cut = booth_.held() > 0.0f ? 1.0f - kit::db_to_gain(-all_.share * booth_.held()) : 0.0f;
    if (now || (cut == 0.0f && booth_cut_ < 1.0e-6f)) {
      booth_cut_ = cut;
      booth_step_ = 0.0f;
    } else {
      booth_step_ = (cut - booth_cut_) / static_cast<float>(period_);
    }
  }

  // The transistors and the iron of this strip.
  void stages() {
    const kit::SideTolerance& left = tolerance_.side[0];
    const kit::SideTolerance& right = tolerance_.side[1];
    using club_mixer_dsp::transistors_of;
    fader_.set(transistors_of(left, kFaderRail, kFaderOdd), transistors_of(right, kFaderRail, kFaderOdd));
    lows_pair_.set(club_mixer_dsp::lows_pair_of(left), club_mixer_dsp::lows_pair_of(right));
    middle_pair_.set(transistors_of(left, kMiddleRail, 0.0f), transistors_of(right, kMiddleRail, 0.0f));
    kit::IronSpec iron = kit::nickel_iron(0.6f);
    iron.lag = 0.0f, iron.soft = 1.0f;
    iron.ring_hz = 24000.0f, iron.ring_q = 1.0f;  // a light winding, open at the top: 1 dB of air
    iron_.set(left.bend(iron), right.bend(iron));
    new_strip_ = false;
  }

  // How hot each part runs, worked out again only while something moves.
  void heats() {
    const float drive = drive_.next(), share = share_.next();
    const kit::PlaceParts& at = places_.tick();
    if (drive == known_drive_ && share == known_share_ && at.strip == known_.strip && at.sum == known_.sum) return;
    known_drive_ = drive, known_share_ = share, known_ = at;
    drive_db_ = kit::gain_to_db(drive);
    all_ = kit::Heat::at(drive);
    all_.share = all_.none() ? 0.0f : share;
    at_fader_ = part_of(all_, 1.0f - at.sum);
    at_sum_ = part_of(all_, at.sum);
    at_iron_ = part_of(all_, kit::max(0.0f, 2.0f * at.output - 1.0f));
    at_booth_ = all_.none() ? 0.0f : at.sum * (1.0f - at.strip);
  }

  // Twice a sample: what the transistors and the iron do to a sound.
  void circuit(float* left, float* right) {
    if (at_fader_.in != 0.0f || at_sum_.in != 0.0f) {
      const kit::Two body = body_.take(kit::Two{*left, *right});
      float a = static_cast<float>(body[0]), b = static_cast<float>(body[1]);
      const float was_a = a, was_b = b;
      fader_.process(&a, &b, at_fader_);
      if (at_sum_.in != 0.0f) {
        bleed_.process(left, right, at_sum_);
        const kit::Two low = floor_.take(kit::Two{a, b});
        float low_a = static_cast<float>(low[0]), low_b = static_cast<float>(low[1]);
        a -= low_a;
        b -= low_b;
        lows_pair_.process(&low_a, &low_b, at_sum_);
        middle_pair_.process(&a, &b, at_sum_);
        a += low_a;
        b += low_b;
      }
      const float bent_a = a - was_a, bent_b = b - was_b;
      loudest_ = kit::max(loudest_, kit::max(std::fabs(was_a), std::fabs(was_b)));
      most_bent_ = kit::max(most_bent_, kit::max(std::fabs(bent_a), std::fabs(bent_b)));
      *left += bent_a;
      *right += bent_b;
    }
    iron_.process(left, right, at_iron_);
    club_mixer_dsp::output_rail(left, all_);
    club_mixer_dsp::output_rail(right, all_);
  }

  static constexpr double kOctave = 0.16609640474436813;  // of a dB
  static constexpr float kFaderRail = 3.0f, kMiddleRail = 2.0f;
  static constexpr float kFaderOdd = 0.005f;
  static constexpr float kGiveBack = 0.2f, kMostGive = 1.3f;

  kit::Smoother drive_, share_, push_, output_, own_gain_[2];
  kit::Smoother own_corner_[4];  // lows left and right, highs left and right
  club_mixer_dsp::Hand hand_[kHands];
  kit::Places places_;
  kit::PlaceParts known_ = {};
  float known_drive_ = -1.0f, known_share_ = -1.0f, drive_db_ = 0.0f, at_booth_ = 0.0f, give_ = 0.0f;
  float gain_[club_mixer_dsp::Amplifiers::kParts] = {1.0f, 1.0f, 1.0f};
  float loudest_ = 0.0f, most_bent_ = 0.0f, bent_ = 0.0f, bent_fall_ = 0.99f;  // for a reading
  float booth_cut_ = 0.0f, booth_step_ = 0.0f, back_ = 1.0f, back_step_ = 0.0f;
  kit::Heat all_, at_fader_, at_sum_, at_iron_;

  club_mixer_dsp::Sweep sweep_;
  club_mixer_dsp::Isolator isolator_;
  club_mixer_dsp::Amplifiers amplifiers_;
  club_mixer_dsp::Booth booth_;
  kit::Character<club_mixer_dsp::Crowd> crowd_;
  club_mixer_dsp::Coil coil_;
  club_mixer_dsp::Way way_;
  club_mixer_dsp::Load body_, floor_;
  kit::Stage fader_, lows_pair_, middle_pair_;
  kit::Bleed bleed_;
  kit::Iron iron_;
  kit::StripTolerance tolerance_;
  kit::Hiss hiss_[2];
  uint64_t hiss_of_ = 0;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  int period_ = 16;
  bool wired_ = false, was_wire_ = false, holding_ = false, corners_moved_ = false;
  bool new_strip_ = true, hissing_ = false, resting_ = true;
};

}  // namespace livemix
