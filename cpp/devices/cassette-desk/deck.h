#pragma once

// The mechanics of a cassette deck: how evenly it pulls the tape, how well
// the tape lies on the head, and the sound carried from one head to the other.

#include <cstdint>

#include "../../kit/amount.h"
#include "../../kit/colour.h"
#include "../../kit/math.h"
#include "../../kit/oversample.h"

namespace livemix {
namespace cassette_desk_dsp {

// Samples between two readings of the mechanics, at the device's own rate.
constexpr int kTick = 32;

// A number from 0 to 1 that belongs to a place in time: the same whenever it
// is asked for, so nothing has to be kept while the desk sleeps.
inline float drawn(uint64_t seed, int64_t at) {
  uint64_t state = seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(at);
  return static_cast<float>(kit::splitmix64(&state) >> 40) * (1.0f / 16777216.0f);
}

// Where the tape is at one moment, for each side.
struct Reading {
  kit::Two late = {};  // how much later than an even deck it passes the head, in seconds
  kit::Two away = {};  // how far a flaw holds it off the head: 0 none, 1 a clear dip
  float pace = 0.0f;   // how much faster than it should it runs, as a share
};

// What the deck is like. All of it may glide.
struct DeckState {
  float uneven = 0.0f;  // 0 to about 2: 1 is 1 % at the slow speed, at the worst
  float fast = 1.0f;    // 0 the slow speed, 1 twice that
  float skew = 0.0f;    // how far the tape leans between its guides, in seconds
  float flaws = 0.0f;   // chance of a flaw in each fifth of a second
  float depth = 0.0f;   // and how far off the head one holds the tape
};

// What makes a deck uneven, each with the rate at which it turns:
//   the reels and the belt   under 1 Hz, wandering
//   the pinch roller         1.3 Hz, never quite round
//   the capstan              7.2 Hz, a pin of 2 mm
//   the tape itself          sticks and slips, up to some hundred hertz
// At twice the speed all turn twice as fast and matter about half as much.
// The place of the tape is the sum of all that over time, so it is written
// down as that: a swing of v in speed at f hertz is v / (2 pi f) seconds.
//
// All of it is a function of the count of samples alone. Four tracks share one
// cassette, so decks with one seed that started together wander together.
class Motor {
 public:
  void init(float rate) { tick_seconds_ = static_cast<double>(kTick) / rate; }
  // `machine` for what all its tracks share, `track` for the flaws of this one.
  void seed(uint32_t machine, uint32_t track) {
    machine_ = machine;
    track_ = track;
    for (int i = 0; i < kWheels; ++i) start_[i] = drawn(machine, 1000 + i);
  }

  Reading at(int64_t tick, const DeckState& deck) const {
    Reading out;
    const double now = static_cast<double>(tick) * tick_seconds_;
    if (deck.uneven > 0.0f) {
      float late = 0.0f, pace = 0.0f;
      if (deck.fast < 1.0f) turn(tick, now, 1.0f, (1.0f - deck.fast) * deck.uneven, &late, &pace);
      if (deck.fast > 0.0f) turn(tick, now, 2.0f, 0.55f * deck.fast * deck.uneven, &late, &pace);
      out.late = kit::two(late);
      out.pace = pace;
    }
    if (deck.skew > 0.0f) {
      const float lean = 0.6f * wheel(now, 0.19, 0.37f) + 0.4f * wheel(now, 0.47, 0.71f);
      out.late += kit::Two{-0.5 * deck.skew * lean, 0.5 * deck.skew * lean};
    }
    if (deck.flaws > 0.0f) {
      const int64_t slot = static_cast<int64_t>(now / kSlot);
      for (int64_t s = slot - 1; s <= slot + 1; ++s) flaw(s, now, deck, &out.away);
    }
    return out;
  }

 private:
  static constexpr int kWheels = 6;
  static constexpr double kSlot = 0.2;

  static float wheel(double now, double hz, float start) {
    const double turns = now * hz + start;
    return kit::SineTable::lookup(static_cast<float>(turns - std::floor(turns)));
  }

  void turn(int64_t tick, double now, float speed, float share, float* late, float* pace) const {
    static constexpr float kHz[kWheels] = {0.29f, 0.53f, 0.86f, 1.31f, 7.2f, 14.4f};
    // The swing of each in speed; a little over a hundredth when they meet.
    static constexpr float kSwing[kWheels] = {0.0008f, 0.0024f, 0.0024f, 0.0045f, 0.0016f, 0.0004f};
    // The capstan's part comes and goes with how the tape is held.
    const float hold = 0.65f + 0.35f * wheel(now, 0.41, start_[2]);
    for (int i = 0; i < kWheels; ++i) {
      const double hz = kHz[i] * speed;
      const float swing = share * kSwing[i] * (i > 3 ? hold : 1.0f);
      *late += swing / (kit::kTwoPi * static_cast<float>(hz)) * wheel(now, hz, start_[i]);
      *pace -= swing * wheel(now, hz, start_[i] + 0.25f);
    }
    *late += share * kScrape * (drawn(machine_, tick) - drawn(machine_, tick - 1));
  }

  void flaw(int64_t slot, double now, const DeckState& deck, kit::Two* away) const {
    if (slot < 0 || drawn(track_, 4 * slot) >= deck.flaws) return;
    const double centre = (static_cast<double>(slot) + drawn(track_, 4 * slot + 1)) * kSlot;
    const float how = drawn(track_, 4 * slot + 2), side = drawn(track_, 4 * slot + 3);
    const double x = (now - centre) / (0.014 + 0.045 * how);
    if (x <= -1.0 || x >= 1.0) return;
    const double hill = (1.0 - x * x) * (1.0 - x * x) * deck.depth * (0.3 + 0.7 * how * how);
    // A crease runs across both tracks, deeper on one of them.
    *away += hill * kit::Two{1.0 - 0.7 * side, 0.3 + 0.7 * side};
  }

  // Seconds the tape jumps between two readings.
  static constexpr float kScrape = 1.6e-6f;

  double tick_seconds_ = kTick / 48000.0;
  uint32_t machine_ = 1, track_ = 1;
  float start_[kWheels] = {};
};

// From the record head to the playback head: a chain at twice the rate in
// front, the tape, and the way back to the rate. Like kit::Twice it carries
// back only what was changed, so with the chain at none and an even deck the
// output is the input kLatency samples late, bit for bit.
class Transport {
 public:
  // How far apart the heads stand, in samples of the device: what the tape
  // may run ahead by.
  static constexpr int kHeads = 160;
  static constexpr int kLatency = kit::Halfband2x::kLatency + kHeads;

  void init() {
    for (kit::Halfband2x& half : half_) half.init();
    reset();
  }
  void reset() {
    for (kit::Halfband2x& half : half_) half.reset();
    for (kit::Two& v : clean_) v = kit::Two{};
    for (kit::Two& v : tape_) v = kit::Two{};
    for (auto& side : dry_)
      for (float& v : side) v = 0.0f;
    write_ = dry_at_ = 0;
  }

  // `late` is by how many samples of twice the rate the tape is late at this
  // sample, `step` how much that grows in half a sample. chain(float*, float*)
  // is called twice.
  template <typename Chain>
  void process(float* left, float* right, kit::Two late, kit::Two step, Chain&& chain) {
    float was[2][2], now[2][2];  // [moment][side]
    float dry[2];
    float* const io[2] = {left, right};
    for (int s = 0; s < 2; ++s) {
      dry[s] = dry_[s][dry_at_];
      dry_[s][dry_at_] = *io[s];
      half_[s].up(*io[s], &was[0][s], &was[1][s]);
    }
    if (++dry_at_ == kLatency) dry_at_ = 0;
    for (int m = 0; m < 2; ++m) {
      float l = was[m][0], r = was[m][1];
      clean_[write_] = kit::Two{l, r};
      chain(&l, &r);
      tape_[write_] = kit::Two{l, r};
      const kit::Two play = read(2.0 * kHeads + late), as_it_was = clean_[(write_ - 2 * kHeads) & kMask];
      now[m][0] = static_cast<float>(play[0] - as_it_was[0]);
      now[m][1] = static_cast<float>(play[1] - as_it_was[1]);
      late += step;
      write_ = (write_ + 1) & kMask;
    }
    for (int s = 0; s < 2; ++s) *io[s] = dry[s] + half_[s].down(now[0][s], now[1][s]);
  }

 private:
  static constexpr int kSize = 1024;
  static constexpr int kMask = kSize - 1;

  // Four points of each side, at that side's own distance.
  kit::Two read(kit::Two distance) const {
    const int l = static_cast<int>(distance[0]), r = static_cast<int>(distance[1]);
    const kit::Two t = distance - kit::Two{static_cast<double>(l), static_cast<double>(r)};
    const auto point = [&](int more) {
      return kit::Two{tape_[(write_ - l - more) & kMask][0], tape_[(write_ - r - more) & kMask][1]};
    };
    const kit::Two before = point(-1), a = point(0), b = point(1), after = point(2);
    const kit::Two c1 = 0.5 * (b - before);
    const kit::Two c2 = before - 2.5 * a + 2.0 * b - 0.5 * after;
    const kit::Two c3 = 0.5 * (after - before) + 1.5 * (a - b);
    return ((c3 * t + c2) * t + c1) * t + a;
  }

  kit::Halfband2x half_[2];
  kit::Two clean_[kSize] = {}, tape_[kSize] = {};
  float dry_[2][kLatency] = {};
  int write_ = 0, dry_at_ = 0;
};

}  // namespace cassette_desk_dsp
}  // namespace livemix
