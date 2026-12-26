#pragma once

// What stands behind the big knobs of a club mixer: an amplifier for each of
// the three parts, the transistors that add them, and the slow limiter that
// keeps a booth from being too loud.

#include "../../kit/amount.h"
#include "../../kit/desk.h"
#include "../../kit/math.h"
#include "../../kit/stage.h"
#include "isolator.h"

namespace livemix {
namespace club_mixer_dsp {

// How far something is held down, in dB, by how loud it is, in dB: nothing,
// then more and more over a stretch of 15 dB, then `slope` dB for each dB.
inline float held_db(float level_db, float from_db, float slope) {
  slope = kit::min(slope, 0.95f);  // louder in is never softer out
  constexpr float kKnee = 15.0f;
  const float past = level_db - from_db + 0.5f * kKnee;
  if (past <= 0.0f) return 0.0f;
  return slope * (past < kKnee ? past * past / (2.0f * kKnee) : past - 0.5f * kKnee);
}

// Holding something down in time. The hold comes on in `go`; it lets go in
// `come` down to what a second, slower memory has kept, and from there with
// that. So one stroke is forgotten soon, and a loud minute slowly.
class Hold {
 public:
  // `even`: how much of `go` it takes to even out the ripple of a low note.
  void set_times(float go, float come, float tick_rate, float even = 0.3f) {
    go_ = 1.0f - std::exp(-1.0f / (go * tick_rate));
    come_ = 1.0f - std::exp(-1.0f / (come * tick_rate));
    learn_ = 1.0f - std::exp(-1.0f / (4.0f * come * tick_rate));
    soft_ = 1.0f - std::exp(-1.0f / (even * go * tick_rate));
  }
  void reset() { held_ = kept_ = out_ = 0.0f; }
  float tick(float wanted) {
    if (wanted >= held_) {
      held_ += (wanted - held_) * go_;
    } else {
      const float floor = kit::min(held_, 0.45f * kept_);
      held_ += (kit::max(wanted, floor) - held_) * come_;
    }
    kept_ += (held_ - kept_) * learn_;
    out_ += (held_ - out_) * soft_;
    if (held_ + out_ + kept_ < 1.0e-4f) reset();
    return out_;
  }
  float now() const { return out_; }
  bool rested() const { return held_ + out_ + kept_ == 0.0f; }

 private:
  float go_ = 0.1f, come_ = 0.01f, learn_ = 0.001f, soft_ = 0.3f;
  float held_ = 0.0f, kept_ = 0.0f, out_ = 0.0f;
};

// The three amplifiers of the isolator, and the one transformer that feeds
// them. When its own part is loud an amplifier gives way: slowly, before
// anything has to bend.
//
// They are not alike, and they do not sit alike. The lows are the biggest
// and have the big reservoir, right at the rectifier: they give way least.
// The middle and the highs hang behind it on a dropping resistor, the highs
// with a reservoir of their own. So when a kick draws its current it stays as
// big as it is, and what is round it leans back for a moment and is there
// again before the next one. That is what binds a mix to its beat: the lows
// seem to grow, and nothing was turned up.
class Amplifiers {
 public:
  static constexpr int kParts = 3;

  void init(float rate, int steps) {
    const float ticks = rate / steps;
    share_ = 0.5f * 1.5708f / steps;  // the mean of both sides, as the peak of a sine
    hold_[0].set_times(0.024f, 0.2f, ticks);
    hold_[1].set_times(0.016f, 0.15f, ticks);
    hold_[2].set_times(0.009f, 0.1f, ticks);
    supply_.set_times(kSagSeconds, kFillSeconds, ticks, 1.0f);
    reset();
  }
  void reset() {
    for (Hold& hold : hold_) hold.reset();
    for (Two& sum : sum_) sum = Two{};
    supply_.reset();
  }

  // Each sample: what the three parts carry.
  void hear(const Isolator& isolator) {
    const Two high = isolator.highs();
    sum_[0] += kit::size_of(isolator.lows());
    sum_[1] += kit::size_of(isolator.middle());
    sum_[2] += kit::size_of(high);
  }

  // Each tick: by how much each part is held, in dB. `gain` is where its knob
  // stands, `drive_db` how hard the desk is run, `give` 0 to 1.3, `load` how
  // much of the mixer hangs on the transformer with it: little in a channel.
  void tick(const float gain[kParts], float drive_db, float give, float load) {
    for (int i = 0; i < kParts; ++i) {
      const float level = static_cast<float>(sum_[i][0] + sum_[i][1]) * share_ * gain[i];
      sum_[i] = Two{};
      const bool heard = level > 1.0e-3f && give > 0.0f;
      const float level_db = heard ? kit::gain_to_db(level) + drive_db : -100.0f;
      hold_[i].tick(kit::min(held_db(level_db, kFrom[i], kSlope[i] * give), kMost));
      if (i == 0) supply_.tick(kit::min(held_db(level_db, kDrawFrom, kDraw * give * load), kDrawMost));
    }
  }
  float held(int part) const { return hold_[part].now() + kBehind[part] * supply_.now(); }
  // How far the transformer is drawn down, in dB.
  float drawn() const { return supply_.now(); }
  bool rested() const { return hold_[0].rested() && hold_[1].rested() && hold_[2].rested() && supply_.rested(); }

 private:
  static constexpr float kFrom[kParts] = {-2.5f, -5.0f, -11.0f};  // the middle of the knee, dBFS
  static constexpr float kSlope[kParts] = {0.7f, 0.7f, 0.8f};
  static constexpr float kMost = 18.0f;
  // The transformer: from where the lows draw it down, by how much, and how
  // far each part feels it.
  static constexpr float kDrawFrom = -17.0f, kDraw = 0.42f, kDrawMost = 5.5f;
  static constexpr float kBehind[kParts] = {0.0f, 0.6f, 0.22f};
  static constexpr float kSagSeconds = 0.012f, kFillSeconds = 0.17f;

  Hold hold_[kParts], supply_;
  Two sum_[kParts] = {};
  float share_ = 0.0f;
};

// How the lows reach the place where the three are added: through a capacitor
// and the coil of their own filter, which ring together an octave over the
// lowest string. The amplifier holds that ring down with its low resistance.
// Where its supply is drawn down the resistance rises, it holds less, and the
// ring comes up: the harder the mixer is leaned on, the bigger the floor.
class Coil {
 public:
  void init(float rate, int steps) {
    steps_ = steps;
    const double g = std::tan(kit::kPi * kHz / rate), damp = 1.0 / kWidth;
    a1_ = 1.0 / (1.0 + g * (g + damp)), a2_ = g * a1_, a3_ = g * a2_;
    damp_ = damp;
    reset();
  }
  void reset() {
    memory_.reset();
    rise_ = step_ = 0.0;
  }
  // Each tick: how far the supply is down, in dB, and how much of it counts.
  void set(float drawn_db, float share, bool now) {
    const double aim = drawn_db > 0.0f ? damp_ * (std::exp2(kOpen * drawn_db * share * (1.0f / 6.0206f)) - 1.0f) : 0.0;
    step_ = now ? 0.0 : (aim - rise_) / steps_;
    if (now) rise_ = aim;
  }
  Two process(Two x) {
    memory_.tick(x, kit::two(a1_), kit::two(a2_), kit::two(a3_));
    rise_ += step_;
    return x + rise_ * memory_.band;
  }

 private:
  static constexpr float kHz = 72.0f, kWidth = 0.6f;
  static constexpr float kOpen = 1.0f;  // dB of ring for each dB the supply is down

  Memory memory_;
  double a1_ = 0.0, a2_ = 0.0, a3_ = 0.0, damp_ = 1.0, rise_ = 0.0, step_ = 0.0;
  int steps_ = 16;
};

// The limiter of the booth, at the sum. It does not catch a peak: it listens
// to the loudness of half a second, hears the deep lows less, and turns the
// whole down by a few dB when it has been too much for a while.
class Booth {
 public:
  void init(float rate, int steps) {
    const float ticks = rate / steps;
    share_ = 1.0f / steps;
    lows_ = 1.0 - std::exp(-kit::kTwoPi * 120.0f / rate);
    listen_ = 1.0f - std::exp(-1.0f / (0.2f * ticks));
    hold_.set_times(0.25f, 0.9f, ticks);
    reset();
  }
  void reset() {
    low_ = sum_ = Two{};
    power_ = 0.0f;
    hold_.reset();
  }
  void hear(float left, float right) {
    const Two x = {left, right};
    low_ += lows_ * (x - low_);
    low_ = kit::size_of(low_) < 1.0e-15 ? kit::two(0.0) : low_;
    const Two heard = x - 0.75 * low_;
    sum_ += heard * heard;
  }
  void tick(float drive_db, float give) {
    power_ += (static_cast<float>(sum_[0] + sum_[1]) * share_ - power_) * listen_;
    if (power_ < 1.0e-12f) power_ = 0.0f;
    sum_ = Two{};
    // The sum of both sides' squares: a sine on both reads as its peak.
    const float wanted = power_ > 1.0e-6f && give > 0.0f
                             ? held_db(0.5f * kit::gain_to_db(power_) + drive_db, kFrom, kSlope * give)
                             : 0.0f;
    hold_.tick(wanted < kMost ? wanted : kMost);
  }
  float held() const { return hold_.now(); }
  bool rested() const { return hold_.rested() && power_ == 0.0f; }

 private:
  static constexpr float kFrom = -11.0f, kSlope = 1.0f, kMost = 8.0f;

  Hold hold_;
  Two low_ = {}, sum_ = {};
  double lows_ = 0.0;
  float share_ = 0.0f, listen_ = 0.0f, power_ = 0.0f;
};

// What a stage has to work for: the lows and the middle. Parted from the
// highs by a gentle slope, so what is added to a sound is added under 2 kHz
// and two bright notes make no third one. `take` hands out the part,
// `give` puts what became of it back on the whole.
class Load {
 public:
  void init(float rate, float hz) {
    pole_ = 1.0 - std::exp(-kit::kTwoPi * hz / rate);
    reset();
  }
  void reset() { held_ = Two{}; }
  Two take(Two x) {
    held_ += pole_ * (x - held_);
    held_ = kit::size_of(held_) < 1.0e-15 ? kit::two(0.0) : held_;
    return held_;
  }

 private:
  double pole_ = 0.1;
  Two held_ = {};
};

// The way to twice the rate and back, which steps aside while there is no
// circuit: then the sound only waits, for as long as the way takes. When a
// circuit comes the way is first walked with what just passed, so nothing is
// heard of the change.
class Way {
 public:
  void init() {
    twice_.init();
    reset();
  }
  void reset() {
    twice_.reset();
    for (auto& side : past_)
      for (float& value : side) value = 0.0f;
    at_ = 0;
    aside_ = false;
  }
  template <typename Circuit>
  void process(float* left, float* right, bool none, Circuit&& circuit) {
    if (!none && aside_) {
      twice_.reset();
      for (int i = 0; i < kPast; ++i) {
        float l = past_[0][(at_ + i) & (kPast - 1)], r = past_[1][(at_ + i) & (kPast - 1)];
        twice_.process(&l, &r, [](float*, float*) {});
      }
    }
    // What a circuit left on the way still comes out after it is gone.
    if (none && !aside_) {
      if (fading_ == 0) fading_ = kPast + 1;
      if (--fading_ == 0) aside_ = true;
    } else if (!none) {
      fading_ = 0;
      aside_ = false;
    }
    const int late = (at_ + kPast - kit::Twice::kLatency) & (kPast - 1);
    past_[0][at_] = *left;
    past_[1][at_] = *right;
    at_ = (at_ + 1) & (kPast - 1);
    if (aside_) {
      *left = past_[0][late];
      *right = past_[1][late];
      return;
    }
    twice_.process(left, right, circuit);
  }

 private:
  static constexpr int kPast = 128;
  kit::Twice twice_;
  float past_[2][kPast] = {};
  int at_ = 0, fading_ = 0;
  bool aside_ = false;
};

// Two transistors with little feedback, so the slope gives from the first
// volt on: the third harmonic grows by 2 dB for each dB and what is over it
// stays far under it. `odd_one` is how far the two are from alike, as the
// second harmonic they leave at full scale: next to none where a voice goes,
// a little in the big pair of the lows, which puts an octave on a bass.
inline kit::StageSpec transistors(float rail, float odd_one) {
  kit::StageSpec spec;
  spec.second = odd_one;
  spec.up = spec.down = rail;
  spec.knee = 1.0f;
  spec.couple_hz = 1.5f;
  return spec;
}

// The big pair of the lows. Their level is high all the time, so theirs has
// some feedback: a third harmonic by the book, and next to no fifth.
inline kit::StageSpec lows_pair_of(const kit::SideTolerance& own) {
  kit::StageSpec spec = transistors(2.4f, 0.018f);
  spec.knee = 0.6f;
  spec.third = 0.0065f;
  spec = own.bend(spec);
  spec.second = 0.018f + 0.02f * own.bias;
  return spec;
}

// A strip's own pair. Hardly any of its bias error is left.
inline kit::StageSpec transistors_of(const kit::SideTolerance& own, float rail, float odd_one) {
  kit::StageSpec spec = own.bend(transistors(rail, 0.0f));
  spec.second = odd_one + 0.02f * own.bias;
  return spec;
}

// Where the output stops for good, highs and all: +15 dBFS, reached from
// +9 on along a knee without a corner. Under that it is a wire and is left out.
inline void output_rail(float* x, const kit::Heat& heat) {
  constexpr float kFrom = 2.8f, kWidth = 5.6f;
  const float size = std::fabs(*x) * heat.in;
  if (size <= kFrom) return;
  const float in = size - kFrom, u = kit::min(in * (1.0f / kWidth), 1.0f);
  const float lost = kWidth * u * u * u * (1.0f - 0.5f * u) + kit::max(in - kWidth, 0.0f);
  const float y = (size - lost) * heat.out;
  *x = *x < 0.0f ? -y : y;
}

}  // namespace club_mixer_dsp
}  // namespace livemix
