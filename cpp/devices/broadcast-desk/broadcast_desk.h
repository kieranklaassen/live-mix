#pragma once

// Broadcast Desk: the sound of a line through a good old broadcast desk.
//
//   gain ► input iron ► low cut, bass, presence, treble ► lows ► strip stage ──┐
//          (channel)                                         (channel, group)  │
//    ┌─────────────────────────────────────────────────────────────────────────┘
//    └► sum stage ► leak ► supply ► limiter ► output iron ► gain back ► width
//       (group, sum)                                                     │
//                              hiss ─────────────────────────────────►  (+)
//
// - Iron (kit/iron.h) is a transformer as flux, so low notes bend first and a
//   sine an octave lower makes twice the third harmonic. Its figures are a
//   large line transformer's: about 1 % at 31.5 Hz near the top of its
//   range, a quarter of that 12 dB down. `iron` drives the two of them and nothing else: at half
//   they are what they were built to be, at full 12 dB hotter, at none they
//   and their corners are gone.
// - The equaliser stands behind the input iron and before the strip stage, so
//   what it lifts is what the desk holds: lifted highs that grow loud are eased
//   back by the supply and the limiter, lifted lows lean on the output iron. Its shelves are of
//   a low q, half of the way over about two octaves, and its bell is broad
//   for small moves whatever `narrow` says (kit::bell_q).
// - It is there at home. What stands on the desk is a decibel or so heavier
//   under 100 Hz, because the winding of the iron takes feedback away from the
//   lows (bloom.h), and it hangs together, because the supply draws loud and
//   soft a decibel nearer. Neither bends anything.
// - It gives way before it bends. The supply that both sides share (supply.h)
//   sinks under a loud mix and the limiter of the line (line_limiter.h) holds
//   what still stands out. The stages behind them bend from the first volt on
//   to +12 dBFS, over so long a way that the third harmonic of a tone in the
//   middle rises by about 2 dB with each dB, with no stair, up to a roar.
// - Only the lows get an octave of the stages (bloom.h), the most in a channel.
// - The leak between the sides rises by 6 dB an octave up to 4 kHz.
// - A strip's two halves are a matched pair: one tolerance for both, so a
//   voice in the middle comes out in the middle, bit for bit, whatever is
//   set, and only the hiss is not the same on both sides.
// - `place` says what is there (kit::Places). At a channel the leak, the
//   supply and the sum's share of them are those of one strip: less, and not
//   none, so that every knob does something everywhere.
// - `amount` scales all of it but the equaliser, the width and the levels. At
//   none the desk is its equaliser and a delay of 31 samples, exactly.
// - The sample count of a silence, not the block, decides when it sleeps, and
//   it wakes as if it had just been made: the same at any block size.

#include "../../kit/desk.h"
#include "../../kit/kit.h"
#include "bloom.h"
#include "even.h"
#include "line_limiter.h"
#include "params.gen.h"
#include "supply.h"

namespace livemix {

class BroadcastDesk : public kit::DeviceBase<broadcast_desk::kNumParams> {
 public:
  static constexpr int kLatency = kit::Twice::kLatency;  // latencySamples in device.json
  static constexpr int kTick = broadcast::Supply::kTick;

  void init(float sample_rate) {
    using namespace broadcast_desk;
    using broadcast::Even;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate(), twice = 2.0f * sr;
    twice_.init();
    places_.init(sr);
    input_.init(twice);
    output_.init(twice);
    strip_.init(twice);
    sum_.init(twice);
    leak_.init(twice);
    bloom_.init(twice);
    supply_.init(sr);
    even_.init(sr, Even::kLowsHz, Even::kMiddleHz, Even::kHighsHz);
    limiter_.init(twice);
    for (kit::Curve& curve : curves_) curve.init(twice);
    side_pole_ = kit::time_to_coeff(1.0f / (kit::kTwoPi * kSideHz), sr);
    Follow* const quick[] = {&amount_, &gain_, &iron_, &bleed_, &width_, &mix_, &level_};
    for (Follow* s : quick) s->set_time(kSmoothingSeconds, sr);
    share_.set_time(0.02f, sr);
    leaks_.set_time(0.02f, sr);
    cut_.set_time(0.01f, sr);
    for (kit::Smoother& s : slow_) s.set_time(0.008f, sr / kTick);
    slow_[kSlowRatio].set_time(0.03f, sr / kTick);
    own_glide_.set_time(0.02f, sr / kTick);
    core_.set_time(0.06f, sr / kTick);
    swells_ = 1.0f - kit::time_to_coeff(0.04f, sr / kTick);
    sinks_ = 1.0f - kit::time_to_coeff(0.4f, sr / kTick);
    fall_ = std::exp2(-Core::kFall / sr);
    forgets_ = std::exp(-static_cast<float>(kTick) / (kRemembers * sr));
    clock_.reset(kTick);
    hold_ = static_cast<int>(kHoldSeconds * sr);
    for (int id = 0; id < kNumParams; ++id) apply(id, false);
    rest();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id, primed() && !resting_);
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (resting_ && !input_present(frames)) {
      silence_output(frames);
      return;
    }
    for (int i = 0; i < frames; ++i) {
      float left, right;
      take_input(i, &left, &right);
      left = sane(left);
      right = sane(right);
      const bool sounding = left != 0.0f || right != 0.0f;
      if (resting_) {
        if (!sounding) {
          out_left_[i] = out_right_[i] = 0.0f;
          continue;
        }
        wake();
      }
      tick_sample(&left, &right, sounding);
      out_left_[i] = left;
      out_right_[i] = right;
      const bool quiet = !sounding && std::fabs(left) < kFloor && std::fabs(right) < kFloor;
      quiet_ = quiet ? quiet_ + 1 : 0;
      if (quiet_ >= hold_) rest();
    }
  }

  // reduction, lean, flux, turn, stands: see "meters" in device.json.
  float meter(int index) const {
    if (index >= 5) return even_.turned(index - 5);
    if (resting_) return 0.0f;
    switch (index) {
      case 0: return -limiter_.reduction();
      case 1: return -supply_.lean();
      case 2: return flux_;
      case 3: return kit::gain_to_db(kit::max(supply_.gain() * limiter_.gain(), 1.0e-6f));
      case 4: return stands_;
      default: return 0.0f;
    }
  }

  // For the harness: the equaliser's level at `hz`, in dB.
  float equaliser_db(float hz) const {
    return (param(broadcast_desk::kLowCut) > 0.5f ? curves_[kCut].db_at(hz) : 0.0f) + curves_[kBassBand].db_at(hz) +
           curves_[kPresenceBand].db_at(hz) + curves_[kTrebleBand].db_at(hz);
  }
  bool asleep() const { return resting_; }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { even_.hold_still(); }

 private:
  static constexpr float kFloor = 1.0e-7f;        // -140 dBFS
  static constexpr float kHoldSeconds = 0.35f;    // a silence longer than the way through
  static constexpr float kSideHz = 180.0f;        // over this the sides are widened
  static constexpr float kOutputDrive = 1.7f;     // the output iron carries the most at the sum
  // The lift of the lows at rest, by place; a group has both stages and a
  // little less than the two. And how much more of it there is at full flux.
  static constexpr float kLiftChannel = 0.05f, kLiftSum = 0.08f, kLiftBoth = 0.07f;
  static constexpr float kSwells = 0.8f;
  static constexpr float kNoHiss = -99.5f;
  static constexpr float kTrace = 1.0e-4f;        // an amount that is none to the ear
  static constexpr float kLeaveSeconds = 0.4f;
  static constexpr float kRemembers = 0.12f;      // how long a reading keeps a peak

  enum Band { kCut, kBassBand, kPresenceBand, kTrebleBand, kBands };
  // The knobs that are followed on the control clock.
  enum Slow {
    kSlowBass, kSlowPresence, kSlowPresenceAt, kSlowNarrow, kSlowTreble,
    kSlowLean, kSlowReach, kSlowRatio, kSlowAttack, kSlowRelease, kSlowGain, kNumSlow
  };
  // How much of the supply a place has, and of the leak: a channel has its
  // own rail behind a resistor, and next to it runs one other wire.
  static constexpr float kShareAt[3] = {0.4f, 0.7f, 1.0f};
  static constexpr float kLeakAt[3] = {0.7f, 0.85f, 1.0f};

  // A knob followed sample by sample through two poles, so it neither starts
  // nor stops with a corner: a gain that is sent into a bend shows one.
  struct Follow {
    kit::Smoother first, last;
    float value = 0.0f;
    void set_time(float seconds, float sample_rate) {
      first.set_time(0.6f * seconds, sample_rate);
      last.set_time(0.6f * seconds, sample_rate);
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
  // The drive of an iron. It rises as it is told and falls by kFall octaves a
  // second at most. The iron itself takes what stands in its core along when
  // the drive falls, so nothing is thrown out; but what stands there also takes
  // a few turns of the wave to go, and let go in one step it leaves 2 to 5 dB
  // more of a peak behind than it does this way.
  struct Core {
    static constexpr float kFall = 40.0f;
    kit::Heat heat;
    float want = 0.0f;
    void snap() { heat = kit::Heat::at(want); }
    void step(float fall) {
      if (heat.in == want) return;
      const float in = kit::max(want, heat.in * fall);
      heat = kit::Heat::at(want == 0.0f && in < 1.0e-3f ? 0.0f : in);
    }
  };
  // What each stage is told.
  struct Heats {
    kit::Heat strip, sum;
  };

  // A number a desk can be sent, or silence for a fault upstream.
  static float sane(float x) { return std::fabs(x) <= 100.0f ? x : 0.0f; }

  static kit::StageSpec strip_stage() {
    kit::StageSpec spec = kit::class_a_stage();
    spec.up = 4.2f, spec.down = 4.1f, spec.knee = 1.0f;
    spec.second = 0.001f, spec.third = 0.0f;
    return spec;
  }
  static kit::StageSpec sum_stage() {
    kit::StageSpec spec = kit::class_a_stage();
    spec.up = 4.1f, spec.down = 4.1f, spec.knee = 1.0f;
    spec.second = 0.001f, spec.third = 0.0f, spec.shift = 0.0f;
    return spec;
  }
  // A line transformer as built at `iron` one half, with a core of the best
  // sheet, which hardly lags. Turned further it is a smaller one of plain sheet
  // for the same line: the core fills sooner, the winding has less
  // inductance, so its low corner climbs and stands up against the capacitor
  // in front of it, and the resonance over the band comes down towards it.
  static kit::IronSpec line_iron(bool output, float iron) {
    kit::IronSpec spec = kit::steel_iron(0.8f);
    const float small = kit::max(0.0f, 2.0f * iron - 1.0f);
    spec.full_hz = output ? 29.0f : 27.0f;
    spec.soft = 0.8f, spec.lag = (output ? 0.0003f : 0.0002f) * (1.0f + 13.0f * small);
    spec.low_hz = (output ? 12.5f : 11.0f) * std::exp2(1.4f * small), spec.low_q = 0.84f + 0.36f * small;
    spec.ring_hz = 36000.0f - 9000.0f * small, spec.ring_q = 0.75f + 0.15f * small;
    return spec;
  }
  // The drive of both irons: none at 0, as built at a half, 24 dB hotter at 1.
  static float iron_drive(float iron) {
    const float twice = 2.0f * iron;
    return iron <= 0.5f ? twice : std::exp2(4.0f * (twice - 1.0f));
  }

  void apply(int id, bool moving) {
    using namespace broadcast_desk;
    const float value = param(id);
    switch (id) {
      case kPlace: {
        const int place = static_cast<int>(value + 0.5f);
        places_.set(place, moving);
        even_.set_place(place);
        share_.set(kShareAt[place], moving);
        leaks_.set(kLeakAt[place], moving);
        break;
      }
      case kStrip: {
        const kit::StripTolerance next = kit::strip_tolerance(static_cast<int>(value + 0.5f));
        own_from_ = own_;
        own_to_ = next.side[0];
        own_seed_ = kit::hiss_seed(next, 0, 0);
        own_glide_.snap(moving ? 0.0f : 1.0f);
        own_glide_.set_target(1.0f);
        if (!moving) {
          own_ = own_to_;
          turn_strip();
        }
        break;
      }
      case kGain: gain_.set(kit::db_to_gain(value), moving); slow_[kSlowGain].set(value, moving); set_hiss(moving); break;
      case kAmount:
        leaving_ = moving && value == 0.0f && !heat_.none() ? static_cast<int>(kLeaveSeconds * sample_rate()) : 0;
        amount_.set(leaving_ > 0 ? kTrace : value, moving);
        break;
      case kIron: iron_.set(iron_drive(value), moving); core_.set(value, moving); break;
      case kLowCut: cut_.set(value > 0.5f ? 1.0f : 0.0f, moving); break;
      case kBass: slow_[kSlowBass].set(value, moving); break;
      case kPresence: slow_[kSlowPresence].set(value, moving); break;
      case kPresenceAt: slow_[kSlowPresenceAt].set(std::log2(value), moving); break;
      case kNarrow: slow_[kSlowNarrow].set(value, moving); break;
      case kTreble: slow_[kSlowTreble].set(value, moving); break;
      case kLean: slow_[kSlowLean].set(9.0f * std::pow(value, 1.6f), moving); break;
      case kBleed: bleed_.set(value * std::sqrt(value), moving); break;
      case kLimit: slow_[kSlowReach].set(value, moving); break;
      case kRatio: slow_[kSlowRatio].set(value, moving); break;
      case kAttack: slow_[kSlowAttack].set(value, moving); break;
      case kRelease: slow_[kSlowRelease].set(value, moving); break;
      case kWidth: width_.set(value, moving); break;
      case kHiss: set_hiss(moving); break;
      case kMix: mix_.set(value, moving); break;
      case kOutput: level_.set(kit::db_to_gain(value), moving); break;
      default: break;
    }
    fresh_ = gliding_ = true;
  }

  // Half of the hiss is made before the gain, and the fader gives that back
  // with the sound; half after it, and that sinks as the sound is sent in
  // hotter. So a line that is sent in low is a noisy one.
  void set_hiss(bool moving) {
    const float db = param(broadcast_desk::kHiss);
    const float gain = kit::db_to_gain(param(broadcast_desk::kGain));
    const float level = db > kNoHiss ? db + kit::gain_to_db(std::sqrt(0.5f + 0.5f / (gain * gain))) : -120.0f;
    for (kit::Hiss& hiss : hiss_) hiss.set(level, 2.0f, moving);
  }

  // Everything still, as after init: the next sound finds the knobs where they are.
  void rest() {
    resting_ = true;
    quiet_ = 0;
    twice_.reset();
    empty();
    for (kit::Section& section : sections_) section.reset();
    for (int id = 0; id < broadcast_desk::kNumParams; ++id) {
      if (id != broadcast_desk::kStrip) apply(id, false);
    }
    own_ = own_to_;
    own_glide_.snap(1.0f);
    turn_strip();
    for (kit::Curve& curve : curves_) curve.snap();
    side_low_ = 0.0f;
    flux_ = stood_ = 0.0f;
    stands_ = loudest_ = 0.0f;
    clock_.reset(kTick);
    fresh_ = true;
  }

  // The first sound after a rest. Whatever was turned meanwhile, and in what
  // order, everything stands where the knobs are.
  void wake() {
    resting_ = false;
    // Each side of each strip at each place hisses by itself.
    const auto place = static_cast<uint64_t>(param(broadcast_desk::kPlace) + 0.5f);
    for (int c = 0; c < 2; ++c) hiss_[c].init(sample_rate(), own_seed_ + 2u * place + static_cast<uint64_t>(c));
    set_hiss(false);
    sent_ = gain_.value;
    glide();
    core_in_.snap();
    core_out_.snap();
    turn_curves();
    limiter_.reset();
    even_.reset();
    bloom_.snap_lift(lift());
  }

  // The circuit with nothing held in it, as it is met again after none.
  void empty() {
    input_.reset();
    output_.reset();
    strip_.reset();
    sum_.reset();
    leak_.reset();
    bloom_.reset();
    supply_.reset();
    limiter_.reset();
    even_.reset();
  }

  // --- the control clock ---------------------------------------------------------------------

  void turn_strip() {
    const kit::StageSpec strip = own_.bend(strip_stage()), sum = own_.bend(sum_stage());
    strip_.set(strip);
    sum_.set(sum);
    turn_iron();
  }

  void turn_iron() {
    core_seen_ = core_.value;
    input_.set(own_.bend(line_iron(false, core_.value)));
    output_.set(own_.bend(line_iron(true, core_.value)));
  }

  void control() {
    bool moved = fresh_;
    if (own_glide_.value != 1.0f) {
      const float t = own_glide_.next();
      const auto way = [t](float a, float b) { return kit::lerp(a, b, t); };
      own_.gain = way(own_from_.gain, own_to_.gain);
      own_.low_corner = way(own_from_.low_corner, own_to_.low_corner);
      own_.high_corner = way(own_from_.high_corner, own_to_.high_corner);
      own_.rail = way(own_from_.rail, own_to_.rail);
      own_.knee = way(own_from_.knee, own_to_.knee);
      own_.bias = way(own_from_.bias, own_to_.bias);
      if (own_glide_.value == 1.0f) own_ = own_to_;
      turn_strip();
      moved = gliding_ = true;
    }
    core_.next();
    if (core_.value != core_seen_) turn_iron();
    for (kit::Smoother& s : slow_) {
      if (s.settled()) continue;
      s.next();
      moved = true;
    }
    if (heat_.share != share_seen_) moved = true;
    share_seen_ = heat_.share;
    supply_.tick(slow_[kSlowLean].value * share_.value * kit::min(heat_.in, 2.0f));
    if (supply_.rail() != rail_seen_) warm_stages();
    if (moved) turn_curves();
    fresh_ = false;
    const float flux = kit::max(std::fabs(output_.flux(0)), std::fabs(output_.flux(1)));
    flux_ = kit::max(flux, flux_ * 0.985f);
    if (flux_ < 1.0e-6f) flux_ = 0.0f;
    stands_ = kit::max(loudest_, stands_ * forgets_);
    if (stands_ < 1.0e-6f) stands_ = 0.0f;
    loudest_ = 0.0f;
    bloom_.set_lift(lift(), 2 * kTick);
  }

  // What the output iron's winding leaves to the lows (bloom.h): with the
  // iron, with the amount, and more while flux stands in the core.
  float lift() {
    const kit::PlaceParts& at = places_.now();
    const float full = kit::min(flux_, 1.0f);
    stood_ += (full - stood_) * (full > stood_ ? swells_ : sinks_);
    if (stood_ < 1.0e-6f) stood_ = 0.0f;
    const float here = at.strip * (kLiftChannel - kLiftBoth * at.sum) + kLiftSum * at.sum;
    return here * 2.0f * core_.value * kit::min(heat_.in, 1.5f) * (1.0f + kSwells * stood_);
  }

  void turn_curves() {
    const float share = heat_.share;
    const float low = kit::lerp(1.0f, own_.low_corner, share), high = kit::lerp(1.0f, own_.high_corner, share);
    curves_[kCut].low_cut(75.0f * low);
    const float bass = slow_[kSlowBass].value, treble = slow_[kSlowTreble].value;
    const float presence = slow_[kSlowPresence].value;
    curves_[kBassBand].low_shelf(110.0f * low, bass, 0.5f);
    curves_[kTrebleBand].high_shelf(7000.0f * high, treble, 0.5f);
    const float at = std::exp2(slow_[kSlowPresenceAt].value);
    const float q = 0.5f * std::exp2(2.6f * slow_[kSlowNarrow].value);
    curves_[kPresenceBand].bell(at * (at > 1000.0f ? high : low), presence, kit::bell_q(q, presence, 11.0f, 0.5f));
    limiter_.set(slow_[kSlowReach].value, slow_[kSlowRatio].value, 0.001f * slow_[kSlowAttack].value,
                 slow_[kSlowRelease].value, share, slow_[kSlowGain].value);
    on_[kBassBand] = bass != 0.0f || slow_[kSlowBass].target != 0.0f;
    on_[kPresenceBand] = presence != 0.0f || slow_[kSlowPresence].target != 0.0f;
    on_[kTrebleBand] = treble != 0.0f || slow_[kSlowTreble].target != 0.0f;
  }

  // --- a sample ------------------------------------------------------------------------------

  // What is followed sample by sample, while any of it moves.
  void glide() {
    const kit::PlaceParts& at = places_.tick();
    leave();
    if (!amount_.settled() || heat_.in != amount_.value) heat_ = kit::Heat::at(amount_.next());
    share_.next();
    leaks_.next();
    const float iron = iron_.next(), wanted = gain_.next();
    // Down no faster than a core lets go; the fader gives the level back, so
    // the time it takes is not heard.
    const float g = sent_ = kit::max(wanted, sent_ * fall_);
    cut_.next();
    bleed_.next();
    width_.next();
    mix_.next();
    level_.next();
    back_ = 1.0f / g;
    in_ = g * (1.0f + heat_.share * (own_.gain - 1.0f));
    core_in_.want = kit::Heat::at(heat_.in * at.input * iron).in;
    core_out_.want = kit::Heat::at(heat_.in * kOutputDrive * at.output * at.output * iron).in;
    warm_stages();
    if (cut_.value == 0.0f) sections_[kCut].reset();
    // The place has the longest way to go: 20 ms, as the leak's share has.
    gliding_ = share_.remaining > 0 || sent_ != gain_.value || !(iron_.settled() && gain_.settled() && cut_.settled() && bleed_.settled() &&
                                        width_.settled() && mix_.settled() && level_.settled() && amount_.settled()) ||
               leaving_ > 0;
  }

  // Towards none the desk stands at a trace for as long as its capacitors
  // take to run out, or what they still hold would go in one step.
  void leave() {
    if (leaving_ == 0 || --leaving_ > 0) return;
    amount_.set(0.0f, false);
    empty();
  }

  // The two stages are driven harder as their rails sink.
  void warm_stages() {
    const kit::PlaceParts& at = places_.now();
    rail_seen_ = supply_.rail();
    // All of it in a channel, half in a group, a third in the sum: over a
    // whole mix an octave is no warmth.
    swell_ = at.strip * (1.0f - 0.85f * at.sum) + 0.35f * at.sum;
    heats_.strip = heat_.times(at.strip * rail_seen_);
    heats_.sum = heat_.times(at.sum * rail_seen_);
  }

  void tick_sample(float* left, float* right, bool sounding) {
    if (gliding_) glide();
    core_in_.step(fall_);
    core_out_.step(fall_);
    if (clock_.tick()) control();
    const bool bent = !heat_.none(), cutting = cut_.value > 0.0f;
    const float g = sent_, cut = cut_.value, in = in_, leak = leaks_.value * bleed_.value * heat_.share;

    twice_.process(left, right, [&](float* l, float* r) {
      if (bent) {
        *l *= in;
        *r *= in;
        input_.process(l, r, core_in_.heat);
      }
      if (cutting) {
        float a = *l, b = *r;
        curves_[kCut].tick();
        sections_[kCut].process(&a, &b, curves_[kCut]);
        *l += cut * (a - *l);
        *r += cut * (b - *r);
      }
      for (int band = kBassBand; band < kBands; ++band) {
        if (!on_[band]) continue;
        curves_[band].tick();
        sections_[band].process(l, r, curves_[band]);
      }
      if (!bent) return;
      bloom_.process(l, r, heat_, swell_);
      strip_.process(l, r, heats_.strip);
      sum_.process(l, r, heats_.sum);
      if (leak > 0.0f) leak_.process(l, r, leak);
      if (!supply_.still()) {
        const float lean = supply_.gain();
        *l *= lean;
        *r *= lean;
      }
      loudest_ = kit::max(loudest_, kit::max(std::fabs(*l), std::fabs(*r)));
      limiter_.process(l, r);
      output_.process(l, r, core_out_.heat);
      *l *= back_;
      *r *= back_;
    });
    if (bent) {
      supply_.step();
      supply_.add(*left * g, *right * g);
      even_.process(left, right, heat_.share, g * heat_.in);
    }

    const float width = width_.value;
    if (width != 1.0f) widen(left, right, width); else side_low_ = 0.0f;
    for (int c = 0; c < 2; ++c) {
      float* const out = c == 0 ? left : right;
      *out += heat_.share * hiss_[c].process(sounding);
    }
    const float mix = mix_.value, level = level_.value;
    if (mix != 1.0f) {
      *left = twice_.dry(0) + mix * (*left - twice_.dry(0));
      *right = twice_.dry(1) + mix * (*right - twice_.dry(1));
    }
    *left *= level;
    *right *= level;
  }

  // Narrower takes the whole of the sides down. Wider lifts them over
  // kSideHz alone, so the lows stay where they stood.
  void widen(float* left, float* right, float width) {
    const float middle = 0.5f * (*left + *right), side = 0.5f * (*left - *right);
    side_low_ = flush_denormal(side + (side_low_ - side) * side_pole_);
    const float out = width <= 1.0f ? side * width : side + (width - 1.0f) * (side - side_low_);
    *left = middle + out;
    *right = middle - out;
  }

  kit::Twice twice_;
  kit::Places places_;
  kit::Iron input_, output_;
  kit::Stage strip_, sum_;
  broadcast::Leak leak_;
  broadcast::Bloom bloom_;
  broadcast::Supply supply_;
  kit::Character<broadcast::Even> even_;
  broadcast::LineLimiter limiter_;
  kit::Curve curves_[kBands];
  kit::Section sections_[kBands];
  bool on_[kBands] = {};
  kit::Hiss hiss_[2];

  Follow amount_, gain_, width_, mix_, level_, cut_, iron_, bleed_;
  kit::Smoother slow_[kNumSlow];
  kit::LinearRamp share_, leaks_;
  kit::LinearRamp own_glide_, core_;  // the strip, and which iron: on the control clock
  kit::ControlClock clock_;
  kit::SideTolerance own_, own_from_, own_to_;
  uint64_t own_seed_ = 0;
  kit::Heat heat_;
  Heats heats_;
  Core core_in_, core_out_;
  float fall_ = 1.0f, sent_ = 1.0f;
  float share_seen_ = -1.0f, back_ = 1.0f, in_ = 1.0f, rail_seen_ = 1.0f, swell_ = 1.0f;
  float core_seen_ = -1.0f, side_pole_ = 0.0f, side_low_ = 0.0f, flux_ = 0.0f;
  float stood_ = 0.0f, swells_ = 0.0f, sinks_ = 0.0f;
  float stands_ = 0.0f, loudest_ = 0.0f, forgets_ = 0.0f;  // for a reading alone
  bool resting_ = true, fresh_ = true, gliding_ = true;
  int quiet_ = 0, hold_ = 1, leaving_ = 0;
};

}  // namespace livemix
