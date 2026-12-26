// Native harness for Two Gates (cpp/devices/two-gates). The conformance pass
// covers silence, many keys, absurd values and other sample rates; the rest
// measures the folder, the gate, how the oscillators bend each other, which
// key each of them has, the pulse and the row, what a finger does to one note,
// and the faults instruments have had before.

#include "../devices/two-gates/two_gates.h"
#include <initializer_list>
#include "support/test_kit.h"

using namespace testkit;
using livemix::TwoGates;
namespace p = livemix::two_gates;
using Wave = std::vector<float>;
static TwoGates device;
static const float kRate = 48000.0f;
static char label[240];

struct Setting { int id; float value; };
using Settings = std::initializer_list<Setting>;
static void set(Settings settings) { for (const Setting& s : settings) device.set_param(s.id, s.value); }
template <typename... Values>
static void check(bool good, const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values..., 0);
  EXPECT(good, label);
}
static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate + 0.5); }
static float key_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static Wave mono(const Stereo& s) {
  Wave out(s.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = 0.5f * (s.left[i] + s.right[i]);
  return out;
}
static Stereo both(double seconds) { return render(device, static_cast<float>(seconds), kRate); }
static Wave go(double seconds) { return mono(both(seconds)); }
// The two gates apart again: the first stands a little left, the second right.
static Wave only(const Stereo& s, int which) {
  const Wave &a = which == 0 ? s.left : s.right, &b = which == 0 ? s.right : s.left; Wave out(s.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = (0.8f * a[i] - 0.6f * b[i]) / 0.28f;
  return out;
}
// Two bare sines with nothing by chance, and a gate that only moves the level.
static void bare(Settings settings, float rate = kRate) {
  device.init(rate);
  set({{p::kShape, 0.0f}, {p::kFold, 0.0f}, {p::kFoldMotion, 0.0f}, {p::kTune2, 0.0f}, {p::kLevel2, 0.0f}, {p::kMemory, 0.2f},
       {p::kBend, 0.0f}, {p::kChance, 0.0f}, {p::kDrift, 0.0f}, {p::kSpring, 0.0f}, {p::kGate, 0.0f}, {p::kSecond, 0.0f}});
  set(settings);
}
// The same, open for as long as a key is down.
static void open(Settings settings, float rate = kRate) { bare({{p::kPlay, 1.0f}, {p::kGate, 1.0f}}, rate); set(settings); }
static Wave note(float hz, float gain, double seconds, int id = 1) {
  device.note_on(id, hz, gain);
  return go(seconds);
}
static double line(const Wave& x, double hz, double from, double to, double rate = kRate) { return db(tone_level(x, hz, rate, at(from, rate), at(to, rate))); }
// In cents.
static double off_by(const Wave& x, double hz, double from, double to, double rate = kRate) {
  double best = 0.0, most = -1.0, span = 60.0;
  for (int pass = 0; pass < 4; ++pass, span /= 8.0) {
    const double middle = best;
    for (int k = -12; k <= 12; ++k) {
      const double c = middle + span * k / 12.0, level = tone_level(x, hz * std::exp2(c / 1200.0), rate, at(from, rate), at(to, rate));
      if (level > most) most = level, best = c;
    }
  }
  return best;
}
static double centre(const Wave& x, double from, double to, double rate = kRate) {
  double slope = 0.0, power = 0.0;
  for (size_t i = at(from, rate) + 1; i < at(to, rate) && i < x.size(); ++i) {
    const double d = x[i] - x[i - 1];
    slope += d * d, power += static_cast<double>(x[i]) * x[i];
  }
  return power > 0.0 ? std::sqrt(slope / power) * rate / (2.0 * kPi) : 0.0;
}
static double loud(const Wave& x, double from, double to) { return db(rms(x, at(from), at(to))); }
// How long after `from` the level has fallen by `by` dB.
static double falls(const Wave& x, double from, double by) {
  const double start = loud(x, from, from + 0.01);
  for (double t = from; t + 0.01 < x.size() / kRate; t += 0.002) if (loud(x, t, t + 0.01) < start - by) return t - from;
  return 1.0e9;
}
// The sharpest corner of a stretch: the fourth difference, in which a smooth
// tone all but vanishes and a step does not.
static double corner(const Wave& x, double from, double to) {
  double worst = 0.0;
  for (size_t i = at(from) + 4; i < at(to) && i < x.size(); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 4.0 * x[i - 1] + 6.0 * x[i - 2] - 4.0 * x[i - 3] + x[i - 4]));
  }
  return worst;
}
// The strongest line under 20 kHz that is no multiple of `hz`, against the
// strongest there is. Through a window whose own sides lie 92 dB down.
static double strays(const Wave& x, double hz) {
  const size_t from = at(0.5), size = 12000;
  double top = 0.0, worst = 0.0; Wave seen(size);
  for (size_t i = 0; i < size; ++i) {
    const double t = 2.0 * kPi * i / size;
    seen[i] = static_cast<float>(x[from + i] * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2.0 * t) - 0.01168 * std::cos(3.0 * t)));
  }
  for (double q = 100.0; q < 20000.0; q += 25.0) {
    double re = 0.0, im = 0.0, c = 1.0, s = 0.0; const double dc = std::cos(2.0 * kPi * q / kRate), ds = std::sin(2.0 * kPi * q / kRate);
    for (float v : seen) {
      re += v * c, im += v * s;
      const double next = c * dc - s * ds;
      s = c * ds + s * dc, c = next;
    }
    const double level = std::sqrt(re * re + im * im);
    top = std::max(top, level);
    if (std::fabs(q - hz * std::round(q / hz)) > 30.0) worst = std::max(worst, level);
  }
  return db(worst / top);
}

static void conformance() {
  Conformance spec;
  spec.name = "two-gates"; spec.num_params = p::kNumParams; spec.mins = p::kParamMin; spec.maxs = p::kParamMax;
  spec.defaults = p::kParamDefault; spec.tail_seconds = 14.0f; spec.max_peak = 1.01f;
  check_instrument(device, spec, kRate);
}
// --- the folder ----------------------------------------------------------------------------------
static void folds() {
  // Every overtone comes in after the one before it, and Fold is heard over its whole range.
  double came[10] = {}, before = 0.0;
  for (int f = 0; f <= 25; ++f) {
    open({{p::kFold, f / 25.0f}}); const Wave x = note(220.0f, 0.7f, 0.5); double over[10];
    for (int k = 2; k < 10; ++k) {
      over[k] = line(x, 220.0 * k, 0.25, 0.5) - line(x, 220.0, 0.25, 0.5);
      if (came[k] == 0.0 && over[k] > -34.0) came[k] = 0.001 + f / 25.0;
    }
    const double now = centre(x, 0.25, 0.5);
    if (f == 0) check(over[2] < -90.0 && over[3] < -40.0, "Fold at none is a sine: %.0f and %.0f dB", over[2], over[3]);
    if (f % 5 == 0 && f > 0) check(now > 1.06 * before, "Fold is heard over its whole range: %.0f Hz after %.0f", now, before);
    if (f % 5 == 0) before = now;
    // The corners are round: past the last fold every overtone is far under the one before it.
    for (int k = 5; f == 7 && k < 9; ++k) check(over[k] < over[k - 1] - 4.0, "folded once, overtone %d is at %.0f dB after %.0f", k, over[k], over[k - 1]);
  }
  for (int k = 4; k < 10; ++k) check(came[k] >= came[k - 2] && came[k] > 0.0, "overtone %d comes in at Fold %.2f, after %.2f", k, came[k], came[k - 2]);
  check(came[9] > came[2] + 0.2, "the overtones come one after another");
  // Nothing folds back, up to C7 with everything driven.
  for (float hz : {262.0f, 1046.5f, 2093.0f}) {
    for (float bend : {0.0f, 0.5f, 1.0f}) {
      open({{p::kFold, 1.0f}, {p::kTune2, 12.0f}, {p::kBend, bend}}); const double stray = strays(note(hz, 1.0f, 0.8), hz);
      check(stray < -70.0, "at %.0f Hz, bent by %.1f, what is no partial is at %.1f dB", static_cast<double>(hz), static_cast<double>(bend), stray);
    }
  }
  for (float wave : {1.0f, 2.0f}) {
    open({{p::kWave, wave}, {p::kShape, 1.0f}}); const double stray = strays(note(2093.0f, 1.0f, 0.8), 2093.0);
    check(stray < -70.0, "wave %.0f at C7: what is no partial is at %.1f dB", static_cast<double>(wave), stray);
  }
  // Each wave beside the folded sine has its own ladder of overtones.
  double third[3], second[3];
  for (int w = 0; w < 3; ++w) {
    open({{p::kWave, static_cast<float>(w)}, {p::kShape, 1.0f}}); const Wave x = note(220.0f, 0.7f, 0.5);
    third[w] = line(x, 660.0, 0.25, 0.5) - line(x, 220.0, 0.25, 0.5), second[w] = line(x, 440.0, 0.25, 0.5) - line(x, 220.0, 0.25, 0.5);
  }
  check(third[0] < -18.0 && third[1] > -14.0 && second[1] < -50.0 && second[2] > -8.0, "triangle %.1f, square %.1f, pulse %.1f dB", third[0], third[1], second[2]);
  // What a stroke does to Fold, both ways.
  double early[2], late[2];
  for (int way = 0; way < 2; ++way) {
    bare({{p::kFold, 0.35f}, {p::kFoldMotion, way == 0 ? 0.6f : -0.35f}, {p::kDecay, 1.0f}, {p::kMemory, 0.0f}});
    const Wave x = note(165.0f, 1.0f, 0.6);
    early[way] = centre(x, 0.005, 0.03), late[way] = centre(x, 0.3, 0.4);
  }
  check(early[0] > 1.4 * late[0] && late[1] > 1.3 * early[1], "a stroke opens the folds (%.0f to %.0f Hz) or they come later (%.0f to %.0f)", early[0], late[0], early[1], late[1]);
}
// --- the gate ------------------------------------------------------------------------------------
static void gates() {
  // The circuit alone: flat, then 12 dB an octave, with the corner where the light puts it.
  p::GateFilter filter;
  filter.init(96000.0f);
  auto passes = [&](double hz, float light, int kind) {
    filter.reset();
    const p::GateFilter::Setting setting = p::GateFilter::setting(kind);
    Wave x = sine(static_cast<float>(hz), 0.3f, 96000.0f);
    for (float& v : x) v = filter.process(v, light, setting);
    return db(tone_level(x, hz, 96000.0, 9600, 28800));
  };
  const double four = passes(4.0 * 606.0, 0.05f, 1), eight = passes(8.0 * 606.0, 0.05f, 1);
  check(std::fabs(passes(60.0, 0.05f, 1)) < 0.3 && std::fabs(passes(606.0, 0.05f, 1) - 0.55) < 0.6, "the corner is at 606 Hz in a twentieth of full light");
  check(four - eight > 11.0 && four - eight < 12.6, "%.1f dB an octave", four - eight);
  check(std::fabs(passes(4000.0, 0.1f, 0) - passes(100.0, 0.1f, 0)) < 1.0 && passes(100.0, 0.02f, 0) < -20.0, "Level moves the level alone");
  check(passes(100.0, 0.02f, 2) < passes(100.0, 0.02f, 1) - 6.0, "Both moves the level as well");
  // A longer light, or a brighter one, leaves the gate glowing for longer.
  auto fall = [&](float hold, float gain, float memory) {
    bare({{p::kHold, hold}, {p::kDecay, 0.03f}, {p::kMemory, memory}});
    return 1000.0 * falls(note(330.0f, gain, 2.5 + hold), hold + 0.002, 40.0);
  };
  const double brief = fall(0.003f, 0.8f, 0.5f), lit = fall(0.3f, 0.8f, 0.5f), dim = fall(0.02f, 0.15f, 0.5f), bright = fall(0.02f, 1.0f, 0.5f);
  check(lit > 1.4 * brief, "after 300 ms of light the gate falls 40 dB in %.0f ms, after 3 ms in %.0f", lit, brief);
  check(bright > 1.05 * dim, "after a bright light in %.0f ms, a dim one %.0f", bright, dim);
  check(fall(0.1f, 0.8f, 1.0f) > 3.0 * fall(0.1f, 0.8f, 0.0f), "Memory makes the fall longer");
  // The fall has two parts: fast, then slow.
  bare({{p::kHold, 0.05f}, {p::kDecay, 0.03f}, {p::kMemory, 0.5f}}); Wave x = note(440.0f, 0.8f, 1.0);
  const double fast = (loud(x, 0.055, 0.065) - loud(x, 0.075, 0.085)) / 0.02, slow = (loud(x, 0.25, 0.26) - loud(x, 0.35, 0.36)) / 0.1;
  check(fast > 3.0 * slow && slow > 10.0, "falls by %.0f dB a second at first, %.0f later", fast, slow);
  // It takes the top away as it closes: what is folded gets softer with the note.
  for (float kind : {1.0f, 2.0f}) {
    bare({{p::kGate, kind}, {p::kFold, 0.8f}, {p::kDecay, 0.8f}}); x = note(110.0f, 0.8f, 0.8); double last = 0.0;
    for (double t : {0.1, 0.2, 0.25}) {
      double top = 0.0;
      for (int k = 14; k < 40; ++k) top += std::pow(tone_level(x, 110.0 * k, kRate, at(t), at(t + 0.05)), 2.0);
      const double now = 0.5 * db(top) - loud(x, t, t + 0.05);
      check(now < last - 3.0, "in gate %.0f what is over 1.5 kHz in a folded note is at %.1f dB of it after %.1f", static_cast<double>(kind), now, last);
      last = now;
    }
  }
  // Strokes that follow each other fast get brighter, at the defaults as they stand, and slow ones hardly.
  double warmed[2];
  for (int k = 0; k < 2; ++k) {
    device.init(kRate); set({{p::kChance, 0.0f}, {p::kDrift, 0.0f}, {p::kSpring, 0.0f}}); double top[2] = {};
    for (int n = 0; n < 4; ++n) x = note(220.0f, 0.4f, k == 0 ? 0.1 : 4.0), top[n > 0] = 10.0 * std::log10(energy_above(x, 900.0, kRate, at(0.002), at(0.06))) + loud(x, 0.002, 0.06);
    warmed[k] = top[1] - top[0];
  }
  check(warmed[0] > 3.0 && warmed[1] < 0.5 * warmed[0], "a fourth stroke 100 ms after the last has %.1f dB more above 900 Hz, 4 s after it %.1f", warmed[0], warmed[1]);
  // Attack and Decay are the times they say.
  bare({{p::kAttack, 0.5f}}); x = note(440.0f, 0.8f, 1.0);
  check(loud(x, 0.05, 0.07) < loud(x, 0.45, 0.47) - 12.0, "Attack swells");
  double ends[2];
  for (int k = 0; k < 2; ++k) {
    bare({{p::kDecay, k == 0 ? 0.5f : 2.0f}});
    ends[k] = 1000.0 * falls(note(440.0f, 0.8f, 4.0), 0.01, 30.0);
  }
  check(ends[1] > 2.5 * ends[0] && ends[1] < 5.0 * ends[0], "Decay four times as long falls in %.0f ms, not %.0f", ends[1], ends[0]);
}
// --- the two of them -----------------------------------------------------------------------------
static void bends() {
  // Ring: the sum and the difference, and neither of the two. A fifth apart: 300 and 450 Hz.
  open({{p::kTune2, 7.01955f}, {p::kRing, 1.0f}}); Wave x = note(300.0f, 0.7f, 1.0); const double under = line(x, 150.0, 0.3, 0.9);
  check(under > loud(x, 0.3, 0.9) - 2.0 && under < loud(x, 0.3, 0.9) + 1.0 && std::fabs(loud(x, 0.3, 0.9) + 20.5) < 3.0, "Ring keeps the level: %.1f, the sum %.1f", loud(x, 0.3, 0.9), under);
  check(under > -40.0 && std::fabs(under - line(x, 750.0, 0.3, 0.9)) < 1.5 && line(x, 300.0, 0.3, 0.9) < under - 50.0, "Ring gives sum and difference in place of the note");
  // Bend: pairs on both sides, a second's pitch apart, more of them the further. And the first bends the second in return.
  double sides[2], back[2];
  for (int k = 0; k < 2; ++k) {
    open({{p::kTune2, -12.0f}, {p::kBend, k == 0 ? 0.25f : 0.7f}}); x = note(1000.0f, 0.7f, 1.0);
    sides[k] = line(x, 2500.0, 0.3, 0.9);
    check(line(x, 500.0, 0.3, 0.9) > -55.0 && line(x, 1500.0, 0.3, 0.9) > -55.0 && line(x, 1250.0, 0.3, 0.9) < -90.0, "Bend has lines at the sum and the difference");
    open({{p::kTune2, -12.0f}, {p::kLevel2, 1.0f}, {p::kBack, static_cast<float>(k)}}); device.note_on(1, 1000.0f, 0.7f);
    back[k] = line(only(both(1.0), 1), 1500.0, 0.3, 0.9);
  }
  check(sides[1] > sides[0] + 25.0, "a deeper Bend reaches further");
  check(back[1] > back[0] + 20.0, "Bend Back puts %.0f dB more beside the second", back[1] - back[0]);
  // A slow second is vibrato of the depth and the speed it is set to, and no change of pitch over a turn.
  open({{p::kSecond, 3.0f}, {p::kTune2, 8.0f}, {p::kBend, 0.3f}}); x = note(440.0f, 0.7f, 2.0);
  double high = 0.0, low = 1.0e9, crossed = -1.0, last = 440.0; int turns = 0, seen = 0;
  for (size_t i = 1; i < x.size(); ++i) {
    if (!(x[i - 1] < 0.0f && x[i] >= 0.0f)) continue;
    const double now = static_cast<double>(i) - x[i] / (x[i] - x[i - 1]), hz = kRate / (now - crossed); crossed = now;
    if (++seen < 50) continue;
    high = std::max(high, hz), low = std::min(low, hz);
    turns += last < 440.0 && hz >= 440.0, last = hz;
  }
  check(std::fabs(high / 440.0 - 1.082) < 0.006 && std::fabs(low / 440.0 - 0.918) < 0.006, "vibrato between %.1f and %.1f Hz", low, high);
  check(turns >= 6 && turns <= 8, "four turns a second: %d", turns);
  open({{p::kSecond, 3.0f}, {p::kTune2, 8.0f}, {p::kRing, 0.5f}, {p::kLevel2, 1.0f}}); x = note(440.0f, 0.7f, 1.6);
  auto level = [&](double hz) { return line(x, hz, 0.25, 1.25); };
  check(std::fabs(level(444.0) - level(436.0)) < 0.5 && level(444.0) > level(440.0) - 6.0 && level(4.0) < -80.0, "slow, Ring is a tremolo and the second is not heard itself");
  // Nothing drifts by rounding: after a minute the two stand to each other as when the hand came to rest.
  open({{p::kTune2, 12.0f}, {p::kLevel2, 1.0f}, {p::kBend, 0.5f}, {p::kBack, 0.5f}});
  auto apart = [&](const Wave& y, double seconds) {
    const size_t a = at(seconds), b = at(seconds + 1.0);
    const double turn = 2.0 * tone_phase(y, 333.0, kRate, a, b) - tone_phase(y, 666.0, kRate, a, b);
    return turn - 2.0 * kPi * std::round(turn / (2.0 * kPi));
  };
  note(333.0f, 0.7f, 25.0); x = go(2.0); go(60.0); const Wave y = go(1.5);
  check(std::fabs(apart(y, 0.2) - apart(x, 0.5)) < 0.01 && std::fabs(off_by(y, 333.0, 0.2, 1.2)) < 0.1 && std::fabs(off_by(x, 333.0, 0.5, 1.5)) < 0.1,
        "locked after a minute: %.4f and %.4f of a turn", apart(y, 0.2), apart(x, 0.5));
}
// --- the hand ------------------------------------------------------------------------------------
// What each of the two sounds over the next stretch, as one of the notes 1 to 4 (0: silent).
static const float kNotes[5] = {0.0f, 200.0f, 290.0f, 410.0f, 610.0f};
static int sounds(const Stereo& s, int which) {
  const Wave x = only(s, which); int of = 0; double most = 1.0e-3;
  for (int n = 1; n < 5; ++n) {
    const double level = tone_level(x, kNotes[n], kRate);
    if (level > most) most = level, of = n;
  }
  return of;
}
static void two_players() {
  struct Move { int note; bool down; int first, second; };
  auto plays = [&](const char* what, std::initializer_list<Move> moves) {
    open({{p::kSecond, 1.0f}, {p::kLevel2, 1.0f}, {p::kDecay, 0.03f}, {p::kMemory, 0.0f}, {p::kGate, 0.0f}}); int step = 0;
    for (const Move& m : moves) {
      ++step;
      if (m.down) device.note_on(m.note, kNotes[m.note], 0.7f);
      else device.note_off(m.note);
      go(0.15); const Stereo s = both(0.15);
      const int first = sounds(s, 0), second = sounds(s, 1);
      check(first == m.first && second == m.second, "%s, move %d: the first has note %d, not %d, the second %d, not %d", what, step, first, m.first, second, m.second);
    }
  };
  // Two keys, both ways round, let go both ways round. One key has both.
  plays("low then high", {{1, true, 1, 1}, {3, true, 1, 3}, {3, false, 1, 0}, {1, false, 0, 0}});
  plays("low then high, low up", {{1, true, 1, 1}, {3, true, 1, 3}, {1, false, 0, 3}, {2, true, 2, 3}, {4, true, 2, 4}});
  plays("high then low", {{3, true, 3, 3}, {1, true, 1, 3}, {3, false, 1, 0}, {1, false, 0, 0}});
  plays("high then low, low up", {{3, true, 3, 3}, {1, true, 1, 3}, {1, false, 0, 3}});
  // Three keys in all six orders: the third takes the one nearer to it, and the key that waits comes back.
  plays("1 2 3", {{1, true, 1, 1}, {2, true, 1, 2}, {3, true, 1, 3}, {3, false, 1, 2}});
  plays("1 3 2", {{1, true, 1, 1}, {3, true, 1, 3}, {2, true, 1, 2}, {2, false, 1, 3}});
  plays("2 1 3", {{2, true, 2, 2}, {1, true, 1, 2}, {3, true, 1, 3}, {1, false, 2, 3}});
  plays("2 3 1", {{2, true, 2, 2}, {3, true, 2, 3}, {1, true, 1, 3}, {3, false, 1, 2}});
  plays("3 1 2", {{3, true, 3, 3}, {1, true, 1, 3}, {2, true, 1, 2}, {1, false, 2, 3}});
  plays("3 2 1", {{3, true, 3, 3}, {2, true, 2, 3}, {1, true, 1, 3}, {1, false, 2, 3}});
  plays("a tune over a bass", {{1, true, 1, 1}, {3, true, 1, 3}, {4, true, 1, 4}, {3, false, 1, 4}, {2, true, 2, 4}, {4, false, 1, 2}, {1, false, 0, 2}});
  // On a key of its own the second is in tune with that key, whatever Tune 2 says; while they share one it is not.
  open({{p::kSecond, 1.0f}, {p::kLevel2, 1.0f}, {p::kTune2, 7.0f}, {p::kDecay, 3.0f}}); device.note_on(1, 200.0f, 0.7f);
  const double shared = off_by(only(both(0.6), 1), 200.0 * std::exp2(7.0 / 12.0), 0.2, 0.6); device.note_on(2, 430.0f, 0.7f);
  check(std::fabs(shared) < 1.0 && std::fabs(off_by(only(both(0.6), 1), 430.0, 0.2, 0.6)) < 1.0, "the second is in tune with its key");
  // A gate that falls keeps its note though the other one goes on.
  device.note_off(2); const Wave falling = only(both(0.5), 1);
  check(line(falling, 430.0, 0.05, 0.3) > line(falling, 200.0, 0.05, 0.3) + 30.0, "a falling gate keeps its note");
  // The difference of two keys is no part of the chord: at the defaults it is far under it, and Bend can still bring it.
  double under[2];
  for (int k = 0; k < 2; ++k) {
    device.init(kRate); set({{p::kPlay, 1.0f}, {p::kChance, 0.0f}, {p::kDrift, 0.0f}, {p::kSpring, 0.0f}});
    if (k == 1) device.set_param(p::kBend, 1.0f);
    device.note_on(1, 200.0f, 0.7f); const Wave two = note(290.0f, 0.7f, 0.8, 2); under[k] = line(two, 90.0, 0.2, 0.8) - line(two, 200.0, 0.2, 0.8);
  }
  check(under[0] < -16.0 && under[1] > under[0] + 6.0, "between two keys their difference is at %.0f dB, with Bend up at %.0f", under[0], under[1]);
  // A struck gate rings on the note it was struck on, though another key that is still down gets its oscillator back.
  bare({{p::kSecond, 1.0f}, {p::kDecay, 6.0f}}); note(200.0f, 0.7f, 0.1); note(430.0f, 0.7f, 0.1, 2); note(380.0f, 0.7f, 0.1, 3); device.note_off(3);
  const Wave rings = only(both(0.5), 1);
  check(line(rings, 380.0, 0.05, 0.5) > line(rings, 430.0, 0.05, 0.5) + 30.0, "no key that comes back moves a struck note");
  // Glide: half way there after a while, and there in the end.
  open({{p::kGlide, 0.8f}}); note(200.0f, 0.7f, 0.3); const Wave x = note(400.0f, 0.7f, 2.5, 2);
  const double early = dominant_frequency(x, kRate, 150.0, 500.0, at(0.08), at(0.14));
  check(early > 225.0 && early < 330.0 && std::fabs(off_by(x, 400.0, 2.0, 2.5)) < 1.0, "glides: %.0f Hz after a tenth of a second", early);
  // Second switched under two held keys: the pair is dealt out as if the keys were struck now.
  open({{p::kSecond, 0.0f}, {p::kLevel2, 1.0f}, {p::kDecay, 3.0f}}); device.note_on(1, kNotes[1], 0.7f); device.note_on(3, kNotes[3], 0.7f); go(0.3);
  device.set_param(p::kSecond, 1.0f); go(0.2); const Stereo split = both(0.2);
  check(sounds(split, 0) == 1 && sounds(split, 1) == 3, "switched to a key of its own, the second has %d and the first %d", sounds(split, 1), sounds(split, 0));
  device.set_param(p::kSecond, 0.0f); go(0.2); const Stereo joined = both(0.2);
  check(sounds(joined, 0) == sounds(joined, 1), "switched back, both have one key: %d and %d", sounds(joined, 0), sounds(joined, 1));
}
// --- the pulse and the row -----------------------------------------------------------------------
static void steps() {
  // The pulse: four a beat at 120, to the sample from the first key, and alike while Chance is at none.
  auto pulse = [&](float chance, float decay) {
    bare({{p::kPlay, 2.0f}, {p::kRate, 120.0f}, {p::kSteps, 4.0f}, {p::kDecay, decay}, {p::kHold, 0.003f}, {p::kMemory, 0.0f}, {p::kFold, chance}, {p::kChance, chance}});
    return note(400.0f, 0.7f, 2.0);
  };
  auto spread = [&](const Wave& y, double length = 0.1) {
    double least = 1.0e9, most = -1.0e9;
    for (int k = 2; k < 16; ++k) {
      const double level = loud(y, 0.125 * k, 0.125 * k + length);
      least = std::min(least, level), most = std::max(most, level);
    }
    return most - least;
  };
  Wave x = pulse(0.0f, 0.03f); int hits = 0; double low = 1.0e-6, last = -1.0, apart = 0.0;
  for (double t = 0.0; t + 0.004 < 2.0; t += 0.002) {
    const double now = rms(x, at(t), at(t + 0.004)) + 1.0e-6;
    if (now > 2.5 * low && t - last > 0.06) {
      if (hits++ > 0) apart = std::max(apart, std::fabs(t - last - 0.125));
      last = t;
    }
    low = now < low || t - last < 0.06 ? now : low * 1.02;
  }
  check(hits == 16 && apart < 0.005 && spread(x) < 0.3, "a pulse of 16 strokes in two seconds: %d, alike within %.2f dB", hits, spread(x));
  x = pulse(1.0f, 0.08f);
  check(spread(x, 0.008) > 3.0, "Chance: the strokes set in %.1f dB apart", spread(x, 0.008));
  check(spread(x) > 5.0 && x == pulse(1.0f, 0.08f), "Chance: strokes %.1f dB apart, the same again after a new start", spread(x));
  // Five steps through three keys, the order of each row, and the sixth is the first again.
  const float keys[3] = {200.0f, 300.0f, 450.0f};
  const float orders[5][5] = {{200, 300, 450, 400, 600}, {200, 0, 300, 300, 0}, {200, 0, 450, 200, 200}, {200, 450, 300, 400, 400}, {900, 400, 300, 0, 0}};
  for (int row = 0; row < 5; ++row) {
    open({{p::kPlay, 3.0f}, {p::kRow, static_cast<float>(row)}, {p::kRate, 60.0f}, {p::kSteps, 3.0f}, {p::kDecay, 0.05f}, {p::kHold, row == 3 ? 1.6f : 0.1f}, {p::kMemory, 0.0f}, {p::kGate, 0.0f}});
    for (int k = 0; k < 3; ++k) device.note_on(k, keys[(k + 1) % 3], 0.8f);
    x = go(10.0 / 3.0);
    for (int step = 0; step < 10; ++step) {
      const double from = step / 3.0 + 0.05, to = from + 0.09;
      const float hz = orders[row][step % 5];
      if (hz == 0.0f) {
        check(loud(x, from + 0.1, to + 0.1) < -60.0, "row %d, step %d rests", row, step);
        continue;
      }
      const double own = line(x, hz, from, to); double other = -200.0;
      for (float q : {200.0f, 300.0f, 450.0f, 400.0f, 600.0f, 900.0f}) other = q == hz ? other : std::max(other, line(x, q, from, to));
      check(own > other + 6.0 && own > -50.0, "row %d, step %d plays %.0f Hz: %.1f against %.1f", row, step, static_cast<double>(hz), own, other);
    }
  }
}
// --- one finger ----------------------------------------------------------------------------------
static void fingers() {
  // Told nothing, or told of a note that is not there, it plays bit for bit the same.
  Stereo told[2];
  for (int strange = 0; strange < 2; ++strange) {
    device.init(kRate); device.note_on(1, 220.0f, 0.7f);
    for (int axis = -1; strange && axis < 5; ++axis) device.note_finger(9, axis, 0.8f), device.note_finger(1, axis, std::nanf(""));
    told[strange] = both(1.0);
  }
  check(told[0].left == told[1].left && told[0].right == told[1].right, "no finger, no difference");
  // Bend: an octave up, an octave down, and back, in tune where it stops.
  open({{p::kFold, 0.2f}}); note(220.0f, 0.7f, 0.2);
  for (float to : {12.0f, -12.0f, 0.0f, 0.37f, 48.0f, -48.0f}) {
    for (int k = 1; k <= 20; ++k) device.note_finger(1, 0, to * k / 20.0f), go(0.005);
    check(std::fabs(off_by(go(0.8), 220.0 * std::exp2(to / 12.0), 0.1, 0.8)) < 3.0, "bent by %.2f it is in tune", static_cast<double>(to));
  }
  // One note of two is moved, and the other stays; and so is one that is let go and rings on.
  open({{p::kSecond, 1.0f}, {p::kDecay, 6.0f}}); note(200.0f, 0.7f, 0.0); note(430.0f, 0.7f, 0.2, 2);
  device.note_finger(2, 0, 3.0f); Stereo s = both(0.6);
  check(std::fabs(off_by(only(s, 1), 430.0 * std::exp2(0.25), 0.1, 0.6)) < 3.0 && std::fabs(off_by(only(s, 0), 200.0, 0.1, 0.6)) < 1.0, "one note of two bends");
  device.note_off(2); device.note_finger(2, 0, -2.0f);
  check(std::fabs(off_by(only(both(0.6), 1), 430.0 * std::exp2(-1.0 / 6.0), 0.1, 0.6)) < 3.0, "a note that falls bends too");
  // Press: louder and brighter, and it takes over without a jump.
  device.init(kRate); set({{p::kPlay, 1.0f}, {p::kSpring, 0.0f}, {p::kChance, 0.0f}, {p::kDrift, 0.0f}, {p::kFold, 0.3f}});
  Wave x = note(220.0f, 0.5f, 0.6); const double struck = loud(x, 0.4, 0.6);
  double level[3], bright[3], fold[3], sharp = corner(x, 0.3, 0.6);
  for (int n = 0; n < 3; ++n) {
    device.note_finger(1, 1, n == 0 ? 0.15f : 0.5f * n); x = go(0.6);
    level[n] = loud(x, 0.4, 0.6), bright[n] = centre(x, 0.4, 0.6);
    sharp = std::max(sharp, corner(x, 0.3, 0.6));
    check(corner(x, 0.0, 0.05) < 1.5 * sharp, "press %d does not click", n);
  }
  check(level[1] > level[0] + 3.0 && level[2] > level[1] + 2.0 && struck > level[0] && struck < level[2], "Press: %.1f, %.1f, %.1f dB around a stroke of %.1f", level[0], level[1], level[2], struck);
  check(bright[1] > 1.1 * bright[0] && bright[2] > 1.05 * bright[1], "Press: %.0f, %.0f, %.0f Hz", bright[0], bright[1], bright[2]);
  // It opens a gate that has gone dark under its key, and lets it fall when it is lifted.
  bare({}); note(220.0f, 0.7f, 5.0);
  check(peak(go(0.2)) == 0.0, "a struck gate goes dark under its key");
  device.note_finger(1, 1, 0.7f);
  check(loud(go(0.3), 0.1, 0.3) > -40.0, "pressing opens it");
  device.note_off(1); go(6.0);
  check(peak(go(0.2)) == 0.0, "and it goes out when the finger is gone");
  // A finger that only lies on a key it has struck changes nothing, and one that comes back under the same id brings nothing along.
  Wave same[4];
  for (int k = 0; k < 4; ++k) {
    device.init(kRate); device.note_on(1, 220.0f, 0.7f);
    if (k == 1) device.note_finger(1, 1, 0.2f);
    if (k > 1) device.note_finger(1, 0, 12.0f), go(0.2), device.note_off(1), go(0.02), device.note_on(k - 1, 220.0f, 0.7f);
    same[k] = go(0.5);
  }
  check(same[0] == same[1], "a resting finger leaves a struck note as it is"); check(same[2] == same[3], "a note under an old id starts at rest");
  // Slide moves Fold about its knob.
  for (int n = 0; n < 3; ++n) {
    open({{p::kFold, 0.4f}}); device.note_on(1, 220.0f, 0.7f);
    if (n != 1) device.note_finger(1, 2, 0.5f * n);
    fold[n] = centre(go(0.6), 0.3, 0.6);
  }
  check(fold[1] > 1.3 * fold[0] && fold[2] > 1.3 * fold[1], "Slide folds: %.0f, %.0f, %.0f Hz", fold[0], fold[1], fold[2]);
  // 200 steps a second make no zipper.
  open({{p::kFold, 0.3f}}); note(220.0f, 0.7f, 0.3); Wave moved;
  for (int k = 0; k < 200; ++k) {
    device.note_finger(1, 0, 4.0f * std::sin(0.05f * k)), device.note_finger(1, 1, 0.6f + 0.3f * std::sin(0.06f * k)), device.note_finger(1, 2, 0.5f + 0.4f * std::sin(0.04f * k));
    const Wave y = go(0.005);
    moved.insert(moved.end(), y.begin(), y.end());
  }
  check(energy_above(moved, 9000.0, kRate) < 2.0e-3, "a moving finger leaves no zipper: %.5f", energy_above(moved, 9000.0, kRate));
  // A thousand values of any kind, on two notes, held and let go.
  device.init(kRate); set({{p::kPlay, 1.0f}, {p::kBend, 0.7f}, {p::kBack, 0.7f}, {p::kFold, 0.8f}}); bool fine = true;
  for (int k = 0; k < 1000; ++k) {
    if (k % 50 == 0) device.note_on(k / 50 % 3, 110.0f * static_cast<float>(1 + k % 7), 0.8f);
    if (k % 70 == 60) device.note_off(k / 50 % 3);
    device.note_finger(k % 4, k % 3, 60.0f * white());
    s = both(0.004);
    fine = fine && finite(s.left) && peak(s.left) <= 1.0;
  }
  for (int id = 0; id < 4; ++id) device.note_off(id);
  go(14.0);
  check(fine && peak(go(0.3)) == 0.0, "a thousand random values stay finite and bounded and end in silence");
}
// --- faults instruments have had -----------------------------------------------------------------
static void clicks() {
  // Every knob thrown from end to end under a held note. The reference is the same patch
  // left alone at either end: what a jump adds must be no sharper than twice what is there.
  const Settings patch = {{p::kPlay, 1.0f}, {p::kDecay, 4.0f}, {p::kFold, 0.35f}, {p::kBend, 0.4f}, {p::kLevel2, 0.6f}, {p::kShape, 0.4f}, {p::kRing, 0.2f}, {p::kSpring, 0.1f}};
  for (int id = 0; id < p::kNumParams; ++id) {
    if (id == p::kPlay || id == p::kRow || id == p::kSteps) continue;  // these strike
    double quiet = 0.0, thrown = 0.0;
    for (int pass = 0; pass < 2; ++pass) {
      device.init(kRate); set(patch); device.set_param(id, p::kParamMin[id]); note(196.0f, 0.6f, 0.5);
      for (int k = 0; k < 6; ++k) {
        if (pass == 1) device.set_param(id, k % 2 == 0 ? p::kParamMax[id] : p::kParamMin[id]);
        const Wave x = go(0.15);
        if (pass == 1) thrown = std::max(thrown, corner(x, 0.0, 0.03));
        quiet = std::max(quiet, corner(x, pass == 1 ? 0.1 : 0.0, 0.15));
      }
    }
    check(thrown < 2.0 * quiet + 2.0e-4, "knob %d thrown clicks: %.5f against %.5f", id, thrown, quiet);
  }
  // Switches between their choices, each to each.
  for (int id : {static_cast<int>(p::kWave), static_cast<int>(p::kSecond), static_cast<int>(p::kGate)}) {
    double quiet = 0.0, thrown = 0.0; device.init(kRate); set(patch); note(196.0f, 0.6f, 0.0); note(330.0f, 0.6f, 0.5, 2);
    const int count = static_cast<int>(p::kParamMax[id]) + 1;
    for (int k = 0; k < count * count; ++k) {
      device.set_param(id, static_cast<float>(k / count));
      quiet = std::max(quiet, corner(go(0.2), 0.1, 0.2));
      device.set_param(id, static_cast<float>(k % count)); const Wave x = go(0.2);
      thrown = std::max(thrown, corner(x, 0.0, 0.05)), quiet = std::max(quiet, corner(x, 0.1, 0.2));
    }
    check(thrown < 2.0 * quiet, "switch %d clicks: %.5f against %.5f", id, thrown, quiet);
  }
  // A key struck again, and one taken over: the moment of the stroke is no sharper than what sounds before it and after it.
  device.init(kRate); set({{p::kSpring, 0.0f}, {p::kChance, 0.0f}}); double before = 0.0;
  for (int k = 0; k < 15; ++k) {
    const Wave x = note(147.0f * static_cast<float>(1 + k % 3), 0.8f, 0.02 + 0.007 * k, k % 4); const double now = corner(x, 0.0, 0.003), after = corner(x, 0.003, 0.02);
    check(now < 1.4 * std::max(before, after) + 5.0e-5, "stroke %d on what sounds clicks: %.5f, before it %.5f, after it %.5f", k, now, before, after);
    before = corner(x, 0.01 + 0.007 * k, 1.0);
  }
}

static void levels() {
  for (float midi : {36.0f, 48.0f, 60.0f, 72.0f, 84.0f}) {
    device.init(kRate); device.note_on(1, key_hz(midi), 0.7f); const Stereo s = both(0.8);
    const double top = db(std::max(peak(s.left), peak(s.right))); device.init(kRate); set({{p::kPlay, 1.0f}});
    const double off = off_by(note(key_hz(midi), 0.7f, 1.5), key_hz(midi), 0.4, 1.5);
    check(top > -24.0 && top < -10.0 && std::fabs(off) < 3.0, "key %.0f peaks at %.1f dBFS and is %.1f cents off at the defaults", static_cast<double>(midi), top, off);
  }
  device.init(kRate);
  for (int k = 0; k < 10; ++k) device.note_on(k, key_hz(40.0f + 5.0f * k), 1.0f);
  Stereo s = both(1.0);
  check(peak(s.left) < 0.5 && peak(s.right) < 0.5, "ten keys stay under the knee: %.2f", std::max(peak(s.left), peak(s.right)));
  // Touch moves the tone and not only the level.
  double heard[2], tone[2], tail[2], wander[2];
  for (int k = 0; k < 2; ++k) {
    device.init(kRate); const Wave x = note(220.0f, k == 0 ? 0.2f : 1.0f, 0.3);
    heard[k] = loud(x, 0.005, 0.06), tone[k] = centre(x, 0.005, 0.06);
  }
  check(heard[1] > heard[0] + 6.0 && tone[1] > 1.2 * tone[0], "touch: %.0f dB and %.0f Hz, %.0f dB and %.0f Hz", heard[0], tone[0], heard[1], tone[1]);
  // Drift moves the pitch and at none it does not.
  for (int k = 0; k < 2; ++k) {
    open({{p::kDrift, static_cast<float>(k)}}); const Wave x = note(440.0f, 0.7f, 8.0); double low = 1.0e9, high = -1.0e9;
    for (double t = 0.5; t < 7.5; t += 0.5) {
      const double c = off_by(x, 440.0, t, t + 0.4);
      low = std::min(low, c), high = std::max(high, c);
    }
    wander[k] = high - low;
  }
  check(wander[0] < 0.1 && wander[1] > 4.0 && wander[1] < 20.0, "Drift wanders over %.2f and %.1f cents", wander[0], wander[1]);
  // A held key is leant on and given way to; from one key to the next the pitch takes its time, and never twice the same.
  open({}); Wave held = note(220.0f, 0.7f, 6.0);
  const double early = loud(held, 0.15, 0.25), most = loud(held, 1.0, 1.3), late = loud(held, 5.5, 6.0);
  check(most > early + 2.0 && most > late + 1.5 && most < early + 7.0, "a held note goes from %.1f to %.1f and to %.1f dB", early, most, late);
  open({}); note(220.0f, 0.7f, 0.5, 9); double reached[3];
  for (int k = 0; k < 3; ++k) held = note(330.0f, 0.7f, 0.5, 1), reached[k] = dominant_frequency(held, kRate, 200.0, 400.0, at(0.008), at(0.03)), device.note_off(1), go(0.5);
  check(reached[0] < 326.0 && reached[0] > 225.0 && std::fabs(reached[0] - reached[1]) > 1.0 && std::fabs(reached[1] - reached[2]) > 1.0, "20 ms into a join it is at %.0f, %.0f, %.0f Hz", reached[0], reached[1], reached[2]);
  // The springs ring on behind the note, to both sides, and at none there is nothing of them.
  for (int k = 0; k < 2; ++k) {
    bare({{p::kSpring, static_cast<float>(k)}, {p::kDecay, 0.03f}, {p::kMemory, 0.0f}}); device.note_on(1, 330.0f, 0.8f);
    s = both(1.0);
    tail[k] = db(rms(s.left, at(0.5), at(0.8)));
  }
  check(tail[1] > -60.0 && tail[0] < -110.0 && correlation(s.left, s.right, at(0.5), at(0.8)) < 0.9, "the springs are at %.0f dB half a second on, and at %.0f without", tail[1], tail[0]);
}

static double differs(const Wave& a, const Wave& b) {
  double worst = a.size() == b.size() ? 0.0 : 1.0;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(a[i]) - b[i]));
  return worst;
}
static void sameness() {
  // The same whatever the block, across a silence and with the row running.
  Wave made[3];
  const int blocks[3] = {128, 1, 2048};
  for (int b = 0; b < 3; ++b) {
    auto play = [&](int samples) {
      const Wave x = render(device, static_cast<float>(samples) / kRate, kRate, blocks[b]).left;
      made[b].insert(made[b].end(), x.begin(), x.end());
    };
    device.init(kRate); set({{p::kChance, 0.6f}, {p::kMemory, 0.3f}}); device.note_on(1, 220.0f, 0.7f);
    play(6144);
    device.note_off(1);
    play(2048 * 170);
    if (b == 0) check(peak(made[0], made[0].size() - 2048) == 0.0, "it is silent in between");
    set({{p::kPlay, 3.0f}, {p::kFold, 0.6f}, {p::kVolume, -12.0f}}); device.note_on(1, 220.0f, 0.7f); device.note_on(2, 330.0f, 0.7f);
    play(2048 * 24);
  }
  check(differs(made[0], made[1]) == 0.0 && differs(made[0], made[2]) == 0.0, "blocks of 1, 128 and 2048 differ by %g and %g", differs(made[0], made[1]), differs(made[0], made[2]));
  // A knob moved in the silence is where it was put when the next note comes.
  Wave after[2];
  for (int silence = 0; silence < 2; ++silence) {
    device.init(kRate);
    if (silence == 1) note(220.0f, 0.7f, 0.1), device.note_off(1), go(14.0);
    set({{p::kFold, 0.9f}, {p::kVolume, -20.0f}, {p::kDrift, 0.0f}, {p::kChance, 0.0f}, {p::kSpring, 0.0f}});
    after[silence] = note(220.0f, 0.7f, 0.2);
  }
  check(differs(after[0], after[1]) < 1.0e-6, "a note after a silence has the knobs as they stand: %g", differs(after[0], after[1]));
  // One id at one pitch, at another, at the first again, and one key up: nothing is left.
  for (int how = 0; how < 4; ++how) {
    device.init(kRate); set({{p::kPlay, static_cast<float>(how)}, {p::kDecay, 0.3f}});
    for (float hz : {220.0f, 330.0f, 220.0f}) note(hz, 0.8f, 0.03, 5);
    device.note_off(5); go(12.0);
    check(peak(go(0.3)) == 0.0, "an id sent three times is let go once, way of playing %d", how);
  }
  // Other rates: in tune, as loud, as long.
  double fell[3], tone[3];
  const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
  for (int n = 0; n < 3; ++n) {
    const float rate = rates[n];
    open({{p::kFold, 0.4f}}, rate); device.note_on(1, 440.0f, 0.7f); Wave x = mono(render(device, 1.0f, rate));
    check(std::fabs(off_by(x, 440.0, 0.2, 1.0, rate)) < 0.5, "in tune at %.0f Hz", static_cast<double>(rate));
    tone[n] = centre(x, 0.5, 1.0, rate);
    device.init(rate); set({{p::kChance, 0.0f}, {p::kSpring, 0.0f}}); device.note_on(1, 440.0f, 0.7f); x = mono(render(device, 1.0f, rate));
    fell[n] = db(rms(x, at(0.25, rate), at(0.35, rate)) / rms(x, at(0.0, rate), at(0.05, rate)));
  }
  for (int k = 0; k < 3; k += 2) check(std::fabs(fell[k] - fell[1]) < 0.7 && std::fabs(tone[k] / tone[1] - 1.0) < 0.04, "the same at another rate: %.1f and %.1f dB, %.0f and %.0f Hz", fell[k], fell[1], tone[k], tone[1]);
}

int main() {
  folds(); gates(); bends(); two_players(); steps(); fingers(); clicks(); levels(); sameness(); conformance(); device.init(kRate);
  set({{p::kPlay, 1.0f}, {p::kWave, 2.0f}, {p::kShape, 0.5f}, {p::kFold, 0.7f}, {p::kBend, 0.5f}, {p::kBack, 0.4f}, {p::kSpring, 0.5f}});
  for (int k = 0; k < 8; ++k) device.note_on(k, key_hz(45.0f + 4.0f * k), 0.7f);
  report_cost("two-gates", 4.0f, kRate, [] { both(4.0); });
  return finish("two-gates");
}
