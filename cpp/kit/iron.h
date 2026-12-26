#pragma once

// A transformer: a winding on a core, driven through a resistance. Not part
// of kit.h.
//
//   #include "../../kit/iron.h"
//
//   kit::Iron input_;                                    // both sides
//   // init, at the rate it RUNS at (twice the device's inside kit::Twice):
//   //   input_.init(2.0f * sample_rate());
//   //   input_.set(kit::steel_iron(0.4f));               // 0 small, 1 big
//   // a control clock, while a knob moves: input_.set(spec);  // clears nothing
//   // each sample, in place:
//   input_.process(&left, &right, heat);                  // heat: amount.h
//
// What it models. The core's flux is the voltage summed over time, so for one
// level it is twice as large an octave lower. The core takes just so much
// flux. Far under it the winding needs next to no current; towards it and past
// it the current shoots up, and drops across the resistance in front what
// would have been the output. From this one cause come: low notes that bend first, from half
// the level on an octave down; peaks of the lows that flatten and then fall in;
// highs that ride on a bent low note unharmed; and a core that lets go as
// soon as the voltage turns.
//
// Under that point there is hysteresis: the core lags behind on the way up
// and on the way down, along the loops Rayleigh found in weak fields, which
// grow with the square of the flux. Its third harmonic doubles with each
// octave down and with each 6 dB of level, which is what measured
// transformers do.
//
// Two linear parts, scaled by the heat's share: the low corner with the bump
// that a coupling capacitor makes with the winding, and the damped resonance
// over 20 kHz of the winding's leakage and its capacitance. That resonance
// wants a rate of 88.2 kHz or more; at 44.1 or 48 it is left out.

#include "amount.h"
#include "math.h"

namespace livemix {
namespace kit {

struct IronSpec {
  // Where a sine at 0 dBFS fills the core, in hertz. At -6 dBFS that is at
  // half of it. 5 (big, or driven low) to 400 (tiny, or driven hard).
  float full_hz = 45.0f;
  // How gently the core fills. The current starts at 1 - 0.7 soft of a full
  // core and takes the whole of 0 dBFS at 1 + soft. 0.9 is soft steel, 0.2
  // abrupt nickel. 0.05 to 1.
  float soft = 0.8f;
  // The third harmonic that hysteresis makes of a sine at 0 dBFS and 100 Hz,
  // as a share: 0.003 is 0.3 %. Twice that at 50 Hz, half at -6 dBFS.
  // 0 to 0.02.
  float lag = 0.003f;
  // The low corner in hertz (2 to 60) and its height there: 0.7 has no bump,
  // 1 rises 1.2 dB half an octave over the corner.
  float low_hz = 12.0f;
  float low_q = 0.85f;
  // The resonance over the band (15000 to 45000 Hz; 0: none) and its height:
  // 0.7 none, 1 is 1.2 dB. Under 20 kHz it lifts by the square of f / ring_hz.
  float ring_hz = 34000.0f;
  float ring_q = 0.8f;
};

// Steel bends early and softly, and lags. `size` 0 to 1: a core from the
// smallest, full at 90 Hz, to one twice as large each way, full at 22 Hz.
inline IronSpec steel_iron(float size) {
  IronSpec spec;
  spec.full_hz = 90.0f * std::exp2(-2.0f * clamp(size, 0.0f, 1.0f));
  spec.soft = 0.9f, spec.lag = 0.004f, spec.low_hz = 12.0f, spec.low_q = 0.85f;
  spec.ring_hz = 32000.0f, spec.ring_q = 0.8f;
  return spec;
}
// Nickel stays clean far longer, then fills at once.
inline IronSpec nickel_iron(float size) {
  IronSpec spec;
  spec.full_hz = 50.0f * std::exp2(-2.0f * clamp(size, 0.0f, 1.0f));
  spec.soft = 0.25f, spec.lag = 0.0006f, spec.low_hz = 10.0f, spec.low_q = 0.75f;
  spec.ring_hz = 40000.0f, spec.ring_q = 0.75f;
  return spec;
}

// Both sides, each with a core of its own. The input must be a number. After
// a sound the flux leaks away and the output is exactly zero once it is gone,
// within 6 s; the core keeps a trace of magnetism, as cores do, which is
// heard nowhere. Cost for both: 42 ns in WebAssembly with "vector": true.
class Iron {
 public:
  void init(float rate) {
    rate_ = rate > 1000.0f ? static_cast<double>(rate) : 48000.0;
    set(IronSpec());
    reset();
  }

  void reset() {
    flux_ = spring_ = Two{};
    low_.reset();
    ring_.reset();
    in_ = 0.0f;
    rested_ = true;
  }

  void set(const IronSpec& spec) { set(spec, spec); }
  void set(const IronSpec& left, const IronSpec& right) {
    ring_on_ = left.ring_hz > 0.0f && right.ring_hz > 0.0f && rate_ > 80000.0;
    set_side(0, left);
    set_side(1, right);
  }

  void process(float* left, float* right, const Heat& heat) {
    if (heat.in == 0.0f) {
      if (!rested_) reset();
      return;
    }
    rested_ = false;
    const double share = heat.share, in = heat.in, out = heat.out;
    // The flux is counted in the drive's own size. A drive that falls takes
    // what stands in the core along, or a full core would stand behind a
    // small drive and throw out all it holds.
    if (heat.in < in_) flux_ *= in / static_cast<double>(in_);
    in_ = heat.in;
    Two x = {*left, *right};

    // The low corner: what lies under it is taken away.
    Two band, low;
    low_.tick(x, &band, &low);
    x -= share * (low_k_ * band + low);

    // The core. The flux grows by the voltage, less what the current drops:
    //   flux + leak·flux + volt·steep·(|flux| - begin)² = rhs   (the last past begin)
    // solved for the flux at the end of the sample, in closed form.
    const Two volts = in * x;
    const Two rhs = flux_ + volt_ * volts;
    const Two much = over(size_of(rhs) - edge_, two(0.0));
    const Two past = 2.0 * much / (full_ + root_of(full_ * full_ + four_curve_ * much));
    const Two drop = steep_ * past * past;
    const Two lost = rhs < 0.0 ? -drop : drop;
    Two flux = (rhs - volt_ * lost) * inv_full_;
    flux = size_of(flux) < 1.0e-15 ? two(0.0) : flux;
    // Hysteresis: walls of the core that give a little (spring_, from -1 to
    // 1) before they move for good; what moved for good comes on top.
    const Two way = flux - flux_, pull = volts - lost;
    spring_ = (spring_ + way) / (1.0 + size_of(way));
    flux_ = flux;
    x += (loop_ * (pull * pull / (size_of(pull) + 1.0e-3)) * spring_ - lost) * out;

    // The resonance over the band.
    if (ring_on_) {
      ring_.tick(x, &band, &low);
      x += share * (low - x);
    }
    *left = static_cast<float>(x[0]);
    *right = static_cast<float>(x[1]);
  }

  // The flux of a side, 1 at a full core: for a display.
  float flux(int side) const { return static_cast<float>(flux_[side]); }

 private:
  static constexpr double kLeakHz = 1.0;  // the flux of a silence is gone by itself
  static constexpr double kLoopThird = 0.254647908947;

  // A second-order filter of both sides, in the trapezoidal form.
  struct Pair {
    Two a1 = {}, a2 = {}, a3 = {}, one = {}, two_ = {};
    void set(int side, double g, double k) {
      a1[side] = 1.0 / (1.0 + g * (g + k));
      a2[side] = g * a1[side];
      a3[side] = g * a2[side];
    }
    void tick(Two x, Two* band, Two* low) {
      const Two v3 = x - two_;
      *band = a1 * one + a2 * v3;
      *low = two_ + a2 * one + a3 * v3;
      one = 2.0 * *band - one;
      two_ = 2.0 * *low - two_;
      // Both states go at once, or the second could stand for seconds.
      const auto still = one * one + two_ * two_ < 1.0e-30;
      one = still ? two(0.0) : one;
      two_ = still ? two(0.0) : two_;
    }
    void reset() { one = two_ = Two{}; }
  };

  void set_side(int s, const IronSpec& spec) {
    // One unit of flux fills the core.
    const double per_sample = 2.0 * 3.14159265358979323846 / rate_;
    const double full_hz = clamp(spec.full_hz, 1.0f, 1000.0f);
    volt_[s] = per_sample * full_hz;
    full_ = 1.0 + per_sample * kLeakHz;
    inv_full_ = 1.0 / full_;
    const double soft = clamp(spec.soft, 0.05f, 1.0f);
    edge_[s] = (1.0 - 0.7 * soft) * full_;
    steep_[s] = 1.0 / (2.89 * soft * soft);  // from there to 1 + soft is 1.7 soft
    four_curve_[s] = 4.0 * volt_[s] * steep_[s];
    // Under a sine the springs follow the flux, so what is added goes as
    // |cos|·sin, whose third harmonic is 4 / (5 pi) of it.
    loop_[s] = clamp(spec.lag, 0.0f, 0.05f) * 100.0 / (kLoopThird * full_hz);

    const double g = std::tan(0.5 * per_sample * clamp(spec.low_hz, 1.0f, 200.0f));
    low_k_[s] = 1.0 / clamp(spec.low_q, 0.3f, 4.0f);
    low_.set(s, g, low_k_[s]);
    if (ring_on_) {
      const double hz = clamp(spec.ring_hz, 8000.0f, static_cast<float>(0.44 * rate_));
      ring_.set(s, std::tan(0.5 * per_sample * hz), 1.0 / clamp(spec.ring_q, 0.3f, 4.0f));
    }
  }

  double rate_ = 48000.0;
  double full_ = 1.0, inv_full_ = 1.0;
  Two volt_ = {}, edge_ = {}, steep_ = {}, four_curve_ = {}, loop_ = {}, low_k_ = {};
  Pair low_, ring_;
  bool ring_on_ = false, rested_ = true;
  Two flux_ = {}, spring_ = {};
  float in_ = 0.0f;  // the drive the flux was built with
};

}  // namespace kit
}  // namespace livemix
