#pragma once

// The amplifiers of this desk and the iron they work into.
//
// Each amplifier is two transistors in class A with a transformer as their
// load. What such a pair runs out of is current, and it has to find current
// for three things at once: for the wire that follows, which asks the same at
// every pitch; for the core, which asks for more the lower the note; and for
// the capacitance of winding and cable, which asks for more the higher it is.
// So the lows and the very top bend first and the middle has the most room.
// Pushed, the middle stands where it stood while the ends are held back: it
// comes forward. Nothing of this is there at a low level, where the pair has
// current enough for all of it.

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

// The current the load asks for, as a gain by pitch (1 in the middle), and
// the way back from what bends in that current to what bends in the voltage.
// Both are pairs of one-pole shelves, and the way back is the exact inverse.
class Load {
 public:
  static constexpr float kCoreHz = 170.0f;    // under it the core takes its share
  static constexpr float kCore = 0.6f;        // how much more, far under it: 4.1 dB
  static constexpr float kWireHz = 3800.0f;   // over it the capacitance does
  static constexpr float kWire = 1.3f;        // how much more, far over it: 7.2 dB

  void init(float rate) {
    const double low = std::tan(kit::kPi * kCoreHz / rate), high = std::tan(kit::kPi * kWireHz / rate);
    low_ = pole(low);
    high_ = pole(high);
    low_back_ = pole(low * (1.0 + kCore));
    high_back_ = pole(high / (1.0 + kWire));
    reset();
  }
  void reset() { lows_ = highs_ = lows_back_ = highs_back_ = Two{}; }

  // Volts to current.
  Two current(Two x) {
    x += static_cast<double>(kCore) * under(x, low_, &lows_);
    return x + static_cast<double>(kWire) * (x - under(x, high_, &highs_));
  }
  // What was added to the current, in volts.
  Two volts(Two added) {
    added -= kCore / (1.0 + kCore) * under(added, low_back_, &lows_back_);
    return added - kWire / (1.0 + kWire) * (added - under(added, high_back_, &highs_back_));
  }

 private:
  static double pole(double g) { return g / (1.0 + g); }
  static Two under(Two x, double p, Two* state) {
    const Two step = (x - *state) * p;
    const Two y = *state + step;
    const Two next = y + step;
    *state = kit::size_of(next) < 1.0e-15 ? two(0.0) : next;
    return y;
  }

  double low_ = 0.0, high_ = 0.0, low_back_ = 0.0, high_back_ = 0.0;
  Two lows_ = {}, highs_ = {}, lows_back_ = {}, highs_back_ = {};
};

// The pair itself. Round: the slope falls from two fifths of the way on, the
// upper half a little before the lower, so the octave comes first and the
// twelfth when the rail is near. A hard stroke charges the capacitor between
// the two, which lets go within 50 ms.
inline kit::StageSpec pair_of_transistors() {
  kit::StageSpec spec = kit::class_a_stage();
  spec.up = 1.7f, spec.down = 1.5f, spec.knee = 0.8f;
  spec.second = 0.035f, spec.third = 0.004f;
  spec.shift = 0.3f, spec.conduct = 0.7f, spec.recover = 0.05f;
  return spec;
}

// The bus: resistors, and behind them the same pair to give back what they
// lose. In class A it draws the same current loud and quiet, so its supply
// never leans, and a mix is held by the pair and the core alone.
inline kit::SumSpec resistor_bus() {
  kit::SumSpec spec;
  spec.stage = pair_of_transistors();
  spec.stage.up = 1.6f, spec.stage.down = 1.45f, spec.stage.knee = 0.9f;
  spec.bleed_db = -66.0f, spec.bleed_corner = 1500.0f;
  spec.lean_db = 0.0f;
  return spec;
}

// --- iron ------------------------------------------------------------------------------------

// The transformer at the input: small, of steel, and first to feel a low note.
inline kit::IronSpec input_iron() {
  kit::IronSpec spec = kit::steel_iron(0.25f);
  spec.low_hz = 9.0f, spec.low_q = 0.75f;
  spec.ring_hz = 36000.0f, spec.ring_q = 0.72f;
  return spec;
}

// The one at the output, larger, with the capacitor that keeps the standing
// current of the pair out of it. Capacitor and winding are a tuned pair under
// the band, and the winding is not the same at every level: the grains of a
// core that is hardly magnetised hold on, and let go more easily the further
// they are moved, up to half of what the core can take. The winding gains
// inductance on the way, the corner sinks and rises in height, and the low
// octave swells. Past half it is used up again and the core fills. So a bass
// note blooms, and does not run away.
class OutputIron {
 public:
  static constexpr float kCornerHz = 17.0f;
  static constexpr float kHeight = 0.75f;
  static constexpr float kRise = 2.2f;       // how many times more inductance, at best
  static constexpr float kBestFlux = 0.5f;
  static constexpr int kEvery = 32;          // samples between two looks at the winding

  void init(float rate) {
    iron_.init(rate);
    go_ = 1.0f / (0.004f * rate);
    // A core settles over a few turns of the lowest note.
    come_ = 1.0f / (0.12f * rate);
    set(kit::steel_iron(0.4f), kit::steel_iron(0.4f));
    reset();
  }
  void reset() {
    iron_.reset();
    held_[0] = held_[1] = 0.0f;
    clock_ = 0;
    tune();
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
    if (clock_ == 0) tune();
    if (++clock_ == kEvery) clock_ = 0;
    iron_.process(left, right, heat);
    for (int s = 0; s < 2; ++s) {
      const float flux = std::fabs(iron_.flux(s));
      held_[s] = flush_denormal(held_[s] + (flux - held_[s]) * (flux > held_[s] ? go_ : come_));
    }
  }

  // The most flux of late, 1 at a full core.
  float held() const { return kit::max(held_[0], held_[1]); }
  // The inductance over that of a core at rest.
  static float permeability(float flux) {
    const float part = flux * flux * (1.0f / (kBestFlux * kBestFlux));
    return 1.0f + kRise * part * std::exp(1.0f - part);
  }

 private:
  void tune() {
    for (int s = 0; s < 2; ++s) {
      const float more = std::sqrt(permeability(held_[s]));
      kit::IronSpec& spec = spec_now_[s];
      spec = spec_[s];
      spec.low_hz /= more;
      spec.low_q *= more;
    }
    iron_.set(spec_now_[0], spec_now_[1]);
  }

  kit::Iron iron_;
  kit::IronSpec spec_[2], spec_now_[2];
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
  kit::IronSpec spec = kit::steel_iron(0.4f);
  spec.low_hz = OutputIron::kCornerHz, spec.low_q = OutputIron::kHeight;
  spec.ring_hz = 36000.0f, spec.ring_q = 0.72f;
  return spec;
}

}  // namespace iron_desk
}  // namespace livemix
