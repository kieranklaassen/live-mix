#pragma once

// What a whole desk does to the balance of a sound and to its picture, slowly
// and without bending any of it. Not part of kit.h.
//
// A desk has no equaliser curve of its own when nothing is turned, and yet a
// mix leaves it heavier, or nearer, or wider. That comes from many broad
// slopes, of transformers, capacitors and supplies, that shift a little with
// what plays. So this is four regions that lie over each other, parted by
// slopes of 6 dB an octave, with a gain each for what both sides have in
// common and for what tells them apart. A desk works those gains out in its
// own way every kEvery samples, from what Loudness tells it.
//
//   kit::Regions regions_;
//   // init:         regions_.init(sample_rate(), 130.0f, 550.0f, 4200.0f);
//   // each sample:  if (regions_.process(&left, &right, heat.share)) {
//   //                 loudness = regions_.whole();      the highest of a moment ago
//   //                 regions_.aim(middle_db, side_db);
//   //               }
//
// With every gain at 0 dB, and at a share of 0, the sound passes bit for bit, and a sound that is
// the same on both sides stays so. It delays nothing. The gains go in straight
// lines from one look to the next. Cost for both sides: 14 ns a sample.

#include <initializer_list>

#include "math.h"

namespace livemix {
namespace kit {

// The highest of the last 20 ms. A steady tone holds it still, so a gain made
// from it does not shake with the wave and bends nothing.
class Highest {
 public:
  void init(float looks_a_second) {
    per_ = clamp_int(static_cast<int>(0.0025f * looks_a_second + 0.5f), 1, 64);
    reset();
  }
  void reset() {
    for (float& value : kept_) value = 0.0f;
    at_ = in_ = 0;
  }
  // Once a look, with the highest since the last.
  float take(float now) {
    if (in_ == per_) {
      in_ = 0;
      if (++at_ == kParts) at_ = 0;
      kept_[at_] = 0.0f;
    }
    ++in_;
    if (now > kept_[at_]) kept_[at_] = now;
    float most = 0.0f;
    for (float value : kept_) most = max(most, value);
    return most;
  }

 private:
  static constexpr int kParts = 9;  // of 2.5 ms: 20 are always seen
  float kept_[kParts] = {};
  int per_ = 4, at_ = 0, in_ = 0;
};

// A reading that goes up in one time and comes down in another, once a look.
struct Hand {
  float value = 0.0f, up = 1.0f, down = 1.0f;
  void set_times(float up_seconds, float down_seconds, float looks_a_second) {
    up = 1.0f - std::exp(-1.0f / (max(up_seconds, 1.0e-4f) * looks_a_second));
    down = 1.0f - std::exp(-1.0f / (max(down_seconds, 1.0e-4f) * looks_a_second));
  }
  // In the end it is there, so that a desk that has long been silent stands where
  // one that has just been made does.
  float take(float goal) {
    const float left = goal - value;
    return value = std::fabs(left) < 0.01f ? goal : value + left * (left > 0.0f ? up : down);
  }
};

class Regions {
 public:
  static constexpr int kEvery = 32;  // samples between two looks
  static constexpr int kCount = 4;   // lows, low middle, middle, highs

  void init(float rate, float lows_hz, float middle_hz, float highs_hz) {
    rate_ = rate > 1000.0f ? rate : 48000.0f;
    const float corner[3] = {lows_hz, middle_hz, highs_hz};
    for (int i = 0; i < 3; ++i) {
      const double g = std::tan(3.14159265358979 * static_cast<double>(min(corner[i], 0.45f * rate_)) / rate_);
      pole_[i] = static_cast<float>(g / (1.0 + g));
    }
    reset();
  }
  float looks_a_second() const { return rate_ / kEvery; }

  // Nothing is held any more; the gains stand where they were aimed at.
  void reset() {
    for (Way* way : {&common_, &apart_}) {
      way->now = way->goal;
      way->low = way->step = way->most = way->seen = Four{};
    }
    peak_ = 0.0f;
    clock_ = 0;
    still_ = true;
  }
  // Nothing has come in since the reset. Until something does the looks wait,
  // so that they fall on the same samples of a sound wherever it begins.
  bool still() const { return still_; }

  // Both sides, in place; `share` is how much of it there is, 0 a wire. True
  // when it is time to look: aim() then says where the gains are in kEvery
  // samples.
  bool process(float* left, float* right, float share) {
    const float l = *left, r = *right;
    if (still_) {
      if (l == 0.0f && r == 0.0f) return false;
      still_ = false;
    }
    const float middle = common_.take(0.5f * (l + r), pole_), side = apart_.take(0.5f * (l - r), pole_);
    peak_ = max(peak_, max(std::fabs(l), std::fabs(r)));
    *left = l + share * (middle + side);
    *right = r + share * (middle - side);
    if (++clock_ < kEvery) return false;
    clock_ = 0;
    common_.rest();
    apart_.rest();
    whole_ = peak_;
    peak_ = 0.0f;
    return true;
  }

  // The highest since the look before, of the louder side; and of one region,
  // of what both sides have in common and of what tells them apart.
  float whole() const { return whole_; }
  float common(int region) const { return common_.seen[region]; }
  float apart(int region) const { return apart_.seen[region]; }

  // Where the gains are at the next look, in dB, for the common part and for
  // what tells the sides apart.
  void aim(const float* common_db, const float* apart_db) {
    common_.aim(common_db);
    apart_.aim(apart_db);
  }

  // What stands there now, of one region of the common part, in dB: for a reading.
  float common_db(int region, float share) const { return gain_to_db(1.0f + share * common_.now[region]); }

 private:
  typedef float Four __attribute__((vector_size(16)));

  // One of the two ways, with its four regions side by side.
  struct Way {
    Four low = {}, now = {}, goal = {}, step = {}, most = {}, seen = {};

    // What the regions add to x.
    float take(float x, const Four& pole) {
      const Four way = (x - low) * pole, under = low + way;
      low = under + way;
      const Four part = Four{under[0], under[1], under[2], x} - Four{0.0f, under[0], under[1], under[2]};
      const Four size = part < 0.0f ? -part : part;
      most = size > most ? size : most;
      now += step;
      const Four added = now * part;
      return (added[0] + added[1]) + (added[2] + added[3]);
    }
    void rest() {
      now = goal;
      step = Four{};
      seen = most;
      most = Four{};
      low = (low < 0.0f ? -low : low) < 1.0e-15f ? Four{} : low;
    }
    // A gain is 10 to the db / 20: here the first terms of e to a sixteenth of
    // it, and that four times by itself. It is right to a thousandth of a dB.
    void aim(const float* db) {
      const Four x = Four{db[0], db[1], db[2], db[3]} * (0.115129255f / 16.0f);
      Four gain = 1.0f + x * (1.0f + x * (0.5f + x * (1.0f / 6.0f + x * (1.0f / 24.0f + x * (1.0f / 120.0f)))));
      for (int i = 0; i < 4; ++i) gain *= gain;
      goal = gain - 1.0f;
      step = (goal - now) * (1.0f / kEvery);
    }
  };

  float rate_ = 48000.0f, whole_ = 0.0f, peak_ = 0.0f;
  Four pole_ = {};
  Way common_, apart_;
  int clock_ = 0;
  bool still_ = true;
};

constexpr float kSilent = -60.0f;

// The level of a peak in dB over home, a sine at -18 dBFS: kSilent to 24.
inline float over_home(float peak) { return clamp(6.0205999f * std::log2(max(peak, 1.0e-9f) * (1.0f / 0.12589254f)), kSilent, 24.0f); }

// What a hand takes from a level that is to be brought up when it is quiet: under
// `floor` it is a tail or a hiss and is brought up the less, and 12 dB further
// down it is nothing, and the hand goes back to `middle`, where it began.
inline float worth(float level, float floor, float middle) {
  return level >= floor ? level : min(middle, floor + (floor - level) * (middle - floor) * (1.0f / 12.0f));
}

// The regions with the way one desk works them. `Law` is that way:
//
//   struct Law {
//     struct Table { float ...; };                     floats alone
//     static constexpr Table kPlaces[3] = {...};       channel, group, sum
//     void init(float looks_a_second);
//     void reset();
//     void look(const Regions&, const Table&, float level, float drive, float* common_db, float* apart_db);
//   };
//
// `level` is the highest of the last 20 ms in dB over home (0 is a sine at
// -18 dBFS), kSilent to 24; `drive` is what a region's own size is still to be
// multiplied by for over_home(). A turn of the place fades from one table to the
// next. While the desk sleeps nothing is kept: it wakes as it was made.
template <typename Law>
class Character {
 public:
  void init(float rate, float lows_hz, float middle_hz, float highs_hz) {
    regions_.init(rate, lows_hz, middle_hz, highs_hz);
    highest_.init(regions_.looks_a_second());
    law_.init(regions_.looks_a_second());
    fade_ = 1.0f - std::exp(-1.0f / (0.008f * regions_.looks_a_second()));
    place_ = 0;
    there_ = 1.0f;
    reset();
  }
  void reset() {
    regions_.reset();  // or the law would hear what was
    highest_.reset();
    law_.reset();
    table_ = Law::kPlaces[place_];
    settled_ = true;
    look(kSilent, 0.0f);
    regions_.reset();
  }
  void set_place(int place) {
    place_ = clamp_int(place, 0, 2);
    settled_ = false;
    if (regions_.still()) reset();
  }

  // Each sample, both sides in place. `drive` is what the sound is still to be
  // multiplied by to be as loud as it is inside the desk.
  void process(float* left, float* right, float share, float drive) {
    share_ = share * there_;
    if (regions_.process(left, right, share_)) look(over_home(highest_.take(regions_.whole() * drive)), drive);
  }
  // For a harness that measures the circuit by itself: the balance stays as it
  // came. Before the first sound.
  void hold_still() { there_ = 0.0f; }
  // What a region of the common part is turned by now, in dB: for a meter.
  float turned(int region) const { return regions_.common_db(clamp_int(region, 0, Regions::kCount - 1), share_); }
  const Law& law() const { return law_; }
  const Regions& regions() const { return regions_; }

 private:
  using Table = typename Law::Table;
  static constexpr int kFields = sizeof(Table) / sizeof(float);

  __attribute__((noinline)) void look(float level, float drive) {
    if (!settled_) fade();
    float common[Regions::kCount] = {}, apart[Regions::kCount] = {};
    law_.look(regions_, table_, level, drive, common, apart);
    regions_.aim(common, apart);
  }
  void fade() {
    float now[kFields], to[kFields];
    __builtin_memcpy(now, &table_, sizeof(Table));
    __builtin_memcpy(to, &Law::kPlaces[place_], sizeof(Table));
    settled_ = true;
    for (int i = 0; i < kFields; ++i) {
      const bool there = std::fabs(to[i] - now[i]) < 1.0e-4f;
      now[i] = there ? to[i] : now[i] + (to[i] - now[i]) * fade_;
      settled_ = settled_ && there;
    }
    __builtin_memcpy(&table_, now, sizeof(Table));
  }

  Regions regions_;
  Highest highest_;
  Law law_;
  Table table_ = Law::kPlaces[0];
  int place_ = 0;
  float fade_ = 1.0f, there_ = 1.0f, share_ = 0.0f;
  bool settled_ = true;
};

}  // namespace kit
}  // namespace livemix
