#pragma once

// The tones of the glow organ: twelve oscillators, or as many as a tuning asks
// for, each with a chain of dividers under it.
//
//   oscillator ─► ÷2 ─► ÷2 ─► ÷2 ─► ...      one chain: every octave of a note
//        │         │     │     │
//        └─────────┴─────┴─────┴──► contacts of the keys
//
// A divider is a capacitor that charges through a resistor and a glow tube that
// lies across it. The tube is dark until the voltage strikes it, then it lights,
// empties the capacitor in some tens of microseconds and goes dark again. Every
// pulse of the tube before it lifts the voltage a little, so it strikes on each
// second one: half the frequency, and locked to it. What one hears of it is
//
//   - a ramp that leans over, since a capacitor charges slower the fuller it is,
//   - a step half way up, the pulse that was not enough to strike it,
//   - a flyback that takes its time, which takes the edge off the top notes,
//   - a droop: the small capacitor to the next stage lets go of the lows.
//
// Each of the four has a closed form in the harmonics of the wave, so a wave is
// written down as its spectrum, up to what the sample rate can hold, and turned
// into a table once for each octave (GlowWaves). The dividers of an octave have
// parts of their own, so the wave changes a little from octave to octave.
//
// A chain keeps one phase, that of its lowest octave, in 32 bits; the octave k
// above it is that phase shifted left by k places. Octaves therefore cannot
// drift against each other, for as long as the organ is on.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../../kit/fft.h"
#include "../../kit/math.h"

namespace livemix {
namespace glow_organ {

// The organ is worked out this many samples at a time, on its own clock.
constexpr int kChunk = 16;
// Octave 0 is 8 to 16 Hz; the last holds what is above hearing and is silent.
constexpr int kOctaves = 13;
constexpr float kLowestHz = 8.0f;

class GlowWaves {
 public:
  static constexpr int kBits = 12;
  static constexpr int kSize = 1 << kBits;
  static constexpr int kMostHarmonics = 512;

  void init(float sample_rate) {
    if (made_for_ == sample_rate) return;
    made_for_ = sample_rate;
    fft_.init();
    const double highest = std::fmin(20000.0, 0.45 * sample_rate);
    for (int octave = 0; octave < kOctaves; ++octave) {
      const double top = 2.0 * kLowestHz * std::ldexp(1.0, octave);
      make(octave, std::min(kMostHarmonics, static_cast<int>(highest / top)));
    }
  }

  // False where not even the fundamental is below what can be heard. A finger can
  // bend a low key under the lowest octave, which then reads that one.
  bool sounds(int octave) const { return octave < kOctaves && harmonics_[octave < 0 ? 0 : octave] > 0; }

  // `kChunk` samples of the wave of this octave, the first at `phase`.
  void read(int octave, uint32_t phase, uint32_t increment, float* out) const {
    const float* table = table_[octave < 0 ? 0 : octave];
    int index[kChunk];
    float fraction[kChunk], low[kChunk], high[kChunk];
    for (int i = 0; i < kChunk; ++i) {
      const uint32_t p = phase + increment * static_cast<uint32_t>(i);
      index[i] = static_cast<int>(p >> (32 - kBits));
      fraction[i] = static_cast<float>(static_cast<int>(p & kFractionMask)) * kFractionScale;
    }
    for (int i = 0; i < kChunk; ++i) {
      low[i] = table[index[i]];
      high[i] = table[index[i] + 1];
    }
    for (int i = 0; i < kChunk; ++i) out[i] = low[i] + (high[i] - low[i]) * fraction[i];
  }

 private:
  static constexpr uint32_t kFractionMask = (1u << (32 - kBits)) - 1u;
  static constexpr float kFractionScale = 1.0f / static_cast<float>(1u << (32 - kBits));

  static constexpr double kStep = 0.13;           // how high the pulse that does not strike lifts it
  static constexpr double kStepFalls = 2.2;       // and how fast that is gone, in shares of a cycle
  static constexpr double kFlybackSec = 18.0e-6;  // time constant of the lit tube
  static constexpr double kDroopHz = 38.0;        // corner of the capacitor to the next stage

  void make(int octave, int harmonics) {
    harmonics_[octave] = harmonics;
    for (int i = 0; i < kSize; ++i) re_[i] = im_[i] = 0.0f;
    const double hz = 1.41421356 * kLowestHz * std::ldexp(1.0, octave);
    // How far the ramp leans over: the low dividers charge nearer to their supply.
    const double lean = 1.9 - 0.11 * octave;
    for (int n = 1; n <= harmonics; ++n) {
      const double w = 2.0 * 3.14159265358979323846 * n;
      // The ramp (1 - e^-at) / (1 - e^-a) over one cycle, then the step half way.
      double re = -lean / (lean * lean + w * w), im = w / (lean * lean + w * w);
      const double way = (n & 1) ? -kStep : kStep;
      const double under = kStepFalls * kStepFalls + w * w;
      re += way * kStepFalls / under;
      im -= way * w / under;
      // The lit tube: a pole. The coupling: a zero at nothing and a pole.
      const double f = n * hz;
      divide(&re, &im, 1.0, 2.0 * 3.14159265358979323846 * f * kFlybackSec);
      divide(&re, &im, 1.0, -kDroopHz / f);
      // The last tenth of the harmonics fades, so that the wave has no ring at its edge.
      const double place = static_cast<double>(n) / harmonics;
      const double fade = place > 0.7 && harmonics > 4 ? std::cos((place - 0.7) / 0.3 * 1.2) : 1.0;
      re_[n] = static_cast<float>(2.0 * re * fade);
      im_[n] = static_cast<float>(2.0 * im * fade);
    }
    // Half a spectrum, so the real part of what comes back is half the wave.
    fft_.inverse(re_, im_);
    float* table = table_[octave];
    for (int i = 0; i < kSize; ++i) table[i] = 2.0f * re_[i];
    table[kSize] = table[0];
  }

  static void divide(double* re, double* im, double by_re, double by_im) {
    const double size = by_re * by_re + by_im * by_im;
    const double r = (*re * by_re + *im * by_im) / size;
    *im = (*im * by_re - *re * by_im) / size;
    *re = r;
  }

  float table_[kOctaves][kSize + 1] = {};
  int harmonics_[kOctaves] = {};
  float re_[kSize] = {}, im_[kSize] = {};
  kit::Fft<kSize> fft_;
  float made_for_ = 0.0f;
};

// What the years did to the parts, the same for every organ of this kind: how
// far each of the twelve has crept, which way it goes when the supply sags, and
// how much of the octave above each divider lets through.
struct Years {
  float creep[12];                 // -1..1, times kCreepCents at Age 1
  float supply[12];                // of the pitch, times the sag
  float weight[12][kOctaves];      // -1..0.25, times kWeightDb at Age 1
  float tired[12][kOctaves];       // 0..1: a tube that strikes late lets the octave above through

  static constexpr float kCreepCents = 13.0f;
  static constexpr float kWeightDb = 5.5f;
  static constexpr float kTired = 0.8f;

  void init() {
    static constexpr float kCreep[12] = {0.21f, -0.62f, 0.48f, -0.17f, 0.95f, -0.34f,
                                         0.66f, -0.91f, 0.08f, -0.45f, 0.78f, -0.73f};
    static constexpr float kSupply[12] = {-0.55f, -1.0f, -0.35f, -0.8f, -0.2f, -0.9f,
                                          -0.65f, -0.15f, -1.0f, -0.45f, -0.75f, -0.3f};
    kit::Rng rng;
    rng.seed(0x6105A9E3u);
    for (int key = 0; key < 12; ++key) {
      creep[key] = kCreep[key];
      supply[key] = kSupply[key];
      for (int octave = 0; octave < kOctaves; ++octave) {
        weight[key][octave] = 0.25f - 1.25f * rng.uniform();
        const float draw = rng.uniform();
        tired[key][octave] = draw * draw * draw;
      }
    }
  }
};

// The oscillators that run. One is taken for each pitch in use, all its octaves
// folded into one; keys that agree with it to within kSameCents join it.
class Chains {
 public:
  static constexpr int kMost = 192;
  static constexpr float kSameCents = 3.0f;

  struct Chain {
    int users = 0;      // contacts that hold on to it; none: free
    bool alone = false; // a finger bends it: no other key joins
    float hz = 0.0f;    // of octave 0, as it was struck
    float ratio = 1.0f; // where a finger has bent it
    int key = 0;        // the nearest of the twelve
    int lift = 0;       // octaves the bend has carried it, for the choice of table
    int lift_before = 0;
    uint32_t phase = 0;
    uint32_t increment = 0;
  };

  void clear() {
    for (Chain& chain : chain_) chain = Chain();
    top_ = 0;
  }

  // The chain a note of `hz` is read from and the octave in it, or -1 when
  // there is none left. `slack`: how many cents it may be off one that runs.
  int join(float hz, float slack, float start, int* octave) {
    const float height = std::log2(hz * (1.0f / kLowestHz));
    int place = static_cast<int>(std::floor(height));
    const float within = height - static_cast<float>(place);
    int free = -1, nearest = -1;
    float least = slack;
    for (int c = 0; c < top_; ++c) {
      const Chain& chain = chain_[c];
      if (chain.users == 0) {
        if (free < 0) free = c;
        continue;
      }
      if (chain.alone) continue;
      float apart = 1200.0f * (within - std::log2(chain.hz * (1.0f / kLowestHz)));
      apart -= 1200.0f * std::floor(apart * (1.0f / 1200.0f) + 0.5f);
      apart = apart < 0.0f ? -apart : apart;
      if (apart <= least) {
        least = apart;
        nearest = c;
      }
    }
    if (nearest >= 0) {
      Chain& chain = chain_[nearest];
      *octave = static_cast<int>(std::floor(std::log2(hz / chain.hz) + 0.5f));
      ++chain.users;
      return nearest;
    }
    const int taken = take(free);
    if (taken < 0) return -1;
    Chain& chain = chain_[taken];
    chain = Chain();
    chain.users = 1;
    chain.hz = std::ldexp(hz, -place);
    const int key = static_cast<int>(std::floor(kit::hz_to_midi(hz) + 0.5f));
    chain.key = ((key % 12) + 12) % 12;
    chain.phase = static_cast<uint32_t>(start * 4294967040.0f);
    *octave = place;
    return taken;
  }

  // A chain of its own for a key whose finger moves, from where the shared one
  // is at this moment. The same one back when nobody shares it, or none is left.
  int part(int from) {
    if (chain_[from].users <= 1) {
      chain_[from].alone = true;
      return from;
    }
    int free = -1;
    for (int c = 0; c < top_ && free < 0; ++c) {
      if (chain_[c].users == 0) free = c;
    }
    const int taken = take(free);
    if (taken < 0) return -1;
    chain_[taken] = chain_[from];
    chain_[taken].users = 1;
    chain_[taken].alone = true;
    --chain_[from].users;
    return taken;
  }

  void leave(int c) {
    if (c >= 0 && chain_[c].users > 0) --chain_[c].users;
    while (top_ > 0 && chain_[top_ - 1].users == 0) --top_;
  }

  Chain& operator[](int c) { return chain_[c]; }
  const Chain& operator[](int c) const { return chain_[c]; }
  int top() const { return top_; }

 private:
  int take(int free) {
    if (free >= 0) return free;
    return top_ < kMost ? top_++ : -1;
  }

  Chain chain_[kMost];
  int top_ = 0;  // none above it is in use
};

}  // namespace glow_organ
}  // namespace livemix
