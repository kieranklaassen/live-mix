#pragma once

// The amplifiers of this desk and the iron they work into.
//
// Each amplifier is two transistors in class A with a transformer as their
// load. Pushed, such a pair gives way before it bends. It draws more current
// on the average the further it swings, for it swings a little further one way
// than the other; that current charges the capacitor that holds its bias; and
// with the bias the gain goes down. This takes some ten milliseconds, and a
// fifth of a second to come back. So what is loud for longer than a stroke is
// held by a slow hand and not by the edge of a curve, and the curve is left
// with the first moment of a stroke, which it rounds.
//
// What does bend is mostly low. The core asks for more current the lower the
// note is; and a small capacitor leads the top around the pair, so that the
// highs pass beside the bending and do not take part in it.

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

// A pole of the first order for both sides, in the trapezoidal form.
class OnePole {
 public:
  void set(double hz, double rate) { set_g(std::tan(3.14159265358979 * hz / rate)); }
  void set_g(double g) { p_ = g / (1.0 + g); }
  void reset() { state_ = Two{}; }
  Two under(Two x) {
    const Two step = (x - state_) * p_;
    const Two y = state_ + step;
    const Two next = y + step;
    state_ = kit::size_of(next) < 1.0e-15 ? two(0.0) : next;
    return y;
  }

 private:
  double p_ = 0.0;
  Two state_ = {};
};

// What the pair is asked to bend, made from the volts that go in, and the way
// back from what it added. A desk's bend is only ever added to the sound, so
// the sound itself keeps its whole top.
class Load {
 public:
  static constexpr double kCoreHz = 170.0;    // under it the core takes its share
  static constexpr double kCore = 0.35;       // how much more, far under it: 2.6 dB
  static constexpr double kAroundHz = 1500.0; // over it the top goes around the pair
  static constexpr double kAfterHz = 2600.0;  // and what it makes up there is short-circuited

  void init(float rate) {
    const double g = std::tan(3.14159265358979 * kCoreHz / rate);
    core_.set_g(g);
    core_back_.set_g(g * (1.0 + kCore));
    around_.set(kAroundHz, rate);
    after_.set(kAfterHz, rate);
    reset();
  }
  void reset() { core_.reset(), core_back_.reset(), around_.reset(), after_.reset(); }

  // Volts to current.
  Two current(Two x) {
    x = around_.under(x);
    return x + kCore * core_.under(x);
  }
  // What was added to the current, in volts.
  Two volts(Two added) {
    added = after_.under(added);
    return added - kCore / (1.0 + kCore) * core_back_.under(added);
  }

 private:
  OnePole core_, core_back_, around_, after_;
};

// The curve of the pair: one long bend from the first volt to a rail far off,
// a little further up than down.
inline kit::StageSpec pair_of_transistors() {
  kit::StageSpec spec;
  spec.up = 1.8f, spec.down = 1.65f, spec.knee = 1.0f;
  spec.second = 0.014f, spec.third = 0.0f;
  return spec;
}

// The amplifier behind the resistors of a bus. All that plays goes through it
// at once, and an octave on a whole mix is mud: it is matched more closely and
// has more room.
inline kit::StageSpec bus_pair() {
  kit::StageSpec spec;
  spec.up = 2.2f, spec.down = 2.1f, spec.knee = 1.0f;
  spec.second = 0.009f, spec.third = 0.0f;
  return spec;
}
constexpr float kBusBleedDb = -66.0f, kBusBleedHz = 1500.0f;

// Where the pair stands. By the swing of late it gives way as a whole; and in
// the middle it gives way less, for there the capacitor at the emitter lets
// the gain grow with the current that the pair now draws, from a few hundred
// hertz up to where the transistor's own capacitance takes it away. So a sound
// that is pushed is held, and its middle comes forward.
class WorkingPoint {
 public:
  static constexpr float kFromHz = 420.0f, kToHz = 3400.0f;
  static constexpr float kMiddle = 0.7f;                 // the most of the middle on top
  static constexpr float kGives = 0.6f;                  // the swing at which it gives way
  static constexpr float kHolds = 0.33f;                 // three to one, far over it
  static constexpr float kComes = 0.007f, kGoes = 0.21f; // seconds
  static constexpr double kFed = 0.4;                    // the part of the swing that is the whole sound
  static constexpr int kEvery = 32;                      // samples between two looks

  void init(float rate) {
    from_.set(kFromHz, rate);
    to_.set(kToHz, rate);
    go_ = 1.0f - std::exp(-kEvery / (kComes * rate));
    come_ = 1.0f - std::exp(-kEvery / (kGoes * rate));
    even_ = 1.0f - std::exp(-kEvery / (0.003f * rate));
    reset();
  }
  void reset() {
    from_.reset(), to_.reset();
    swing_ = Two{};
    held_ = smooth_ = 0.0f;
    gain_ = 1.0, middle_ = gain_step_ = middle_step_ = 0.0;
    clock_ = 0;
  }

  // Both sides stand on one supply and give way together, so the image keeps
  // its place. `drive` is how hot the pair runs, `share` how much of it is there.
  // The top does not bend the pair, but it has to be fed as well.
  Two process(Two x, Two current, float drive, float share) {
    swing_ = kit::over(swing_, kit::size_of(kFed * x + (1.0 - kFed) * current));
    if (++clock_ == kEvery) look(drive, share);
    gain_ += gain_step_;
    middle_ += middle_step_;
    return gain_ * (x + middle_ * (to_.under(x) - from_.under(x)));
  }

  double gain() const { return gain_; }
  // The gain, and the middle's gain on top, by the swing in full scale.
  static float gain_at(float swing) {
    const float part = swing * (1.0f / kGives);
    return std::exp(-kHolds * std::log(1.0f + part * part));
  }
  static float middle_at(float swing) {
    const float s2 = swing * swing, s4 = s2 * s2;
    return kMiddle * s4 / (s4 + 0.03f);
  }

 private:
  void look(float drive, float share) {
    clock_ = 0;
    const float swing = drive * static_cast<float>(swing_[0] > swing_[1] ? swing_[0] : swing_[1]);
    // Far over what it was built for the current is large and the capacitor
    // charges the sooner: nothing stands out for long, and no edge cuts it.
    const float s2 = swing * swing, hurry = 1.0f + 0.25f * s2 * s2;
    held_ = flush_denormal(held_ + (swing - held_) * (swing > held_ ? kit::min(go_ * hurry, 0.7f) : come_));
    smooth_ = flush_denormal(smooth_ + (held_ - smooth_) * kit::min(even_ * hurry, 0.7f));
    swing_ = Two{};
    gain_step_ = (1.0f + share * (gain_at(smooth_) - 1.0f) - gain_) * (1.0 / kEvery);
    middle_step_ = (share * middle_at(smooth_) - middle_) * (1.0 / kEvery);
  }

  OnePole from_, to_;
  Two swing_ = {};
  float go_ = 0.0f, come_ = 0.0f, even_ = 0.0f, held_ = 0.0f, smooth_ = 0.0f;
  double gain_ = 1.0, middle_ = 0.0, gain_step_ = 0.0, middle_step_ = 0.0;
  int clock_ = 0;
};

// --- iron ------------------------------------------------------------------------------------

// The transformer at the input: small, of steel, and first to feel a low note.
inline kit::IronSpec input_iron() {
  kit::IronSpec spec = kit::steel_iron(0.8f);
  spec.lag = 0.0004f;
  spec.low_hz = 9.0f, spec.low_q = 0.75f;
  spec.ring_hz = 32000.0f, spec.ring_q = 0.76f;
  return spec;
}

// The one at the output, larger, with the capacitor that keeps the standing
// current of the pair out of it, and with a third winding from which the pair
// takes its feedback. Two things follow from how the core is filled.
//
// The grains of a core that is hardly magnetised hold on, and let go more
// easily the further they are moved, up to half of what it can take: the
// winding gains inductance on the way and the corner under the band sinks.
//
// And the fuller the core, the less of the lows the third winding brings
// back, so the pair gives more of them. That takes the core a few turns to
// come to and a good while to come back from: a bass note swells behind its
// stroke, and stands while its string already dies away. It blooms and holds.
// It cannot run away, for the core that fills also bends.
class OutputIron {
 public:
  static constexpr float kCornerHz = 17.0f;
  static constexpr float kHeight = 0.75f;
  static constexpr float kRise = 1.0f;       // how many times more inductance, at best
  static constexpr float kBestFlux = 0.33f;
  static constexpr float kBloomHz = 110.0f;   // under it the feedback goes missing
  static constexpr float kBloom = 0.7f;     // the most of it: 4.6 dB
  static constexpr float kSwell = 0.045f, kHold = 0.4f;  // seconds to come and to go
  static constexpr int kEvery = 32;          // samples between two looks at the winding

  void init(float rate) {
    iron_.init(rate);
    go_ = 1.0f - std::exp(-kEvery / (kSwell * rate));
    come_ = 1.0f - std::exp(-kEvery / (kHold * rate));
    const double g = std::tan(kit::kPi * kBloomHz / rate);
    pole_ = g / (1.0 + g);
    set(kit::steel_iron(0.4f), kit::steel_iron(0.4f));
    reset();
  }
  void reset() {
    iron_.reset();
    held_[0] = held_[1] = 0.0f;
    peak_ = lows_ = missing_ = step_ = Two{};
    clock_ = 0;
    tune();
    missing_ = aim_;
  }
  void set(const kit::IronSpec& left, const kit::IronSpec& right) {
    spec_[0] = left;
    spec_[1] = right;
    tune();
  }

  void process(float* left, float* right, const kit::Heat& heat) {
    if (heat.none()) {
      iron_.process(left, right, heat);
      return;
    }
    const Two x = {*left, *right};
    const Two climb = (x - lows_) * pole_;
    const Two lows = lows_ + climb;
    lows_ = lows + climb;
    lows_ = kit::size_of(lows_) < 1.0e-15 ? two(0.0) : lows_;
    missing_ += step_;
    const Two y = x + missing_ * static_cast<double>(heat.share) * lows;
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
    iron_.process(left, right, heat);
    peak_ = kit::over(peak_, kit::size_of(Two{iron_.flux(0), iron_.flux(1)}));
    if (++clock_ < kEvery) return;
    clock_ = 0;
    for (int s = 0; s < 2; ++s) {
      const float flux = static_cast<float>(peak_[s]);
      held_[s] = flush_denormal(held_[s] + (flux - held_[s]) * (flux > held_[s] ? go_ : come_));
    }
    peak_ = Two{};
    missing_ = aim_;
    tune();
    step_ = (aim_ - missing_) * (1.0 / kEvery);
  }

  // The most flux of late, 1 at a full core.
  float held() const { return kit::max(held_[0], held_[1]); }
  // The inductance over that of a core at rest.
  static float permeability(float flux) {
    const float part = flux * flux * (1.0f / (kBestFlux * kBestFlux));
    return 1.0f + kRise * part * std::exp(1.0f - part);
  }
  // The share of the lows that the pair gives on top: none at home, half of
  // the most where the core is filled to a sixth.
  static float bloom(float flux) {
    const float f2 = flux * flux, f4 = f2 * f2;
    return kBloom * f4 / (f4 + 0.001f);
  }

 private:
  void tune() {
    for (int s = 0; s < 2; ++s) {
      const float more = std::sqrt(permeability(held_[s]));
      kit::IronSpec& spec = spec_now_[s];
      spec = spec_[s];
      spec.low_hz /= more;
      spec.low_q *= more;
      aim_[s] = bloom(held_[s]);
    }
    iron_.set(spec_now_[0], spec_now_[1]);
  }

  kit::Iron iron_;
  kit::IronSpec spec_[2], spec_now_[2];
  Two peak_ = {}, lows_ = {}, missing_ = {}, step_ = {}, aim_ = {};
  double pole_ = 0.0;
  float held_[2] = {};
  float go_ = 0.0f, come_ = 0.0f;
  int clock_ = 0;
};

// The same iron stands at the end of every place, whole, with its corner and
// its capacitor; what a place changes is how hard it is driven. `drive` 1 is
// the sum's.
inline kit::Heat work_of(const kit::Heat& heat, float drive) {
  kit::Heat work = heat.times(drive);
  if (!work.none()) work.share = heat.share * kit::min(1.0f, 2.0f * drive);
  return work;
}

inline kit::IronSpec output_iron() {
  kit::IronSpec spec = kit::steel_iron(0.85f);
  spec.lag = 0.0004f;
  spec.low_hz = OutputIron::kCornerHz, spec.low_q = OutputIron::kHeight;
  spec.ring_hz = 0.0f;  // damped away: of the small one at the input something is left
  return spec;
}

}  // namespace iron_desk
}  // namespace livemix
