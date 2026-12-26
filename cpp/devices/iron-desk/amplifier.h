#pragma once

// The amplifiers of this desk. The iron they work into is in transformers.h.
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
#include "one_pole.h"

namespace livemix {
namespace iron_desk {

using kit::Two;
using kit::two;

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
  void still() { core_.still(), core_back_.still(), around_.still(), after_.still(); }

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
  spec.up = 2.4f, spec.down = 2.2f, spec.knee = 1.0f;
  spec.second = 0.014f, spec.third = 0.0f;
  return spec;
}

// The amplifier behind the resistors of a bus. All that plays goes through it
// at once, and an octave on a whole mix is mud: it is matched more closely and
// has more room.
inline kit::StageSpec bus_pair() {
  kit::StageSpec spec;
  spec.up = 2.3f, spec.down = 2.2f, spec.knee = 1.0f;
  spec.second = 0.009f, spec.third = 0.0f;
  return spec;
}
constexpr float kBusBleedDb = -66.0f, kBusBleedHz = 1500.0f;

// Where the pair stands. By the swing of late it gives way as a whole; and in
// the middle it gives way less, for there the capacitor at the emitter lets
// the gain grow with the current that the pair now draws, from a few hundred
// hertz up to where the transistor's own capacitance takes it away. So a sound
// that is pushed is held, and its middle comes forward.
//
// The very top has a limit of its own. The winding and the wire behind it are
// a capacitance, and what charges that is the standing current of the pair and
// no more. A little of the top is always lost in it, and of a loud, sharp
// front a good deal: it is rounded within a millisecond, by the gain of the
// top and not by a corner in the wave, so it turns soft and not rough.
class WorkingPoint {
 public:
  static constexpr float kFromHz = 250.0f, kToHz = 3200.0f;
  static constexpr float kMiddle = 0.42f;                // the most of the middle on top
  static constexpr float kGives = 0.6f;                  // the swing at which it gives way
  static constexpr float kHolds = 0.26f;                 // two to one, far over it
  static constexpr float kComes = 0.009f, kGoes = 0.21f; // seconds
  static constexpr float kSettles = 0.04f;               // and until the middle has followed
  static constexpr double kFed = 0.4;                    // the part of the swing that is the whole sound
  static constexpr float kLost = 0.03f;                  // of the top, always: 0.3 dB
  static constexpr float kSharp = 0.30f;                 // and the most of a loud front: 3.1 dB
  static constexpr float kFull = 0.5f;                   // the swing of the top that costs half of it
  static constexpr float kLets = 0.06f;                  // seconds until the next front is let through
  static constexpr int kEvery = 32;                      // samples between two looks

  void init(float rate) {
    from_.set(kFromHz, rate);
    to_.set(kToHz, rate);
    go_ = 1.0f - std::exp(-kEvery / (kComes * rate));
    come_ = 1.0f - std::exp(-kEvery / (kGoes * rate));
    even_ = 1.0f - std::exp(-kEvery / (0.003f * rate));
    sharpen_ = 1.0f - std::exp(-kEvery / (0.0004f * rate));
    let_ = 1.0f - std::exp(-kEvery / (kLets * rate));
    settle_ = 1.0f - std::exp(-kEvery / (kSettles * rate));
    reset();
  }
  void reset() {
    from_.reset(), to_.reset();
    swing_ = edge_ = Two{};
    held_ = smooth_ = stood_ = front_ = 0.0f;
    gain_ = 1.0, middle_ = lost_ = gain_step_ = middle_step_ = lost_step_ = 0.0;
    clock_ = 0;
  }

  // Both sides stand on one supply and give way together, so the image keeps
  // its place. `drive` is how hot the pair runs, `share` how much of it is there.
  // The top does not bend the pair, but it has to be fed as well.
  Two process(Two x, Two current, float drive, float share) {
    const Two under = to_.under(x), top = x - under;
    swing_ = kit::over(swing_, kit::size_of(kFed * x + (1.0 - kFed) * current));
    edge_ = kit::over(edge_, kit::size_of(top));
    if (++clock_ == kEvery) look(drive, share);
    gain_ += gain_step_;
    middle_ += middle_step_;
    lost_ += lost_step_;
    return gain_ * (x + middle_ * (under - from_.under(x)) - lost_ * top);
  }

  double gain() const { return gain_; }
  // How far the middle stands out of it, and how much of the top is lost.
  double middle() const { return middle_; }
  double lost() const { return lost_; }
  // The sample after which the point was looked at anew.
  bool looked() const { return clock_ == 0; }
  // The gain, the middle's gain on top and what the top loses, by the swing
  // in full scale.
  static float gain_at(float swing) {
    const float part = swing * (1.0f / kGives);
    return std::exp(-kHolds * std::log(1.0f + part * part));
  }
  static float middle_at(float swing) {
    const float s2 = swing * swing, s4 = s2 * s2;
    return kMiddle * s4 / (s4 + 0.03f);
  }
  static float lost_at(float swing) {
    const float s2 = swing * swing;
    return kLost + (kSharp - kLost) * s2 / (s2 + kFull * kFull);
  }

 private:
  void look(float drive, float share) {
    clock_ = 0;
    from_.still(), to_.still();
    const float swing = drive * static_cast<float>(swing_[0] > swing_[1] ? swing_[0] : swing_[1]);
    const float edge = drive * static_cast<float>(edge_[0] > edge_[1] ? edge_[0] : edge_[1]);
    // Far over what it was built for the current is large and the capacitor
    // charges the sooner: nothing stands out for long, and no edge cuts it.
    const float s2 = swing * swing, hurry = 1.0f + 0.25f * s2 * s2;
    held_ = flush_denormal(held_ + (swing - held_) * (swing > held_ ? kit::min(go_ * hurry, 0.7f) : come_));
    smooth_ = flush_denormal(smooth_ + (held_ - smooth_) * kit::min(even_ * hurry, 0.7f));
    // The capacitor behind the middle takes longer: a stroke is over before the
    // middle has come forward, and only what stands is lifted.
    stood_ = flush_denormal(stood_ + (smooth_ - stood_) * settle_);
    front_ = flush_denormal(front_ + (edge - front_) * (edge > front_ ? sharpen_ : let_));
    swing_ = edge_ = Two{};
    gain_step_ = (1.0f + share * (gain_at(smooth_) - 1.0f) - gain_) * (1.0 / kEvery);
    middle_step_ = (share * middle_at(stood_) - middle_) * (1.0 / kEvery);
    lost_step_ = (share * lost_at(front_) - lost_) * (1.0 / kEvery);
  }

  OnePole from_, to_;
  Two swing_ = {}, edge_ = {};
  float go_ = 0.0f, come_ = 0.0f, even_ = 0.0f, sharpen_ = 0.0f, let_ = 0.0f, settle_ = 0.0f;
  float held_ = 0.0f, smooth_ = 0.0f, stood_ = 0.0f, front_ = 0.0f;
  double gain_ = 1.0, middle_ = 0.0, lost_ = 0.0, gain_step_ = 0.0, middle_step_ = 0.0, lost_step_ = 0.0;
  int clock_ = 0;
};

}  // namespace iron_desk
}  // namespace livemix
