#pragma once

// The three big knobs of a club mixer and its sweep: filters that a hand
// throws from end to end while the music plays.

#include "../../kit/amount.h"
#include "../../kit/math.h"
#include "../../kit/smooth.h"

namespace livemix {
namespace club_mixer_dsp {

using kit::Two;

// Forgets a filter's two memories together, once nothing is left in them.
inline void let_go(Two* one, Two* two) {
  const auto still = *one * *one + *two * *two < 1.0e-30;
  *one = still ? kit::two(0.0) : *one;
  *two = still ? kit::two(0.0) : *two;
}

// A knob in a hand. The wiper has weight: it starts and stops softly, within
// 20 ms, so a throw from one end to the other has no edge. One tick is one
// tick of the control clock.
class Hand {
 public:
  void init(float seconds, float tick_rate) {
    first_.set_time(0.5f * seconds, tick_rate);
    second_.set_time(0.5f * seconds, tick_rate);
  }
  void set(float value, bool primed) {
    first_.set(value, primed);
    if (!primed) second_.snap(value);
  }
  void snap() {
    first_.snap(first_.target);
    second_.snap(first_.target);
  }
  float next() {
    second_.set_target(first_.next());
    return second_.next();
  }
  float value() const { return second_.value; }
  bool settled() const { return first_.settled() && second_.value == first_.target; }

 private:
  kit::Smoother first_, second_;
};

// What a second-order section is for both sides: poles at a corner, and how
// much it passes far over the corner, at it and far under it.
//   H = (high s² + band s + low) / (s² + damp s + 1),   s over the corner
// Where high and low are 1 and band is damp it is a wire, bit for bit.
struct Shape {
  Two a1 = {}, a2 = {}, a3 = {};      // the poles
  Two dry = {}, band = {}, low = {};  // what is added to the input: 0 is a wire

  void set(int side, double g, double damp, double high, double middle, double low_gain) {
    a1[side] = 1.0 / (1.0 + g * (g + damp));
    a2[side] = g * a1[side];
    a3[side] = g * a2[side];
    dry[side] = high - 1.0;
    band[side] = middle - high * damp;
    low[side] = low_gain - high;
  }
  void wire(int side) { dry[side] = band[side] = low[side] = 0.0; }
};

// A shape on its way to the next one, in straight lines from tick to tick.
class Glide {
 public:
  void init(int steps) { steps_ = steps; }
  void snap(const Shape& shape) {
    now = aim_ = shape;
    left_ = 0;
  }
  void to(const Shape& shape) {
    aim_ = shape;
    const double part = 1.0 / steps_;
    step_.a1 = (shape.a1 - now.a1) * part;
    step_.a2 = (shape.a2 - now.a2) * part;
    step_.a3 = (shape.a3 - now.a3) * part;
    step_.dry = (shape.dry - now.dry) * part;
    step_.band = (shape.band - now.band) * part;
    step_.low = (shape.low - now.low) * part;
    left_ = steps_;
  }
  void tick() {
    if (left_ == 0) return;
    if (--left_ == 0) {
      now = aim_;
      return;
    }
    now.a1 += step_.a1;
    now.a2 += step_.a2;
    now.a3 += step_.a3;
    now.dry += step_.dry;
    now.band += step_.band;
    now.low += step_.low;
  }
  Shape now;

 private:
  Shape aim_, step_;
  int steps_ = 16, left_ = 0;
};

// The memory of one section, both sides. After process(), `band` and `low`
// are its two taps, for whoever wants to know what lies on which side.
struct Memory {
  Two one = {}, two = {}, band = {}, low = {};
  void reset() { one = two = band = low = Two{}; }
  void tick(Two x, Two a1, Two a2, Two a3) {
    const Two v3 = x - two;
    band = a1 * one + a2 * v3;
    low = two + a2 * one + a3 * v3;
    one = 2.0 * band - one;
    two = 2.0 * low - two;
    let_go(&one, &two);
  }
  Two process(Two x, const Shape& shape) {
    tick(x, shape.a1, shape.a2, shape.a3);
    return x + shape.dry * x + shape.band * band + shape.low * low;
  }
};

// Lows, middle and highs, each with a gain of its own, parted at two corners
// by 24 dB an octave.
//
// A real isolator parts the sound with filters, turns each part up or down
// and adds them again. With slopes this steep the three parts add up to the
// right level but not to the sound that went in: its phase is turned round
// both corners, and that is heard on a stroke. This one has the levels of
// that circuit exactly, at every frequency and in every position of the
// knobs, and the least phase that goes with them. So with the three in the
// middle it is a wire, and a part that is gone is as gone as it would be.
//
// How. With f as frequency to the fourth, the level of the three parts added
// (gains l, m, h; corners a and b, also to the fourth) is
//
//   h f² + (l a + m b) f + l a b     over     (f + a)(f + b)
//
// Every factor f + r of that is the level of a pair of equal second-order
// terms with the damping of a maximally flat filter, turned at r. The upper
// half is parted into its two factors at every tick, in closed form. When
// the middle is gone the two are a complex pair, whose terms are damped more
// and less; that is the hole between lows and highs. The whole is thus the
// square of one filter of the fourth order, and it is run as that filter
// twice.
//
// Each of the two is laid out as a sum: its sections stand still at the two
// corners, and the knobs only weigh what they give out. Nothing inside ever
// stores what a knob did a moment ago, so a hand may throw a part out within
// one stroke and no click comes of it.
class Isolator {
 public:
  void init(float rate, int steps) {
    rate_ = rate;
    steps_ = steps;
    left_ = 0;
    reset();
  }
  void reset() {
    for (Once& once : at_) once.low.reset(), once.high.reset();
  }

  // Where each side is parted, in hertz. Read by the next set().
  void corners(const float low_hz[2], const float high_hz[2]) {
    for (int side = 0; side < 2; ++side) {
      const double top = kit::clamp(high_hz[side], 100.0f, static_cast<float>(0.45 * rate_));
      const double bottom = kit::clamp(low_hz[side], 20.0f, static_cast<float>(0.7 * top));
      const double g = std::tan(kPi * bottom / rate_), w = std::tan(kPi * top / rate_);
      low_g_[side] = g;
      high_g_[side] = w;
      apart(g, w, &from_low_[side]);
      apart(w, g, &from_high_[side]);
    }
  }

  // Gains of 0 and up. With `now` they are there at once.
  void set(double low, double middle, double high, bool now) {
    for (int side = 0; side < 2; ++side) weigh(side, low, middle, high);
    if (now) {
      now_ = aim_;
      left_ = 0;
      return;
    }
    const double part = 1.0 / steps_;
    for (int i = 0; i < kWeights; ++i) step_.of[i] = (aim_.of[i] - now_.of[i]) * part;
    left_ = steps_;
  }

  Two process(Two x) {
    if (left_ > 0) {
      if (--left_ == 0) {
        now_ = aim_;
      } else {
        for (int i = 0; i < kWeights; ++i) now_.of[i] += step_.of[i];
      }
    }
    in_ = x;
    return once(&at_[1], once(&at_[0], x));
  }

  // What each part carries now, before its gain, for whoever drives the
  // gains: read off the filters that are there anyway (12 dB an octave).
  Two lows() const { return at_[0].low.low; }
  Two highs() const { return in_ - kFlat * at_[0].high.band - at_[0].high.low; }
  Two middle() const { return in_ - kFlat * at_[0].low.band - at_[0].low.low - highs(); }

 private:
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr double kFlat = 1.41421356237309504880;  // the damping of a maximally flat pair

  // The poles of the two sections, then what is added to the input: a share
  // of itself and of both taps of each section. All 0 is a wire.
  enum { kLowA1, kLowA2, kLowA3, kHighA1, kHighA2, kHighA3, kDry, kLowBand, kLowLow, kHighBand, kHighLow, kWeights };
  struct Weights {
    Two of[kWeights] = {};
  };
  struct Once {
    Memory low, high;
  };
  // 1 over the other corner's term, as seen from one's own: e s + f.
  struct Apart {
    double e = 0.0, f = 1.0;
  };

  static double fourth_root(double x) { return std::sqrt(std::sqrt(x)); }

  static void apart(double own, double other, Apart* out) {
    const double p = kFlat * (other - own), q = other * other - own * own;
    const double under = p * q * kFlat * own - q * q - p * p * own * own;
    out->e = p / under;
    out->f = (p * kFlat * own - q) / under;
  }

  Two once(Once* memory, Two x) const {
    const Two* w = now_.of;
    memory->low.tick(x, w[kLowA1], w[kLowA2], w[kLowA3]);
    memory->high.tick(x, w[kHighA1], w[kHighA2], w[kHighA3]);
    return x + (w[kDry] * x + w[kLowBand] * memory->low.band + w[kLowLow] * memory->low.low + w[kHighBand] * memory->high.band +
                w[kHighLow] * memory->high.low);
  }

  void weigh(int side, double l, double m, double h) {
    const double g = low_g_[side], w = high_g_[side];
    Two* to = aim_.of;
    const double low_a1 = 1.0 / (1.0 + g * (g + kFlat)), high_a1 = 1.0 / (1.0 + w * (w + kFlat));
    to[kLowA1][side] = low_a1, to[kLowA2][side] = g * low_a1, to[kLowA3][side] = g * g * low_a1;
    to[kHighA1][side] = high_a1, to[kHighA2][side] = w * high_a1, to[kHighA3][side] = w * w * high_a1;
    for (int i = kDry; i < kWeights; ++i) to[i][side] = 0.0;
    if (l == 1.0 && m == 1.0 && h == 1.0) return;

    // The two factors, each as one second-order term: s² + x1 s + x0 and
    // root s² + y1 s + y0.
    const double a = g * g * g * g, b = w * w * w * w, sum = l * a + m * b, last = l * a * b;
    const double inside = sum * sum - 4.0 * h * last, root = std::sqrt(h);
    double x1, x0, y1, y0;
    if (inside >= 0.0) {
      const double far = 0.5 * (sum + std::sqrt(inside));  // (f + near)(h f + far)
      const double near = far > 0.0 ? last / far : 0.0;
      x1 = kFlat * fourth_root(near), x0 = std::sqrt(near);
      y1 = kFlat * fourth_root(h * far), y0 = std::sqrt(far);
    } else {
      const double at = fourth_root(std::sqrt(last / h));
      const double turn = 0.25 * std::acos(-sum / (2.0 * std::sqrt(h * last)));
      x1 = 2.0 * at * std::sin(turn), x0 = at * at;
      y1 = root * 2.0 * at * std::cos(turn), y0 = root * at * at;
    }
    // Their product over both corners' terms, as a sum with one term over each.
    const auto over = [&](double own, const Apart& other, int band, int low) {
      const double k = kFlat * own, c = own * own;
      const double u1 = x1 - k, u0 = x0 - c, v1 = y1 - root * k, v0 = y0 - root * c;
      const double r1 = u1 * v0 + u0 * v1 - u1 * v1 * k, r0 = u0 * v0 - u1 * v1 * c;
      const double t1 = r1 * other.f + r0 * other.e - r1 * other.e * k, t0 = r0 * other.f - r1 * other.e * c;
      to[band][side] = t1 / own;
      to[low][side] = t0 / c;
    };
    to[kDry][side] = root - 1.0;
    over(g, from_low_[side], kLowBand, kLowLow);
    over(w, from_high_[side], kHighBand, kHighLow);
  }

  double rate_ = 48000.0, low_g_[2] = {}, high_g_[2] = {};
  Apart from_low_[2], from_high_[2];
  Weights now_, aim_, step_;
  int steps_ = 16, left_ = 0;
  Once at_[2];
  Two in_ = {};
};

// One knob over the whole sound: to the left a low pass comes down, to the
// right a high pass goes up, 12 dB an octave each, and in the middle there is
// neither, bit for bit. They are two filters, so a hand that goes from one
// side to the other never carries a memory across.
//
// The peak at the corner is a loop with a small lamp in it. The louder the
// peak sings the warmer the lamp and the more it damps, so a loud bass that
// is swept through swells and does not howl; and because a lamp is slow,
// nothing is bent.
class Sweep {
 public:
  void init(float rate, int steps) {
    rate_ = rate;
    warm_ = 1.0 - std::exp(-steps / (0.008 * rate));
    cool_ = 1.0 - std::exp(-steps / (0.12 * rate));
    share_ = 0.5 / steps;
    lower_.glide.init(steps);
    upper_.glide.init(steps);
    reset();
  }
  void reset() {
    lower_.stop();
    upper_.stop();
    sung_ = Two{};
    lamp_ = 0.0;
  }

  // The next set lands at once.
  void snap() { fresh_ = true; }

  // `place` -1 to 1, `peak` 0 to 1; `heat` is how much of the lamp there is
  // and how hard it is driven.
  void set(float place, float peak, const kit::Heat& heat, float own_left, float own_right) {
    const float own[2] = {own_left, own_right};
    const double heard = (sung_[0] + sung_[1]) * share_ * heat.in * heat.share;
    sung_ = Two{};
    lamp_ += (heard - lamp_) * (heard > lamp_ ? warm_ : cool_);
    if (lamp_ < 1.0e-9) lamp_ = 0.0;
    if (place == 0.0f && !lower_.on && !upper_.on) return;
    const double damp = std::exp2(0.5 - 2.75 * peak) + kLamp * (lamp_ < 16.0 ? lamp_ : 16.0);
    aim(&lower_, -place, damp, own, true);
    aim(&upper_, place, damp, own, false);
    fresh_ = false;
  }

  Two process(Two x) {
    if (lower_.on) x = run(&lower_, x);
    if (upper_.on) x = run(&upper_, x);
    return x;
  }

  // Where the corners stand for a place of the knob, in hertz.
  static float low_pass_hz(float turned) { return 20000.0f * std::exp2(-7.38f * turned); }  // to 120
  static float high_pass_hz(float turned) { return 20.0f * std::exp2(7.97f * turned); }     // to 5000

  bool lamp_out() const { return lamp_ == 0.0; }
  // What the lamp adds to the damping now.
  float damped() const { return static_cast<float>(kLamp * (lamp_ < 16.0 ? lamp_ : 16.0)); }

 private:
  // How far the knob has to be out of the middle for the filter to be whole.
  static constexpr float kIn = 0.07f;
  // What a lamp as bright as a full level adds to the damping.
  static constexpr double kLamp = 0.2;

  struct Part {
    Glide glide;
    Memory memory;
    bool on = false, leaving = false;
    void stop() {
      memory.reset();
      on = leaving = false;
    }
  };

  void aim(Part* part, float turned, double damp, const float own[2], bool is_low) {
    const double there = kit::clamp(turned / kIn, 0.0f, 1.0f);
    if (there == 0.0 && (!part->on || part->leaving || fresh_)) return part->stop();
    // Back in the middle it stays one tick more, and goes to a wire on the way.
    part->leaving = there == 0.0;
    const float hz = is_low ? low_pass_hz(kit::max(turned, 0.0f)) : high_pass_hz(kit::max(turned, 0.0f));
    Shape shape, wire;
    for (int side = 0; side < 2; ++side) {
      const double g = std::tan(3.14159265358979 * kit::min(hz * own[side], 0.45f * static_cast<float>(rate_)) / rate_);
      const double rest = 1.0 - there;
      wire.set(side, g, damp, 1.0, damp, 1.0);
      wire.wire(side);
      shape.set(side, g, damp, is_low ? rest : 1.0, rest * damp, is_low ? 1.0 : rest);
      if (there == 0.0) shape.wire(side);
    }
    if (!part->on) part->glide.snap(fresh_ ? shape : wire);
    part->on = true;
    part->glide.to(shape);
  }

  Two run(Part* part, Two x) {
    part->glide.tick();
    const Two y = part->memory.process(x, part->glide.now);
    sung_ += kit::size_of(part->memory.band);
    return y;
  }

  double rate_ = 48000.0, warm_ = 0.0, cool_ = 0.0, share_ = 0.0, lamp_ = 0.0;
  Part lower_, upper_;
  Two sung_ = {};
  bool fresh_ = true;
};

}  // namespace club_mixer_dsp
}  // namespace livemix
