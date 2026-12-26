#pragma once

// The parts of a mixing desk, shared by every device that is one and by the
// channel strip. Not part of kit.h: a desk includes this beside the kit, and
// gets with it
//
//   amount.h      Amount, Heat     how much of the circuit is there; none is none
//   stage.h       Stage            an amplifier: bends, slew, bias that comes back
//   iron.h        Iron             a transformer: flux, hysteresis, two corners
//   equaliser.h   Curve, Section   shelf, bell and cuts true to the top of the band
//   here          Twice            a chain run at twice the rate, clean when it is
//                 Places           channel, group or sum, and what each has
//                 strip_tolerance  the small errors of channel 1 to 32
//                 SumBus           adding stages, both sides
//                 Bleed, Hiss      what leaks across, what is always there
//
// Every part holds both sides and works in place. Home is kHome (-18 dBFS):
// there a desk is at its best, and 18 to 24 dB lie over it. A desk whole:
//
//   kit::Amount amount_;  kit::Places places_;  kit::Twice twice_;
//   kit::Iron input_, output_;  kit::Stage strip_;  kit::SumBus bus_;
//   // init: amount_, places_ (sample_rate()); twice_ (); the rest (2 * sample_rate())
//   // a control: const kit::StripTolerance own = kit::strip_tolerance(strip);
//   //            strip_.set(own.side[0].bend(spec), own.side[1].bend(spec));
//   // each sample, l and r times the gain into the desk:
//   const kit::Heat heat = amount_.tick();
//   const kit::PlaceParts& at = places_.tick();
//   const kit::Heat in = heat.times(at.input), strip = heat.times(at.strip),
//                   sum = heat.times(at.sum), end = heat.times(at.output);
//   twice_.process(&l, &r, [&](float* a, float* b) {      // twice a sample
//     input_.process(a, b, in);
//     strip_.process(a, b, strip);
//     bus_.process(a, b, sum);
//     output_.process(a, b, end);
//   });                                                   // 31 samples late
//
// In WebAssembly a stereo channel of two irons, one class A stage and the way
// to twice the rate and back costs 390 ns a sample, 1.9 % of real time at 48
// kHz, with or without the vector instructions. The costs given at each part
// are for one call and both sides, with "vector": true in the manifest;
// without it a part by itself takes up to a third more.
//
// Every part's input has to be a number and within +-1000: a desk guards its
// own input once.

#include "amount.h"
#include "colour.h"
#include "equaliser.h"
#include "iron.h"
#include "math.h"
#include "oversample.h"
#include "smooth.h"
#include "stage.h"

namespace livemix {
namespace kit {

// A number a desk can be sent, or silence for a fault upstream.
inline float sane(float x) { return std::fabs(x) <= 100.0f ? x : 0.0f; }

// The same, held at 24 dB over full scale.
inline float within_ceiling(float x) {
  constexpr float kCeiling = 16.0f;
  if (x >= -kCeiling && x <= kCeiling) return x;
  return x > kCeiling ? kCeiling : (x < -kCeiling ? -kCeiling : 0.0f);
}

// A knob followed sample by sample through two poles, so it neither starts
// nor stops with a corner: a gain that is sent into a bend shows one.
struct Follow {
  Smoother first, last;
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

// -18 dBFS, the peak of a sine at a desk's home level.
constexpr float kHome = 0.12589254f;

// --- twice the rate --------------------------------------------------------------------------

// A chain run at twice the rate, whose way back carries only what the chain
// changed. So with the chain at none the output is the input kLatency
// samples late, bit for bit and up to the very top of the band, and mixing
// it with dry() never combs. What a chain does over 0.42 of the rate (20 kHz
// at 48) is let go. Both sides; 65 ns a sample.
class Twice {
 public:
  static constexpr int kLatency = Halfband2x::kLatency;  // the device's latencySamples

  void init() {
    for (Halfband2x& half : half_) half.init();
    reset();
  }
  void reset() {
    for (int s = 0; s < 2; ++s) {
      half_[s].reset();
      for (float& value : late_[s]) value = 0.0f;
      dry_[s] = 0.0f;
    }
    at_ = 0;
  }

  // `chain(float* left, float* right)` is called twice, in order.
  template <typename Chain>
  void process(float* left, float* right, Chain&& chain) {
    float was[2][2], now[2][2];  // [moment][side]
    float* const io[2] = {left, right};
    for (int s = 0; s < 2; ++s) {
      dry_[s] = late_[s][at_];
      late_[s][at_] = *io[s];
      half_[s].up(*io[s], &was[0][s], &was[1][s]);
      now[0][s] = was[0][s];
      now[1][s] = was[1][s];
    }
    if (++at_ == kLatency) at_ = 0;
    chain(&now[0][0], &now[0][1]);
    chain(&now[1][0], &now[1][1]);
    for (int s = 0; s < 2; ++s) *io[s] = dry_[s] + half_[s].down(now[0][s] - was[0][s], now[1][s] - was[1][s]);
  }

  // The input of kLatency samples ago, for a mix; valid after process().
  float dry(int side) const { return dry_[side]; }

 private:
  Halfband2x half_[2];
  float late_[2][kLatency] = {};
  float dry_[2] = {};
  int at_ = 0;
};

// --- where on the desk -----------------------------------------------------------------------

// The choices of a desk's `place`, in this order in its device.json:
// "Channel", "Group", "Sum".
enum Place { kPlaceChannel = 0, kPlaceGroup = 1, kPlaceSum = 2 };

// How much of each part a place has, 0 to 1: hand it to Heat::times. The
// equaliser and the noise are at every place, so no knob is dead anywhere.
struct PlaceParts {
  float input;     // the input's iron and first stage: only a channel has one
  float strip;     // the stage after the equaliser and the fader's own
  float sum;       // the adding stage
  float output;    // the output's iron: small in a channel, worked in the sum
  float bus;       // a compressor or a limiter on the bus, where the design has one
};

inline PlaceParts parts_of(int place) {
  switch (place) {
    case kPlaceGroup: return {0.0f, 1.0f, 1.0f, 0.7f, 1.0f};
    case kPlaceSum: return {0.0f, 0.0f, 1.0f, 1.0f, 1.0f};
    default: return {1.0f, 1.0f, 0.0f, 0.5f, 0.0f};
  }
}

// The place, turned without a click: the parts fade over 20 ms. Free while
// it stands still.
class Places {
 public:
  void init(float sample_rate) {
    ramp_.set_time(0.02f, sample_rate);
    set(kPlaceChannel, false);
  }
  void set(int place, bool primed) {
    const PlaceParts next = parts_of(place);
    if (!primed) {
      from_ = to_ = now_ = next;
      ramp_.snap(1.0f);
      return;
    }
    from_ = now_;
    to_ = next;
    ramp_.snap(0.0f);
    ramp_.set_target(1.0f);
  }
  const PlaceParts& tick() {
    if (ramp_.remaining == 0) return now_;
    const float t = ramp_.next();
    if (ramp_.remaining == 0) {
      now_ = to_;
    } else {
      now_.input = lerp(from_.input, to_.input, t);
      now_.strip = lerp(from_.strip, to_.strip, t);
      now_.sum = lerp(from_.sum, to_.sum, t);
      now_.output = lerp(from_.output, to_.output, t);
      now_.bus = lerp(from_.bus, to_.bus, t);
    }
    return now_;
  }
  const PlaceParts& now() const { return now_; }

 private:
  PlaceParts from_ = parts_of(0), to_ = parts_of(0), now_ = parts_of(0);
  LinearRamp ramp_;
};

// --- one strip of many -----------------------------------------------------------------------

constexpr int kStrips = 32;

// How one channel strays from the drawing, as its parts' tolerances make it.
struct SideTolerance {
  float gain = 1.0f;         // within 0.15 dB: two strips differ by up to 0.3
  float low_corner = 1.0f;   // times a corner under 1 kHz: within 1.5 %, two by up to 3 %
  float high_corner = 1.0f;  // times a corner over 1 kHz: the same
  float rail = 1.0f;         // times where it stops: within 6 % (0.5 dB)
  float knee = 1.0f;         // times how gently: within 10 %
  float bias = 0.0f;         // added to the second harmonic at 0 dBFS: within 0.4 %

  // The gain with an amount's share, so that none is 0 dB.
  float gain_at(const Heat& heat) const { return 1.0f + heat.share * (gain - 1.0f); }

  StageSpec bend(StageSpec spec) const {
    spec.up *= rail;
    spec.down *= rail;
    spec.knee = clamp(spec.knee * knee, 0.05f, 1.0f);
    spec.second += bias;
    return spec;
  }
  IronSpec bend(IronSpec spec) const {
    spec.low_hz *= low_corner;
    spec.ring_hz *= high_corner;
    spec.full_hz /= rail;
    return spec;
  }
};

// A side on its way from one strip to another.
inline SideTolerance between(const SideTolerance& a, const SideTolerance& b, float t) {
  SideTolerance out;
  out.gain = lerp(a.gain, b.gain, t);
  out.low_corner = lerp(a.low_corner, b.low_corner, t);
  out.high_corner = lerp(a.high_corner, b.high_corner, t);
  out.rail = lerp(a.rail, b.rail, t);
  out.knee = lerp(a.knee, b.knee, t);
  out.bias = lerp(a.bias, b.bias, t);
  return out;
}

struct StripTolerance {
  SideTolerance side[2];  // left and right of one strip: near each other
  uint32_t seed = 1;      // for what else is this strip's own: its hiss, a wow
};

// Strip 1 to 32 (others are held to that): the same strip every time, on
// every machine. Strip 1 is the best on the desk, a quarter as far off as
// the others and never exact. Call when the number changes, about 200 ns.
inline StripTolerance strip_tolerance(int strip) {
  strip = clamp_int(strip, 1, kStrips);
  StripTolerance out;
  uint64_t state = 0x5DE5C0DE00ull + static_cast<uint64_t>(strip);
  // Anywhere between -1 and 1: a part is let through by its tolerance.
  const auto draw = [&state]() { return static_cast<float>(splitmix64(&state) >> 40) * (2.0f / 16777216.0f) - 1.0f; };
  const float reach = strip == 1 ? 0.25f : 1.0f;
  float common[6];
  for (float& value : common) value = 0.8f * draw();
  for (SideTolerance& side : out.side) {
    float off[6];
    for (int i = 0; i < 6; ++i) off[i] = reach * (common[i] + 0.2f * draw());
    side.gain = db_to_gain(0.15f * off[0]);
    side.low_corner = 1.0f + 0.015f * off[1];
    side.high_corner = 1.0f + 0.015f * off[2];
    side.rail = 1.0f + 0.06f * off[3];
    side.knee = 1.0f + 0.1f * off[4];
    side.bias = 0.004f * off[5];
  }
  out.seed = static_cast<uint32_t>(splitmix64(&state) >> 32) | 1u;
  return out;
}

// --- across ----------------------------------------------------------------------------------

// What one side leaks into the other: a floor from the shared ground and
// supply, and over a corner 6 dB more each octave through the air between
// two wires, up to 20 kHz. What one side gives the other it loses, so a
// mono sound passes bit for bit and nothing gets louder. Desks measure -80
// to -60 dB at 1 kHz; -40 is heard as a narrower top.
// Runs at any rate; about 2 ns a sample.
class Bleed {
 public:
  void init(float rate) {
    rate_ = rate > 1000.0f ? rate : 48000.0f;
    set(-70.0f, 1000.0f);
    reset();
  }
  void reset() { state_ = 0.0f; }

  // `db` is the leak well under the corner, -120 (none) to -12; `corner_hz`
  // 100 to 15000 is where it has risen by 3 dB.
  void set(float db, float corner_hz) {
    floor_ = db > -119.0f ? db_to_gain(min(db, -12.0f)) : 0.0f;
    const float top = min(20000.0f, 0.45f * rate_);
    const float t = std::tan(kPi * top / rate_);
    pole_ = t / (1.0f + t);
    // The upper corner as the bilinear filter has it, far under 20 kHz.
    rise_ = floor_ * (t * rate_ / (kPi * clamp(corner_hz, 100.0f, 15000.0f)) - 1.0f);
    // Never past an even mix of the two, however it is set.
    if (floor_ + rise_ > 0.5f) rise_ = 0.5f - floor_;
  }

  void process(float* left, float* right, const Heat& heat) {
    const float apart = *right - *left;
    const float v = (apart - state_) * pole_;
    const float low = v + state_;
    state_ = flush_denormal(low + v);
    const float leak = heat.share * (floor_ * apart + rise_ * (apart - low));
    *left += leak;
    *right -= leak;
  }

 private:
  float rate_ = 48000.0f, floor_ = 0.0f, rise_ = 0.0f, pole_ = 0.0f, state_ = 0.0f;
};

// --- the adding stage ------------------------------------------------------------------------

struct SumSpec {
  StageSpec stage;               // the amplifier that adds, or makes up for the adding
  float bleed_db = -75.0f;       // see Bleed::set
  float bleed_corner = 2000.0f;
  // How far a supply that both sides share gives way, in dB, when the sum is
  // held at full scale: 0 to 6. It goes in 10 ms and comes back in `rest`
  // seconds, so a whole mix leans and rights itself as one.
  float lean_db = 0.0f;
  float rest = 0.18f;
};

// Into a virtual earth: every channel's current meets at the input of one
// amplifier held at zero. The more channels, the less feedback is left to
// hold it: with 1 to 64 its harmonics rise with their number (0.1 % third at
// 0 dBFS for 32) and its speed falls. Little bleed, hard rails.
inline SumSpec earth_sum(int channels) {
  const float load = static_cast<float>(clamp_int(channels, 1, 64)) / 32.0f;
  SumSpec spec;
  spec.stage.up = 1.6f, spec.stage.down = 1.55f, spec.stage.knee = 0.2f + 0.1f * load;
  spec.stage.second = 0.0005f * load, spec.stage.third = 0.001f * load;
  spec.stage.slew_hz = 40000.0f / (0.5f + 0.5f * load);
  spec.bleed_db = -80.0f, spec.bleed_corner = 2500.0f;
  return spec;
}

// Passive: the channels meet at plain resistors, which bend nothing and lose
// the level, and one gentle amplifier with little feedback makes up for it.
// It bends early and evenly, leaks more and leans on its supply.
inline SumSpec passive_sum() {
  SumSpec spec;
  spec.stage.up = 1.5f, spec.stage.down = 1.7f, spec.stage.knee = 0.8f, spec.stage.second = 0.03f;
  spec.stage.couple_hz = 3.0f;
  spec.bleed_db = -64.0f, spec.bleed_corner = 1200.0f, spec.lean_db = 1.5f;
  return spec;
}

// What a bus gives its channels to hear of the hiss: how much louder than one
// channel's own the hiss of the adding stage is, in dB. An earth sum's noise
// grows with every channel tied to it, playing or not.
inline float earth_sum_hiss_db(int channels) {
  return 20.0f * std::log10(0.5f * (1.0f + static_cast<float>(clamp_int(channels, 1, 64))));
}

// An adding stage, at the rate of its amplifier. Cost: 60 ns.
class SumBus {
 public:
  void init(float rate) {
    rate_ = rate > 1000.0f ? rate : 48000.0f;
    stage_.init(rate_);
    bleed_.init(rate_);
    set(SumSpec());
    reset();
  }
  void reset() {
    stage_.reset();
    bleed_.reset();
    load_ = 0.0f;
    gain_ = 1.0f;
  }

  void set(const SumSpec& spec) { set(spec, spec.stage, spec.stage); }
  // With the two sides' own tolerances in their stages.
  void set(const SumSpec& spec, const StageSpec& left, const StageSpec& right) {
    stage_.set(left, right);
    bleed_.set(spec.bleed_db, spec.bleed_corner);
    lean_ = db_to_gain(clamp(spec.lean_db, 0.0f, 6.0f)) - 1.0f;
    go_ = 1.0f / (0.01f * rate_);
    come_ = 1.0f / (clamp(spec.rest, 0.02f, 2.0f) * rate_);
  }

  void process(float* left, float* right, const Heat& heat) {
    if (heat.in == 0.0f) {
      if (load_ != 0.0f) reset();
      return;
    }
    bleed_.process(left, right, heat);
    if (lean_ > 0.0f) {
      // The current both sides draw goes with their size.
      const float l = *left < 0.0f ? -*left : *left, r = *right < 0.0f ? -*right : *right;
      const float drawn = 0.6f * heat.in * (l + r);
      load_ = settle_to_zero(load_ + (drawn - load_) * (drawn > load_ ? go_ : come_));
      // All of it for a tone at 0 dBFS on both sides, a quarter at -12, never
      // more than 1.5 times it.
      const float held = min(load_, 1.5f);
      gain_ = 1.0f / (1.0f + heat.share * lean_ * held);
      *left *= gain_;
      *right *= gain_;
    }
    stage_.process(left, right, heat);
  }

  // How far the supply gives way now, in dB (0 to -9): for a meter.
  float lean() const { return gain_to_db(gain_); }

 private:
  Stage stage_;
  Bleed bleed_;
  float rate_ = 48000.0f, lean_ = 0.0f, go_ = 0.0f, come_ = 0.0f;
  float load_ = 0.0f, gain_ = 1.0f;
};

// --- hiss ------------------------------------------------------------------------------------

// The noise of the circuit, one side: seeded, tilted about 1 kHz, as loud in
// each hertz at every rate. Its level is the RMS from 20 Hz to 20 kHz in
// dBFS: -90 is a good desk, -70 an old one. At -120 there is none and the
// output is 0.
//
// It is there while something plays: it opens within 30 ms of the first
// sound, stands 1.5 s after the last and is gone 1.5 s later, exactly, so a
// desk can sleep and a pause between two songs is silence. Runs at the
// device's own rate, added after kit::Twice; 8 ns a sample.
//
// Every side of every strip at every place hisses by itself (hiss_seed): many
// that were alike would add up as one sound in the middle and not as a crowd.
//
//   hiss_[c].init(sample_rate(), kit::hiss_seed(tolerance, place, c));  hiss_[c].set(param(kHiss), 1.0f, primed());
//   out[c] += hiss_[c].process(in_left != 0.0f || in_right != 0.0f);
inline uint64_t hiss_seed(const StripTolerance& own, int place, int side) {
  return 8u * static_cast<uint64_t>(own.seed) + 2u * static_cast<uint64_t>(place) + static_cast<uint64_t>(side);
}

class Hiss {
 public:
  static constexpr float kHoldSeconds = 1.5f;
  static constexpr float kFadeSeconds = 1.5f;

  void init(float sample_rate, uint64_t seed) {
    rate_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
    rng_.seed(seed);
    level_.set_time(0.005f, rate_);
    pole_ = std::exp(-kTwoPi * 1000.0f / rate_);
    hold_ = static_cast<int>(kHoldSeconds * rate_);
    opening_ = 1.0f / (0.03f * rate_);
    closing_ = 1.0f / (kFadeSeconds * rate_);
    set(-120.0f, 0.0f, false);
    reset();
  }
  void reset() {
    low_ = 0.0f;
    open_ = 0.0f;
    left_ = 0;
  }

  // `tilt` -12 to 12: how many dB the noise far over 1 kHz stands above the
  // white one, and as many below under it. Negative is duller.
  void set(float db, float tilt, bool primed) {
    tilt = clamp(tilt, -12.0f, 12.0f);
    high_gain_ = db_to_gain(tilt);
    low_gain_ = 1.0f / high_gain_;
    if (!(db > -119.5f)) {
      level_.set(0.0f, primed);
      return;
    }
    // The power that passes from 20 Hz to 20 kHz, from the filter written out.
    const float top = min(20000.0f, 0.5f * rate_);
    const int steps = 48;
    float power = 0.0f;
    for (int i = 0; i < steps; ++i) {
      const float w = kTwoPi * top * (static_cast<float>(i) + 0.5f) / (steps * rate_);
      const float re = 1.0f - pole_ * std::cos(w), im = pole_ * std::sin(w);
      const float a = 1.0f - pole_;
      // low = a / d, high = 1 - low, both over |d|².
      const float d2 = re * re + im * im;
      const float low_re = a * re / d2, low_im = -a * im / d2;
      const float sum_re = high_gain_ + (low_gain_ - high_gain_) * low_re;
      const float sum_im = (low_gain_ - high_gain_) * low_im;
      power += sum_re * sum_re + sum_im * sum_im;
    }
    // White noise of this generator has a power of 1/3 over half the rate.
    power *= top / (steps * 0.5f * rate_) / 3.0f;
    level_.set(db_to_gain(min(db, -20.0f)) / std::sqrt(power), primed);
  }

  float process(bool sounding) {
    if (sounding) left_ = hold_;
    if (left_ > 0) {
      --left_;
      open_ = min(1.0f, open_ + opening_);
    } else if (open_ > 0.0f) {
      open_ = max(0.0f, open_ - closing_);
    }
    const float level = level_.next();
    if (open_ == 0.0f || level == 0.0f) return 0.0f;
    const float white = rng_.bipolar();
    low_ = flush_denormal(white + (low_ - white) * pole_);
    return level * open_ * open_ * (high_gain_ * (white - low_) + low_gain_ * low_);
  }

  // Nothing comes and nothing is on its way.
  bool silent() const { return open_ == 0.0f; }

 private:
  StreamRng rng_;
  Smoother level_;
  float rate_ = 48000.0f, pole_ = 0.0f, opening_ = 0.0f, closing_ = 0.0f;
  float high_gain_ = 1.0f, low_gain_ = 1.0f;
  float low_ = 0.0f, open_ = 0.0f;
  int hold_ = 1, left_ = 0;
};

}  // namespace kit
}  // namespace livemix
