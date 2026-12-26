#pragma once

// What the harness of Struck Filters plays with and measures by: one drum
// set, strokes on it, and the pitch, the corners and the rest of what it gives.

#include <limits>

#include "../devices/struck-filters/struck_filters.h"
#include "support/test_kit.h"

using namespace testkit;
using livemix::StruckFilters;
namespace p = livemix::struck_filters;
static StruckFilters device;
static const float kRate = 48000.0f;
static char label[240];

#define HOLDS(condition, ...)                                                   \
  do { std::snprintf(label, sizeof label, __VA_ARGS__); EXPECT(condition, label); } while (0)

using Sets = std::vector<std::pair<int, float>>;
using Mono = std::vector<float>;

static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate + 0.5); }
static float note_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
static void apply(const Sets& sets) {
  for (const auto& s : sets) device.set_param(s.first, s.second);
}
static void fresh(const Sets& sets, float rate = kRate) {
  device.init(rate);
  apply(sets);
}
static Sets with(Sets a, const Sets& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}
static Mono mono(const Stereo& s) {
  Mono m(s.size());
  for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.left[i] + s.right[i]);
  return m;
}
static void strike(const Sets& sets, float hz, float gain, float rate = kRate) {
  fresh(sets, rate);
  device.note_on(1, hz, gain);
}
static Mono heard(float seconds, float rate = kRate) { return mono(render(device, seconds, rate)); }
static void add(Mono* x, const Mono& more) { x->insert(x->end(), more.begin(), more.end()); }
// One key held for as long as it is listened to.
static Mono stroke(const Sets& sets, float midi, float gain, float seconds, float rate = kRate) {
  strike(sets, note_hz(midi), gain, rate);
  return heard(seconds, rate);
}
// One bare filter, tuned to its key, with nothing loose: a plain ring.
static const Sets kBare = {{p::kTune, 0.0f}, {p::kNoise, 0.0f}, {p::kBend, 0.0f}, {p::kSecondLevel, 0.0f},
                           {p::kShake, 0.0f}, {p::kGrit, 0.0f}, {p::kDrift, 0.0f}, {p::kSpread, 0.0f}};
static double cents_off(const Mono& x, double hz, double from, double to, double rate = kRate) {
  return 1200.0 * std::log2(dominant_frequency(x, rate, hz * 0.97, hz * 1.03, at(from, rate), at(to, rate)) / hz);
}
// The pitch at a moment, from the zero crossings about it.
static double pitch_at(const Mono& x, double seconds, int turns, double* when = nullptr, double rate = kRate) {
  std::vector<double> up;
  for (size_t i = at(seconds, rate); i + 1 < x.size() && static_cast<int>(up.size()) <= turns; ++i) {
    if (x[i] <= 0.0f && x[i + 1] > 0.0f) up.push_back(i + x[i] / (static_cast<double>(x[i]) - x[i + 1]));
  }
  if (when && !up.empty()) *when = 0.5 * (up.front() + up.back()) / rate;
  return static_cast<int>(up.size()) > turns ? turns * rate / (up.back() - up.front()) : 0.0;
}
// Largest second difference: what a click has and a low ring has not.
static double corner(const Mono& x, size_t from = 0, size_t to = SIZE_MAX) {
  double worst = 0.0;
  for (size_t i = from + 2; i < std::min(to, x.size()); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  }
  return worst;
}
// What is left over `hz` after six poles have taken what is under it.
static double over(Mono x, double hz, double from, double to) {
  const double a = std::exp(-2.0 * kPi * hz / kRate);
  for (int pass = 0; pass < 6; ++pass) {
    double low = x[0];
    for (float& v : x) {
      low = v + (low - v) * a;
      v = static_cast<float>(v - low);
    }
  }
  return rms(x, at(from), at(to));
}
static double worst_gap(const Mono& a, const Mono& b, size_t from = 0) {
  double worst = 0.0;
  for (size_t i = from; i < std::min(a.size(), b.size()); ++i) worst = std::max(worst, std::fabs(double(a[i]) - b[i]));
  return worst;
}
