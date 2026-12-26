#pragma once

// The iron of this desk: the transformer a channel begins with, and the one
// every place ends with, whose core makes the lows bloom.

#include "../../kit/desk.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

// The transformer at the input: small, of steel, and first to feel a low note.
inline kit::IronSpec input_iron() {
  kit::IronSpec spec = kit::steel_iron(0.85f);
  spec.lag = 0.0001f;
  spec.low_hz = 6.0f, spec.low_q = 0.75f;
  spec.ring_hz = 0.0f;  // over the band and damped: what the winding takes of the top is the pair's to give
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
  static constexpr float kCornerHz = 14.0f;
  static constexpr float kHeight = 0.75f;
  static constexpr float kRise = 1.0f;       // how many times more inductance, at best
  static constexpr float kBestFlux = 0.33f;
  static constexpr float kBloomHz = 130.0f;   // under it the feedback goes missing
  static constexpr float kWarm = 0.02f;     // what it never brings back: 0.2 dB
  static constexpr float kBloom = 0.52f;    // the most of it: 3.6 dB
  static constexpr float kHalf = 0.158f;    // the flux at which half of that is there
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
    missing_ += step_;
    const Two y = x + missing_ * static_cast<double>(heat.share) * lows;
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
    iron_.process(left, right, heat);
    peak_ = kit::over(peak_, kit::size_of(Two{iron_.flux(0), iron_.flux(1)}));
    if (++clock_ < kEvery) return;
    clock_ = 0;
    lows_ = kit::size_of(lows_) < 1.0e-15 ? two(0.0) : lows_;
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
  // The share of the lows that the pair gives on top: next to none at rest,
  // half of the most where the core is filled to a sixth.
  static float bloom(float flux) {
    const float part = flux * (1.0f / kHalf), p2 = part * part, p6 = p2 * p2 * p2;
    return kWarm + (kBloom - kWarm) * p6 / (p6 + 1.0f);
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
  kit::IronSpec spec = kit::steel_iron(0.9f);
  spec.lag = 0.0001f;
  spec.low_hz = OutputIron::kCornerHz, spec.low_q = OutputIron::kHeight;
  spec.ring_hz = 0.0f;
  return spec;
}

}  // namespace iron_desk
}  // namespace livemix
