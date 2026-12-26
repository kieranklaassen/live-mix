#pragma once

// What the harnesses of the bowed instruments play and measure with: keys, fingers and
// knobs at their moments, the pitch and the partials of what comes out, and what
// a line of notes tells of the one who plays it. Before it is included `Played`
// names the instrument, in the namespace `bowed_measure`.

#include <functional>

#include "support/test_kit.h"

namespace bowed_measure {
using namespace testkit;
using namespace livemix;
using namespace livemix::bowed;

constexpr float kRate = 48000.0f;
inline Played player;
// The last two knobs of one that is made in more than one wood.
constexpr int kWoodKnob = Played::kCount - 2, kVolumeKnob = Played::kCount - 1;

inline float midi(float note) { return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f); }
inline double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
size_t at(double seconds, float rate = kRate) { return static_cast<size_t>(seconds * rate); }

// Something that happens at a moment: a key, a finger, a knob.
struct Event {
  double seconds;
  std::function<void(Played&)> act;
};
inline Event on(double t, int id, float note, float gain = 0.7f) {
  return {t, [=](Played& d) { d.note_on(id, midi(note), gain); }};
}
inline Event off(double t, int id) { return {t, [=](Played& d) { d.note_off(id); }}; }
inline Event finger(double t, int id, int axis, float value) { return {t, [=](Played& d) { d.note_finger(id, axis, value); }}; }
inline Event knob(double t, int id, float value) { return {t, [=](Played& d) { d.set_param(id, value); }}; }

using Knobs = std::vector<std::pair<int, float>>;

// Renders with the events on the grid of the blocks, and reads the meters.
struct Watch {
  std::vector<float> slips, finger;
};
inline Stereo play(const Knobs& knobs, const std::vector<Event>& events, double seconds, float rate = kRate, int block = 32,
            Watch* watch = nullptr) {
  player.init(rate);
  for (const auto& k : knobs) player.set_param(k.first, k.second);
  Stereo out;
  std::vector<bool> done(events.size(), false);
  const size_t total = at(seconds, rate);
  while (out.left.size() < total) {
    const double now = static_cast<double>(out.left.size()) / rate;
    double next = seconds;
    for (size_t i = 0; i < events.size(); ++i) {
      if (done[i]) continue;
      if (events[i].seconds <= now + 1.0e-9) {
        events[i].act(player);
        done[i] = true;
      } else {
        next = std::min(next, events[i].seconds);
      }
    }
    const size_t until = std::max<size_t>(1, static_cast<size_t>(std::ceil((next - now) * rate - 1.0e-6)));
    const int frames = static_cast<int>(std::min({static_cast<size_t>(block), total - out.left.size(), until}));
    player.process(frames);
    for (int i = 0; i < frames; ++i) {
      out.left.push_back(player.out_left()[i]);
      out.right.push_back(player.out_right()[i]);
    }
    if (watch) {
      watch->slips.push_back(player.meter(6));
      watch->finger.push_back(player.meter(4));
    }
  }
  return out;
}

// The pitch over a stretch, from how far the phase of the tone near `hz` turns
// between its first and its second half. A long half cannot tell one turn from
// none, so it begins with a stretch short enough for a tone half a semitone off
// and lengthens it.
inline double pitch(const std::vector<float>& x, double hz, double from, double to, float rate = kRate) {
  double found = hz, reach = std::min(std::max(12.0 / hz, 0.03), to - from);
  for (bool whole = false; !whole; reach *= 2.0) {
    whole = reach >= to - from;
    // Where it is short, in many places: what most of the stretch says.
    double sum = 0.0;
    int n = 0;
    const double wide = whole ? to - from : reach, last = to - wide;
    for (double t = from; t <= last + 1.0e-6; t += std::max(wide, 1.0e-3), ++n) {
      const size_t a = at(t, rate), half = at(wide, rate) / 2;
      double turned = tone_phase(x, found, rate, a + half, a + 2 * half) - tone_phase(x, found, rate, a, a + half);
      while (turned > M_PI) turned -= 2.0 * M_PI;
      while (turned < -M_PI) turned += 2.0 * M_PI;
      sum += turned / (2.0 * M_PI * half / rate);
    }
    found += sum / n;
  }
  return found;
}

// The first `count` partials, in dB.
inline std::vector<double> partials(const std::vector<float>& x, double hz, double from, double to, int count) {
  std::vector<double> out;
  for (int n = 1; n <= count; ++n) out.push_back(db(tone_level(x, hz * n, kRate, at(from), at(to))));
  return out;
}
inline double apart(const std::vector<double>& a, const std::vector<double>& b) {
  double level = 0.0, sum = 0.0;
  for (size_t i = 0; i < a.size(); ++i) level += (a[i] - b[i]) / a.size();
  for (size_t i = 0; i < a.size(); ++i) sum += std::fabs(a[i] - b[i] - level) / a.size();
  return sum;
}
inline double level(const std::vector<float>& x, double from, double to, float rate = kRate) {
  return db(rms(x, at(from, rate), at(to, rate)));
}
inline double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
inline double middle(std::vector<double> v) {
  return std::sort(v.begin(), v.end()), v.empty() ? 0.0 : v[v.size() / 2];
}
inline char text[240];
#define SAY(...) (std::snprintf(text, sizeof text, __VA_ARGS__), text)

// Without what the player's body adds: the instrument alone.
const Knobs kStill = {{kHand, 0.0f}, {kVibrato, 0.0f}, {kRoom, 0.0f}};
inline Knobs with(Knobs base, const Knobs& more) {
  base.insert(base.end(), more.begin(), more.end());
  return base;
}

// The same from all of the first partials, each by what it has to say: the lowest
// one of a low string is weak and half the wood's.
inline double pitch_of(const std::vector<float>& x, double hz, double from, double to) {
  double sum = 0.0, weights = 0.0;
  for (int n = 1; n <= 5; ++n) {
    const double w = tone_level(x, n * hz, kRate, at(from), at(to));
    sum += w * cents(pitch(x, n * hz, from, to), n * hz), weights += w;
  }
  return sum / weights;
}

// How the player goes about a line, note by note: how loud each is, how wide and
// how fast the hand rolls on it and when it begins.
struct Told {
  double loud = 0.0, wide = 0.0, begins = 9.0, first = 0.0, last = 0.0;
};
inline std::vector<Told> told(const Knobs& knobs, const std::vector<float>& line, const std::vector<float>& gains, double each, std::vector<Event> more = {}) {
  std::vector<Event> events = more;
  for (size_t i = 0; i < line.size(); ++i) {
    events.push_back(on(each * i, 1 + static_cast<int>(i), line[i], gains[i % gains.size()]));
    events.push_back(off(each * (i + 1) + 0.05, 1 + static_cast<int>(i)));
  }
  const Stereo s = play(with({{kRoom, 0.0f}}, knobs), events, each * line.size());
  std::vector<Told> out;
  for (size_t i = 0; i < line.size(); ++i) {
    const double from = each * i, hz = midi(line[i]);
    Told t;
    t.loud = level(s.left, from + 0.1, from + each - 0.03);
    t.first = level(s.left, from + 0.06, from + 0.2) - t.loud, t.last = level(s.left, from + each - 0.2, from + each - 0.02) - t.loud;
    std::vector<double> bends;
    for (double u = 0.12; u < each - 0.1; u += 0.02) bends.push_back(cents(pitch(s.left, hz, from + u, from + u + 0.07), hz));
    for (size_t k = 0; k + 11 < bends.size(); ++k) {
      const auto two = std::minmax_element(bends.begin() + k, bends.begin() + k + 11);
      const double wide = *two.second - *two.first;
      if (wide > 9.0 && t.begins > 8.0) t.begins = 0.12 + 0.02 * k;
      t.wide = std::max(t.wide, wide);
    }
    out.push_back(t);
  }
  return out;
}
inline double spread(std::vector<double> v) {
  std::sort(v.begin(), v.end());
  return v[v.size() * 9 / 10] - v[v.size() / 10];
}

// Between the partials, against the whole: `low` to `high` in hertz.
inline double hair(const std::vector<float>& x, double hz, double low, double high, double from, double to) {
  double sum = 0.0;
  int n = 0;
  for (double f = (std::ceil(low / hz) + 0.5) * hz; f < high; f += hz, ++n) sum += std::pow(tone_level(x, f, kRate, at(from), at(to)), 2);
  return 10.0 * std::log10(sum / std::max(n, 1) + 1e-20) - level(x, from, to);
}
// Two notes to and fro between string and wood at the body's own note.
inline double beating(float wolf, float note, float string = 2.0f) {
  const Stereo s = play({{kHand, 0.0f}, {kVibrato, 0.0f}, {kRoom, 0.0f}, {kSwell, 0.0f}, {kSympathy, 0.0f}, {kString, string}, {kWolf, wolf}}, {on(0.0, 1, note, 0.6f)}, 3.2);
  // The level in steps of 10 ms, and how much of it swings 3 to 8 times a second.
  std::vector<double> v;
  double mean = 0.0;
  for (double t = 1.0; t < 3.0; t += 0.01) v.push_back(rms(s.left, at(t), at(t + 0.02)));
  for (double x : v) mean += x / v.size();
  double most = 0.0;
  for (double hz = 3.0; hz <= 8.0; hz += 0.25) {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < v.size(); ++i) {
      const double w = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / v.size());
      re += w * (v[i] / mean - 1.0) * std::cos(2.0 * M_PI * hz * i * 0.01);
      im += w * (v[i] / mean - 1.0) * std::sin(2.0 * M_PI * hz * i * 0.01);
    }
    most = std::max(most, 4.0 * std::sqrt(re * re + im * im) / v.size());
  }
  return most;
}
inline double difference(const std::vector<float>& a, const std::vector<float>& b) {
  double most = 0.0;
  for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) most = std::max(most, std::fabs(static_cast<double>(a[i]) - b[i]));
  return most;
}

// A jump in the wave, against what the same music does where nothing happens.
inline double jolt(const std::vector<float>& x, double from, double to) {
  double most = 0.0;
  for (size_t i = at(from) + 2; i < at(to) && i < x.size(); ++i) most = std::max(most, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  return most;
}

}  // namespace bowed_measure
