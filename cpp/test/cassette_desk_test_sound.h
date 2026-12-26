#pragma once

// What the harness of the Cassette Desk plays and how it reads the answer.

#include <cstdarg>
#include <ctime>
#include <utility>
#include <vector>

#include "../devices/cassette-desk/cassette_desk.h"
#include "support/test_kit.h"

namespace cassette_desk_test {

using namespace testkit;

constexpr float kRate = 48000.0f;
constexpr size_t kSettled = 24000;  // half a second: tones are read from here

using Setting = std::vector<std::pair<int, float>>;

inline livemix::CassetteDesk desk;
inline char label[260];

// Prints a figure and keeps it as the name of the check that follows.
inline void say(const char* format, ...) {
  va_list list;
  va_start(list, format);
  std::vsnprintf(label, sizeof label, format, list);
  va_end(list);
  std::printf("  %s\n", label);
}

inline float gain(float level) { return livemix::kit::db_to_gain(level); }

inline Setting with(Setting setting, const Setting& more) {
  setting.insert(setting.end(), more.begin(), more.end());
  return setting;
}
// A deck that stands still and a tape without a flaw, to read tones on.
inline Setting still(const Setting& more = {}) {
  return with({{livemix::cassette_desk::kWow, 0.0f}, {livemix::cassette_desk::kWear, 0.0f}}, more);
}

// Most tests measure the circuit by itself; what the desk does to the balance on
// top of that is measured in desk_test_whole.h, and what has to hold for all of
// it is run a second time with this off.
inline bool circuit_alone = true;

inline void start(const Setting& setting, float rate = kRate) {
  desk.init(rate);
  if (circuit_alone) desk.circuit_alone();
  for (const auto& [id, value] : setting) desk.set_param(id, value);
}

// Noise as dark as a whole mix, at an rms level in dBFS.
inline std::vector<float> many_sounds(float level) {
  std::vector<float> many = noise(2.0f, kRate, 1.0f);
  double low = 0.0;
  for (float& v : many) v = static_cast<float>(low += (v - low) * 0.05);
  const double scale = gain(level) / rms(many);
  for (float& v : many) v *= static_cast<float>(scale);
  return many;
}

inline Stereo tone(const Setting& setting, float hz, float level, float seconds = 1.2f, float rate = kRate) {
  start(setting, rate);
  return run(desk, sine(hz, seconds, rate, gain(level)));
}

// Harmonic n against the first, in dB.
inline double harmonic(const std::vector<float>& y, double hz, int n, double rate = kRate) {
  return db(tone_level(y, hz * n, rate, kSettled) / tone_level(y, hz, rate, kSettled));
}

// What a tone at home level gains or loses, in dB.
inline double response(const Setting& setting, float hz, float level = -18.0f, float rate = kRate) {
  const Stereo y = tone(setting, hz, level, hz < 100.0f ? 1.6f : 0.8f, rate);
  return db(tone_level(y.left, hz, rate, kSettled)) - level;
}

// The pitch of a tone every 10 ms, in cents off `hz`: how far its phase turns
// against a steady one.
inline std::vector<double> pitch(const std::vector<float>& y, double hz, double rate = kRate) {
  const size_t step = static_cast<size_t>(rate * 0.01);
  std::vector<double> cents;
  double before = 0.0;
  for (size_t from = 0; from + 2 * step <= y.size(); from += step) {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < 2 * step; ++i) {
      const double w = 1.0 - std::cos(kPi * i / step), turn = 2.0 * kPi * std::fmod(hz * (from + i) / rate, 1.0);
      re += w * y[from + i] * std::cos(turn), im -= w * y[from + i] * std::sin(turn);
    }
    const double phase = std::atan2(im, re);
    if (from > 0) cents.push_back(1731.23 * std::remainder(phase - before, 2.0 * kPi) / (2.0 * kPi * 0.01 * hz));
    before = phase;
  }
  return cents;
}
inline double most(const std::vector<double>& x, size_t from = 20) {
  double top = 0.0;
  for (size_t i = from; i < x.size(); ++i) top = std::max(top, std::fabs(x[i]));
  return top;
}
inline double apart(const std::vector<double>& a, const std::vector<double>& b, size_t from = 20) {
  double top = 0.0;
  for (size_t i = from; i < a.size(); ++i) top = std::max(top, std::fabs(a[i] - b[i]));
  return top;
}

// The loudest moment over 5 kHz: four one-pole cuts in a row. A click has
// all of its sound there and a low tone none.
inline double edge(const std::vector<float>& x, size_t from, size_t to, float rate = kRate) {
  const double keep = std::exp(-2.0 * kPi * 5000.0 / rate);
  double low[4] = {}, worst = 0.0;
  for (size_t i = from > 4000 ? from - 4000 : 0; i < to && i < x.size(); ++i) {
    double v = x[i];
    for (double& state : low) {
      state = v + (state - v) * keep;
      v -= state;
    }
    if (i >= from) worst = std::max(worst, std::fabs(v));
  }
  return worst;
}

// Several tones at once, each a whole number of hertz, at `level` dBFS rms
// together, and what came out in the last second that did not go in, in dB
// under the whole: over 3 kHz only, with `high`.
inline double dirt(const Setting& setting, float level, double* high) {
  const int second = static_cast<int>(kRate);
  std::vector<std::pair<int, double>> parts;
  for (int note : {98, 147, 233, 349})
    for (int n = 1; n < 15; ++n) parts.push_back({note * n, std::pow(n, -1.3)});
  const auto turn = [&](int hz, int i) { return 2.0 * kPi * std::fmod(static_cast<double>(hz) * i / second, 1.0); };
  std::vector<double> once(second, 0.0);
  for (const auto& [hz, size] : parts)
    for (int i = 0; i < second; ++i) once[i] += size * std::sin(turn(hz, i) + hz * 2.399);
  const auto power = [](const std::vector<double>& of) {
    double sum = 1.0e-20;
    for (double v : of) sum += v * v;
    return sum / of.size();
  };
  const double scale = gain(level) / std::sqrt(power(once));
  std::vector<float> x(3 * second);
  for (int i = 0; i < 3 * second; ++i) x[i] = static_cast<float>(once[i % second] * scale);
  start(setting);
  const Stereo y = run(desk, x);
  std::vector<double> rest(y.left.begin() + 2 * second, y.left.end());
  const double whole = power(rest);
  for (const auto& part : parts) {
    double re = 0.0, im = 0.0;
    for (int i = 0; i < second; ++i) re += rest[i] * std::cos(turn(part.first, i)), im += rest[i] * std::sin(turn(part.first, i));
    for (int i = 0; i < second; ++i)
      rest[i] -= (re * std::cos(turn(part.first, i)) + im * std::sin(turn(part.first, i))) * 2.0 / second;
  }
  const double left = power(rest), keep = std::exp(-2.0 * kPi * 3000.0 / kRate);
  double low[2] = {};
  for (double& v : rest)
    for (double& state : low) state = v + (state - v) * keep, v -= state;
  *high = 10.0 * std::log10(power(rest) / whole);
  return 10.0 * std::log10(left / whole);
}

// A tone at `low` dBFS with a stroke of 0.4 s at `high` in it, from 0.8 s on.
inline std::vector<float> stroke(float low, float high, float hz = 500.0f, float seconds = 2.4f, float rate = kRate) {
  std::vector<float> x = sine(hz, seconds, rate, 1.0f);
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = static_cast<double>(i) / rate;
    x[i] *= gain(t >= 0.8 && t < 1.2 ? high : low);
  }
  return x;
}
// How much louder than it went in the sound is, `ms` after the stroke began.
inline double at(const std::vector<float>& y, const std::vector<float>& x, double ms, float rate = kRate) {
  const size_t from = static_cast<size_t>((0.8 + 0.001 * ms) * rate), wide = static_cast<size_t>(0.004 * rate);
  return db(rms(y, from + livemix::CassetteDesk::kLatency, from + livemix::CassetteDesk::kLatency + wide) / rms(x, from, from + wide));
}

inline double cpu_seconds(const Setting& setting, const std::vector<float>& left, const std::vector<float>& right) {
  double best = 1.0e9;
  for (int pass = 0; pass < 3; ++pass) {
    start(setting);
    const std::clock_t from = std::clock();
    run(desk, left, right);
    best = std::min(best, static_cast<double>(std::clock() - from) / CLOCKS_PER_SEC);
  }
  return best;
}

}  // namespace cassette_desk_test
