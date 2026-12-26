#pragma once

// What the tests of the Glue Desk measure with: a tone or a mix sent through
// one place of the desk, and what comes out by band, by harmonic and in time.

#include <ctime>
#include <initializer_list>
#include <utility>

#include "../devices/glue-desk/glue_desk.h"
#include "support/test_kit.h"

namespace glue_desk_test {

using namespace livemix;
using namespace testkit;
using namespace glue_desk;

constexpr float kRate = 48000.0f;
constexpr size_t kLate = 31;
using Settings = std::vector<std::pair<int, float>>;

inline char label[240];  // for the sentence of an expectation
#define SAY(...) (std::snprintf(label, sizeof label, __VA_ARGS__), label)

// Most tests measure the circuit by itself; what the desk does to the balance on
// top of that is measured in desk_test_whole.h, and what has to hold for all of
// it is run a second time with this off.
inline bool circuit_alone = true;

inline GlueDesk& desk() {
  static GlueDesk device;
  return device;
}
inline void prepare(const Settings& settings, float rate = kRate) {
  desk().init(rate);
  if (circuit_alone) desk().circuit_alone();
  for (const auto& [id, value] : settings) desk().set_param(id, value);
}
inline Stereo through(const Stereo& x, const Settings& settings, float rate = kRate) {
  prepare(settings, rate);
  return run(desk(), x.left, x.right);
}
inline std::vector<float> through(const std::vector<float>& x, const Settings& settings, float rate = kRate) {
  prepare(settings, rate);
  return run(desk(), x).left;
}
inline float gain(float decibels) { return kit::db_to_gain(decibels); }

// The gain in dB of a sine at `hz` and `level` dBFS, once it stands.
inline double gain_at(float hz, float level, const Settings& settings, float rate = kRate) {
  const float seconds = hz < 100.0f ? 1.2f : 0.4f;
  const std::vector<float> y = through(sine(hz, seconds, rate, gain(level)), settings, rate);
  return db(tone_level(y, hz, rate, y.size() / 2)) - level;
}
// Harmonic `n` under the fundamental, in dB.
inline double harmonic(float hz, float level, int n, const Settings& settings) {
  const std::vector<float> y = through(sine(hz, hz < 100.0f ? 1.2f : 0.4f, kRate, gain(level)), settings);
  return db(tone_level(y, n * hz, kRate, y.size() / 2) / tone_level(y, hz, kRate, y.size() / 2));
}

// Two seconds of a mix: a kick, a snare, hats, a bass line and a chord held.
// Its peak stands at `peak_db`.
inline Stereo mix(float peak_db, float rate = kRate) {
  const size_t frames = static_cast<size_t>(2.0f * rate);
  Stereo out{std::vector<float>(frames), std::vector<float>(frames)};
  const double bass_hz[4] = {55.0, 82.4, 65.4, 49.0}, chord_hz[5] = {146.8, 220.0, 349.2, 523.3, 659.3};
  double bass_at = 0.0, last = 0.0;
  rng_state() = 77u;
  for (size_t i = 0; i < frames; ++i) {
    const double t = static_cast<double>(i) / rate, beat = std::fmod(t, 0.5), off = std::fmod(t + 0.5, 1.0);
    const double noise = white(), bright = noise - last;
    last = noise;
    double both = 0.9 * std::sin(2.0 * kPi * (50.0 * beat + 3.0 * (1.0 - std::exp(-30.0 * beat)))) * std::exp(-9.0 * beat);
    if (t >= 0.5) both += 0.35 * (noise + std::sin(2.0 * kPi * 190.0 * off)) * std::exp(-18.0 * off);
    both += 0.08 * bright * std::exp(-40.0 * std::fmod(t, 0.25));
    bass_at += bass_hz[static_cast<int>(t / 0.5) % 4] / rate;
    for (int k = 1; k <= 12; ++k) both += 0.45 * std::sin(2.0 * kPi * k * bass_at) / k * std::exp(-0.25 * k - 1.5 * beat);
    double left = both, right = both;
    for (int c = 0; c < 5; ++c) {
      double voice = 0.0;
      for (int k = 1; k <= 10; ++k) voice += std::sin(2.0 * kPi * k * chord_hz[c] * t + c) / k * std::exp(-0.15 * k);
      left += 0.1 * (0.7 - 0.1 * c) * voice;
      right += 0.1 * (0.3 + 0.1 * c) * voice;
    }
    out.left[i] = static_cast<float>(left);
    out.right[i] = static_cast<float>(right);
  }
  const float scale = gain(peak_db) / static_cast<float>(std::max(peak(out.left), peak(out.right)));
  for (std::vector<float>* side : {&out.left, &out.right}) {
    for (float& v : *side) v *= scale;
  }
  return out;
}

// Two poles, low or high, run over a whole signal.
inline std::vector<float> filtered(const std::vector<float>& x, double hz, bool high, double rate = kRate) {
  const double g = std::tan(kPi * hz / rate), k = 1.41421356, a1 = 1.0 / (1.0 + g * (g + k));
  double one = 0.0, two = 0.0;
  std::vector<float> y(x.size());
  for (size_t i = 0; i < x.size(); ++i) {
    const double v3 = x[i] - two, band = a1 * one + g * a1 * v3, low = two + g * a1 * one + g * g * a1 * v3;
    one = 2.0 * band - one;
    two = 2.0 * low - two;
    y[i] = static_cast<float>(high ? x[i] - k * band - low : low);
  }
  return y;
}
// The level in dB of what lies between two pitches.
inline double band(const std::vector<float>& x, double low, double high) {
  std::vector<float> y = filtered(filtered(x, low, true), low, true);
  y = filtered(filtered(y, high, false), high, false);
  return db(rms(y, x.size() / 8));
}

// The loudest 5 ms over 5 kHz, in dB: what a click or a zipper leaves there
// and a low tone does not.
inline double loudest_top(const std::vector<float>& y, size_t from, float rate = kRate) {
  const std::vector<float> top = filtered(filtered(y, 5000.0, true, rate), 5000.0, true, rate);
  const size_t window = static_cast<size_t>(0.005f * rate);
  double worst = 0.0;
  for (size_t at = from; at + window <= top.size(); at += window / 2) worst = std::max(worst, rms(top, at, at + window));
  return db(worst);
}

// By how many dB the desk is turned down at a moment, told by a soft high tone
// that lies under the sound in `x` and takes no part in anything: its level in
// 5 ms from `seconds` on, against its level with nothing over it.
class Pilot {
 public:
  static constexpr double kHz = 1000.0;
  static constexpr float kLevel = 0.002f;
  Pilot(std::vector<float> x, const Settings& settings, float rate = kRate) : rate_(rate) {
    const std::vector<float> tone = sine(static_cast<float>(kHz), static_cast<float>(x.size()) / rate, rate, kLevel);
    const std::vector<float> plain = through(x, settings, rate);
    for (size_t i = 0; i < x.size(); ++i) x[i] += tone[i];
    y_ = through(x, settings, rate);
    for (size_t i = 0; i < y_.size(); ++i) y_[i] -= plain[i];
    rest_ = db(tone_level(through(tone, settings, rate), kHz, rate, tone.size() / 2));
  }
  double down(double seconds) const {
    const size_t from = static_cast<size_t>(seconds * rate_) + kLate;
    const std::vector<float> piece(y_.begin() + from, y_.begin() + from + static_cast<size_t>(0.005 * rate_));
    return rest_ - db(tone_level(piece, kHz, rate_, 0));
  }

 private:
  float rate_;
  std::vector<float> y_;
  double rest_;
};

inline double cpu_seconds() { return static_cast<double>(std::clock()) / CLOCKS_PER_SEC; }

}  // namespace glue_desk_test
