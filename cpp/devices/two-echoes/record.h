#pragma once

// What a recording costs the sound: the amplifier of the old machine, the
// tape under the record head, and what the gap of the playback head loses.
//
// Nothing here bends at a corner. A loud passage first moves the working
// point: a supply sinks, a tape fills, and the gain gives way over some
// hundredths of a second and comes back over some tenths. Only what is left
// after that bends, over a long way, and only in the lows and the middle.
// The highs of a loud sound are lost on a tape and not bent: they are turned
// down as they come. So a curve sees nothing over about 2 kHz that would
// make a partial past half the sample rate, and runs at the rate itself.

#include "../../kit/kit.h"
#include "../../kit/stage.h"

namespace livemix {
namespace two_echoes_parts {

// Four sounds at once: one vector where a device has them, and the same
// arithmetic one after the other where not.
typedef float Four __attribute__((vector_size(16)));

// What a machine is like in one state of repair. A machine ages from one of
// these to another, so that a worn new one is an old one.
struct Make {
  // Where the tape gives way: a sound of this RMS is held back by 3 dB.
  float gives = 0.48f;
  // How far the curve of the tape reaches, in full scale. A third harmonic is
  // the square of level over reach, by eight.
  float reach = 2.4f;
  // Highs of this RMS lose 3 dB: a loud one wipes itself off the tape.
  float highs = 0.2f;
  // The highest pitch that still leaves the tape at 0.4 s to the far head.
  // A tape that is not flat on the head loses by the wavelength, so this
  // corner goes with the speed.
  float close_hz = 9000.0f;
  // What the amplifier behind the head passes, whatever the speed.
  float wide_hz = 7000.0f;
  // The bump of the lows where the wavelength is that of the head itself.
  float bump_db = 2.0f;
  float bump_hz = 85.0f;  // at 0.4 s
  float grain = 0.0f;     // uneven coating: noise that comes with the sound
  float hiss = 0.0f;      // RMS
  float left_over = 0.0f; // what the erase head leaves of the last turn
  float spots = 0.0f;     // how deep the worn places are
  float join = 0.0f;      // how deep the hole at the join is
  float knock = 0.0f;     // and how loud it knocks on a head
  float wow = 0.0f, flutter = 0.0f, scrape = 0.0f, wander = 0.0f, jerk = 0.0f;
};

inline float in_steps(float a, float b, float t) { return a * std::pow(b / a, t); }

// From `fresh` to `worn` by the age, 0 to 1. What a careful owner would not
// notice yet comes slowly at first.
inline Make aged(const Make& fresh, const Make& worn, float age) {
  const float early = age, late = age * age, sway = age * std::sqrt(age);
  Make now;
  now.gives = in_steps(fresh.gives, worn.gives, early);
  now.reach = in_steps(fresh.reach, worn.reach, early);
  now.highs = in_steps(fresh.highs, worn.highs, early);
  now.close_hz = in_steps(fresh.close_hz, worn.close_hz, early);
  now.wide_hz = in_steps(fresh.wide_hz, worn.wide_hz, early);
  now.bump_db = kit::lerp(fresh.bump_db, worn.bump_db, early);
  now.bump_hz = kit::lerp(fresh.bump_hz, worn.bump_hz, early);
  now.grain = kit::lerp(fresh.grain, worn.grain, late);
  now.hiss = kit::lerp(fresh.hiss, worn.hiss, late);
  now.left_over = kit::lerp(fresh.left_over, worn.left_over, late);
  now.spots = kit::lerp(fresh.spots, worn.spots, late);
  now.join = kit::lerp(fresh.join, worn.join, late);
  now.knock = kit::lerp(fresh.knock, worn.knock, late);
  now.wow = kit::lerp(fresh.wow, worn.wow, sway);
  now.flutter = kit::lerp(fresh.flutter, worn.flutter, sway);
  now.scrape = kit::lerp(fresh.scrape, worn.scrape, late);
  now.wander = kit::lerp(fresh.wander, worn.wander, sway);
  now.jerk = kit::lerp(fresh.jerk, worn.jerk, late);
  return now;
}

// The level a part gives way to: the mean square of a sound, quickly up and
// slowly down. A second store behind the first keeps what is left of the wave
// itself out of the gain, where it would be a third harmonic of the lows.
struct Load {
  float value = 0.0f, still = 0.0f;
  float up = 0.0f, down = 0.0f, second = 0.0f;
  void init(float up_seconds, float down_seconds, float rate) {
    up = kit::time_to_coeff(up_seconds, rate);
    down = kit::time_to_coeff(down_seconds, rate);
    second = kit::time_to_coeff(0.7f * up_seconds, rate);
    reset();
  }
  void reset() { value = still = 0.0f; }
  float next(float square) {
    value = flush_denormal(square + (value - square) * (square > value ? up : down));
    still = flush_denormal(value + (still - value) * second);
    return still;
  }
};

// The tape at the record head, for up to four tracks, which give way
// together, so that nothing moves from side to side.
//
//   x ─┬─► under 2.6 kHz ─► × gain ─┬────────────────────────►(+)─►
//      │                            └─► what the curve adds ──►▲
//      └─► over it ───────► × gain × what a loud high leaves ─►│
class Magnet {
 public:
  void init(float rate) {
    split_.set_cutoff(kSplitHz, rate);
    slope_.set_cutoff(kBendHz, rate);
    load_.init(0.012f, 0.18f, rate);
    glare_.init(0.004f, 0.07f, rate);
    reset();
  }
  void reset() {
    low_ = bent_ = Four{};
    load_.reset();
    glare_.reset();
  }

  void set(const Make& make) {
    give_ = 1.0f / (make.gives * make.gives);
    wipe_ = 1.0f / (make.highs * make.highs);
    curve_ = 1.0f / (make.reach * make.reach);
  }

  Four process(Four x) {
    low_ = x + (low_ - x) * split_.a + kTiny;
    const Four high = x - low_;
    const float load = load_.next(square(x)), glare = glare_.next(square(high));
    const float gain = 1.0f / std::sqrt(1.0f + give_ * load);
    const float left = gain / std::sqrt(1.0f + wipe_ * glare);
    const Four low = gain * low_;
    // The curve is u / sqrt(1 + (u / reach)²), of what lies under 1.6 kHz.
    bent_ = low + (bent_ - low) * slope_.a + kTiny;
    const Four root = 1.0f + curve_ * bent_ * bent_;
    const Four bend = bent_ / Four{std::sqrt(root[0]), std::sqrt(root[1]), std::sqrt(root[2]), std::sqrt(root[3])};
    return low + left * high + (bend - bent_);
  }

 private:
  static constexpr float kSplitHz = 2600.0f, kBendHz = 1600.0f;
  static constexpr float kTiny = 1.0e-18f;

  // The louder of the first two tracks (there are no more).
  static float square(Four x) {
    const float a = x[0] * x[0], b = x[1] * x[1];
    return a > b ? a : b;
  }

  kit::OnePole split_, slope_;  // for their coefficients
  Load load_, glare_;
  float give_ = 0.0f, wipe_ = 0.0f, curve_ = 0.0f;
  Four low_ = {}, bent_ = {};
};

// The amplifier in front of the old machine's record head: one transistor
// that has much room below and little above. Its supply is small: pushed, it
// sinks, and the gain with it. What still reaches the bend swells one half of
// the wave and rounds the other, and a coupling capacitor charges on the
// peaks, so that it leans away and comes back.
class FrontAmp {
 public:
  // `lean`: how lopsided the transistor works, as a second harmonic at full
  // scale. A supply that has sunk leaves it less room on one side.
  static kit::StageSpec spec(float lean = kLean) {
    kit::StageSpec spec;
    spec.up = 1.5f, spec.down = 3.0f, spec.knee = 1.0f, spec.second = -lean;
    spec.shift = 0.4f, spec.conduct = 0.4f, spec.recover = 0.09f, spec.couple_hz = 6.0f;
    return spec;
  }

  void init(float rate) {
    stage_.init(rate);
    stage_.set(spec());
    first_.set_cutoff(kBendHz, rate);
    second_.set_cutoff(1.5f * kBendHz, rate);
    body_.set_cutoff(kBodyHz, rate);
    supply_.init(0.02f, 0.26f, rate);
    amount_ = -1.0f;
    reset();
  }
  void reset() {
    stage_.reset();
    first_.reset();
    second_.reset();
    body_.reset();
    supply_.reset();
  }

  // 0 to 1: from hardly touched to a supply on its knees. The supply sinks
  // long before the wave is bent. Past the middle the transistor leans more
  // and more, so the octave grows and leads. The more current, the more body
  // the sound has and the less edge. What played music at home level loses is
  // given back: a push is heard as thicker and not as quieter.
  void push(float amount) {
    if (amount == amount_) return;
    amount_ = amount;
    heat_ = kit::Heat::at(kLeast * std::pow(kMost / kLeast, amount));
    const float current = kLeastCurrent * std::pow(kMostCurrent / kLeastCurrent, amount);
    sink_ = current * current;
    const float past = kit::max(amount - kEven, 0.0f) / (1.0f - kEven);
    stage_.set(spec(kLean + (kMostLean - kLean) * past * past));
    const float tilt = amount - kEven;
    low_gain_ = kit::db_to_gain(5.0f * tilt);
    high_gain_ = kit::db_to_gain(-8.0f * tilt);
    back_ = std::sqrt(1.0f + sink_ * kHome * kHome) / (1.0f + 0.6f * (low_gain_ - 1.0f));
  }

  float process(float x) {
    const float gain = 1.0f / std::sqrt(1.0f + sink_ * supply_.next(x * x));
    x *= gain;
    const float low = second_.lowpass(first_.lowpass(x));
    float bent = low, other = 0.0f;
    stage_.process(&bent, &other, heat_);
    const float whole = x + (bent - low);
    const float body = body_.lowpass(whole);
    return back_ * (low_gain_ * body + high_gain_ * (whole - body));
  }

 private:
  static constexpr float kLeast = 0.12f, kMost = 7.0f;
  static constexpr float kLean = 0.012f, kMostLean = 0.045f;
  // -18 dBFS, RMS, and the peaks of played music, which the supply follows
  // up faster than it comes back: it sees some 4 dB more than the RMS.
  static constexpr float kHome = 0.2f;
  // The level that costs 3 dB is one over the current: RMS 1.6 at least, 0.16 at most.
  static constexpr float kLeastCurrent = 0.6f, kMostCurrent = 6.2f;
  static constexpr float kEven = 0.4f;       // where the tone is as it came
  static constexpr float kBodyHz = 700.0f;
  static constexpr float kBendHz = 1500.0f;

  kit::Stage stage_;
  kit::OnePole first_, second_, body_;
  Load supply_;
  kit::Heat heat_;
  float amount_ = -1.0f, sink_ = 0.0f, back_ = 1.0f, low_gain_ = 1.0f, high_gain_ = 1.0f;
};

// Playback for up to four tracks at once: gap, distance and amplifier. All
// have the same corners, so the four run abreast (kit/filters.h has the same
// filters one at a time).
class Playback {
 public:
  void reset() {
    low_ = bump_1_ = bump_2_ = first_ = second_ = air_ = Four{};
    // What set() keeps from call to call holds for one sample rate only.
    bump_db_ = -100.0f, bump_hz_ = -1.0f, thin_ = -1.0f;
  }

  // `tone` 0 to 1: dark, as built at a half, thin. `quick` is the speed, 1 at
  // 0.4 s to the far head. `dip` takes highs off where the tape is worn.
  // `dark_octaves` is how far down the highs go at tone 0.
  void set(const Make& make, float tone, float quick, float low_hz, float dark_octaves, float dip, float rate) {
    const float dark = tone < 0.5f ? 1.0f - 2.0f * tone : 0.0f;
    const float thin = tone > 0.5f ? 2.0f * tone - 1.0f : 0.0f;
    const float close = make.close_hz * quick * (1.0f - 0.6f * dip);
    float corner = close * make.wide_hz / std::sqrt(close * close + make.wide_hz * make.wide_hz);
    corner *= std::exp2(0.7f * thin - dark_octaves * dark);
    corner = kit::clamp(corner, 260.0f, 0.44f * rate);
    highs_.set(corner, 0.62f, rate);
    air_pole_.set_cutoff(1.7f * corner, rate);
    if (thin != thin_) {
      thin_ = thin;
      lows_pole_.set_cutoff(low_hz * std::exp2(kThinOctaves * thin), rate);
    }
    if (make.bump_db != bump_db_ || std::fabs(make.bump_hz * quick - bump_hz_) > 0.01f * bump_hz_) {
      bump_db_ = make.bump_db;
      bump_hz_ = make.bump_hz * quick;
      bump_.set_peak(kit::clamp(bump_hz_, 25.0f, 400.0f), 0.8f, bump_db_, rate);
    }
    // A thin sound is brought nearer: some of what the lows took is given back.
    near_ = 1.0f + 0.5f * thin;
    // What the two filters hold the sound back by, in samples.
    late_ = rate * (1.0f / 0.62f + 1.0f / 1.7f) / (kit::kTwoPi * corner);
  }
  float late() const { return late_; }
  // What the ears get more of a thin sound. The way back does not have it.
  float near() const { return near_; }

  Four process(Four x) {
    // The tiny constant keeps what dies away off the denormals. It ends at
    // the tape, which takes nothing under -140 dBFS, and when the device sleeps.
    x += kTiny;
    low_ = x + (low_ - x) * lows_pole_.a;
    x += kTiny - low_;
    const Four bumped = bump_.b0 * x + bump_1_;
    bump_1_ = bump_.b1 * x - bump_.a1 * bumped + bump_2_;
    bump_2_ = bump_.b2 * x - bump_.a2 * bumped;
    const Four away = bumped - second_;
    const Four band = highs_.a1 * first_ + highs_.a2 * away;
    const Four low = second_ + highs_.a2 * first_ + highs_.a3 * away;
    first_ = 2.0f * band - first_;
    second_ = 2.0f * low - second_;
    air_ = low + (air_ - low) * air_pole_.a;
    return air_;
  }

 private:
  static constexpr float kTiny = 1.0e-18f;
  static constexpr float kThinOctaves = 3.0f;

  kit::OnePole lows_pole_, air_pole_;  // for their coefficients
  kit::Biquad bump_;
  kit::Svf highs_;
  float bump_db_ = -100.0f, bump_hz_ = -1.0f, thin_ = -1.0f, late_ = 0.0f, near_ = 1.0f;
  Four low_ = {}, bump_1_ = {}, bump_2_ = {}, first_ = {}, second_ = {}, air_ = {};
};

}  // namespace two_echoes_parts
}  // namespace livemix
