#pragma once

// Equaliser sections that keep their curve up to the top of the band: shelf,
// bell, low cut and high cut of the second order. Not part of kit.h.
//
//   #include "../../kit/equaliser.h"
//
//   kit::Curve high_;  kit::Section high_of_;             // the curve, and both sides' memory
//   // init:         high_.init(sample_rate());  high_of_.reset();
//   // a control clock, every 32 samples while a knob moves:
//   //               high_.high_shelf(12000.0f, high_db);   // glides there in 64 samples
//   // each sample, in place:
//   high_.tick();
//   high_of_.process(&left, &right, high_);
//
// Why. The usual sections squeeze everything between a corner and half the
// sample rate, so a shelf at 12 kHz is steeper and a bell narrower than the
// circuit's. Here the poles are where the circuit's are in time and the
// zeros are solved so that the level is the circuit's at 0 Hz, at the corner
// and at half the rate (Vicanek's matched sections). At 48 kHz a 16 dB shelf
// at 12 kHz stays within 0.5 dB of the circuit up to 20 kHz.
//
// Boost and cut are mirrored: a cut is the inverse of the boost, so the two
// in a row give the input back. At 0 dB the section is the input bit for
// bit. It is minimum phase and delays nothing, so it runs at the device's
// own rate, before or after kit::Twice, or inside it.

#include "amount.h"
#include "math.h"
#include "smooth.h"

namespace livemix {
namespace kit {

class Curve {
 public:
  void init(float rate) {
    rate_ = rate > 1000.0f ? static_cast<double>(rate) : 48000.0;
    g_ = 0.1;
    k_ = 1.0;
    fresh_ = true;
    flat();
    fresh_ = true;
  }

  // The next set lands at once, for a device that sets its curves anew after
  // init or a sleep. Without it a set glides over kGlide samples.
  void snap() { fresh_ = true; }

  // The input bit for bit, once the glide is over.
  void flat() { aim(g_, k_, 1.0, k_, 1.0); }

  // A set costs about 60 ns. `hz` 10 to 0.45 of the rate, `db` -24 to 24. `q` 0.3 to 1.2: 0.7071 has
  // no bump; more dips on the near side of the corner before it lifts, as a
  // coil and a capacitor do.
  void low_shelf(float hz, float db, float q = kSqrtHalf) { shelf(hz, db, q, true); }
  void high_shelf(float hz, float db, float q = kSqrtHalf) { shelf(hz, db, q, false); }

  // `q` 0.1 to 20: hz over the width in hertz between the two points of half
  // the gain in dB. See bell_q for a width that goes with the gain.
  void bell(float hz, float db, float q) {
    db = clamp(db, -24.0f, 24.0f);
    if (db == 0.0f) return flat();
    const double w0 = turn(hz);
    const double amp = std::exp(kDbToLog * 0.5 * std::fabs(static_cast<double>(db)));  // root of the gain
    const double wide = 1.0 / clamp(q, 0.05f, 40.0f);
    const Poles poles = poles_at(w0, wide / amp);
    const double x = 3.14159265358979323846 / w0;
    const double inside = (1.0 - x * x) * (1.0 - x * x);
    const double top = (inside + x * x * wide * wide * amp * amp) / (inside + x * x * wide * wide / (amp * amp));
    solve(poles, 1.0, w0, amp * amp * amp * amp, top, db < 0.0f);
  }

  // Two poles, 12 dB an octave; `q` 0.5 to 40 is the height at the corner.
  // For 18 dB an octave: one_pole_low_cut and a low_cut of q 1. For 24: two of
  // q 0.541 and 1.307.
  void low_cut(float hz, float q = kSqrtHalf) {
    const double w0 = turn(hz);
    const double wide = 1.0 / clamp(q, 0.3f, 100.0f);
    const double x = 3.14159265358979323846 / w0;
    const Poles poles = poles_at(w0, wide);
    const double top = x * x / std::sqrt((x * x - 1.0) * (x * x - 1.0) + x * x * wide * wide);
    double g, k;
    form(poles, &g, &k);
    aim(g, k, top, 0.0, 0.0);
  }
  void one_pole_low_cut(float hz) { aim(std::tan(0.5 * turn(hz)), 2.0, 1.0, 1.0, 0.0); }
  void high_cut(float hz, float q = kSqrtHalf) {
    const double w0 = turn(hz);
    const double wide = 1.0 / clamp(q, 0.3f, 100.0f);
    const double x = 3.14159265358979323846 / w0;
    const auto level = [&](double f) { return 1.0 / ((f * f - 1.0) * (f * f - 1.0) + f * f * wide * wide); };
    // Solved at the corner, or where that comes close to half the rate, under
    // it: two points that lie so near each other leave the band below to
    // itself, and a cut at 18 kHz stood 1 dB up at 11.
    const double middle = w0 < 2.0 ? w0 : (w0 > 2.4 ? 1.4 : 2.0 - 1.5 * (w0 - 2.0));
    solve(poles_at(w0, wide), 1.0, middle, level(middle / w0), level(x), false);
  }

  // Once a sample, before the sections that read it.
  void tick() {
    if (left_ == 0) return;
    if (--left_ == 0) {
      now_ = aim_;
      return;
    }
    now_.a1 += step_.a1;
    now_.a2 += step_.a2;
    now_.a3 += step_.a3;
    now_.dry += step_.dry;
    now_.band += step_.band;
    now_.low += step_.low;
  }

  // The level in dB at `hz` of the curve it is gliding to: for a display and
  // for tests.
  float db_at(float hz) const {
    const double t = std::tan(3.14159265358979323846 * clamp(hz, 0.0f, 0.4999f * static_cast<float>(rate_)) / rate_) / g_;
    const double re = low_gain_ - high_gain_ * t * t, im = band_gain_ * t;
    const double den_re = 1.0 - t * t, den_im = k_ * t;
    return static_cast<float>(10.0 * std::log10((re * re + im * im + 1e-30) / (den_re * den_re + den_im * den_im + 1e-30)));
  }

 private:
  friend class Section;
  static constexpr int kGlide = 64;
  static constexpr double kDbToLog = 0.11512925464970229;  // ln(10) / 20

  // A state-variable section in the trapezoidal form: y = x + dry·x +
  // band·v1 + low·v2. All three are 0 when it is flat.
  struct Set {
    double a1 = 0.0, a2 = 0.0, a3 = 0.0, dry = 0.0, band = 0.0, low = 0.0;
  };
  struct Poles {
    double a1, a2;
  };

  double turn(float hz) const {
    const double top = 0.45 * rate_;
    const double held = hz > 1.0f ? static_cast<double>(hz) : 1.0;
    return 2.0 * 3.14159265358979323846 * (held < top ? held : top) / rate_;
  }

  // The poles of s² + wide·s + 1 at w0, as they are in time.
  static Poles poles_at(double w0, double wide) {
    const double q = 0.5 * wide;
    const double decay = std::exp(-q * w0);
    const double swing = q < 1.0 ? std::cos(std::sqrt(1.0 - q * q) * w0) : std::cosh(std::sqrt(q * q - 1.0) * w0);
    return {-2.0 * decay * swing, decay * decay};
  }

  // A Butterworth shelf (or one of another q) and its circuit's level.
  void shelf(float hz, float db, float q, bool is_low) {
    db = clamp(db, -24.0f, 24.0f);
    if (db == 0.0f) return flat();
    // Whichever of the two has its poles on the low side of the corner is
    // solved, and the other is its inverse: a boost of the lows, a cut of the
    // highs.
    const double gain = std::exp(kDbToLog * std::fabs(static_cast<double>(db)));
    const double root = std::sqrt(std::sqrt(gain));
    const double w0 = turn(hz), wide = 1.0 / clamp(q, 0.3f, 2.0f);
    const Poles poles = poles_at(w0 / root, wide);
    const double x = 3.14159265358979323846 / w0;
    // The level squared of the shelf with 1 above and `gain` below.
    const auto level = [&](double f) {
      const double s2 = f * f, r2 = root * root, w2 = wide * wide;
      const double top = (r2 - s2) * (r2 - s2) + w2 * r2 * s2;
      const double bottom = (1.0 / r2 - s2) * (1.0 / r2 - s2) + w2 * s2 / r2;
      return top / bottom;
    };
    const double middle = w0 < 1.4 ? w0 : 1.4;
    if (is_low) {
      solve(poles, gain * gain, middle, level(middle / w0), level(x), db < 0.0f);
    } else {
      const double down = 1.0 / (gain * gain);
      solve(poles, 1.0, middle, level(middle / w0) * down, level(x) * down, db > 0.0f);
    }
  }

  static void form(const Poles& poles, double* g, double* k) {
    const double at_zero = 1.0 + poles.a1 + poles.a2, at_top = 1.0 - poles.a1 + poles.a2;
    *g = std::sqrt(at_zero / at_top);
    *k = 2.0 * *g * (1.0 - poles.a2) / at_zero;
  }

  // The zeros from the level squared at 0 Hz, at `w` and at half the rate.
  void solve(const Poles& poles, double zero2, double w, double middle2, double top2, bool invert) {
    const double at_zero = 1.0 + poles.a1 + poles.a2, at_top = 1.0 - poles.a1 + poles.a2;
    const double s = std::sin(0.5 * w);
    const double p1 = s * s, p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double a0 = at_zero * at_zero, a1 = at_top * at_top, a2 = -4.0 * poles.a2;
    const double b0 = a0 * zero2, b1 = a1 * top2;
    const double b2 = (middle2 * (a0 * p0 + a1 * p1 + a2 * p2) - b0 * p0 - b1 * p1) / p2;
    const double r0 = std::sqrt(b0), r1 = std::sqrt(b1);
    const double half = 0.5 * (r0 + r1);
    const double inside = half * half + b2;
    const double n0 = 0.5 * (half + std::sqrt(inside > 0.0 ? inside : 0.0));
    const double n2 = -b2 / (4.0 * n0);
    // As a state-variable section: the levels at half the rate, in the band
    // and at 0 Hz.
    double g, k;
    form(poles, &g, &k);
    const double high = r1 / at_top, low = r0 / at_zero, band = 2.0 * g * (n0 - n2) / at_zero;
    if (!invert) return aim(g, k, high, band, low);
    // The inverse has the zeros for poles: g and k from the numerator.
    const double turned = std::sqrt(low / high);
    aim(g * turned, band * turned / low, 1.0 / high, k * turned / low, 1.0 / low);
  }

  // H = (high·p² + band·p + low) / (p² + k·p + 1), p = s over the corner.
  void aim(double g, double k, double high, double band, double low) {
    g_ = g, k_ = k, high_gain_ = high, band_gain_ = band, low_gain_ = low;
    Set next;
    next.a1 = 1.0 / (1.0 + g * (g + k));
    next.a2 = g * next.a1;
    next.a3 = g * next.a2;
    next.dry = high - 1.0;
    next.band = band - high * k;
    next.low = low - high;
    // Flat: exactly nothing, whatever the last bit of k is.
    if (high == 1.0 && low == 1.0 && band == k) next.dry = next.band = next.low = 0.0;
    if (fresh_) {
      now_ = aim_ = next;
      left_ = 0;
      fresh_ = false;
      return;
    }
    aim_ = next;
    left_ = kGlide;
    const double part = 1.0 / kGlide;
    step_.a1 = (next.a1 - now_.a1) * part;
    step_.a2 = (next.a2 - now_.a2) * part;
    step_.a3 = (next.a3 - now_.a3) * part;
    step_.dry = (next.dry - now_.dry) * part;
    step_.band = (next.band - now_.band) * part;
    step_.low = (next.low - now_.low) * part;
  }

  double rate_ = 48000.0;
  Set now_, aim_, step_;
  int left_ = 0;
  bool fresh_ = true;
  double g_ = 0.1, k_ = 1.0, high_gain_ = 1.0, band_gain_ = 1.0, low_gain_ = 1.0;
};

// What the two sides of a section remember. The sides of a strip whose
// corners differ (strip_tolerance in desk.h) have a curve each. Cost:
// 12 ns in WebAssembly for both. Silence in is exact silence out once it has rung off.
class Section {
 public:
  void reset() { one_ = two_ = Two{}; }

  void process(float* left, float* right, const Curve& curve) { process(left, right, curve, curve); }
  // With a curve for each side.
  void process(float* left, float* right, const Curve& left_curve, const Curve& right_curve) {
    const Curve::Set& l = left_curve.now_;
    const Curve::Set& r = right_curve.now_;
    const Two a1 = {l.a1, r.a1}, a2 = {l.a2, r.a2}, a3 = {l.a3, r.a3};
    const Two dry = {l.dry, r.dry}, band = {l.band, r.band}, low = {l.low, r.low};
    Two x = {*left, *right};
    const Two v3 = x - two_;
    const Two v1 = a1 * one_ + a2 * v3;
    const Two v2 = two_ + a2 * one_ + a3 * v3;
    one_ = 2.0 * v1 - one_;
    two_ = 2.0 * v2 - two_;
    const auto still = one_ * one_ + two_ * two_ < 1.0e-30;
    one_ = still ? two(0.0) : one_;
    two_ = still ? two(0.0) : two_;
    x += dry * x + band * v1 + low * v2;
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

 private:
  Two one_ = {}, two_ = {};
};

// A bell whose width goes with its gain: broad for small moves, gripping for
// large ones. `q` is the width at `full_db`; `narrowing` 0 is one width at
// every gain, 1 has a third of the q near 0 dB. Boost and cut alike.
inline float bell_q(float q, float db, float full_db, float narrowing) {
  const float part = clamp((db < 0.0f ? -db : db) / max(full_db, 1.0f), 0.0f, 1.0f);
  return q * (1.0f - clamp(narrowing, 0.0f, 1.0f) * (2.0f / 3.0f) * (1.0f - part));
}

// The width a coil gives a bell: the coil's own resistance tells less the
// higher it is tuned, so q rises by `rise` (0.2 to 0.5) powers of the ratio.
inline float coil_q(float q_at_1k, float hz, float rise) {
  return q_at_1k * std::exp2(rise * std::log2(clamp(hz, 20.0f, 20000.0f) * 0.001f));
}

}  // namespace kit
}  // namespace livemix
