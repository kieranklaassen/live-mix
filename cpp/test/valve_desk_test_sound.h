#pragma once

// What the harness of the Valve Desk plays and how it reads the answer.

#include <cstdarg>
#include <ctime>
#include <utility>
#include <vector>

#include "../devices/valve-desk/valve_desk.h"
#include "support/test_kit.h"

namespace valve_desk_test {

using namespace testkit;

constexpr float kRate = 48000.0f;
constexpr size_t kSettled = 24000;  // half a second: tones are read from here

using Setting = std::vector<std::pair<int, float>>;

inline livemix::ValveDesk desk;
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

// Most tests measure the circuit by itself; what the desk does to the balance on
// top of that is measured in desk_test_whole.h, and what has to hold for all of
// it is run a second time with this off.
inline bool circuit_alone = true;

inline void start(const Setting& setting, float rate = kRate) {
  desk.init(rate);
  if (circuit_alone) desk.circuit_alone();
  for (const auto& [id, value] : setting) desk.set_param(id, value);
}

inline Stereo tone(const Setting& setting, float hz, float level, float seconds = 1.2f, float rate = kRate) {
  start(setting, rate);
  return run(desk, sine(hz, seconds, rate, gain(level)));
}

// A second of the hiss that a strip leaves behind a sound.
inline std::vector<float> hiss_of(float strip, float place) {
  start({{livemix::valve_desk::kHiss, 1.0f}, {livemix::valve_desk::kStrip, strip}, {livemix::valve_desk::kPlace, place}});
  run(desk, sine(200.0f, 0.2f, kRate, 0.1f));
  return render(desk, 1.0f, kRate).left;
}

// Harmonic n against the first, in dB.
inline double harmonic(const std::vector<float>& y, double hz, int n, double rate = kRate) {
  return db(tone_level(y, hz * n, rate, kSettled) / tone_level(y, hz, rate, kSettled));
}

// The level a quiet tone comes out at, in dB: the equaliser and the corners.
inline double response(const Setting& setting, float hz, float rate = kRate) {
  const float seconds = hz < 100.0f ? 1.6f : 0.8f;
  const Stereo y = tone(setting, hz, -40.0f, seconds, rate);
  return db(tone_level(y.left, hz, rate, kSettled)) + 40.0;
}

// What is left of a tone at -20 dBFS after `seconds` of the same tone 20 dB
// louder, in dB against what it was before.
struct Return {
  double at20, at120, at400, at1500, at2300;
};
inline Return after_burst(const Setting& setting, float seconds, float hz = 1000.0f, float rate = kRate) {
  start(setting, rate);
  std::vector<float> x = sine(hz, 3.2f + seconds, rate, gain(-20.0f));
  const size_t from = static_cast<size_t>(0.5f * rate), to = from + static_cast<size_t>(seconds * rate);
  for (size_t i = from; i < to; ++i) x[i] *= 10.0f;
  const Stereo y = run(desk, x);
  const auto at = [&](double ms) {
    const size_t start_at = to + static_cast<size_t>(ms * 0.001 * rate), wide = static_cast<size_t>(0.01 * rate);
    return db(rms(y.left, start_at, start_at + wide) / rms(y.left, from / 2, from - 100));
  };
  return {at(20.0), at(120.0), at(400.0), at(1500.0), at(2300.0)};
}

// The loudest moment under 1 kHz: four one-pole cuts in a row. A high tone
// has nothing there until something jumps.
inline double thud(const std::vector<float>& x, size_t from, size_t to) {
  const double keep = std::exp(-2.0 * kPi * 1000.0 / kRate);
  double low[4] = {}, worst = 0.0;
  for (size_t i = 0; i < to && i < x.size(); ++i) {
    double v = x[i];
    for (double& state : low) v = state = v + (state - v) * keep;
    if (i >= from) worst = std::max(worst, std::fabs(v));
  }
  return worst;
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
  // Within 3 Hz of a part it is the part itself, a little louder or softer as
  // the desk leans: that is what the desk is for, and no dirt.
  const auto apart = [&](double hz) {
    const double c = std::cos(2.0 * kPi * hz / second), d = std::sin(2.0 * kPi * hz / second);
    double x_now = 1.0, y_now = 0.0, re = 0.0, im = 0.0;
    const auto turned = [&]() {
      const double next = x_now * c - y_now * d;
      y_now = x_now * d + y_now * c, x_now = next;
    };
    for (int i = 0; i < second; ++i, turned()) re += rest[i] * x_now, im += rest[i] * y_now;
    x_now = 1.0, y_now = 0.0;
    for (int i = 0; i < second; ++i, turned()) rest[i] -= (re * x_now + im * y_now) * 2.0 / second;
  };
  for (const auto& part : parts)
    for (int near = -3; near <= 3; ++near) apart(part.first + near);
  const double left = power(rest), keep = std::exp(-2.0 * kPi * 3000.0 / kRate);
  double low[2] = {};
  for (double& v : rest)
    for (double& state : low) state = v + (state - v) * keep, v -= state;
  *high = 10.0 * std::log10(power(rest) / whole);
  return 10.0 * std::log10(left / whole);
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

}  // namespace valve_desk_test
