#pragma once

// What the harness of the glow organ measures with.

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "../kit/fft.h"
#include "support/test_kit.h"

namespace glow_measures {

using namespace testkit;

constexpr float kRate = 48000.0f;

inline float key(int midi) { return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f); }
inline size_t at(double seconds, float rate = kRate) { return static_cast<size_t>(seconds * rate); }
inline double cents(double hz, double of) { return 1200.0 * std::log2(hz / of); }

inline double loudest(const Stereo& s, double from = 0.0, double to = 1.0e6) {
  return std::max(peak(s.left, at(from), at(to)), peak(s.right, at(from), at(to)));
}

using Script = std::function<void(int)>;

// `script` is called every 50 ms with the number of the step.
template <typename Device>
Stereo played(Device& device, const Script& script, int steps, int block) {
  Stereo all;
  for (int n = 0; n < steps; ++n) {
    script(n);
    all = concat(all, render(device, 0.05f, kRate, block));
  }
  return all;
}

// Where the partial near `hz` really is: from how far its phase turns between
// two windows, first close together, then far apart.
inline double turned(const std::vector<float>& x, double hz, size_t from, size_t length, double rate) {
  double re = 0.0, im = 0.0;
  for (size_t i = 0; i < length && from + i < x.size(); ++i) {
    const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(length));
    const double p = 2.0 * kPi * hz * static_cast<double>(from + i) / rate;
    re += w * x[from + i] * std::cos(p);
    im -= w * x[from + i] * std::sin(p);
  }
  return std::atan2(im, re);
}
inline double pitch_near(const std::vector<float>& x, double hz, double from, double to, double rate = 48000.0) {
  const double whole = to - from;
  for (double hop : {0.02, 0.07, 0.25, 0.5 * whole}) {
    if (hop > 0.5 * whole) continue;
    const size_t start = static_cast<size_t>(from * rate), step = static_cast<size_t>(hop * rate);
    const size_t length = static_cast<size_t>(std::min(whole - hop, 0.12 + 3.0 * hop) * rate);
    const double turn = turned(x, hz, start + step, length, rate) - turned(x, hz, start, length, rate);
    hz += std::remainder(turn, 2.0 * kPi) / (2.0 * kPi) * rate / static_cast<double>(step);
  }
  return hz;
}

// How the level of one partial moves over eleven seconds: how deep its beat is
// and how often it comes, near the rate that is expected.
inline void beat(const Stereo& s, double hz, double expect, double* depth_db, double* rate_there) {
  std::vector<float> level;
  for (double t = 1.0; t < 11.7; t += 0.05) level.push_back(static_cast<float>(tone_level(s.left, hz, kRate, at(t), at(t + 0.25))));
  const double middle = mean(level);
  *depth_db = db(*std::max_element(level.begin(), level.end()) / std::max(1.0e-9f, *std::min_element(level.begin(), level.end())));
  for (float& v : level) v -= static_cast<float>(middle);
  *rate_there = dominant_frequency(level, 20.0, expect * 0.6, expect * 1.6);
}

// Where the partials of one key lie, by their power: semitones over the key.
inline double brightness(const std::vector<float>& x, double hz, double from, double to) {
  double whole = 0.0, turned = 0.0;
  for (int n = 1; n * hz < 8000.0; ++n) {
    const double level = tone_level(x, n * hz, kRate, at(from), at(to));
    whole += level * level;
    turned += level * level * n;
  }
  return 12.0 * std::log2(turned / whole);
}

// What a click is and a tone is not: the largest second difference.
inline double jerk(const std::vector<float>& x, double from, double to) {
  double worst = 0.0;
  for (size_t i = at(from) + 2; i < std::min(at(to), x.size()); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  }
  return worst;
}

// What lies between the partials of a chord, against all of it, and the share of
// that over 3 kHz.
inline void dirt(const Stereo& s, const std::vector<float>& pressed, double* all, double* top) {
  constexpr int kSize = 131072;
  static livemix::kit::Fft<kSize> fft;
  static float re[kSize], im[kSize];
  fft.init();
  std::vector<double> hz;
  for (float of : pressed) hz.push_back(pitch_near(s.left, of, 1.0, 3.7));
  for (int i = 0; i < kSize; ++i) {
    const double p = 2.0 * kPi * i / kSize;
    re[i] = static_cast<float>(s.left[at(1.0) + static_cast<size_t>(i)] * (0.35875 - 0.48829 * std::cos(p) + 0.14128 * std::cos(2.0 * p) - 0.01168 * std::cos(3.0 * p)));
    im[i] = 0.0f;
  }
  fft.forward(re, im);
  double whole = 0.0, between = 0.0, high = 0.0;
  for (int b = 30; b < kSize / 2; ++b) {
    const double f = b * static_cast<double>(kRate) / kSize, power = static_cast<double>(re[b]) * re[b] + static_cast<double>(im[b]) * im[b];
    bool partial = false;
    for (double of : hz) partial = partial || std::fabs(std::remainder(f, of)) < 3.0;
    whole += power;
    if (!partial) (f > 3000.0 ? high : between) += power;
  }
  *all = 10.0 * std::log10((between + high) / whole + 1.0e-20);
  *top = 10.0 * std::log10(high / whole + 1.0e-20);
}

// How far apart two sounds are, as the measure of the presets has it: half the
// mean difference in sixteen bands over four stretches, a third of it in how
// the level moves, a sixth in how wide they are.
struct Print {
  std::vector<double> bands, level, width;
};

inline Print print_of(const Stereo& s) {
  constexpr int kSize = 4096;
  static livemix::kit::Fft<kSize> fft;
  static float re[kSize], im[kSize];
  fft.init();
  const size_t frames = s.size();
  std::vector<double> power(64, 0.0);
  double side[4] = {}, middle[4] = {}, whole = 0.0;
  const auto floored = [](double v, double of) { return v > 0.0 && of > 0.0 ? std::max(-50.0, 10.0 * std::log10(v / of)) : -50.0; };
  for (size_t start = 0; start + kSize <= frames; start += kSize / 2) {
    const size_t stretch = std::min<size_t>(3, start * 4 / frames);
    for (size_t i = 0; i < kSize; ++i) {
      const float l = s.left[start + i], r = s.right[start + i];
      re[i] = 0.5f * (l + r) * static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / kSize));
      im[i] = 0.0f;
      side[stretch] += 0.25 * (l - r) * (l - r);
      middle[stretch] += 0.25 * (l + r) * (l + r);
    }
    fft.forward(re, im);
    for (int b = 1; b < kSize / 2; ++b) {
      const int band = static_cast<int>(std::floor(std::log2(b * static_cast<double>(kRate) / kSize / 40.0) / std::log2(400.0) * 16.0));
      if (band < 0 || band >= 16) continue;
      const double p = static_cast<double>(re[b]) * re[b] + static_cast<double>(im[b]) * im[b];
      power[stretch * 16 + static_cast<size_t>(band)] += p;
      whole += p;
    }
  }
  Print print;
  for (double p : power) print.bands.push_back(floored(p, whole));
  for (size_t start = 0; start < frames; start += 4800) {
    double sum = 0.0;
    const size_t end = std::min(frames, start + 4800);
    for (size_t i = start; i < end; ++i) sum += 0.25 * (s.left[i] + s.right[i]) * (s.left[i] + s.right[i]);
    print.level.push_back(sum / static_cast<double>(end - start));
  }
  const double loudest_tenth = *std::max_element(print.level.begin(), print.level.end());
  for (double& v : print.level) v = floored(v, loudest_tenth);
  for (int k = 0; k < 4; ++k) print.width.push_back(std::max(-30.0, floored(side[k], middle[k])));
  return print;
}

inline double print_distance(const Print& a, const Print& b) {
  const auto apart = [](const std::vector<double>& x, const std::vector<double>& y) {
    double sum = 0.0;
    for (size_t i = 0; i < x.size(); ++i) sum += std::fabs(x[i] - y[i]);
    return sum / static_cast<double>(x.size());
  };
  return apart(a.bands, b.bands) / 2.0 + apart(a.level, b.level) / 3.0 + apart(a.width, b.width) / 6.0;
}

}  // namespace glow_measures
