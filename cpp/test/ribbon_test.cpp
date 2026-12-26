// Native harness for Ribbon (cpp/devices/ribbon). The conformance pass covers
// silence, many keys, parameter abuse and other sample rates. The rest measures
// what the instrument is made of, in this order: the hands (the arm, how one note
// is joined to the next, how a finger that was lifted comes down, the roll, the
// other hand), the tone (waves, filter, warm input), the pedal and the strings,
// the keys, a player's own finger, and the faults instruments have had before.

#include "../devices/ribbon/ribbon.h"

#include <functional>
#include <initializer_list>

#include "support/test_kit.h"

using namespace testkit;
using livemix::Ribbon;
namespace p = livemix::ribbon;
static Ribbon device;
static const float kRate = 48000.0f;
static const int kTick = 16;  // samples between two looks of the hands at this rate
static char label[240];

struct Setting { int id; float value; };
static void set(std::initializer_list<Setting> settings) {
  for (const Setting& s : settings) device.set_param(s.id, s.value);
}
template <typename... Values>
static void check(bool good, const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values...);
  EXPECT(good, label);
}
static double cents(double hz, double reference) { return 1200.0 * std::log2(hz / reference); }
static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate); }
static float key_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static std::vector<float> mono(const Stereo& s) {
  std::vector<float> out(s.left.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = 0.5f * (s.left[i] + s.right[i]);
  return out;
}
static std::vector<float> go(double seconds) { return mono(render(device, static_cast<float>(seconds), kRate)); }
// A hand of stone, one soft oscillator, no pedal and nothing that rings.
static void bare(float rate = kRate) {
  device.init(rate);
  set({{p::kVibrato, 0.0f}, {p::kHand, 0.0f}, {p::kSettle, 1.0f}, {p::kStrings, 0.0f}, {p::kPedalMix, 0.0f},
       {p::kSecondLevel, 0.0f}, {p::kBend, 0.0f}, {p::kWarmth, 0.0f}, {p::kGrain, 0.0f}, {p::kResonance, 0.0f}});
}
// The pitch of the strongest line within half a semitone, in cents from `hz`.
static double off_by(const std::vector<float>& x, double hz, double from, double to, double rate = kRate) {
  double best = 0.0, most = -1.0, span = 48.0;
  for (int pass = 0; pass < 4; ++pass) {
    const double middle = best;
    for (int k = -12; k <= 12; ++k) {
      const double c = middle + span * k / 12.0, level = tone_level(x, hz * std::exp2(c / 1200.0), rate, at(from, rate), at(to, rate));
      if (level > most) most = level, best = c;
    }
    span /= 8.0;
  }
  return best;
}
static double line(const std::vector<float>& x, double hz, double from, double to) {
  return db(tone_level(x, hz, kRate, at(from), at(to)));
}
static double centre(const std::vector<float>& x, double from, double to) {
  double slope = 0.0, power = 0.0;
  for (size_t i = at(from) + 1; i < at(to); ++i) {
    const double d = x[i] - x[i - 1];
    slope += d * d, power += static_cast<double>(x[i]) * x[i];
  }
  return power > 0.0 ? std::sqrt(slope / power) * kRate / (2.0 * kPi) : 0.0;
}
// Where the finger stands, tick by tick, in cents from `hz`.
static std::vector<double> path(double seconds, double hz) {
  std::vector<double> out;
  for (size_t i = 0; i < at(seconds); i += kTick) {
    device.process(kTick);
    out.push_back(cents(std::max(device.meter(Ribbon::kMeterFinger), 1.0f), hz));
  }
  return out;
}
static double ticks(double seconds) { return seconds * kRate / kTick; }
static double middling(std::vector<double> v) {
  std::sort(v.begin(), v.end());
  return v.empty() ? 0.0 : v[v.size() / 2];
}
static double greatest(const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); }
static double least(const std::vector<double>& v) { return *std::min_element(v.begin(), v.end()); }

// --- the hands --------------------------------------------------------------

static void test_arm() {
  // The way there: smooth to its second difference, and longer for a longer way.
  double times[4];
  const float ways[4] = {1.0f, 7.0f, 12.0f, 36.0f};
  for (int i = 0; i < 4; ++i) {
    bare();
    device.set_param(p::kGlide, 0.4f);
    device.note_on(1, key_hz(48.0f), 0.7f);
    path(0.8, 1.0);
    device.note_on(2, key_hz(48.0f + ways[i]), 0.7f);
    const double way = 100.0 * ways[i];
    const std::vector<double> y = path(1.2, key_hz(48.0f));
    double began = 0.0, came = 0.0, back = 0.0, bend = 0.0, turn = 0.0;
    for (size_t k = 3; k < y.size(); ++k) {
      if (began == 0.0 && y[k] > 0.01 * way) began = static_cast<double>(k);
      if (came == 0.0 && y[k] > 0.99 * way) came = static_cast<double>(k);
      back = std::min(back, y[k] - y[k - 1]);
      const double now = y[k] - 2.0 * y[k - 1] + y[k - 2];
      bend = std::max(bend, std::fabs(now));
      turn = std::max(turn, std::fabs(now - (y[k - 1] - 2.0 * y[k - 2] + y[k - 3])));
    }
    times[i] = (came - began) / ticks(1.0);
    // Least jerk: 5.8 ways over the square of the time, and no corner in it.
    const double whole = ticks(p::reach_seconds(ways[i] / 12.0, 0.4));
    check(back > -0.01 && bend < 6.2 * way / (whole * whole) + 0.01 && turn < 66.0 * way / (whole * whole * whole) + 0.02,
          "the arm over %.0f keys is smooth (back %.3f, bend %.4f, turn %.5f ct)", ways[i], back, bend, turn);
  }
  check(times[0] > 0.04 && times[1] > 2.5 * times[0] && times[2] > 1.1 * times[1] && times[3] > 1.2 * times[2] && times[3] < 2.0 * times[2],
        "a longer way takes longer: %.3f %.3f %.3f %.3f s", times[0], times[1], times[2], times[3]);
  // Ten octaves without a step, also where a new key turns the arm round.
  bare();
  device.set_param(p::kGlide, 1.3f);
  device.note_on(1, 16.352f, 0.7f);
  path(0.3, 1.0);
  device.note_on(2, 16744.0f, 0.7f);
  std::vector<double> y = path(2.0, 16.352);
  device.note_on(3, 55.0f, 0.7f);
  const std::vector<double> z = path(4.5, 16.352);
  y.insert(y.end(), z.begin(), z.end());
  double most = 0.0, corner = 0.0;
  for (size_t k = 2; k < y.size(); ++k) {
    most = std::max(most, std::fabs(y[k] - y[k - 1]));
    corner = std::max(corner, std::fabs(y[k] - 2.0 * y[k - 1] + y[k - 2]));
  }
  check(greatest(y) > 6000.0 && most < 4.0 && corner < 0.02, "over the whole ribbon: up to %.0f ct, %.2f ct a tick, corner %.4f", greatest(y), most, corner);
  EXPECT_NEAR(y.back(), cents(55.0, 16.352), 0.5, "and it comes to its note");
}

static void test_settle() {
  // Past the note by a hair, then home. Told not to, it stays.
  double miss[3], rest[3];
  const float settles[3] = {0.0f, 0.5f, 1.0f};
  for (int i = 0; i < 3; ++i) {
    bare();
    device.set_param(p::kSettle, settles[i]);
    device.note_on(1, 220.0f, 0.7f);
    path(1.5, 1.0);
    device.note_on(2, 440.0f, 0.7f);
    const std::vector<double> y = path(1.6, 440.0);
    miss[i] = greatest(y);
    rest[i] = y.back();
  }
  check(miss[0] > 20.0 && miss[0] < 60.0 && miss[1] > 8.0 && miss[1] < 30.0 && miss[2] < 0.2, "past the note by %.1f, %.1f and %.1f ct", miss[0], miss[1], miss[2]);
  check(std::fabs(rest[0] - miss[0]) < 0.5 && std::fabs(rest[1]) < 0.2 && std::fabs(rest[2]) < 0.2, "at rest %.1f, %.1f and %.1f ct off", rest[0], rest[1], rest[2]);
  // In tune as it is delivered, but for the roll, all over the ribbon.
  for (float midi : {31.0f, 45.0f, 60.0f, 72.0f, 86.0f}) {
    device.init(kRate);
    device.set_param(p::kVibrato, 0.0f);
    device.note_on(1, key_hz(midi), 0.7f);
    path(1.0, 1.0);
    double sum = 0.0;
    for (double y : path(4.0, key_hz(midi))) sum += y / ticks(4.0);
    bare();
    device.note_on(1, key_hz(midi), 0.7f);
    const double heard = off_by(go(1.6), key_hz(midi), 0.4, 1.5);
    check(std::fabs(sum) < 3.0 && std::fabs(heard) < 1.0, "key %.0f: the hand is %.2f ct off, the note %.2f", midi, sum, heard);
  }
}

// A line as it is delivered, each key held a little into the next. For every
// join: the milliseconds of the middle half of the slide and of the way from a
// tenth to nine tenths, the share of that before half way, and how far the level
// falls for a moment. `held` is the length of a note.
struct Join { double half, whole, first, dip; };
static std::vector<Join> joins(std::initializer_list<int> steps, int count, double held) {
  device.init(kRate);
  set({{p::kStrings, 0.0f}, {p::kVibrato, 0.0f}, {p::kPedalMix, 0.0f}});
  std::vector<Join> out;
  float key = 64.0f;
  device.note_on(0, key_hz(key), 0.6f);
  std::vector<float> before = go(held);
  for (int i = 1; i <= count; ++i) {
    const float step = static_cast<float>(steps.begin()[static_cast<size_t>(i - 1) % steps.size()]), from = key;
    key += step;
    device.note_on(i, key_hz(key), i % 3 == 0 ? 0.7f : 0.55f);
    const double shares[5] = {0.1, 0.25, 0.5, 0.75, 0.9};
    double when[5] = {};
    std::vector<float> x;
    for (int t = 0; t < static_cast<int>(held * 1000.0); ++t) {
      if (t == 40) device.note_off(i - 1);
      const std::vector<float> part = go(0.001);
      x.insert(x.end(), part.begin(), part.end());
      const double share = cents(std::max(device.meter(Ribbon::kMeterFinger), 1.0f), key_hz(from)) / (100.0 * step);
      for (int k = 0; k < 5; ++k) when[k] = when[k] == 0.0 && share > shares[k] ? t + 1.0 : when[k];
    }
    double low = 0.0;
    const double stood = db(rms(before, before.size() - at(0.1)));
    for (double t = 0.0; t < 0.22; t += 0.01) low = std::min(low, db(rms(x, at(t), at(t + 0.025))) - stood);
    out.push_back({when[3] - when[1], when[4] - when[0], (when[2] - when[0]) / std::max(when[4] - when[0], 1.0), low});
    before = x;
  }
  return out;
}

// No two joins alike. The bounds are about what was measured of players of a
// bowed string: the middle half of a step takes 10 to 26 ms in the median and
// seldom over 40, the next one differs by 2.2 times and by 3 dB in how the level
// falls, and it leaves quickly and settles slowly.
static void test_joins() {
  for (double held : {0.24, 0.7}) {
    std::vector<double> half, first, dip, times_apart, dips_apart;
    int slow = 0, alike = 0;
    const std::vector<Join> near = joins({2, 1, -1, 2, 2, -2, 1, -2, -1, -2}, 60, held);
    for (size_t i = 0; i < near.size(); ++i) {
      half.push_back(near[i].half), first.push_back(near[i].first), dip.push_back(near[i].dip);
      if (i == 0) continue;
      const double longer = std::max(near[i].half, near[i - 1].half), shorter = std::max(std::min(near[i].half, near[i - 1].half), 1.0);
      times_apart.push_back(longer / shorter);
      dips_apart.push_back(std::fabs(near[i].dip - near[i - 1].dip));
      slow += near[i].half > 45.0 && near[i - 1].half > 45.0 ? 1 : 0;
      alike += times_apart.back() < 1.25 && dips_apart.back() < 1.0 ? 1 : 0;
    }
    check(middling(half) > 9.0 && middling(half) < 34.0 && least(half) > 1.0 && greatest(half) < 110.0, "notes of %.2f s: the middle half of a step takes %.0f ms (%.0f to %.0f)", held, middling(half), least(half), greatest(half));
    check(middling(times_apart) > 1.6 && middling(dips_apart) > 1.2, "notes of %.2f s: a join and the next differ %.2f times and by %.1f dB", held, middling(times_apart), middling(dips_apart));
    check(slow == 0 && alike <= 8, "notes of %.2f s: %d times two slow joins in a row, %d times two alike", held, slow, alike);
    check(middling(first) < 0.46, "notes of %.2f s: half way after %.2f of the time", held, middling(first));
    check(middling(dip) < (held > 0.5 ? -2.5 : -0.8) && middling(dip) > -8.0, "notes of %.2f s: the hand breathes by %.1f dB", held, middling(dip));
  }
  // A carried slide is never followed by another: the finger alone, on a long line.
  livemix::ribbon::Finger finger;
  livemix::kit::Rng rng;
  finger.reset();
  rng.seed(7u);
  std::vector<double> ways;
  for (int i = 0; i < 600; ++i) {
    finger.place(8.0, 1.0, rng);
    ways.push_back(finger.slide(8.0 + 1.0 / 6.0, 0.1, 1.0, 1.0, rng));
  }
  const double slow = 1.9 * middling(ways);
  int carried = 0, running = 0;
  for (size_t i = 1; i < ways.size(); ++i) {
    carried += ways[i] > slow ? 1 : 0;
    running += ways[i] > slow && ways[i - 1] > slow ? 1 : 0;
  }
  check(carried > 30 && carried < 120 && running == 0, "of 600 slides %d are carried, %d of them after another", carried, running);
  std::vector<double> half;
  for (const Join& join : joins({12, -12}, 16, 0.7)) half.push_back(join.half);
  check(middling(half) > 60.0 && middling(half) < 200.0 && greatest(half) / least(half) > 1.6, "the middle half of an octave takes %.0f ms (%.0f to %.0f)", middling(half), least(half), greatest(half));
}

// Quick notes with a gap between them are struck and not slid: the finger was
// lifted. Notes that touch are slid. What of the sound is on the way to a note?
static void test_detached() {
  const int keys[8] = {62, 65, 69, 67, 74, 69, 65, 64};
  double smeared[3], between[3];
  const double gaps[3] = {0.0, 0.035, 0.08};
  for (int g = 0; g < 3; ++g) {
    device.init(kRate);
    set({{p::kStrings, 0.0f}, {p::kVibrato, 0.0f}, {p::kPedalMix, 0.0f}});
    double off = 0.0, all = 0.0;
    std::vector<double> fell;
    for (int i = 0; i < 16; ++i) {
      device.note_on(i, key_hz(static_cast<float>(keys[i % 8])), 0.6f);
      double low = 0.0, high = 0.0;
      for (int t = 0; t < static_cast<int>((0.14 + gaps[g]) * 1000.0); ++t) {
        if (t == 140) device.note_off(i);
        const double now = rms(go(0.001));
        const double away = std::fabs(cents(device.meter(Ribbon::kMeterFinger), key_hz(static_cast<float>(keys[i % 8]))));
        all += now * now;
        off += away > 40.0 ? now * now : 0.0;
        low += t >= 5 && t < 15 ? now * now : 0.0;
        high += t >= 100 && t < 140 ? 0.25 * now * now : 0.0;
      }
      if (gaps[g] == 0.0) device.note_off(i);
      if (i > 0) fell.push_back(10.0 * std::log10(low / high));
    }
    smeared[g] = 100.0 * off / all;
    between[g] = middling(fell);
  }
  check(smeared[0] > 6.0 && smeared[1] < 4.0 && smeared[2] < 2.0, "of the sound %.1f %% is on its way when notes touch, %.1f and %.1f when they do not", smeared[0], smeared[1], smeared[2]);
  check(between[1] < -8.0 && between[2] < -11.0, "and the level falls before each new one (%.1f, %.1f dB)", between[1], between[2]);
}

// A long note speaks, grows and gives way, and its tone goes along; no two begin
// alike. The roll comes late, widens, is never twice the same, and is about the note.
static void test_long_note() {
  double begins[3];
  for (int take = 0; take < 3; ++take) {
    if (take == 0) device.init(kRate);
    device.set_param(p::kStrings, 0.0f);
    device.note_on(1, 293.66f, 0.6f);
    const std::vector<float> x = go(3.6);
    device.note_off(1);
    go(1.0);
    auto level = [&](double t) { return db(rms(x, at(t), at(t + 0.2))); };
    double top = -200.0, when = 0.0;
    for (double t = 0.3; t < 3.4; t += 0.1) {
      if (level(t) > top) top = level(t), when = t;
    }
    begins[take] = level(0.15) - level(0.8);
    const double dark = centre(x, 0.2, 0.4), full = centre(x, when, when + 0.2);
    check(when > 0.4 && when < 3.0 && top - level(0.2) > 2.5 && top - level(3.3) > 1.5 && top - level(0.2) < 10.0 && full > 1.08 * dark,
          "a long note grows %.1f dB until %.1f s and gives %.1f back, from %.0f to %.0f Hz", top - level(0.2), when, top - level(3.3), dark, full);
  }
  check(std::fabs(begins[0] - begins[1]) > 0.1 && std::fabs(begins[1] - begins[2]) > 0.1, "three starts: %.2f, %.2f, %.2f dB", begins[0], begins[1], begins[2]);
  device.init(kRate);
  set({{p::kVibrato, 40.0f}, {p::kVibratoRate, 5.0f}});
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<double> y = path(8.0, 220.0);
  auto swing = [&](double from, double to) {
    double sum = 0.0, square = 0.0, n = 0.0;
    for (size_t k = static_cast<size_t>(ticks(from)); k < static_cast<size_t>(ticks(to)); ++k) sum += y[k], square += y[k] * y[k], n += 1.0;
    return std::make_pair(sum / n, std::sqrt(square / n - sum * sum / (n * n)) * 1.414);
  };
  check(swing(0.05, 0.25).second < 4.0 && swing(0.6, 1.0).second < 0.8 * swing(1.8, 3.0).second && swing(1.8, 3.0).second > 25.0 && std::fabs(swing(1.0, 8.0).first) < 4.0,
        "the roll: %.1f, %.1f, %.1f ct, its middle %.1f ct off", swing(0.05, 0.25).second, swing(0.6, 1.0).second, swing(1.8, 3.0).second, swing(1.0, 8.0).first);
  double tops[6];
  for (int i = 0; i < 6; ++i) tops[i] = greatest(std::vector<double>(y.begin() + static_cast<long>(ticks(3.0 + 0.4 * i)), y.begin() + static_cast<long>(ticks(3.2 + 0.4 * i))));
  std::sort(tops, tops + 6);
  check(tops[5] > 1.1 * tops[0], "no two turns alike: from %.1f to %.1f ct", tops[0], tops[5]);
  // It stops while the arm moves: the roll itself is read.
  double still = 0.0;
  device.set_param(p::kGlide, 1.0f);
  device.note_on(2, 440.0f, 0.7f);
  path(0.25, 1.0);
  for (int i = 0; i < 900; ++i) {
    device.process(kTick);
    still = std::max(still, std::fabs(static_cast<double>(device.meter(Ribbon::kMeterRoll))));
  }
  check(still < 0.5, "no roll while the arm moves (%.2f ct)", still);
}

static void test_other_hand() {
  // The loudness comes over the time of the rise, and nowhere faster.
  for (float rise : {0.05f, 0.5f, 2.0f}) {
    bare();
    set({{p::kSwell, rise}, {p::kOpen, 0.0f}, {p::kShape, 0.0f}, {p::kCutoff, 3500.0f}});
    device.note_on(1, 880.0f, 0.7f);
    const std::vector<float> x = go(rise * 2.0 + 0.3);
    std::vector<double> level;
    for (size_t i = 0; i + 109 <= x.size(); i += 109) level.push_back(rms(x, i, i + 109));
    const double full = level.back(), window = 109.0 / kRate;
    double low = 0.0, high = 0.0, steep = 0.0;
    for (size_t i = 1; i < level.size(); ++i) {
      if (low == 0.0 && level[i] > 0.1 * full) low = static_cast<double>(i) * window;
      if (high == 0.0 && level[i] > 0.9 * full) high = static_cast<double>(i) * window;
      steep = std::max(steep, (level[i] - level[i - 1]) / (full * window));
    }
    check(high - low > 0.5 * rise && high - low < 1.3 * rise && steep < 2.6 / rise, "a rise of %.2f s takes %.3f s, at most %.2f of it a rise", rise, high - low, steep * rise);
  }
  // A light touch is softer and darker, step by step.
  double loud = -200.0, bright = 0.0;
  for (float gain : {0.1f, 0.4f, 0.7f, 1.0f}) {
    device.init(kRate);
    device.note_on(1, 220.0f, gain);
    const std::vector<float> x = go(1.4);
    const double level = db(rms(x, at(0.5), at(1.4))), colour = centre(x, 0.5, 1.4);
    check(level > loud + 1.5 && colour > 1.02 * bright, "gain %.1f: %.1f dB, %.0f Hz", gain, level, colour);
    loud = level, bright = colour;
  }
  for (float fall : {0.1f, 1.0f}) {
    bare();
    device.set_param(p::kRelease, fall);
    device.note_on(1, 440.0f, 0.8f);
    const double before = db(rms(go(1.0), at(0.5), at(1.0)));
    device.note_off(1);
    const std::vector<float> x = go(fall * 2.5 + 0.2);
    const double half = db(rms(x, at(0.45 * fall), at(0.55 * fall))) - before, whole = db(rms(x, at(0.95 * fall), at(1.05 * fall))) - before;
    check(half < -15.0 && half > -40.0 && whole < -45.0 && whole > -75.0, "release %.1f s: %.0f dB half way, %.0f at its end", fall, half, whole);
  }
}

// --- the sound --------------------------------------------------------------

// One held note on a hand of stone.
static std::vector<float> note(std::initializer_list<Setting> settings, double hz, float gain, double seconds) {
  bare();
  set(settings);
  device.note_on(1, static_cast<float>(hz), gain);
  return go(seconds);
}
static void test_tone() {
  // From a triangle, which has no even overtones, to a saw, which has all.
  double over[2][2], between[2];
  for (int saw = 0; saw < 2; ++saw) {
    const std::vector<float> x = note({{p::kShape, static_cast<float>(saw)}, {p::kOpen, 0.0f}, {p::kCutoff, 3500.0f}}, 220.0, 0.7f, 1.5);
    for (int k = 0; k < 2; ++k) {
      const double hz = k ? 1100.0 : 440.0;
      over[saw][k] = line(x, hz, 0.5, 1.5) - line(x, 220.0, 0.5, 1.5);
    }
  }
  check(over[0][0] < -45.0 && std::fabs(over[0][1] + 27.0) < 3.0 && std::fabs(over[1][0] + 6.0) < 2.0 && std::fabs(over[1][1] - over[0][1] - 14.0) < 1.5,
        "triangle: 2nd %.1f, 5th %.1f dB; saw: %.1f, %.1f dB", over[0][0], over[0][1], over[1][0], over[1][1]);
  // Nothing folds back on a high saw: what is no overtone of it.
  std::vector<float> x = note({{p::kShape, 1.0f}, {p::kOpen, 1.0f}, {p::kCutoff, 3500.0f}}, 1661.2, 0.7f, 1.2);
  double folded = -200.0;
  for (double hz = 700.0; hz < 15000.0; hz += 61.0) {
    if (std::fabs(hz / 1661.2 - std::round(hz / 1661.2)) * 1661.2 > 60.0) folded = std::max(folded, line(x, hz, 0.4, 1.2));
  }
  check(folded < line(x, 1661.2, 0.4, 1.2) - 70.0, "a high saw folds back at %.1f dB", folded - line(x, 1661.2, 0.4, 1.2));
  // They bend each other: new lines between the overtones, and the pitch stays.
  const double away = 8.0 * std::exp2(8.0 * 0.45);
  for (int bent = 0; bent < 2; ++bent) {
    x = note({{p::kSecond, 3.0f}, {p::kSecondLevel, 0.5f}, {p::kApart, 0.45f}, {p::kBend, bent ? 0.6f : 0.0f}, {p::kShape, 0.0f}, {p::kOpen, 0.0f}, {p::kCutoff, 3500.0f}}, 330.0, 0.7f, 1.6);
    between[bent] = line(x, 330.0 + 2.0 * away, 0.5, 1.5) - line(x, 330.0, 0.5, 1.5);
    EXPECT_NEAR(line(x, 330.0 + away, 0.5, 1.5) - line(x, 330.0, 0.5, 1.5), -6.0, bent ? 6.0 : 0.8, "the second stands a fixed distance away");
    check(std::fabs(off_by(x, 330.0, 0.5, 1.5)) < 1.0, "bent or not it is in tune (%.2f ct)", off_by(x, 330.0, 0.5, 1.5));
  }
  check(between[0] < -60.0 && between[1] > -25.0, "bending brings lines between: %.1f to %.1f dB", between[0], between[1]);
  for (int how : {1, 2}) {
    x = note({{p::kSecond, static_cast<float>(how)}, {p::kSecondLevel, 0.6f}, {p::kApart, 0.0f}, {p::kShape, 0.0f}}, 220.0, 0.7f, 1.5);
    EXPECT_NEAR(off_by(x, how == 1 ? 110.0 : 330.0, 0.5, 1.5), 0.0, 1.0, "the second at its interval");
  }
  // The pressure opens the filter: two poles, and a peak that holds still.
  double ratio[2], corner[2];
  for (int open = 0; open < 2; ++open) {
    double colour[2];
    for (int hard = 0; hard < 2; ++hard) colour[hard] = centre(note({{p::kOpen, static_cast<float>(open)}, {p::kCutoff, 200.0f}, {p::kShape, 1.0f}}, 110.0, hard ? 1.0f : 0.1f, 1.0), 0.6, 1.0);
    ratio[open] = colour[1] / colour[0];
  }
  check(ratio[0] < 1.05 && ratio[1] > 2.0, "touch opens the filter by %.2f and %.2f", ratio[0], ratio[1]);
  for (int sharp = 0; sharp < 2; ++sharp) {
    std::vector<float> y[2];
    for (int shut = 0; shut < 2; ++shut) y[shut] = note({{p::kOpen, 0.0f}, {p::kCutoff, shut ? 300.0f : 3500.0f}, {p::kShape, 1.0f}, {p::kResonance, static_cast<float>(sharp)}}, 110.0, 0.8f, 1.0);
    auto passed = [&](double hz) { return line(y[1], hz, 0.5, 1.0) - line(y[0], hz, 0.5, 1.0); };
    corner[sharp] = passed(220.0);
    if (!sharp) check(passed(1760.0) - passed(880.0) < -8.0 && passed(1760.0) - passed(880.0) > -14.0, "the filter falls %.1f dB an octave", passed(1760.0) - passed(880.0));
    check(peak(y[1]) < 0.5, "and it does not run away (%.2f)", peak(y[1]));
  }
  check(corner[1] > corner[0] + 7.0, "resonance lifts its corner from %.1f to %.1f dB", corner[0], corner[1]);
}

// The input gives way more than it bends, each overtone is far under the last,
// twice as loud is no sudden stair, and the top is left alone.
static void test_warmth() {
  double third[3];
  for (int loud = 0; loud < 3; ++loud) {
    for (double hz : {220.0, 5000.0}) {
      p::WarmStage stage;
      stage.set_rate(192000.0f);
      stage.reset();
      stage.set(p::kParamDefault[p::kWarmth], 0.0f);
      const double size = std::pow(10.0, (-12.0 + 6.0 * loud) / 20.0);
      std::vector<float> x(192000);
      for (size_t i = 0; i < x.size(); ++i) x[i] = stage.process(static_cast<float>(size * std::sin(2.0 * kPi * hz * static_cast<double>(i) / 192000.0)));
      double over[6];
      for (int k = 1; k < 6; ++k) over[k] = db(tone_level(x, hz * k, 192000.0f, 96000, 192000));
      if (hz > 1000.0) {
        check(over[3] < over[1] - 50.0, "the top is not bent (%.1f dB)", over[3] - over[1]);
        continue;
      }
      third[loud] = over[3] - over[1];
      if (loud == 2) check(over[2] < over[1] - 30.0 && over[3] < over[2] - 6.0 && over[5] < over[3] - 25.0, "at its loudest the overtones are at %.1f, %.1f, %.1f", over[2] - over[1], over[3] - over[1], over[5] - over[1]);
    }
  }
  check(third[2] < -36.0 && third[1] - third[0] < 14.0 && third[2] - third[1] < 14.0, "the third overtone climbs evenly: %.1f, %.1f, %.1f dB", third[0], third[1], third[2]);
  // Turned up it is thicker and not softer, and grows while a loud note is held.
  double level[2], second[2];
  std::vector<float> x;
  for (int warm = 0; warm < 2; ++warm) {
    x = note({{p::kShape, 0.0f}, {p::kWarmth, warm ? 0.8f : 0.0f}, {p::kOpen, 0.0f}, {p::kSwell, 0.01f}, {p::kCutoff, 3000.0f}}, 220.0, 0.7f, 1.2);
    level[warm] = db(rms(x, at(0.6), at(1.2)));
    second[warm] = line(x, 440.0, 0.6, 1.2) - line(x, 220.0, 0.6, 1.2);
  }
  const double grown = second[1] - (line(x, 440.0, 0.03, 0.07) - line(x, 220.0, 0.03, 0.07));
  check(std::fabs(level[1] - level[0]) < 3.0 && second[0] < -45.0 && second[1] > -26.0 && grown > 1.5, "warmth: %.1f dB of level, second overtone %.1f to %.1f, %.1f more as it is held", level[1] - level[0], second[0], second[1], grown);
}

static void test_pedal() {
  static const double kWays[7] = {1200.0, 2400.0, 701.955, -200.0, -500.0, -1200.0, -3600.0};
  for (int pedal = 0; pedal < 7; ++pedal) {
    for (float hz : {110.0f, 392.0f, 880.0f}) {
      const float grain = hz == 392.0f ? 0.0f : 0.4f;
      const std::vector<float> x = note({{p::kPedal, static_cast<float>(pedal)}, {p::kPedalMix, 1.0f}, {p::kGrain, grain}, {p::kOpen, 0.0f}, {p::kCutoff, 500.0f}}, hz, 0.7f, 2.2);
      const double there = hz * std::exp2(kWays[pedal] / 1200.0), off = off_by(x, there, 0.7, 2.2), main = line(x, there, 0.7, 2.2);
      check(std::fabs(off) < 5.0 && (there < 80.0 || main > db(rms(x, at(0.7), at(2.2)) * 1.414) - 3.5), "pedal %d on %.0f Hz, grain %.1f: %.2f ct off, %.1f dB", pedal, hz, grain, off, main);
      if (pedal < 5) check(line(x, hz, 0.7, 2.2) < main - 20.0, "pedal %d on %.0f Hz: none of the note itself (%.1f dB)", pedal, hz, line(x, hz, 0.7, 2.2) - main);
    }
  }
  EXPECT_NEAR(off_by(note({{p::kPedalMix, 1.0f}, {p::kPedalFoot, 0.5f}, {p::kPedal, 5.0f}}, 440.0, 0.7f, 1.6), 440.0 * std::exp2(-0.5), 0.6, 1.6), 0.0, 5.0, "the foot stops anywhere");
  // The balance, how much grain puts beside the note, and how late it answers.
  double level[3], beside[2];
  size_t begins[2];
  for (int i = 0; i < 3; ++i) {
    const std::vector<float> x = note({{p::kPedalMix, 0.5f * static_cast<float>(i)}, {p::kShape, 0.0f}, {p::kOpen, 0.0f}, {p::kCutoff, 1500.0f}}, 330.0, 0.7f, 1.4);
    level[i] = line(x, 660.0, 0.6, 1.4) - line(x, 330.0, 0.6, 1.4);
  }
  check(level[0] < -45.0 && level[1] > -9.0 && level[1] < 3.0 && level[2] > 30.0, "mix: the octave at %.1f, %.1f, %.1f dB", level[0], level[1], level[2]);
  for (int i = 0; i < 2; ++i) {
    std::vector<float> x = note({{p::kPedalMix, 1.0f}, {p::kGrain, i ? 0.8f : 0.0f}, {p::kShape, 0.0f}, {p::kPedal, 2.0f}}, 330.0, 0.7f, 2.0);
    double power = 1.0e-12;
    for (double hz = 420.0; hz < 570.0; hz += 2.0) power += std::fabs(hz - 495.0) > 6.0 ? std::pow(tone_level(x, hz, kRate, at(0.6), at(2.0)), 2.0) : 0.0;
    beside[i] = 10.0 * std::log10(power) - line(x, 495.0, 0.6, 2.0);
    x = note({{p::kPedalMix, static_cast<float>(i)}, {p::kSwell, 0.008f}}, 440.0, 1.0f, 0.4);
    for (begins[i] = 0; std::fabs(x[begins[i]]) < 0.3 * peak(x);) ++begins[i];
  }
  check(beside[1] > beside[0] + 12.0 && beside[1] > -15.0, "grain beside the note: %.1f to %.1f dB", beside[0], beside[1]);
  const double late = 1000.0 * (static_cast<double>(begins[1]) - static_cast<double>(begins[0])) / kRate;
  check(late > 3.0 && late < 45.0, "the pedal answers %.1f ms late", late);
  // What the foot does: down with a note, up with it, and rocking. At 0, .5, 1, 2 and 3 of its time.
  const double kPlaces[3][5] = {{0, 0.5, 1, 1, 1}, {1, 0.5, 0, 0, 0}, {0, 0.5, 1, 0, 1}}, kMoments[5] = {0.0, 0.5, 1.0, 2.0, 3.0};
  for (int move = 1; move < 4; ++move) {
    note({{p::kPedalMove, static_cast<float>(move)}, {p::kFootTime, 0.8f}}, 220.0, 0.7f, 0.001);
    double worst = 0.0, now = 0.001;
    for (int k = 0; k < 5; ++k) {
      const double next = 0.8 * kMoments[k] + 0.001;
      if (next > now) go(next - now);
      now = next;
      worst = std::max(worst, std::fabs(device.meter(Ribbon::kMeterFoot) - kPlaces[move - 1][k]));
    }
    check(worst < 0.05, "the foot's way %d is off by %.3f at most", move, worst);
    if (move == 3) continue;
    device.note_on(2, 440.0f, 0.7f);
    go(0.045);
    check(std::fabs(device.meter(Ribbon::kMeterFoot) - kPlaces[move - 1][0]) < 0.05, "and a new note begins it anew (%.2f)", device.meter(Ribbon::kMeterFoot));
  }
}

static void test_strings() {
  // They ring on at the notes the finger rested on, and not where it only passed.
  double rested[2], passed[2], early[2], late[2];
  for (int i = 0; i < 2; ++i) {
    note({{p::kStrings, i ? 0.8f : 0.0f}, {p::kRelease, 0.05f}, {p::kGlide, 0.6f}}, 220.0, 0.8f, 1.2);
    device.note_on(2, 330.0f, 0.8f);
    const double played = line(go(1.5), 330.0, 0.8, 1.5);
    device.note_off(1);
    device.note_off(2);
    const std::vector<float> x = go(2.4);
    rested[i] = std::min(line(x, 220.0, 0.2, 0.8), line(x, 330.0, 0.2, 0.8)) - played;
    passed[i] = line(x, 270.0, 0.2, 0.8) - played;
    early[i] = line(x, 330.0, 0.2, 0.6);
    late[i] = line(x, 330.0, 1.8, 2.2);
  }
  check(rested[1] > -40.0 && passed[1] < rested[1] - 25.0 && early[1] - late[1] > 20.0 && early[1] - late[1] < 50.0,
        "strings: %.1f dB from the melody on its notes, %.1f between, %.1f dB down later", rested[1], passed[1], early[1] - late[1]);
  check(rested[0] < -110.0, "no strings, no ring (%.1f dB)", rested[0]);
}

// --- keys, fingers and faults -----------------------------------------------

static void test_keys() {
  // One finger: a held key slides to the next, a chord lands on its last.
  double cent[2];
  for (int chord = 0; chord < 2; ++chord) {
    note({{p::kGlide, 0.5f}}, 220.0, 0.7f, chord ? 0.04 : 0.1);
    device.note_on(2, 440.0f, 0.7f);
    go(chord ? 0.012 : 0.1);
    cent[chord] = cents(device.meter(0), 220.0);
  }
  check(cent[0] > 1.0 && cent[0] < 900.0 && std::fabs(cent[1] - 1200.0) < 0.5, "later it slides (%.0f ct on the way), in a chord it is there (%.1f)", cent[0], cent[1]);
  // Back to the key that is still down, and not when both are let go.
  go(0.3);
  device.note_off(2);
  EXPECT_NEAR(path(0.9, 220.0).back(), 0.0, 0.5, "back to the key that is still down");
  device.note_on(2, 440.0f, 0.7f);
  go(0.9);
  device.note_off(2);
  go(0.02);
  device.note_off(1);
  EXPECT_NEAR(path(0.3, 440.0).back(), 0.0, 0.5, "both let go: the finger stays");
  // Two fingers: a second key moves none, a third moves the nearer.
  note({{p::kSecond, 4.0f}, {p::kSecondLevel, 1.0f}, {p::kApart, 0.0f}, {p::kGlide, 0.1f}, {p::kShape, 0.0f}}, 220.0, 0.7f, 0.4);
  device.note_on(2, 330.0f, 0.7f);
  double moved = 0.0;
  for (double y : path(0.5, 220.0)) moved = std::max(moved, std::fabs(y));
  const std::vector<float> x = go(1.0);
  check(moved < 0.1 && line(x, 220.0, 0.1, 0.9) > -35.0 && line(x, 330.0, 0.1, 0.9) > -35.0, "two fingers, the first moved %.2f ct: %.1f and %.1f dB", moved, line(x, 220.0, 0.1, 0.9), line(x, 330.0, 0.1, 0.9));
  auto stand = [](double first, double other, const char* what) {
    go(0.5);
    check(std::fabs(cents(device.meter(0), first)) < 0.5 && (other == 0.0 || std::fabs(cents(device.meter(1), other)) < 0.5), "%s (%.1f and %.1f Hz)", what, device.meter(0), device.meter(1));
  };
  device.note_on(3, 392.0f, 0.7f);
  stand(220.0, 392.0, "a third moves the nearer");
  device.note_off(1);
  stand(330.0, 392.0, "a finger let go takes the key that waits");
  device.set_param(p::kSecond, 0.0f);
  device.note_off(2);
  stand(392.0, 0.0, "one finger again, on the key that is down");
  // One id at one pitch, another and the first again, then let go once. And more
  // keys than it remembers, let go in another order.
  for (float how : {0.0f, 4.0f}) {
    bare();
    device.set_param(p::kSecond, how);
    for (float hz : {220.0f, 330.0f, 220.0f}) {
      device.note_on(7, hz, 0.7f);
      go(0.05);
    }
    device.note_off(7);
    go(1.6);
    check(peak(go(0.2)) == 0.0, "one key let go ends it, second %.0f", how);
    for (int k = 0; k < 40; ++k) device.note_on(k, key_hz(40.0f + static_cast<float>(k)), 0.6f);
    go(0.1);
    for (int k = 39; k >= 0; --k) device.note_off((k * 17) % 40);
    go(1.6);
    check(peak(go(0.2)) == 0.0, "a pile of keys ends, second %.0f", how);
  }
  // Levels: one note over the keyboard, and ten at once.
  for (int midi = 36; midi <= 84; midi += 6) {
    device.init(kRate);
    device.note_on(1, key_hz(static_cast<float>(midi)), 0.7f);
    const Stereo s = render(device, 3.0f, kRate);
    const double top = db(std::max(peak(s.left), peak(s.right)));
    check(top > -24.0 && top < -10.0, "key %d peaks at %.1f dBFS", midi, top);
  }
  device.init(kRate);
  set({{p::kSecond, 4.0f}, {p::kSecondLevel, 1.0f}});
  for (int k = 0; k < 10; ++k) device.note_on(k, key_hz(36.0f + 5.0f * static_cast<float>(k)), 1.0f);
  const Stereo s = render(device, 3.0f, kRate);
  check(std::max(peak(s.left), peak(s.right)) < 0.5, "ten keys stay under the knee (%.2f)", std::max(peak(s.left), peak(s.right)));
}

// A player's finger on one note.
static void test_finger() {
  // Down an octave and up again, on a held note and on one that rings on; then to the ends of the ribbon.
  for (int ringing = 0; ringing < 2; ++ringing) {
    note({{p::kRelease, 8.0f}}, 440.0, 0.7f, 0.4);
    if (ringing) device.note_off(1);
    float from = 0.0f;
    for (float to : {-12.0f, 0.0f, 7.31f}) {
      for (int i = 1; i <= 40; ++i) {
        device.note_finger(1, 0, from + (to - from) * static_cast<float>(i) / 40.0f);
        go(0.005);
      }
      from = to;
      EXPECT_NEAR(off_by(go(0.7), 440.0 * std::exp2(to / 12.0), 0.1, 0.7), 0.0, 3.0, ringing ? "a bend on a ringing note is in tune" : "a bend is in tune");
    }
  }
  note({}, 60.0, 0.7f, 0.3);
  device.note_finger(1, 0, -48.0f);
  EXPECT_NEAR(path(0.3, 16.0).back(), 0.0, 0.5, "it stays at the lower end");
  device.note_finger(1, 0, 48.0f);
  EXPECT_NEAR(path(0.3, 960.0).back(), 0.0, 0.5, "four octaves up");
  // The next key takes the finger from where it was bent to, in one path, and
  // the key it left keeps its bend.
  device.set_param(p::kGlide, 0.3f);
  device.note_on(2, 480.0f, 0.7f);
  const std::vector<double> y = path(0.8, 480.0);
  double most = 0.0;
  for (size_t k = 1; k < y.size(); ++k) most = std::max(most, std::fabs(y[k] - y[k - 1]));
  check(std::fabs(y[0] - 1200.0) < 2.0 && most < 4.0 && std::fabs(y.back()) < 0.5, "from the bend it slides on: %.1f, at most %.2f, to %.1f ct", y[0], most, y.back());
  device.note_off(2);
  EXPECT_NEAR(path(1.2, 960.0).back(), 0.0, 0.5, "and back to the key as it was bent");
  // However slowly a finger bends, the roll stops for it.
  note({{p::kVibrato, 60.0f}}, 220.0, 0.7f, 2.5);
  double rolled = 0.0;
  for (int i = 0; i < 300; ++i) {
    device.note_finger(1, 0, 0.01f * static_cast<float>(i));
    go(0.005);
    if (i > 60) rolled = std::max(rolled, std::fabs(static_cast<double>(device.meter(Ribbon::kMeterRoll))));
  }
  check(rolled < 1.0, "no roll under a finger that bends two keys a second (%.2f ct)", rolled);
  // A finger that moves evenly with a hundred values a second has no steps left.
  note({{p::kShape, 0.0f}}, 440.0, 0.7f, 0.4);
  std::vector<double> speed;
  double stood = 0.0;
  for (int i = 1; i <= 100; ++i) {
    device.note_finger(1, 0, 0.02f * static_cast<float>(i));
    for (double y : path(0.01, 440.0)) {
      if (i > 20) speed.push_back(y - stood);
      stood = y;
    }
  }
  check(greatest(speed) < 1.25 * middling(speed) && least(speed) > 0.75 * middling(speed), "an even bend is even: %.4f to %.4f ct a tick", least(speed), greatest(speed));
  // Press: louder and brighter. Slide: a triangle in front, a saw at the back, the knob in the middle.
  double loud = -200.0, bright = 0.0, shade = 0.0;
  for (float press : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    device.init(kRate);
    set({{p::kVibrato, 0.0f}, {p::kHand, 0.0f}, {p::kPedalMix, 0.0f}, {p::kStrings, 0.0f}});
    device.note_on(1, 220.0f, 0.5f);
    go(0.5);
    device.note_finger(1, 1, press);
    const std::vector<float> x = go(1.2);
    const double level = db(rms(x, at(0.4), at(1.2))), colour = centre(x, 0.4, 1.2);
    check(level > loud + 2.0 && colour > 1.1 * bright, "press %.2f: %.1f dB, %.0f Hz", press, level, colour);
    loud = level, bright = colour;
  }
  for (float slide : {0.0f, 0.5f, 1.0f}) {
    note({{p::kOpen, 0.0f}, {p::kCutoff, 3500.0f}}, 220.0, 0.7f, 0.1);
    device.note_finger(1, 2, slide);
    const std::vector<float> x = go(1.0);
    const double even = line(x, 440.0, 0.4, 1.0) - line(x, 220.0, 0.4, 1.0), colour = centre(x, 0.4, 1.0);
    check(colour > 1.2 * shade && (slide > 0.0f || even < -45.0) && (slide < 1.0f || even > -8.0), "slide %.1f: second overtone at %.1f dB, %.0f Hz", slide, even, colour);
    shade = colour;
  }
  // In a chord one note alone moves.
  std::vector<float> chord[4];
  for (int axis = -1; axis < 3; ++axis) {
    note({{p::kSecond, 4.0f}, {p::kSecondLevel, 1.0f}, {p::kApart, 0.0f}, {p::kShape, 0.3f}, {p::kOpen, 0.2f}, {p::kCutoff, 3500.0f}}, 220.0, 0.8f, 0.001);
    device.note_on(2, 311.0f, 0.8f);
    go(0.3);
    if (axis >= 0) device.note_finger(2, axis, axis == 0 ? 2.0f : axis == 1 ? 0.2f : 0.0f);
    chord[axis + 1] = go(1.2);
  }
  auto change = [&](int take, double hz) { return line(chord[take], hz, 0.3, 1.2) - line(chord[0], hz, 0.3, 1.2); };
  const double bent = line(chord[1], 311.0 * std::exp2(1.0 / 6.0), 0.3, 1.2) - line(chord[0], 311.0, 0.3, 1.2);
  check(std::fabs(change(1, 220.0)) < 0.5 && change(1, 311.0) < -30.0 && std::fabs(bent) < 1.0, "one note bends: the other %.2f dB, itself %.1f", change(1, 220.0), bent);
  check(std::fabs(change(2, 220.0)) < 0.6 && change(2, 311.0) < -8.0, "one note is let up: the other %.2f dB, itself %.1f", change(2, 220.0), change(2, 311.0));
  check(std::fabs(change(3, 440.0)) < 0.5 && change(3, 622.0) < -3.0, "one note slides: the other %.2f dB, itself %.1f", change(3, 440.0), change(3, 622.0));
  // Sent none, or some for a note that is not there, it is the same to the last bit.
  Stereo take[2];
  for (int sent = 0; sent < 2; ++sent) {
    device.init(kRate);
    if (sent) device.note_finger(1, 1, 1.0f);
    device.note_on(1, 330.0f, 0.7f);
    take[sent] = render(device, 0.5f, kRate);
    if (sent) {
      device.note_finger(9, 0, 5.0f);
      device.note_finger(1, 0, std::nanf(""));
      device.note_finger(1, 3, 1.0f);
    }
    device.note_on(2, 440.0f, 0.7f);
    take[sent] = concat(take[sent], render(device, 0.5f, kRate));
  }
  EXPECT(take[0].left == take[1].left && take[0].right == take[1].right, "a finger that says nothing changes nothing");
  // Anything at all, as fast as it comes.
  device.init(kRate);
  device.set_param(p::kSecond, 4.0f);
  double top = 0.0;
  for (int i = 0; i < 1000; ++i) {
    if (i % 90 == 0) device.note_on(i / 90 % 3, key_hz(50.0f + static_cast<float>(i % 31)), 0.9f);
    if (i % 210 == 200) device.note_off(i / 90 % 3);
    device.note_finger(i % 4, i % 3, i % 37 == 0 ? 1.0e30f : 50.0f * white() * (i % 3 == 0 ? 1.0f : 0.03f));
    const Stereo s = render(device, 0.004f, kRate);
    top = std::max(top, finite(s.left) && finite(s.right) ? static_cast<double>(std::max(peak(s.left), peak(s.right))) : 99.0);
  }
  check(top < 1.0, "a thousand random values stay whole (%.2f)", top);
  for (int id = 0; id < 4; ++id) device.note_off(id);
  render(device, 18.0f, kRate);
  EXPECT(peak(render(device, 0.2f, kRate).left) == 0.0, "and it goes to sleep");
}

// How much of what an event changes is there within a twelfth of a millisecond,
// against the same passage without it. A jump is all there at once; an edge the
// wave has before or after by itself is none.
static double suddenness(const std::function<void()>& setup, const std::function<void()>& event) {
  double worst = 0.0;
  for (int moment = 0; moment < 3; ++moment) {
    std::vector<float> takes[2];
    for (int with = 0; with < 2; ++with) {
      setup();
      render(device, 0.4f + 0.0027f * static_cast<float>(moment), kRate, 16);
      if (with) event();
      takes[with] = go(0.08);
    }
    double most = 1.0e-9, step = 0.0, own[2] = {};
    auto apart = [&](size_t i) { return static_cast<double>(takes[1][i]) - takes[0][i]; };
    for (size_t i = 4; i < takes[0].size(); ++i) {
      most = std::max(most, std::fabs(apart(i)));
      if (i < at(0.02)) step = std::max(step, std::fabs(apart(i) - apart(i - 4)));
      for (int with = 0; with < 2 && i > at(0.05); ++with) own[with] = std::max(own[with], std::fabs(static_cast<double>(takes[with][i]) - takes[with][i - 4]));
    }
    worst = std::max(worst, step / std::max(most, (own[0] + own[1]) / 0.15));
  }
  return worst;
}

static void test_clicks() {
  const float low = 82.4f;
  auto dull = [&](float second) {
    device.init(kRate);
    set({{p::kShape, 0.0f}, {p::kVibrato, 0.0f}, {p::kSwell, 0.03f}, {p::kRelease, 0.05f}, {p::kPedal, 5.0f}, {p::kSecond, second},
         {p::kCutoff, 160.0f}, {p::kOpen, 0.2f}});  // dull, or the edges of the wave itself would count
    device.note_on(1, low, 0.8f);
  };
  struct Case { const char* name; float second; std::function<void()> event; };
  const Case cases[] = {
      {"a key held into the next", 0, [&] { device.note_on(2, 2.0f * low, 0.8f); }},
      {"the same key again", 0, [&] { device.note_on(1, low, 0.8f); }},
      {"a second finger", 4, [&] { device.note_on(2, 1.5f * low, 0.8f); }},
      {"a key let go", 0, [&] { device.note_off(1); }},
      {"a softer key", 0, [&] { device.note_on(2, low, 0.1f); }},
      {"let go and struck elsewhere", 0, [&] { device.note_off(1); device.note_on(2, 1.3f * low, 0.8f); }},
      {"let go, and after a moment struck", 0, [&] { device.set_param(p::kRelease, 1.0f); device.note_off(1); go(0.032); device.note_on(2, 1.3f * low, 0.8f); }},
      {"nine keys at once", 4, [&] { for (int k = 2; k < 11; ++k) device.note_on(k, low * (1.0f + 0.2f * static_cast<float>(k)), 0.9f); }},
      {"a bend in one step", 0, [&] { device.note_finger(1, 0, 3.0f); }},
      {"a press in one step", 0, [&] { device.note_finger(1, 1, 0.1f); }},
      {"a slide in one step", 0, [&] { device.note_finger(1, 2, 1.0f); }},
  };
  for (const Case& c : cases) {
    const double sudden = suddenness([&] { dull(c.second); }, c.event);
    check(sudden < 0.13, "%s is no click (%.3f)", c.name, sudden);
  }
  // Every knob from end to end while it sounds, and every choice.
  for (int id = 0; id < p::kNumParams; ++id) {
    for (int way = 0; way < 2; ++way) {
      const float* ends[2] = {p::kParamMin, p::kParamMax};
      const double sudden = suddenness(
          [&] {
            dull(0.0f);
            set({{p::kSecondLevel, 0.7f}, {p::kPedalMix, 0.5f}, {p::kStrings, 0.5f}, {p::kVibrato, 20.0f}, {id, ends[way][id]}});
          },
          [&] { device.set_param(id, ends[1 - way][id]); });
      check(sudden < 0.15, "knob %d jumped %s is no click (%.3f)", id, way ? "down" : "up", sudden);
    }
  }
}

static void test_sameness() {
  // The same at any block size, across silences around the length after which it sleeps.
  auto phrase = [](int block, float gap) {
    device.init(kRate);
    set({{p::kRelease, 0.08f}, {p::kPedalMove, 1.0f}, {p::kStrings, 0.0f}});
    device.note_on(1, 330.0f, 0.7f);
    Stereo out = render(device, 0.128f, kRate, block);
    device.note_finger(1, 0, 1.5f);
    device.note_on(2, 220.0f, 0.9f);
    out = concat(out, render(device, 0.128f, kRate, block));
    device.note_off(1);
    device.note_off(2);
    out = concat(out, render(device, gap, kRate, block));
    set({{p::kCutoff, 1500.0f}, {p::kApart, 0.8f}, {p::kPedalFoot, 0.4f}});
    out = concat(out, render(device, 0.016f, kRate, block));
    device.note_on(3, 392.0f, 0.6f);
    return concat(out, render(device, 0.3f, kRate, block));
  };
  for (float gap : {0.04f, 0.2f, 0.24f, 0.26f, 0.28f, 0.3f, 0.32f, 0.34f, 0.36f, 0.38f, 0.42f, 0.9f}) {
    const Stereo whole = phrase(128, gap);
    for (int block : {1, 2048}) {
      const Stereo other = phrase(block, gap);
      double worst = 0.0;
      for (size_t i = 0; i < whole.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(whole.left[i]) - other.left[i]) + std::fabs(static_cast<double>(whole.right[i]) - other.right[i]));
      check(worst < 1.0e-6, "blocks of %d after %.2f s of silence (%g)", block, gap, worst);
    }
  }
  // And alike at every sample rate, the ribbon and the pedal each by itself.
  for (float mix : {0.0f, 1.0f}) {
    double level[3], colour[3];
    const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
    for (int i = 0; i < 3; ++i) {
      bare(rates[i]);
      set({{p::kPedalMix, mix}, {p::kShape, 0.7f}, {p::kWarmth, 0.6f}, {p::kStrings, 0.4f}});
      device.note_on(1, 392.0f, 0.8f);
      const std::vector<float> x = mono(render(device, 1.6f, rates[i]));
      level[i] = db(rms(x, at(0.5, rates[i])));
      colour[i] = 10.0 * std::log10(energy_above(x, 2000.0, rates[i], at(0.5, rates[i])));
      const double off = off_by(x, mix > 0.0f ? 784.0 : 392.0, 0.6, 1.5, rates[i]);
      check(std::fabs(off) < 1.0, "in tune at %.0f Hz (%.2f ct)", rates[i], off);
    }
    check(std::fabs(level[0] - level[1]) < 0.4 && std::fabs(level[2] - level[1]) < 0.4 && std::fabs(colour[2] - colour[1]) < 0.7 && std::fabs(colour[0] - colour[1]) < 0.7,
          "mix %.0f: levels %.2f %.2f %.2f dB, above 2 kHz %.2f %.2f %.2f dB", mix, level[0], level[1], level[2], colour[0], colour[1], colour[2]);
  }
}

int main() {
  Conformance spec;
  spec.name = "ribbon";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin, spec.maxs = p::kParamMax, spec.defaults = p::kParamDefault;
  spec.tail_seconds = 18.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec, kRate);
  test_arm();
  test_settle();
  test_joins();
  test_detached();
  test_long_note();
  test_other_hand();
  test_tone();
  test_warmth();
  test_pedal();
  test_strings();
  test_keys();
  test_finger();
  test_clicks();
  test_sameness();
  device.init(kRate);
  set({{p::kSecond, 4.0f}, {p::kSecondLevel, 0.8f}, {p::kPedal, 1.0f}, {p::kPedalMix, 0.5f}, {p::kStrings, 0.6f}, {p::kGrain, 0.6f}});
  for (int k = 0; k < 8; ++k) device.note_on(k, key_hz(45.0f + 4.0f * static_cast<float>(k)), 0.7f);
  report_cost("ribbon, eight keys held", 10.0f, kRate, [] { render(device, 10.0f, kRate); });
  return finish("ribbon");
}
