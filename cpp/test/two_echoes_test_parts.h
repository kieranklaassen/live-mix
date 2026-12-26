#pragma once

// What the harness of Two Echoes measures with (two_echoes_test.cpp).

#include "../devices/two-echoes/two_echoes.h"
#include "support/test_kit.h"

using namespace testkit;
using livemix::TwoEchoes;
namespace p = livemix::two_echoes;

static TwoEchoes device;
static const float kRate = 48000.0f;
enum Side { kOld = 0, kNew = 1 };

static size_t at_ms(double ms, double rate = kRate) { return static_cast<size_t>(ms * 0.001 * rate + 0.5); }

static size_t peak_index(const std::vector<float>& x, size_t from, size_t to) {
  size_t best = from;
  for (size_t i = from; i < to && i < x.size(); ++i) {
    if (std::fabs(x[i]) > std::fabs(x[best])) best = i;
  }
  return best;
}

// One machine alone in the middle, wet only, nothing worn or moving.
static void still(Side side, float ms, float rate = kRate) {
  device.init(rate);
  device.set_param(p::kMix, 1.0f);
  device.set_param(p::kBalance, side == kOld ? 0.0f : 1.0f);
  device.set_param(p::kSides, 2.0f);
  device.set_param(p::kChorus, 0.0f);
  device.set_param(p::kSpring, 0.0f);
  device.set_param(p::kOldAge, 0.0f);
  device.set_param(p::kNewAge, 0.0f);
  device.set_param(p::kNewThrow, 0.0f);
  device.set_param(p::kNewHeads, 0.0f);
  device.set_param(p::kOldTime, ms);
  device.set_param(p::kNewTime, ms);
  device.set_param(p::kOldRepeats, 0.0f);
  device.set_param(p::kNewRepeats, 0.0f);
}

// A short soft knock, and one at each sample rate that sounds the same.
static std::vector<float> knock(float seconds, float gain = 0.5f, float rate = kRate) {
  std::vector<float> x = silence(seconds, rate);
  const int n = static_cast<int>(0.002f * rate);
  for (int i = 0; i < n; ++i) x[i] = gain * static_cast<float>(std::sin(kPi * (i + 0.5) / n));
  return x;
}

// Level of a harmonic under its tone, in dB.
static double harmonic(const std::vector<float>& x, double hz, int order, size_t from) {
  return db(tone_level(x, hz * order, kRate, from)) - db(tone_level(x, hz, kRate, from));
}

// The pitch of a sine near `hz` over each 20 ms, in cents from it, by the
// times it passes nought. `swing` spans the middle 95 of a hundred: in a hole
// of a worn tape there is next to no tone, and what is left has no pitch.
struct Pitch {
  std::vector<double> cents;
  double low = 1e9, high = -1e9;
  double swing() const {
    std::vector<double> sorted = cents;
    std::sort(sorted.begin(), sorted.end());
    return sorted[sorted.size() * 975 / 1000] - sorted[sorted.size() * 25 / 1000];
  }
};
static Pitch pitch(const std::vector<float>& x, double hz, size_t from, size_t to) {
  Pitch out;
  double last = -1.0, start = -1.0;
  int count = 0;
  const int turns = static_cast<int>(hz * 0.02);
  for (size_t i = from + 1; i < to && i < x.size(); ++i) {
    if (!(x[i - 1] < 0.0f && x[i] >= 0.0f)) continue;
    last = static_cast<double>(i) - x[i] / (x[i] - x[i - 1]);
    if (start < 0.0) start = last;
    else if (++count == turns) {
      const double cents = 1200.0 * std::log2(turns * kRate / (last - start) / hz);
      out.cents.push_back(cents);
      out.low = std::min(out.low, cents);
      out.high = std::max(out.high, cents);
      start = last;
      count = 0;
    }
  }
  return out;
}

static double response(Side side, float age, float hz, float ms = 480.0f) {
  still(side, ms);
  device.set_param(side == kOld ? p::kOldAge : p::kNewAge, age);
  const size_t from = at_ms(ms + 100);
  Stereo out = run(device, sine(hz, 0.001f * ms + 0.5f, kRate, 0.05f));
  return db(rms(out.left, from) / (0.05 * std::sqrt(0.5)));
}
