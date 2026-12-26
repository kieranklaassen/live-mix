#pragma once

// What the harness of Fingertip measures a sound with: its pitch to a cent, the
// share of light in it, its corners, and the print that tells two sounds apart.

#include <algorithm>
#include <complex>
#include <numeric>

#include "fourier.h"
#include "support/test_kit.h"

using namespace testkit;
constexpr float kRate = 48000.0f;
inline size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate); }
inline std::vector<float> mono(const Stereo& s) {
  std::vector<float> out(s.left.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = 0.5f * (s.left[i] + s.right[i]);
  return out;
}
inline double mean_of(const std::vector<double>& x) { return std::accumulate(x.begin(), x.end(), 0.0) / static_cast<double>(x.size()); }
// How far each is from the middle of them, over that middle.
inline double spread_of(const std::vector<double>& x) {
  double sum = 0.0;
  for (double v : x) sum += std::fabs(v / mean_of(x) - 1.0);
  return sum / static_cast<double>(x.size());
}
// The strongest line near `hz`, by a parabola over the levels round it.
inline double pitch_near(const std::vector<float>& x, double hz, size_t from, size_t n) {
  const double step = 0.3 * kRate / static_cast<double>(n);
  double best = hz, most = -1.0;
  for (int k = -8; k <= 8; ++k) {
    const double level = tone_level(x, hz + k * step, kRate, from, from + n);
    if (level > most) most = level, best = hz + k * step;
  }
  const double a = std::log(tone_level(x, best - step, kRate, from, from + n)), b = std::log(most),
               c = std::log(tone_level(x, best + step, kRate, from, from + n)), bend = a - 2.0 * b + c;
  return bend < 0.0 ? best + 0.5 * step * (a - c) / bend : best;
}
// The power of `x` in one Hann window, bin by bin.
inline std::vector<double> spectrum(const std::vector<float>& x, size_t from, size_t n) {
  std::vector<std::complex<double>> v(n);
  for (size_t i = 0; i < n; ++i) v[i] = (from + i < x.size() ? x[from + i] : 0.0f) * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
  fourier_transform(v);
  std::vector<double> power(n / 2);
  for (size_t i = 0; i < n / 2; ++i) power[i] = std::norm(v[i]);
  return power;
}
// Share of the power over `hz`, dB.
inline double above(const std::vector<float>& x, double hz, size_t from) {
  const std::vector<double> power = spectrum(x, from, 16384);
  double high = 0.0, all = 1.0e-20;
  for (size_t k = 2; k < power.size(); ++k) all += power[k], high += static_cast<double>(k) * kRate / 16384.0 > hz ? power[k] : 0.0;
  return 10.0 * std::log10(high / all + 1.0e-12);
}
// The largest corner of `x` in a window: what a click has and a tone has not.
inline double corner(const std::vector<float>& x, size_t from, size_t to) {
  double worst = 0.0;
  for (size_t i = from + 3; i < std::min(to, x.size()); ++i) worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
  return worst;
}

// --- what one sound is like beside another ------------------------------------------------
// The same print the presets are told apart by: where the power lies in
// sixteen bands over four stretches, how the level moves and how wide it is.
struct Print { std::vector<double> bands, level, width; };
inline Print print_of(const Stereo& s) {
  const std::vector<float> x = mono(s);
  const size_t size = 4096;
  double power[4][16] = {}, sides[4] = {}, mids[4] = {}, total = 0.0;
  for (size_t start = 0; start + size <= x.size(); start += size / 2) {
    const size_t part = std::min<size_t>(3, start * 4 / x.size());
    for (size_t i = start; i < start + size; ++i) {
      sides[part] += 0.25 * std::pow(s.left[i] - s.right[i], 2.0), mids[part] += static_cast<double>(x[i]) * x[i];
    }
    const std::vector<double> bins = spectrum(x, start, size);
    for (size_t k = 1; k < bins.size(); ++k) {
      const int band = static_cast<int>(std::floor(std::log2(static_cast<double>(k) * kRate / static_cast<double>(size) / 40.0) / std::log2(400.0) * 16.0));
      if (band >= 0 && band < 16) power[part][band] += bins[k], total += bins[k];
    }
  }
  const auto floored = [](double v, double whole) { return v > 0.0 && whole > 0.0 ? std::max(-50.0, 10.0 * std::log10(v / whole)) : -50.0; };
  Print out;
  for (auto& part : power) for (double v : part) out.bands.push_back(floored(v, total));
  double most = 0.0;
  std::vector<double> tenths;
  for (size_t i = 0; i + at(0.1) <= x.size(); i += at(0.1)) tenths.push_back(rms(x, i, i + at(0.1))), most = std::max(most, tenths.back());
  for (double v : tenths) out.level.push_back(floored(v * v, most * most));
  for (int i = 0; i < 4; ++i) out.width.push_back(std::max(-30.0, floored(sides[i], mids[i])));
  return out;
}
inline double distance(const Print& a, const Print& b) {
  const auto apart = [](const std::vector<double>& x, const std::vector<double>& y) {
    double sum = 0.0;
    for (size_t i = 0; i < x.size(); ++i) sum += std::fabs(x[i] - y[i]);
    return sum / static_cast<double>(x.size());
  };
  return 0.5 * apart(a.bands, b.bands) + 0.35 * apart(a.level, b.level) + 0.15 * apart(a.width, b.width);
}
