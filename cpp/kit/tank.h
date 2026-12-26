#pragma once

// A spring tank: two coils of steel hung side by side, a coil and magnet that
// shake them at one end and another that listens at the other. Small and
// cheap, for the spring inside an organ's cabinet, behind a gate or in an old
// echo; spring-reverb is the device where the spring is the subject. Not part
// of kit.h: a device that needs it includes this beside the kit.
//
//   #include "../../kit/kit.h"
//   #include "../../kit/tank.h"
//
//   kit::SpringTank tank_;
//
//   // init:       tank_.init(sample_rate(), kSeed);
//   //             tank_.set_times(29.0f, 37.0f);  tank_.set_decay(2.2f);  tank_.set_dark(0.4f);
//   // a control:  tank_.set_size(size);           (any of them at any moment: the tank glides)
//   // awake:      idle_.wake(input_present(frames) || !tank_.asleep())
//   // each sample, all of them, silent ones too:
//   float a, b;
//   tank_.process(send * spring_gain, &a, &b);    // the two springs apart, to be placed
//   left += 0.8f * a + 0.3f * b;
//   right += 0.3f * a + 0.8f * b;
//   //          or  mono += tank_.process(send);  // both at one pickup, as in a real one
//
// What it models, for each spring:
//
//        in ─►(+)─► loss ─► 48 allpasses ─► line ──┬──► pickup
//              ▲ -g                                ▼ +g
//              └── line ◄── 48 allpasses ◄── loss ◄┘
//
// - A coiled spring is dispersive. Under a transition frequency (near 4.5 kHz
//   for the steel and the coil of a tank) the higher a wave the slower it
//   travels, without limit at the transition itself: lows arrive first and
//   the top is dragged out behind them, the chirp. Each crossing adds as much
//   again. A chain of first-order allpasses at a rate whose half is the
//   transition frequency has a curve of that kind: 2 kHz comes about 0.6 ms
//   after the lows at the first echo, 3 kHz 2 ms, 4 kHz 9 ms, voiced and not
//   fitted to one tank. What a real spring passes over the transition is weak
//   and is left out.
// - Sound crosses the spring once to the pickup, is thrown back there, crosses
//   back, is thrown back upside down and crosses again. So the first echo
//   comes after one crossing (`time`), and each next one after two more, with
//   three, five, seven times the chirp.
// - The wire loses a little on the way, the highs more: Decay is the time to
//   -60 dB of the lows and Dark how much sooner 2 kHz is gone.
// - The two springs differ in length, so their echoes fill each other's gaps,
//   and they swing a little on their mounts, each at its own slow pace (Drift).
// - A driving coil gives no bass: 12 dB an octave under 90 Hz.
//
// Level. The feed is scaled by Decay so that noise in the tank's band comes
// out, both springs together, about as loud as it went in, short or long (3 dB
// less at Dark 0, 6 at 0.5, 10 at 1). A steady tone on one of a spring's own
// resonances stands higher, by 13 dB at 3 s: a device that may be sent one
// ends in a soft clip.
//
// Rate and cost. The springs run at the sample rate over a whole number, near
// 9.2 kHz, with a filter down and one up. It holds 19 KB, 16 of them the lines. The
// figures of its cost are at process().
//
// Silence. When all that travels has been under -140 dBFS for a quarter of a
// second the tank empties itself: exact zeros from there, and asleep() says
// so. No denormals: a constant of 1e-18, which that emptying also ends, keeps
// every tail off them.

#include <cmath>
#include <cstdint>

#include "delay.h"
#include "filters.h"
#include "lfo.h"
#include "math.h"
#include "smooth.h"

namespace livemix {
namespace kit {

class SpringTank {
 public:
  static constexpr int kStages = 48;  // allpasses in one crossing
  // Half of the rate the springs run at is the transition frequency, as near
  // to this as a whole divisor comes: 4.41 kHz at 44.1 kHz, 4.8 at 48 and 96.
  static constexpr float kTransitionHz = 4600.0f;
  static constexpr float kDarkHz = 2000.0f;  // where Dark is measured
  static constexpr float kFloor = 1.0e-7f;   // -140 dBFS: under it the tank is empty

  // Empty, at 29 and 37 ms, size 1, decay 2 s, dark 0.3, tension 0.5, drift
  // 0.3. Call from the device's init; 8 to 220 kHz.
  void init(float sample_rate, uint32_t seed) {
    SineTable::init();
    const float rate = (sample_rate >= 8000.0f && sample_rate <= 220000.0f) ? sample_rate : 48000.0f;
    factor_ = clamp_int(static_cast<int>(rate / (2.0f * kTransitionHz) + 0.5f), 1, kMaxFactor);
    low_rate_ = rate / static_cast<float>(factor_);
    make_filter();
    for (int n = 0; n < 2; ++n) {
      drift_[n].seed(seed + 0x9E3779B9u * static_cast<uint32_t>(n + 1));
      drift_[n].set_rate(kDriftHz[n], low_rate_);
      high_pass_[n].set_cutoff(kLowHz, low_rate_);
    }
    hold_ = static_cast<int>(0.25f * low_rate_);
    clear();
    const float control_rate = low_rate_ / kControl;
    for (int k = 0; k < kSettings; ++k) setting_[k].set_time(k <= kTime1 ? 0.12f : 0.04f, control_rate);
    size_ = 1.0f;
    set_times(29.0f, 37.0f);
    set_decay(2.0f);
    set_dark(0.3f);
    set_tension(0.5f);
    set_drift(0.3f);
  }

  // Empties the springs; the settings stay.
  void clear() {
    for (int l = 0; l < kLanes; ++l) {
      line_[l].clear();
      through_[l] = 0.0f;
      damped_[l] = 0.0f;
    }
    for (auto& stage : stage_) {
      for (float& value : stage) value = 0.0f;
    }
    for (auto& row : pickup_) {
      for (float& value : row) value = 0.0f;
    }
    for (auto& row : past_) {
      for (float& value : row) value = 0.0f;
    }
    for (float& value : coming_) value = 0.0f;
    for (OnePole& pole : high_pass_) pole.reset();
    phase_ = 0;
    count_ = 0;
    past_at_ = 0;
    pickup_at_ = 0;
    quiet_ = 0;
    asleep_ = true;
  }

  // --- the settings, any of them at any moment -------------------------------------------------
  //
  // They glide while the tank sounds and are simply there when it is empty.

  // One crossing of each spring in milliseconds, 10 to 90 (times the size):
  // when the first echo comes. A real tank has 25 to 45. Unlike ones that
  // share no simple ratio sound fullest.
  void set_times(float first_ms, float second_ms) {
    milliseconds_[0] = within(first_ms, 10.0f, 90.0f, 29.0f);
    milliseconds_[1] = within(second_ms, 10.0f, 90.0f, 37.0f);
    aim_times();
  }
  // Both springs longer or shorter, 0.5 to 2 (the times stay within 10 and
  // 90 ms). Turned while it rings it bends the pitch of what is inside.
  void set_size(float size) {
    size_ = within(size, 0.5f, 2.0f, 1.0f);
    aim_times();
  }
  // Seconds until the lows (under 300 Hz) have fallen by 60 dB, 0.2 to 12.
  void set_decay(float seconds) { setting_[kDecay].set(std::log(within(seconds, 0.2f, 12.0f, 2.0f)), !asleep_); }
  // 0: 2 kHz lasts 0.8 times as long as the lows; 1: 0.15 times.
  void set_dark(float dark) { setting_[kDark].set(within(dark, 0.0f, 1.0f, 0.3f), !asleep_); }
  // The shape of the chirp. 0 is a slack coil: a long sweep over the whole
  // band. 1 is a taut one: a tight slap with a short whip at the very top.
  void set_tension(float tension) { setting_[kTension].set(within(tension, 0.0f, 1.0f, 0.5f), !asleep_); }
  // How far the springs swing, 0 none to 1: the crossing then wanders by up
  // to 0.25 ms, which moves the colour of the tail and no pitch by a cent.
  void set_drift(float drift) { setting_[kSwing].set(within(drift, 0.0f, 1.0f, 0.3f), !asleep_); }

  // Nothing is inside: exact zeros come out until something goes in.
  bool asleep() const { return asleep_; }

  // --- each sample ------------------------------------------------------------------------------
  //
  // One sample in, held to ±8 (what is no number is silence). In WebAssembly at
  // 48 kHz 70 ns a sample (0.33 % of real time), 50 ns built with the vector
  // instructions; the two apart are 10 ns more, 96 kHz costs one and a half
  // times as much of real time, asleep it is under 5 ns.
  // The filters' delay is taken out of the springs' own, so `time` is what is
  // measured from in to out.

  // The two springs apart, for a device that places them.
  void process(float x, float* first, float* second) {
    if (!take(x)) {
      *first = 0.0f;
      *second = 0.0f;
      return;
    }
    *first = give(0);
    *second = give(1);
    advance();
  }

  // Both at one pickup.
  float process(float x) {
    if (!take(x)) return 0.0f;
    const float y = give(2);
    advance();
    return y;
  }

 private:
  // The four crossings side by side, two a spring: 0 there and 1 back on the
  // first, 2 there and 3 back on the second. What a crossing takes in this
  // sample left the others at least 10 ms ago, so the four run abreast.
  static constexpr int kLanes = 4;
  enum Setting : int { kTime0 = 0, kTime1, kDecay, kDark, kTension, kSwing, kSettings };
  static constexpr int kLine = 1024;  // 93 ms at 11 kHz, the highest rate the springs run at
  static constexpr int kControl = 8;  // springs' samples between two looks at the settings
  static constexpr int kMaxFactor = 24;
  // Taps of the two filters for each sample of the springs. They are one
  // filter, 16 of these long: down and up again is 16 of the springs' samples.
  static constexpr int kTaps = 16;
  static constexpr float kLowHz = 58.0f;  // two poles here are 3 dB down at 90 Hz
  static constexpr float kBias = 1.0e-18f;
  static constexpr float kDriftHz[2] = {0.23f, 0.31f};
  static constexpr float kDriftSeconds = 0.00025f;
  static constexpr float kSlack = 0.45f, kTaut = 0.80f;    // the allpasses' coefficient at Tension 0 and 1
  static constexpr float kApart[2] = {0.0f, 0.02f};        // so that the two chirps do not lie on each other

  static float within(float x, float lo, float hi, float otherwise) {
    return x >= lo ? (x <= hi ? x : hi) : (x < lo ? lo : otherwise);
  }

  void aim_times() {
    for (int n = 0; n < 2; ++n) {
      setting_[kTime0 + n].set(clamp(milliseconds_[n] * size_, 10.0f, 90.0f) * 0.001f, !asleep_);
    }
  }

  // A low-pass of 16·factor taps, a sinc under a Kaiser window, 6 dB down at
  // 0.46 of the springs' rate: flat to 3.4 kHz and 2 dB down at 4. What would
  // fold back under 4 kHz is 48 dB down, and images are 80.
  void make_filter() {
    const double pi = 3.14159265358979323846;
    const double cutoff = 0.92 / factor_;  // of half the sample rate
    const int length = kTaps * factor_;
    const double middle = length / 2;
    double sum[kMaxFactor] = {};
    for (int i = 0; i < length; ++i) {
      const double t = i - middle;
      const double r = t / middle;
      const double sinc = t == 0.0 ? 1.0 : std::sin(pi * cutoff * t) / (pi * cutoff * t);
      const double value = sinc * bessel_i0(7.0 * std::sqrt(1.0 - r * r));
      filter_[i % factor_][i / factor_] = static_cast<float>(value);
      sum[i % factor_] += value;
    }
    // Each phase is given the same sum, which puts exact zeros on every whole
    // multiple of the springs' rate: beside those lie the images of the lows,
    // which would whistle where nothing covers them.
    for (int p = 0; p < factor_; ++p) {
      const float scale = static_cast<float>(1.0 / (sum[p] * factor_));
      for (float& tap : filter_[p]) tap *= scale;
    }
  }
  static double bessel_i0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 32; ++k) {
      term *= (x / (2.0 * k)) * (x / (2.0 * k));
      sum += term;
    }
    return sum;
  }

  // Takes one sample in, and runs the springs when it is their turn. False
  // when there is nothing inside and nothing came.
  bool take(float x) {
    x = x > -8.0f ? (x < 8.0f ? x : 8.0f) : (x <= -8.0f ? -8.0f : 0.0f);
    if (asleep_) {
      if (x < kFloor * 0.1f && x > -kFloor * 0.1f) return false;
      asleep_ = false;
      settle();
    }
    // The filter down, turned round: a sample is added at once to the 16
    // samples of the springs it will be heard in, so every sample costs alike.
    x = flush_denormal(x);
    const float* tap = filter_[phase_ == 0 ? 0 : factor_ - phase_];
    for (int j = 0; j < kTaps; ++j) coming_[j] += tap[j] * x;
    if (phase_ == 0) {
      springs(coming_[0]);
      for (int j = 0; j + 1 < kTaps; ++j) coming_[j] = coming_[j + 1];
      coming_[kTaps - 1] = 0.0f;
    }
    return true;
  }

  // The filter up, for spring 0, spring 1 or both (2).
  float give(int which) const {
    const float* past = past_[which] + past_at_;  // the newest first
    const float* tap = filter_[phase_];
    float product[kTaps];
    for (int j = 0; j < kTaps; ++j) product[j] = tap[j] * past[j];
    float sum = 0.0f;
    for (int j = 0; j < kTaps; ++j) sum += product[j];
    return sum * static_cast<float>(factor_);
  }

  void advance() {
    if (++phase_ < factor_) return;
    phase_ = 0;
    if (quiet_ >= hold_) clear();
  }

  // One sample of both springs, at their rate.
  void springs(float x) {
    if (count_ == 0) control();
    if (++count_ >= kControl) count_ = 0;
    for (int l = 0; l < kLanes; ++l) {
      length_[l] += length_step_[l];
      coefficient_[l] += coefficient_step_[l];
      loss_[l] += loss_step_[l];
      gain_[l] += gain_step_[l];
    }
    feed_ += feed_step_;

    x = high_pass_[1].highpass(high_pass_[0].highpass(x));

    // What reaches the end of each crossing: its line, read through a
    // first-order allpass whose delay is the fraction, kept in 0.2 to 1.2.
    float end[kLanes];
    for (int l = 0; l < kLanes; ++l) {
      const int whole = static_cast<int>(length_[l] - 0.2f);
      const float fraction = length_[l] - static_cast<float>(whole);
      const float eta = (1.0f - fraction) / (1.0f + fraction);
      end[l] = line_[l].read(whole + 1) + eta * (line_[l].read(whole) - through_[l]);
      through_[l] = end[l];
    }
    // The pickup hears the way there 16 samples before its end, which is what
    // the two filters take.
    const float heard[2] = {end[0], end[2]};
    for (int n = 0; n < 2; ++n) {
      end[2 * n] = pickup_[n][pickup_at_];
      pickup_[n][pickup_at_] = heard[n];
    }
    pickup_at_ = (pickup_at_ + 1) & (kTaps - 1);

    // The ends throw back what comes, the near one upside down.
    const float in = x * feed_;
    float y[kLanes] = {in - gain_[1] * end[1], gain_[0] * end[0],
                       in - gain_[3] * end[3], gain_[2] * end[2]};
    float loudest = 0.0f;
    for (int l = 0; l < kLanes; ++l) {
      const float size = y[l] < 0.0f ? -y[l] : y[l];
      if (size > loudest) loudest = size;
    }
    quiet_ = loudest > kFloor ? 0 : quiet_ + 1;

    // The wire: its loss, then the chain (a + 1/z) / (1 + a/z), written as
    // y' = a·y + (1 - a²)·s, s' = y - a·s, all four crossings abreast.
    float a[kLanes], c[kLanes];
    for (int l = 0; l < kLanes; ++l) {
      damped_[l] = y[l] + kBias + (damped_[l] - y[l]) * loss_[l];
      y[l] = damped_[l];
      a[l] = coefficient_[l];
      c[l] = 1.0f - a[l] * a[l];
    }
    for (int m = 0; m < kStages; ++m) {
      float* state = stage_[m];
      for (int l = 0; l < kLanes; ++l) {
        const float s = state[l];
        state[l] = y[l] - a[l] * s;
        y[l] = a[l] * y[l] + c[l] * s;
      }
    }
    for (int l = 0; l < kLanes; ++l) line_[l].write(y[l]);

    // The newest sample goes in front; each is written twice, 16 apart, so
    // that the last 16 always lie in a row.
    past_at_ = (past_at_ + kTaps - 1) & (kTaps - 1);
    const float out[3] = {heard[0], heard[1], heard[0] + heard[1]};
    for (int k = 0; k < 3; ++k) {
      past_[k][past_at_] = out[k];
      past_[k][past_at_ + kTaps] = out[k];
    }
  }

  // Settings that moved while the tank was empty are there at once.
  void settle() {
    for (Smoother& setting : setting_) setting.snap(setting.target);
    moved_ = true;
    control();
    for (int l = 0; l < kLanes; ++l) {
      length_[l] = to_[l].length;
      coefficient_[l] = to_[l].coefficient;
      loss_[l] = to_[l].loss;
      gain_[l] = to_[l].gain;
    }
    feed_ = feed_to_;
  }

  // Every 8 samples of the springs: where each figure of the four crossings
  // is to be 8 samples on. They get there in a straight line.
  void control() {
    for (Smoother& setting : setting_) {
      if (setting.settled()) continue;
      setting.next();
      moved_ = true;
    }
    if (moved_) work_out();
    moved_ = false;
    for (int n = 0; n < 2; ++n) {
      const float sway = setting_[kSwing].value * kDriftSeconds * low_rate_ * drift_[n].next(kControl);
      to_[2 * n].length = rest_[2 * n] + sway;
      to_[2 * n + 1].length = rest_[2 * n + 1] + sway;
    }
    constexpr float kPart = 1.0f / kControl;
    for (int l = 0; l < kLanes; ++l) {
      length_step_[l] = (to_[l].length - length_[l]) * kPart;
      coefficient_step_[l] = (to_[l].coefficient - coefficient_[l]) * kPart;
      loss_step_[l] = (to_[l].loss - loss_[l]) * kPart;
      gain_step_[l] = (to_[l].gain - gain_[l]) * kPart;
    }
    feed_step_ = (feed_to_ - feed_) * kPart;
  }

  // How long one allpass holds a wave of cosine `cosine` back, in samples.
  static float allpass_delay(float a, float cosine) { return (1.0f - a * a) / (1.0f + a * a + 2.0f * a * cosine); }

  // The figures of each crossing from the settings.
  void work_out() {
    const float decay = std::exp(setting_[kDecay].value);
    // How long 2 kHz lasts against the lows: 0.8 at Dark 0 to 0.15 at 1.
    const float share = 0.8f * std::exp(-1.673976f * setting_[kDark].value);
    const float cosine = std::cos(kTwoPi * kDarkHz / low_rate_);
    float kept = 0.0f;
    for (int n = 0; n < 2; ++n) {
      const float time = setting_[kTime0 + n].value;
      const float a = lerp(kSlack, kTaut, setting_[kTension].value) + kApart[n];
      const float lows = kStages * allpass_delay(a, 1.0f);  // what the chain holds the lows back
      const float later = kStages * allpass_delay(a, cosine) - lows;  // and 2 kHz more than them
      const float gain = std::exp(-6.907755f * time / decay);
      // The loss is a one-pole whose gain at 2 kHz, times the crossing's
      // own, takes 60 dB in decay · share.
      const float dark = clamp(
          std::exp(-6.907755f * ((time + later / low_rate_) / (decay * share) - time / decay)), 0.03f, 0.9999f);
      const float u = 1.0f - dark * dark;
      const float v = 1.0f - dark * dark * cosine;
      const float loss = (v - std::sqrt(v * v - u * u)) / u;
      const float rest = time * low_rate_ - lows - loss / (1.0f - loss);
      for (int back = 0; back < 2; ++back) {
        const int l = 2 * n + back;
        to_[l].coefficient = a;
        to_[l].loss = loss;
        to_[l].gain = gain;
        // The drift goes no further than 3 samples either way.
        rest_[l] = clamp(rest - (back == 0 ? static_cast<float>(kTaps) : 0.0f), 5.0f, kLine - 8.0f);
      }
      kept += 0.5f * gain * gain * gain * gain;
    }
    feed_to_ = kSqrtHalf * std::sqrt(1.0f - kept);
  }

  struct Crossing {
    float length = 200.0f;     // its line, in the springs' samples
    float coefficient = 0.6f;  // of its allpasses
    float loss = 0.1f;         // the pole of what the wire takes from the highs
    float gain = 0.5f;         // what is thrown back at its end
  };

  DelayLine<kLine> line_[kLanes];
  float stage_[kStages][kLanes] = {};
  float filter_[kMaxFactor][kTaps] = {};  // by phase, then by the springs' samples
  float coming_[kTaps] = {};              // the springs' next 16 samples as far as they are known
  float past_[3][2 * kTaps] = {};         // the pickup's last 16: first, second, both
  float pickup_[2][kTaps] = {};
  float through_[kLanes] = {};  // the reading allpasses' last output
  float damped_[kLanes] = {};
  float length_[kLanes] = {}, length_step_[kLanes] = {};
  float coefficient_[kLanes] = {}, coefficient_step_[kLanes] = {};
  float loss_[kLanes] = {}, loss_step_[kLanes] = {};
  float gain_[kLanes] = {}, gain_step_[kLanes] = {};
  float feed_ = 0.0f, feed_step_ = 0.0f, feed_to_ = 0.0f;
  float rest_[kLanes] = {};  // each line's length without the drift
  Crossing to_[kLanes];
  OnePole high_pass_[2];
  Drift drift_[2];
  Smoother setting_[kSettings];  // in the order of Setting; Decay as its logarithm
  float milliseconds_[2] = {29.0f, 37.0f};
  float size_ = 1.0f;
  float low_rate_ = 9600.0f;
  int factor_ = 5;
  int phase_ = 0;  // of the sample rate in the springs'
  int count_ = 0;  // to the next look at the settings
  int past_at_ = 0;
  int pickup_at_ = 0;
  int quiet_ = 0;
  int hold_ = 2400;
  bool moved_ = true;
  bool asleep_ = true;
};

}  // namespace kit
}  // namespace livemix
