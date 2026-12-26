#pragma once

// What the harness of the Club Mixer plays and how it reads the answer.

#include <cstdarg>
#include <ctime>
#include <functional>
#include <utility>
#include <vector>

#include "../devices/club-mixer/club_mixer.h"
#include "support/test_kit.h"

namespace club_mixer_test {

using namespace testkit;

constexpr float kRate = 48000.0f;
constexpr size_t kSettled = 24000;  // half a second: tones are read from here

using Setting = std::vector<std::pair<int, float>>;

inline livemix::ClubMixer desk;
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

// Harmonic n against the first, in dB.
inline double harmonic(const std::vector<float>& y, double hz, int n) {
  return db(tone_level(y, hz * n, kRate, kSettled) / tone_level(y, hz, kRate, kSettled));
}

// The level a quiet tone comes out at, in dB: the filters alone.
inline double response(const Setting& setting, float hz, float rate = kRate) {
  const float seconds = hz < 100.0f ? 1.6f : 0.8f;
  const Stereo y = tone(setting, hz, -50.0f, seconds, rate);
  return db(tone_level(y.left, hz, rate, kSettled)) + 50.0;
}

// The level at `hz` of three parts parted at 24 dB an octave, turned up or
// down and added: what the isolator has to be. By the bilinear filter's scale.
inline double three_parts(double hz, double low, double middle, double high, double a, double b, double rate = kRate) {
  const auto on = [&](double f) { return std::pow(std::tan(kPi * f / rate), 4.0); };
  const double x = on(hz), la = on(a), lb = on(b);
  return db((high * x * x + (low * la + middle * lb) * x + low * la * lb) / ((x + la) * (x + lb)));
}
// The law of a big knob, as the device says it.
inline double knob(double place) { return place > 0.0 ? std::pow(10.0, 0.45 * place) : (1.0 + place) * (1.0 + place); }

// The loudest moment over 5 kHz: four one-pole cuts in a row. A click has
// all of its sound there and a low tone none.
inline double edge(const std::vector<float>& x, size_t from, size_t to) {
  const double keep = std::exp(-2.0 * kPi * 5000.0 / kRate);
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

// Several notes at once, each partial a whole number of hertz, at `level` dBFS
// rms together, and what came out in the last second that did not go in, in
// dB under the whole; `high` gets what of it lies over 3 kHz.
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

// A loop of a kick, a clap of noise and hats, with a bass under it and a held
// chord: `level` is its rms in dBFS. The hats and the kick fall together.
inline std::vector<float> band_plays(float seconds, float level) {
  std::vector<float> x(static_cast<size_t>(seconds * kRate));
  rng_state() = 0x77117711u;
  double thud = 0.0, before = 0.0;
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = i / static_cast<double>(kRate), beat = std::fmod(t, 0.5), off = std::fmod(t, 0.25);
    if (beat < 1.0 / kRate) thud = 0.0;
    thud += 2.0 * kPi * (48.0 + 110.0 * std::exp(-beat / 0.02)) / kRate;
    const double hiss = white(), bright = hiss - before;
    before = hiss;
    double v = 0.9 * std::exp(-beat / 0.13) * std::sin(thud) + 0.1 * bright * std::exp(-off / 0.03);
    if (std::fmod(t, 1.0) >= 0.5) v += 0.25 * hiss * std::exp(-beat / 0.05);
    for (double hz : {55.0, 110.0}) v += 0.13 * std::sin(2.0 * kPi * hz * t);
    for (double hz : {220.0, 277.2, 329.6, 659.3, 1318.5}) v += 0.05 * std::sin(2.0 * kPi * hz * t);
    x[i] = static_cast<float>(v);
  }
  const double scale = gain(level) / rms(x);
  for (float& v : x) v = static_cast<float>(v * scale);
  return x;
}

// Plays `x` and moves a knob on the way: `where(second)` is called every 128
// samples, as a host sends what a hand does.
inline Stereo by_hand(const std::vector<float>& x, int id, const std::function<float(double)>& where, int id2 = -1) {
  Stereo out;
  for (size_t i = 0; i < x.size(); i += 128) {
    desk.set_param(id, where(i / static_cast<double>(kRate)));
    if (id2 >= 0) desk.set_param(id2, where(i / static_cast<double>(kRate)));
    const Stereo y = run(desk, std::vector<float>(x.begin() + i, x.begin() + std::min(i + 128, x.size())));
    out.left.insert(out.left.end(), y.left.begin(), y.left.end());
    out.right.insert(out.right.end(), y.right.begin(), y.right.end());
  }
  return out;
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

}  // namespace club_mixer_test
