#pragma once

// What the harness of the string section plays and measures with: keys, fingers and
// knobs at their moments, the pitch, the bands and the level of what comes out, and
// how far two sounds lie apart.

#include <complex>
#include <functional>

#include "../devices/string-section/string_section.h"
#include "support/test_kit.h"

namespace string_section_measure {
using namespace testkit;
using namespace livemix;
using namespace livemix::string_section;

constexpr float kRate = 48000.0f;
inline StringSection section;

inline float midi(float note) { return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f); }
inline double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
inline size_t at(double seconds, float rate = kRate) { return static_cast<size_t>(seconds * rate); }

// Something that happens at a moment: a key, a finger, a knob.
struct Event {
  double seconds;
  std::function<void(StringSection&)> act;
};
inline Event on(double t, int id, float note, float gain = 0.7f) {
  return {t, [=](StringSection& d) { d.note_on(id, midi(note), gain); }};
}
inline Event off(double t, int id) { return {t, [=](StringSection& d) { d.note_off(id); }}; }
inline Event finger(double t, int id, int axis, float value) { return {t, [=](StringSection& d) { d.note_finger(id, axis, value); }}; }
inline Event knob(double t, int id, float value) { return {t, [=](StringSection& d) { d.set_param(id, value); }}; }
inline std::vector<Event> chord(double t, std::vector<float> notes, double seconds, float gain = 0.7f, int id = 1) {
  std::vector<Event> out;
  for (float n : notes) out.push_back(on(t, id, n, gain)), out.push_back(off(t + seconds, id++));
  return out;
}
inline std::vector<Event> operator+(std::vector<Event> a, const std::vector<Event>& b) { return a.insert(a.end(), b.begin(), b.end()), a; }

using Knobs = std::vector<std::pair<int, float>>;
inline Knobs with(Knobs base, const Knobs& more) { return base.insert(base.end(), more.begin(), more.end()), base; }

// Renders with every event on its own sample. `look` is called after each block with
// the time, for whoever wants to watch the players.
inline Stereo play(const Knobs& knobs, const std::vector<Event>& events, double seconds, float rate = kRate, int block = 128, const std::function<void(double)>& look = {}) {
  section.init(rate);
  for (const auto& k : knobs) section.set_param(k.first, k.second);
  Stereo out;
  std::vector<bool> done(events.size(), false);
  const size_t total = at(seconds, rate);
  while (out.left.size() < total) {
    const double now = static_cast<double>(out.left.size()) / rate;
    double next = seconds;
    for (size_t i = 0; i < events.size(); ++i) {
      if (done[i]) continue;
      if (events[i].seconds <= now + 1.0e-9) {
        events[i].act(section);
        done[i] = true;
      } else {
        next = std::min(next, events[i].seconds);
      }
    }
    const size_t until = std::max<size_t>(1, static_cast<size_t>(std::ceil((next - now) * rate - 1.0e-6)));
    const int frames = static_cast<int>(std::min({static_cast<size_t>(block), total - out.left.size(), until}));
    section.process(frames);
    for (int i = 0; i < frames; ++i) {
      out.left.push_back(section.out_left()[i]);
      out.right.push_back(section.out_right()[i]);
    }
    if (look) look(now);
  }
  return out;
}

inline double level(const std::vector<float>& x, double from, double to, float rate = kRate) { return db(rms(x, at(from, rate), at(to, rate))); }
inline double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
inline double middle(std::vector<double> v) { return std::sort(v.begin(), v.end()), v.empty() ? 0.0 : v[v.size() / 2]; }
inline double spread(std::vector<double> v) { return std::sort(v.begin(), v.end()), v[v.size() * 9 / 10] - v[v.size() / 10]; }
inline double deviation(const std::vector<double>& v) {
  double mean = 0.0, sum = 0.0;
  for (double x : v) mean += x / v.size();
  for (double x : v) sum += (x - mean) * (x - mean) / v.size();
  return std::sqrt(sum);
}
inline char text[240];
#define SAY(...) (std::snprintf(text, sizeof text, __VA_ARGS__), text)

// Nobody rolls, wanders, sits beside the pitch or differs from the others.
const Knobs kStill = {{kHand, 0.0f}, {kVibrato, 0.0f}, {kTuning, 0.0f}, {kRoom, 0.0f}};

// The pitch over a stretch, from how fast the phase of the tone near `hz` turns.
inline double pitch(const std::vector<float>& x, double hz, double from, double to, float rate = kRate) {
  double found = hz;
  for (double reach : {std::max(14.0 / hz, 0.05), 0.2, to - from}) {
    double re = 0.0, im = 0.0, turns = std::min(reach, to - from) / 2;
    const size_t half = at(turns, rate);
    for (double t = from; t + 2.0 * turns <= to + 1.0e-6; t += turns) {
      const size_t a = at(t, rate);
      const double turned = tone_phase(x, found, rate, a + half, a + 2 * half) - tone_phase(x, found, rate, a, a + half);
      const double weight = tone_level(x, found, rate, a, a + 2 * half);
      re += weight * std::cos(turned), im += weight * std::sin(turned);
    }
    found += std::atan2(im, re) / (2.0 * M_PI * static_cast<double>(half) / rate);
  }
  return found;
}
inline double cents_off(const std::vector<float>& x, double hz, double from, double to, float rate = kRate) {
  double sum = 0.0, weights = 0.0;
  for (int n = 1; n <= 4; ++n) {
    const double w = tone_level(x, n * hz, rate, at(from, rate), at(to, rate));
    sum += w * cents(pitch(x, n * hz, from, to, rate), n * hz), weights += w;
  }
  return sum / weights;
}

inline void fft(std::vector<std::complex<double>>& x) {
  const size_t n = x.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(x[i], x[j]);
  }
  for (size_t length = 2; length <= n; length <<= 1) {
    const std::complex<double> turn = std::polar(1.0, -2.0 * M_PI / static_cast<double>(length));
    for (size_t i = 0; i < n; i += length) {
      std::complex<double> w = 1.0;
      for (size_t k = 0; k < length / 2; ++k, w *= turn) {
        const std::complex<double> a = x[i + k], b = x[i + k + length / 2] * w;
        x[i + k] = a + b, x[i + k + length / 2] = a - b;
      }
    }
  }
}

// What a sound is like apart from how loud it is: its energy in sixteen bands over
// four stretches, its level in tenths of a second, its width. The same print the
// presets are told apart by.
struct Print {
  std::vector<double> bands, level, width;
};
inline Print print_of(const Stereo& s) {
  constexpr size_t kSize = 4096, kBands = 16;
  const size_t frames = s.left.size();
  Print p;
  std::vector<double> power(4 * kBands, 0.0);
  double sides[4] = {}, mids[4] = {}, whole = 0.0;
  for (size_t start = 0; start + kSize <= frames; start += kSize / 2) {
    const size_t stretch = std::min<size_t>(3, start * 4 / frames);
    std::vector<std::complex<double>> x(kSize);
    for (size_t i = 0; i < kSize; ++i) {
      const double mid = 0.5 * (s.left[start + i] + s.right[start + i]), side = 0.5 * (s.left[start + i] - s.right[start + i]);
      x[i] = mid * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / kSize));
      sides[stretch] += side * side, mids[stretch] += mid * mid;
    }
    fft(x);
    for (size_t bin = 1; bin < kSize / 2; ++bin) {
      const double band = std::floor(std::log2(bin * kRate / kSize / 40.0) / std::log2(400.0) * kBands);
      if (band < 0.0 || band >= kBands) continue;
      power[stretch * kBands + static_cast<size_t>(band)] += std::norm(x[bin]), whole += std::norm(x[bin]);
    }
  }
  auto floored = [](double value, double all) { return value > 0.0 && all > 0.0 ? std::max(-50.0, 10.0 * std::log10(value / all)) : -50.0; };
  for (double v : power) p.bands.push_back(floored(v, whole));
  double top = 0.0;
  std::vector<double> tenths;
  for (size_t a = 0; a + 4800 <= frames; a += 4800) {
    double sum = 0.0;
    for (size_t i = a; i < a + 4800; ++i) sum += 0.25 * std::pow(s.left[i] + s.right[i], 2);
    tenths.push_back(sum), top = std::max(top, sum);
  }
  for (double v : tenths) p.level.push_back(floored(v, top));
  for (int i = 0; i < 4; ++i) p.width.push_back(std::max(-30.0, floored(sides[i], mids[i])));
  return p;
}
inline double apart(const Print& a, const Print& b) {
  auto mean = [](const std::vector<double>& x, const std::vector<double>& y) {
    double sum = 0.0;
    for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) sum += std::fabs(x[i] - y[i]);
    return sum / static_cast<double>(std::min(x.size(), y.size()));
  };
  return 0.5 * mean(a.bands, b.bands) + 0.35 * mean(a.level, b.level) + 0.15 * mean(a.width, b.width);
}
// How much of a stretch lies over `hz`, dB against all of it.
inline double above(const std::vector<float>& x, double hz, double from, double to) {
  constexpr size_t kSize = 4096;
  double over = 0.0, all = 1.0e-30;
  for (size_t start = at(from); start + kSize <= at(to); start += kSize / 2) {
    std::vector<std::complex<double>> bins(kSize);
    for (size_t i = 0; i < kSize; ++i) bins[i] = x[start + i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / kSize));
    fft(bins);
    for (size_t bin = 1; bin < kSize / 2; ++bin) all += std::norm(bins[bin]), over += bin * kRate / kSize > hz ? std::norm(bins[bin]) : 0.0;
  }
  return 10.0 * std::log10(over / all + 1.0e-12);
}
// One note of a known pitch: its partials against the first, how much of it lies in a
// band, and how much of the whole is no partial at all but hair.
struct Note {
  std::vector<double> partial, power;
  double hz, bin, whole = 1.0e-30;
  double share(double low, double high, bool beside = false) const {
    double sum = 1.0e-30;
    for (size_t i = static_cast<size_t>(low / bin); i < static_cast<size_t>(high / bin); ++i) {
      if (!beside || std::fabs(i * bin / hz - std::round(i * bin / hz)) > 0.3) sum += power[i];
    }
    return 10.0 * std::log10(sum / whole);
  }
  double between(double low, double high) const { return share(low, high, true) + 4.0; }  // four tenths of the band were looked at
};
inline Note look(const std::vector<float>& x, double hz, double from, size_t size) {
  std::vector<std::complex<double>> bins(size);
  for (size_t i = 0; i < size; ++i) bins[i] = x[at(from) + i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / size));
  fft(bins);
  Note n;
  n.hz = hz, n.bin = kRate / static_cast<double>(size);
  for (size_t i = 0; i < size / 2; ++i) n.power.push_back(std::norm(bins[i])), n.whole += i * n.bin > 100.0 ? n.power[i] : 0.0;
  for (int k = 1; k <= 8; ++k) n.partial.push_back(n.share(0.97 * k * hz, 1.03 * k * hz));
  for (int k = 7; k >= 0; --k) n.partial[k] -= n.partial[0];
  return n;
}
// How loud a stretch is to the ear, dB: the low and the very high count for less, so a
// brighter sound is not taken for a softer one.
inline double heard(const Stereo& s, double from, double to) {
  constexpr size_t kSize = 4096;
  double sum = 1.0e-12;
  for (const std::vector<float>* x : {&s.left, &s.right}) {
    for (size_t start = at(from); start + kSize <= at(to); start += kSize / 2) {
      std::vector<std::complex<double>> bins(kSize);
      for (size_t i = 0; i < kSize; ++i) bins[i] = (*x)[start + i] * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / kSize));
      fft(bins);
      for (size_t bin = 3; bin < kSize / 2; ++bin) {
        const double q = std::pow(bin * kRate / kSize, 2);
        const double ear = 1.4884e8 * q * q / ((q + 424.36) * std::sqrt((q + 11599.29) * (q + 544496.41)) * (q + 1.4884e8));
        sum += 1.585 * ear * ear * std::norm(bins[bin]);
      }
    }
  }
  return 10.0 * std::log10(sum);
}
// The same seven notes, C2 to C6, each way they can be played: at the usual place very
// soft and with the whole bow, then over the board and at the bridge.
constexpr int kLadders = 4, kRungs = 7;
constexpr float kLadder[kLadders][2] = {{0.4f, 0.1f}, {0.4f, 1.0f}, {0.0f, 0.6f}, {0.97f, 0.6f}};
inline std::vector<double> ladder(int way, int which) {
  std::vector<Event> events;
  const bool glass = way == 6;
  const int times = way == 2 ? 4 : 1;  // no two short strokes are alike, so each is made four times
  const double step = way == 2 || way == 3 ? 0.7 : 1.1;
  for (int i = 0; i < kRungs * times; ++i) events = events + chord(i * step, {36.0f + 8.0f * (i / times)}, step - 0.25, 0.7f, 1 + i);
  const Knobs knobs = {{kRoom, 0.0f}, {kPlace, kLadder[which][0]}, {kSwell, kLadder[which][1]}, {kWay, glass ? 0.0f : static_cast<float>(way)}, {kFingers, glass ? 1.0f : 0.0f}};
  const Stereo s = play(knobs, events, kRungs * times * step);
  std::vector<double> out(kRungs, 0.0);
  for (int i = 0; i < kRungs * times; ++i) out[i / times] += heard(s, i * step, i * step + step - 0.05) / times;
  return out;
}
inline double difference(const std::vector<float>& a, const std::vector<float>& b) {
  double most = 0.0;
  for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) most = std::max(most, std::fabs(static_cast<double>(a[i]) - b[i]));
  return most;
}
// The sharpest corner of the wave, against what the same music has where nothing happens.
inline double jolt(const std::vector<float>& x, double from, double to) {
  double most = 0.0;
  for (size_t i = at(from) + 2; i < at(to) && i < x.size(); ++i) most = std::max(most, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  return most;
}

}  // namespace string_section_measure
