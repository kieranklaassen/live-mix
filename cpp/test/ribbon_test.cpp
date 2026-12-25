// Native harness for Ribbon (cpp/devices/ribbon). The conformance pass covers
// silence, many keys, parameter abuse and other sample rates; the rest measures
// the hands (the path of the arm, its miss, the roll, the other hand's key),
// the tone (the two waves, how they bend each other, the filter, the warm
// input), the pedal, the strings, what a player's finger does to one note, and
// the faults instruments have had before.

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
// What the speaker alone does to a tone.
static double spoken(double hz) {
  static livemix::ribbon::Speaker speaker;
  speaker.reset(kRate);
  std::vector<float> x(at(0.5));
  for (size_t i = 0; i < x.size(); ++i) {
    const float tone = static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(i) / kRate));
    x[i] = 0.5f * (speaker.process(0, tone) + speaker.process(1, tone));
  }
  return line(x, hz, 0.2, 0.5);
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
    std::vector<double> apart(takes[0].size());
    double most = 1.0e-9, step = 0.0;
    for (size_t i = 0; i < apart.size(); ++i) {
      apart[i] = static_cast<double>(takes[1][i]) - takes[0][i];
      most = std::max(most, std::fabs(apart[i]));
    }
    double own[2] = {};
    for (size_t i = 4; i < apart.size(); ++i) {
      if (i < at(0.02)) step = std::max(step, std::fabs(apart[i] - apart[i - 4]));
      for (int with = 0; with < 2 && i > at(0.05); ++with) own[with] = std::max(own[with], std::fabs(static_cast<double>(takes[with][i]) - takes[with][i - 4]));
    }
    worst = std::max(worst, step / std::max(most, (own[0] + own[1]) / 0.15));
  }
  return worst;
}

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
    double began = 0.0, came = 0.0, least = 0.0, bend = 0.0, turn = 0.0;
    for (size_t k = 2; k < y.size(); ++k) {
      if (began == 0.0 && y[k] > 0.01 * way) began = static_cast<double>(k);
      if (came == 0.0 && y[k] > 0.99 * way) came = static_cast<double>(k);
      least = std::min(least, y[k] - y[k - 1]);
      const double now = y[k] - 2.0 * y[k - 1] + y[k - 2];
      bend = std::max(bend, std::fabs(now));
      if (k > 2) turn = std::max(turn, std::fabs(now - (y[k - 1] - 2.0 * y[k - 2] + y[k - 3])));
    }
    times[i] = (came - began) / ticks(1.0);
    // Least jerk: 5.8 ways over the square of the time, and no corner in it.
    const double whole = ticks(0.4 * std::pow(ways[i] / 12.0, ways[i] < 12.0f ? 0.56 : 0.48));
    check(least > -0.01 && bend < 6.2 * way / (whole * whole) + 0.01 && turn < 66.0 * way / (whole * whole * whole) + 0.02,
          "the arm over %.0f keys is smooth (back %.3f, bend %.4f, turn %.5f ct)", ways[i], least, bend, turn);
  }
  check(times[0] > 0.05 && times[1] > 2.5 * times[0] && times[2] > 1.1 * times[1] && times[3] > 1.2 * times[2] && times[3] < 2.0 * times[2],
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
  double top = 0.0, most = 0.0, corner = 0.0;
  for (size_t k = 2; k < y.size(); ++k) {
    top = std::max(top, y[k]);
    most = std::max(most, std::fabs(y[k] - y[k - 1]));
    corner = std::max(corner, std::fabs(y[k] - 2.0 * y[k - 1] + y[k - 2]));
  }
  check(top > 6000.0 && most < 4.0 && corner < 0.02, "over the whole ribbon: up to %.0f ct, %.2f ct a tick, corner %.4f", top, most, corner);
  EXPECT_NEAR(y.back(), cents(55.0, 16.352), 0.5, "and it comes to its note");
  device.set_param(p::kGlide, 1.0f);
  device.note_on(2, 16.352f, 0.7f);
  path(2.0, 1.0);
  device.note_on(3, 16744.0f, 0.7f);
  EXPECT_NEAR(path(3.0, 16.352).back(), 12000.0, 0.5, "ten octaves end to end");
  // What is heard is where the finger is, in the middle of a slide as well.
  bare();
  set({{p::kShape, 0.0f}, {p::kGlide, 3.0f}, {p::kOpen, 1.0f}});
  device.note_on(1, 220.0f, 0.7f);
  go(0.5);
  device.note_on(2, 440.0f, 0.7f);
  go(1.45);
  std::vector<float> x;
  double said = 0.0, first = -1.0, last = 0.0;
  for (int i = 0; i < 100; ++i) {
    const std::vector<float> part = mono(render(device, 0.001f, kRate, 48));
    x.insert(x.end(), part.begin(), part.end());
    said += 0.01 * device.meter(Ribbon::kMeterFinger);
  }
  int waves = -1;
  for (size_t i = 1; i < x.size(); ++i) {
    if (x[i - 1] >= 0.0f || x[i] < 0.0f) continue;
    last = static_cast<double>(i) - x[i] / (x[i] - x[i - 1]);
    if (first < 0.0) first = last;
    ++waves;
  }
  EXPECT_NEAR(cents(waves * kRate / (last - first), said), 0.0, 8.0, "the sound slides with the finger");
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
    miss[i] = *std::max_element(y.begin(), y.end());
    rest[i] = y.back();
  }
  check(miss[0] > 20.0 && miss[0] < 60.0 && miss[1] > 8.0 && miss[1] < 30.0 && miss[2] < 0.2, "past the note by %.1f, %.1f and %.1f ct", miss[0], miss[1], miss[2]);
  check(std::fabs(rest[0] - miss[0]) < 0.5 && std::fabs(rest[1]) < 0.2 && std::fabs(rest[2]) < 0.2, "at rest %.1f, %.1f and %.1f ct off", rest[0], rest[1], rest[2]);
  // In tune as it is delivered, but for the roll, all over the ribbon.
  for (float midi : {31.0f, 45.0f, 60.0f, 72.0f, 86.0f}) {
    device.init(kRate);
    device.set_param(p::kVibrato, 0.0f);
    device.note_on(1, key_hz(midi), 0.7f);
    const std::vector<double> y = path(5.0, key_hz(midi));
    double sum = 0.0;
    for (size_t k = static_cast<size_t>(ticks(1.0)); k < y.size(); ++k) sum += y[k];
    sum /= static_cast<double>(y.size()) - ticks(1.0);
    bare();
    device.note_on(1, key_hz(midi), 0.7f);
    const double heard = off_by(go(1.6), key_hz(midi), 0.4, 1.5);
    check(std::fabs(sum) < 3.0 && std::fabs(heard) < 1.0, "key %.0f: the hand is %.2f ct off, the note %.2f", midi, sum, heard);
  }
}

static void test_roll() {
  bare();
  set({{p::kVibrato, 40.0f}, {p::kVibratoRate, 5.0f}});
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<double> y = path(6.0, 220.0);
  auto widest = [&](double from, double to) {
    double most = 0.0;
    for (size_t k = static_cast<size_t>(ticks(from)); k < static_cast<size_t>(ticks(to)); ++k) most = std::max(most, std::fabs(y[k]));
    return most;
  };
  check(widest(0.0, 0.15) < 0.5 && widest(0.2, 0.45) < 20.0 && widest(1.0, 2.0) > 32.0 && widest(1.0, 6.0) < 60.0,
        "vibrato is late: %.1f, %.1f, then %.1f ct", widest(0.0, 0.15), widest(0.2, 0.45), widest(1.0, 6.0));
  // No two turns alike.
  std::vector<double> tops, lengths;
  double high = 0.0, sum = 0.0, still = 0.0;
  size_t crossed = 0;
  for (size_t k = static_cast<size_t>(ticks(1.0)); k < y.size(); ++k) {
    high = std::max(high, y[k]);
    if (y[k - 1] < 0.0 && y[k] >= 0.0) {
      if (crossed) tops.push_back(high), lengths.push_back(static_cast<double>(k - crossed) / ticks(1.0));
      crossed = k, high = 0.0;
    }
  }
  auto spread = [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()) / *std::min_element(v.begin(), v.end()); };
  for (double v : lengths) sum += v;
  const double rate = static_cast<double>(lengths.size()) / sum;
  check(tops.size() > 20 && spread(tops) > 1.15 && spread(lengths) > 1.06 && std::fabs(rate - 5.0) < 0.3,
        "%d turns at %.2f Hz, depths by %.2f, lengths by %.2f", static_cast<int>(tops.size()), rate, spread(tops), spread(lengths));
  // It stops while the arm moves: the roll itself is read.
  device.set_param(p::kGlide, 1.0f);
  device.note_on(2, 440.0f, 0.7f);
  path(0.25, 1.0);
  for (int i = 0; i < 1500; ++i) {
    device.process(kTick);
    still = std::max(still, std::fabs(static_cast<double>(device.meter(Ribbon::kMeterRoll))));
  }
  check(still < 0.5, "no roll while the arm moves (%.2f ct)", still);
  // Tremor: near eight a second, about a cent as delivered.
  bare();
  device.set_param(p::kHand, 0.5f);
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<double> t = path(8.0, 220.0);
  std::vector<float> quick(t.size());
  double slow = 0.0, power = 0.0;
  for (size_t k = 0; k < t.size(); ++k) {
    slow += (t[k] - slow) * 0.004;
    quick[k] = static_cast<float>(t[k] - slow);
    power += quick[k] * quick[k];
  }
  const double shake = std::sqrt(power / static_cast<double>(t.size())), hz = dominant_frequency(quick, ticks(1.0), 3.0, 20.0);
  check(shake > 0.5 && shake < 2.5 && hz > 6.0 && hz < 10.5, "tremor of %.2f ct at %.1f Hz", shake, hz);
}

static void test_other_hand() {
  // The loudness comes over the time of the rise, and nowhere faster.
  for (float rise : {0.05f, 0.5f, 2.0f}) {
    bare();
    set({{p::kSwell, rise}, {p::kOpen, 0.0f}, {p::kShape, 0.0f}, {p::kCutoff, 6000.0f}});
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

// A slow line as it is delivered: what a teacher would hear.
static void test_line() {
  // Forty joins of whole tones and then of octaves, up and down: the middle half
  // of each slide in ms, how soon it is half way, and how far the hand eases off.
  auto middling = [](std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
  };
  double takes[2], ways[2], half[2], ease = 0.0;
  for (int far = 0; far < 2; ++far) {
    std::vector<double> times, shares, dips, times_apart, dips_apart;
    device.init(kRate);
    set({{p::kStrings, 0.0f}, {p::kVibrato, 0.0f}});
    const float steps[8] = {60, 62, 64, 66, 68, 66, 64, 62}, wide[8] = {57, 69, 57, 69, 57, 69, 57, 69};
    double stood = 0.0;
    for (int i = 0; i < (far ? 17 : 41); ++i) {
      const float *line_up = far ? wide : steps, from = line_up[(i + 7) % 8], to = line_up[i % 8];
      device.note_on(i, key_hz(to), 0.6f);
      double when[5] = {};
      std::vector<float> x;
      for (int t = 0; t < 900; ++t) {
        if (t == 50) device.note_off(i - 1);
        const std::vector<float> part = mono(render(device, 0.001f, kRate, 48));
        x.insert(x.end(), part.begin(), part.end());
        const double share = cents(std::max(device.meter(Ribbon::kMeterFinger), 1.0f), key_hz(from)) / (100.0 * (to - from));
        for (int k = 0; k < 5; ++k) {
          if (when[k] == 0.0 && share > (k == 0 ? 0.1 : k == 4 ? 0.9 : 0.25 * k)) when[k] = t + 1;
        }
      }
      double low = 0.0;
      for (double t = 0.0; t < 0.3; t += 0.01) low = std::min(low, db(rms(x, at(t), at(t + 0.03))) - stood);
      stood = db(rms(x, x.size() - at(0.1)));
      if (i == 0) continue;
      if (!times.empty()) {
        times_apart.push_back(std::max(when[3] - when[1], 1.0) / std::max(times.back(), 1.0));
        if (times_apart.back() < 1.0) times_apart.back() = 1.0 / times_apart.back();
        dips_apart.push_back(std::fabs(low - dips.back()));
      }
      times.push_back(when[3] - when[1]), dips.push_back(low), shares.push_back((when[2] - when[0]) / std::max(when[4] - when[0], 1.0));
    }
    takes[far] = middling(times), half[far] = middling(shares);
    ways[far] = middling(times_apart);
    if (!far) {
      ease = middling(dips);
      check(ways[0] > 1.4 && ways[0] < 3.5 && middling(dips_apart) > 1.2, "one join and the next differ by %.2f in time and %.1f dB in how the hand eases off", ways[0], middling(dips_apart));
      check(*std::min_element(times.begin(), times.end()) > 5.0 && *std::max_element(times.begin(), times.end()) < 160.0, "no join is a step and none a drawl (%.0f to %.0f ms)", *std::min_element(times.begin(), times.end()), *std::max_element(times.begin(), times.end()));
    }
  }
  check(takes[0] > 15.0 && takes[0] < 70.0 && takes[1] > 2.0 * takes[0], "the middle half of a near slide takes %.0f ms, of an octave %.0f", takes[0], takes[1]);
  check(half[0] < 0.46 && half[1] < 0.46, "it leaves quickly and settles slowly: half way after %.2f and %.2f of the time", half[0], half[1]);
  check(ease < -2.0 && ease > -9.0, "the other hand eases off by %.1f dB", ease);
  // A long note speaks, grows and gives way, and its tone goes along; no two begin alike.
  double begins[3];
  for (int take = 0; take < 3; ++take) {
    if (take == 0) device.init(kRate);
    set({{p::kStrings, 0.0f}});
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
  // The roll as delivered: nothing at first, then wider and wider, about the note.
  device.init(kRate);
  device.note_on(1, 440.0f, 0.7f);
  const std::vector<double> y = path(8.0, 440.0);
  auto swing = [&](double from, double to) {
    double sum = 0.0, square = 0.0, n = 0.0;
    for (size_t k = static_cast<size_t>(ticks(from)); k < static_cast<size_t>(ticks(to)); ++k) sum += y[k], square += y[k] * y[k], n += 1.0;
    return std::make_pair(sum / n, std::sqrt(square / n - sum * sum / (n * n)) * 1.414);
  };
  check(swing(0.0, 0.25).second < 4.0 && swing(0.6, 1.0).second > 2.0 && swing(0.6, 1.0).second < 0.8 * swing(1.8, 3.0).second && swing(1.8, 3.0).second > 12.0 && std::fabs(swing(1.0, 8.0).first) < 4.0,
        "the roll: %.1f, %.1f, %.1f ct, its middle %.1f ct off", swing(0.0, 0.25).second, swing(0.6, 1.0).second, swing(1.8, 3.0).second, swing(1.0, 8.0).first);
}

static void test_tone() {
  // From a triangle, which has no even overtones, to a saw, which has all.
  double second[2], fifth[2], between[2];
  for (int saw = 0; saw < 2; ++saw) {
    bare();
    set({{p::kShape, static_cast<float>(saw)}, {p::kOpen, 0.0f}, {p::kCutoff, 6000.0f}});
    device.note_on(1, 220.0f, 0.7f);
    const std::vector<float> x = go(1.5);
    second[saw] = line(x, 440.0, 0.5, 1.5) - line(x, 220.0, 0.5, 1.5) - spoken(440.0) + spoken(220.0);
    fifth[saw] = line(x, 1100.0, 0.5, 1.5) - line(x, 220.0, 0.5, 1.5) - spoken(1100.0) + spoken(220.0);
  }
  check(second[0] < -45.0 && std::fabs(fifth[0] + 28.0) < 2.0 && std::fabs(second[1] + 6.0) < 1.5 && std::fabs(fifth[1] + 14.0) < 1.5,
        "triangle: 2nd %.1f, 5th %.1f dB; saw: %.1f, %.1f dB", second[0], fifth[0], second[1], fifth[1]);
  // Nothing folds back on a high saw: what is no overtone of it.
  bare();
  set({{p::kShape, 1.0f}, {p::kOpen, 1.0f}, {p::kCutoff, 6000.0f}});
  device.note_on(1, 1661.2f, 0.7f);
  std::vector<float> x = go(1.2);
  double folded = -200.0;
  for (double hz = 700.0; hz < 15000.0; hz += 61.0) {
    if (std::fabs(hz / 1661.2 - std::round(hz / 1661.2)) * 1661.2 > 60.0) folded = std::max(folded, line(x, hz, 0.4, 1.2));
  }
  check(folded < line(x, 1661.2, 0.4, 1.2) - 70.0, "a high saw folds back at %.1f dB", folded - line(x, 1661.2, 0.4, 1.2));
  // They bend each other: new lines between the overtones, and the pitch stays.
  for (int bent = 0; bent < 2; ++bent) {
    bare();
    set({{p::kSecond, 3.0f}, {p::kSecondLevel, 0.5f}, {p::kApart, 0.45f}, {p::kBend, bent ? 0.6f : 0.0f}, {p::kShape, 0.0f}, {p::kOpen, 0.0f}, {p::kCutoff, 6000.0f}});
    device.note_on(1, 330.0f, 0.7f);
    x = go(1.6);
    const double away = 8.0 * std::exp2(8.0 * 0.45);
    between[bent] = line(x, 330.0 + 2.0 * away, 0.5, 1.5) - line(x, 330.0, 0.5, 1.5);
    EXPECT_NEAR(line(x, 330.0 + away, 0.5, 1.5) - line(x, 330.0, 0.5, 1.5), -6.0, bent ? 6.0 : 0.8, "the second stands a fixed distance away");
    check(std::fabs(off_by(x, 330.0, 0.5, 1.5)) < 1.0, "bent or not it is in tune (%.2f ct)", off_by(x, 330.0, 0.5, 1.5));
  }
  check(between[0] < -60.0 && between[1] > -25.0, "bending brings lines between: %.1f to %.1f dB", between[0], between[1]);
  // The places of the second oscillator, and its beat.
  for (int how : {1, 2}) {
    bare();
    set({{p::kSecond, static_cast<float>(how)}, {p::kSecondLevel, 0.6f}, {p::kApart, 0.0f}, {p::kShape, 0.0f}});
    device.note_on(1, 220.0f, 0.7f);
    EXPECT_NEAR(off_by(go(1.5), how == 1 ? 110.0 : 330.0, 0.5, 1.5), 0.0, 1.0, "the second at its interval");
  }
  bare();
  set({{p::kSecond, 0.0f}, {p::kSecondLevel, 1.0f}, {p::kApart, 0.7071f}, {p::kShape, 0.0f}});
  device.note_on(1, 220.0f, 0.7f);
  x = go(3.0);
  int dips = 0;
  const double middle = 0.5 * rms(x, at(0.5));
  double last = 1.0;
  for (size_t i = at(0.5); i + 480 < x.size(); i += 480) {
    const double level = rms(x, i, i + 480);
    dips += level < middle && last >= middle ? 1 : 0;
    last = level;
  }
  check(dips >= 7 && dips <= 8, "two alike beat three times a second (%d in 2.5 s)", dips);
}

static void test_filter() {
  // The pressure opens it.
  double ratio[2], over[2], peak_level = 0.0;
  for (int open = 0; open < 2; ++open) {
    double colour[2];
    for (int hard = 0; hard < 2; ++hard) {
      bare();
      set({{p::kOpen, static_cast<float>(open)}, {p::kCutoff, 200.0f}, {p::kShape, 1.0f}});
      device.note_on(1, 110.0f, hard ? 1.0f : 0.1f);
      colour[hard] = centre(go(1.0), 0.6, 1.0);
    }
    ratio[open] = colour[1] / colour[0];
  }
  check(ratio[0] < 1.05 && ratio[1] > 2.0, "touch opens the filter by %.2f and %.2f", ratio[0], ratio[1]);
  // Two poles: 12 dB an octave above the corner. Resonance is a peak that holds still.
  for (int k = 0; k < 2; ++k) {
    std::vector<float> x[2];
    for (int shut = 0; shut < 2; ++shut) {
      bare();
      set({{p::kOpen, 0.0f}, {p::kCutoff, shut ? 400.0f : 6000.0f}, {p::kShape, 1.0f}, {p::kResonance, k ? 1.0f : 0.0f}});
      device.note_on(1, 110.0f, 0.8f);
      x[shut] = go(1.0);
      peak_level = std::max(peak_level, peak(x[shut]));
    }
    auto passed = [&](double hz) { return line(x[1], hz, 0.5, 1.0) - line(x[0], hz, 0.5, 1.0); };
    over[k] = passed(330.0);
    if (k == 0) check(passed(3520.0) - passed(1760.0) < -8.5 && passed(3520.0) - passed(1760.0) > -14.0, "the filter falls %.1f dB an octave", passed(3520.0) - passed(1760.0));
  }
  check(over[1] > over[0] + 8.0 && peak_level < 0.5, "resonance lifts its corner from %.1f to %.1f dB, peak %.2f", over[0], over[1], peak_level);
}

static void test_warmth() {
  // Loud notes bend, soft ones do not, and a long loud one goes on growing fuller.
  double bent[2][2], grown = 0.0;
  for (int warm = 0; warm < 2; ++warm) {
    for (int hard = 0; hard < 2; ++hard) {
      bare();
      set({{p::kShape, 0.0f}, {p::kWarmth, warm ? 0.6f : 0.0f}, {p::kOpen, 0.0f}, {p::kSwell, 0.01f}, {p::kCutoff, 3000.0f}});
      device.note_on(1, 220.0f, hard ? 1.0f : 0.02f);
      const std::vector<float> x = go(1.2);
      bent[warm][hard] = line(x, 440.0, 0.6, 1.2) - line(x, 220.0, 0.6, 1.2);
      if (warm && hard) grown = bent[1][1] - (line(x, 440.0, 0.03, 0.07) - line(x, 220.0, 0.03, 0.07));
    }
  }
  check(bent[0][1] < -45.0 && bent[1][1] > -26.0 && bent[1][0] < bent[1][1] - 6.0, "second overtone: clean %.1f, warm %.1f, warm and soft %.1f dB", bent[0][1], bent[1][1], bent[1][0]);
  check(grown > 1.5, "and it grows by %.1f dB while the note is held", grown);
  // Smooth: it gives way more than it bends, each overtone is far under the last,
  // twice as loud is no sudden stair, and the top is left alone.
  double third[3];
  for (int loud = 0; loud < 3; ++loud) {
    for (double hz : {220.0, 5000.0}) {
      livemix::ribbon::WarmStage stage;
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
      if (loud == 2) check(over[2] < over[1] - 30.0 && over[3] < over[2] - 6.0 && over[5] < over[3] - 25.0 && over[1] - db(size) < -1.5, "at its loudest: %.1f dB held, overtones %.1f, %.1f, %.1f", over[1] - db(size), over[2] - over[1], over[3] - over[1], over[5] - over[1]);
    }
  }
  check(third[2] < -36.0 && third[1] - third[0] < 14.0 && third[2] - third[1] < 14.0, "the third overtone climbs evenly: %.1f, %.1f, %.1f dB", third[0], third[1], third[2]);
}

static void test_pedal() {
  static const double kWays[7] = {1200.0, 2400.0, 701.955, -200.0, -500.0, -1200.0, -3600.0};
  for (int pedal = 0; pedal < 7; ++pedal) {
    for (float hz : {110.0f, 392.0f, 880.0f}) {
      for (float grain : {0.0f, 0.4f}) {
        bare();
        set({{p::kPedal, static_cast<float>(pedal)}, {p::kPedalMix, 1.0f}, {p::kGrain, grain}, {p::kOpen, 0.0f}, {p::kCutoff, 500.0f}});
        device.note_on(1, hz, 0.7f);
        const std::vector<float> x = go(2.2);
        const double there = hz * std::exp2(kWays[pedal] / 1200.0), off = off_by(x, there, 0.7, 2.2);
        const double main = line(x, there * std::exp2(off / 1200.0), 0.7, 2.2), left = line(x, hz, 0.7, 2.2);
        check(std::fabs(off) < 5.0 && main - spoken(there) > db(rms(x, at(0.7), at(2.2)) * 1.414) - 3.0, "pedal %d on %.0f Hz, grain %.1f: %.2f ct off, %.1f dB", pedal, hz, grain, off, main);
        if (pedal < 5) check(left < main - 20.0, "pedal %d on %.0f Hz: none of the note itself (%.1f dB)", pedal, hz, left - main);
      }
    }
  }
  // Half way down is half the interval, and none is the note.
  for (float foot : {0.0f, 0.5f}) {
    bare();
    set({{p::kPedalMix, 1.0f}, {p::kPedalFoot, foot}, {p::kPedal, 5.0f}});
    device.note_on(1, 440.0f, 0.7f);
    EXPECT_NEAR(off_by(go(1.6), 440.0 * std::exp2(-foot), 0.6, 1.6), 0.0, 5.0, "the foot stops anywhere");
  }
  // The balance, and how much grain puts beside the note.
  double level[3], beside[2];
  for (int i = 0; i < 3; ++i) {
    bare();
    set({{p::kPedalMix, 0.5f * static_cast<float>(i)}, {p::kShape, 0.0f}, {p::kOpen, 0.0f}, {p::kCutoff, 1500.0f}});
    device.note_on(1, 330.0f, 0.7f);
    const std::vector<float> x = go(1.4);
    level[i] = line(x, 660.0, 0.6, 1.4) - line(x, 330.0, 0.6, 1.4);
  }
  check(level[0] < -45.0 && level[1] > -9.0 && level[1] < 3.0 && level[2] > 30.0, "mix: the octave at %.1f, %.1f, %.1f dB", level[0], level[1], level[2]);
  for (int i = 0; i < 2; ++i) {
    bare();
    set({{p::kPedalMix, 1.0f}, {p::kGrain, i ? 0.8f : 0.0f}, {p::kShape, 0.0f}, {p::kPedal, 2.0f}});
    device.note_on(1, 330.0f, 0.7f);
    const std::vector<float> x = go(2.0);
    double power = 0.0;
    for (double hz = 420.0; hz < 570.0; hz += 2.0) {
      if (std::fabs(hz - 495.0) > 6.0) power += std::pow(tone_level(x, hz, kRate, at(0.6), at(2.0)), 2.0);
    }
    beside[i] = 10.0 * std::log10(power + 1.0e-12) - line(x, 495.0, 0.6, 2.0);
  }
  check(beside[1] > beside[0] + 12.0 && beside[1] > -15.0, "grain beside the note: %.1f to %.1f dB", beside[0], beside[1]);
  // It answers late, as such a pedal does, and not much.
  size_t begins[2];
  for (int wet = 0; wet < 2; ++wet) {
    bare();
    set({{p::kPedalMix, static_cast<float>(wet)}, {p::kSwell, 0.008f}});
    device.note_on(1, 440.0f, 1.0f);
    const std::vector<float> x = go(0.4);
    const double half = 0.3 * peak(x);
    for (begins[wet] = 0; std::fabs(x[begins[wet]]) < half;) ++begins[wet];
  }
  const double late = 1000.0 * (static_cast<double>(begins[1]) - static_cast<double>(begins[0])) / kRate;
  check(late > 3.0 && late < 45.0, "the pedal answers %.1f ms late", late);
}

static void test_foot() {
  auto foot = [](int move) {
    bare();
    set({{p::kPedalMove, static_cast<float>(move)}, {p::kFootTime, 0.8f}});
    device.note_on(1, 220.0f, 0.7f);
    std::vector<double> y;
    for (size_t i = 0; i < at(2.45); i += kTick) {
      device.process(kTick);
      y.push_back(device.meter(Ribbon::kMeterFoot));
    }
    return y;
  };
  auto when = [](const std::vector<double>& y, double share) { return y[static_cast<size_t>(ticks(0.8 * share))]; };
  const std::vector<double> down = foot(1), up = foot(2), rock = foot(3);
  check(when(down, 0.0) < 0.01 && std::fabs(when(down, 0.5) - 0.5) < 0.05 && when(down, 1.1) > 0.99 && when(down, 3.0) > 0.99, "down with the note: %.2f, %.2f, %.2f", when(down, 0.0), when(down, 0.5), when(down, 1.1));
  check(when(up, 0.0) > 0.99 && std::fabs(when(up, 0.5) - 0.5) < 0.05 && when(up, 1.1) < 0.01, "up with the note: %.2f, %.2f, %.2f", when(up, 0.0), when(up, 0.5), when(up, 1.1));
  check(when(rock, 0.0) < 0.01 && when(rock, 1.0) > 0.98 && when(rock, 2.0) < 0.02 && when(rock, 3.0) > 0.98, "down and up: %.2f, %.2f, %.2f", when(rock, 1.0), when(rock, 2.0), when(rock, 3.0));
  // The next note starts the way anew, and its sound goes along.
  bare();
  set({{p::kPedalMove, 2.0f}, {p::kFootTime, 0.5f}, {p::kPedalMix, 1.0f}, {p::kPedal, 5.0f}});
  device.note_on(1, 440.0f, 0.7f);
  EXPECT_NEAR(off_by(go(1.8), 440.0, 0.8, 1.8), 0.0, 3.0, "the foot has come up to the note");
  device.note_on(2, 440.0f, 0.7f);
  go(0.045);
  check(device.meter(Ribbon::kMeterFoot) > 0.95f, "a new note has the foot down again (%.2f)", device.meter(Ribbon::kMeterFoot));
}

static void test_strings() {
  // They ring on at the notes the finger rested on, and not where it only passed.
  double rested[2], passed[2], early[2], late[2];
  for (int i = 0; i < 2; ++i) {
    bare();
    set({{p::kStrings, i ? 0.8f : 0.0f}, {p::kRelease, 0.05f}, {p::kGlide, 0.6f}});
    device.note_on(1, 220.0f, 0.8f);
    go(1.2);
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

static void test_keys() {
  // One finger: a held key slides to the next, a chord lands on its last.
  double cent[2];
  for (int chord = 0; chord < 2; ++chord) {
    bare();
    device.set_param(p::kGlide, 0.5f);
    device.note_on(1, 220.0f, 0.7f);
    go(chord ? 0.04 : 0.1);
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
  bare();
  set({{p::kSecond, 4.0f}, {p::kSecondLevel, 1.0f}, {p::kApart, 0.0f}, {p::kGlide, 0.1f}, {p::kShape, 0.0f}});
  device.note_on(1, 220.0f, 0.7f);
  go(0.4);
  device.note_on(2, 330.0f, 0.7f);
  double moved = 0.0;
  for (double y : path(0.5, 220.0)) moved = std::max(moved, std::fabs(y));
  const std::vector<float> x = go(1.0);
  check(moved < 0.1 && line(x, 220.0, 0.1, 0.9) > -35.0 && line(x, 330.0, 0.1, 0.9) > -35.0, "two fingers, the first moved %.2f ct: %.1f and %.1f dB", moved, line(x, 220.0, 0.1, 0.9), line(x, 330.0, 0.1, 0.9));
  device.note_on(3, 392.0f, 0.7f);
  go(0.5);
  check(std::fabs(cents(device.meter(0), 220.0)) < 0.5 && std::fabs(cents(device.meter(1), 392.0)) < 0.5, "a third moves the nearer: %.1f and %.1f Hz", device.meter(0), device.meter(1));
  device.note_off(1);
  go(0.5);
  check(std::fabs(cents(device.meter(0), 330.0)) < 0.5, "a finger let go takes the key that waits (%.1f Hz)", device.meter(0));
  device.set_param(p::kSecond, 0.0f);
  device.note_off(2);
  go(0.5);
  check(std::fabs(cents(device.meter(0), 392.0)) < 0.5, "one finger again, on the key that is down (%.1f Hz)", device.meter(0));
  // One id at one pitch, another and the first again, then let go once.
  for (float how : {0.0f, 4.0f}) {
    bare();
    device.set_param(p::kSecond, how);
    for (float hz : {220.0f, 330.0f, 220.0f}) {
      device.note_on(7, hz, 0.7f);
      go(0.05);
    }
    device.note_off(7);
    go(1.6);
    check(peak(go(0.5)) == 0.0, "one key let go ends it, second %.0f", how);
  }
  // More keys than it remembers, let go in another order.
  bare();
  for (int k = 0; k < 40; ++k) device.note_on(k, key_hz(40.0f + static_cast<float>(k)), 0.6f);
  go(0.1);
  for (int k = 39; k >= 0; --k) device.note_off((k * 17) % 40);
  go(1.6);
  EXPECT(peak(go(0.2)) == 0.0, "a pile of keys ends");
}

static void test_levels() {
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
    bare();
    device.set_param(p::kRelease, 8.0f);
    device.note_on(1, 440.0f, 0.7f);
    go(0.4);
    if (ringing) device.note_off(1);
    for (float to : {-12.0f, 0.0f, 7.31f}) {
      const float from = to == -12.0f ? 0.0f : (to == 0.0f ? -12.0f : 0.0f);
      for (int i = 1; i <= 40; ++i) {
        device.note_finger(1, 0, from + (to - from) * static_cast<float>(i) / 40.0f);
        go(0.005);
      }
      EXPECT_NEAR(off_by(go(0.7), 440.0 * std::exp2(to / 12.0), 0.1, 0.7), 0.0, 3.0, ringing ? "a bend on a ringing note is in tune" : "a bend is in tune");
    }
  }
  bare();
  device.note_on(1, 60.0f, 0.7f);
  go(0.3);
  device.note_finger(1, 0, -48.0f);
  EXPECT_NEAR(path(0.3, 16.0).back(), 0.0, 0.5, "it stays at the lower end");
  device.note_finger(1, 0, 48.0f);
  EXPECT_NEAR(path(0.3, 960.0).back(), 0.0, 0.5, "four octaves up");
  EXPECT(peak(go(0.2)) < 0.5, "and it is whole there");
  // The next key takes the finger from where it was bent to, in one path.
  device.set_param(p::kGlide, 0.3f);
  device.note_on(2, 480.0f, 0.7f);
  const std::vector<double> y = path(0.8, 480.0);
  double most = 0.0;
  for (size_t k = 1; k < y.size(); ++k) most = std::max(most, std::fabs(y[k] - y[k - 1]));
  check(std::fabs(y[0] - 1200.0) < 2.0 && most < 4.0 && std::fabs(y.back()) < 0.5, "from the bend it slides on: %.1f, at most %.2f, to %.1f ct", y[0], most, y.back());
  device.note_off(2);
  EXPECT_NEAR(path(1.2, 960.0).back(), 0.0, 0.5, "and back to the key as it was bent");
  // Press: louder and brighter, with no jump, from the touch it was struck with.
  double loud = -200.0, bright = -200.0;
  for (float press : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    device.init(kRate);
    set({{p::kVibrato, 0.0f}, {p::kHand, 0.0f}, {p::kPedalMix, 0.0f}});
    device.note_on(1, 220.0f, 0.5f);
    go(0.5);
    device.note_finger(1, 1, press);
    const std::vector<float> x = go(1.2);
    double high = 0.0;
    for (int k = 6; k < 12; ++k) high += std::pow(tone_level(x, 220.0 * k, kRate, at(0.4), at(1.2)), 2.0);
    const double level = db(rms(x, at(0.4), at(1.2))), colour = 10.0 * std::log10(high) - line(x, 220.0, 0.4, 1.2);
    check(level > loud + 2.0 && colour > bright + 1.0, "press %.2f: %.1f dB, its overtones from the sixth at %.1f", press, level, colour);
    loud = level, bright = colour;
  }
  // Slide: a triangle in front, a saw at the back, the knob in the middle.
  double even[3], shade[3];
  for (int i = 0; i < 3; ++i) {
    bare();
    set({{p::kOpen, 0.0f}, {p::kCutoff, 6000.0f}});
    device.note_on(1, 220.0f, 0.7f);
    device.note_finger(1, 2, 0.5f * static_cast<float>(i));
    const std::vector<float> x = go(1.0);
    even[i] = line(x, 440.0, 0.4, 1.0) - line(x, 220.0, 0.4, 1.0);
    shade[i] = centre(x, 0.4, 1.0);
  }
  check(even[0] < -45.0 && even[2] > -7.5 && shade[1] > 1.2 * shade[0] && shade[2] > 1.2 * shade[1], "slide: second overtone at %.1f and %.1f dB, %.0f %.0f %.0f Hz", even[0], even[2], shade[0], shade[1], shade[2]);
  // In a chord one note alone moves.
  std::vector<float> chord[4];
  for (int axis = -1; axis < 3; ++axis) {
    bare();
    set({{p::kSecond, 4.0f}, {p::kSecondLevel, 1.0f}, {p::kApart, 0.0f}, {p::kShape, 0.3f}, {p::kOpen, 0.2f}, {p::kCutoff, 6000.0f}});
    device.note_on(1, 220.0f, 0.8f);
    device.note_on(2, 311.0f, 0.8f);
    go(0.3);
    if (axis >= 0) device.note_finger(2, axis, axis == 0 ? 2.0f : axis == 1 ? 0.2f : 0.0f);
    chord[axis + 1] = go(1.2);
  }
  auto one = [&](int take, double hz) { return line(chord[take], hz, 0.3, 1.2); };
  check(std::fabs(one(1, 220.0) - one(0, 220.0)) < 0.5 && one(1, 311.0) < one(0, 311.0) - 30.0 && std::fabs(one(1, 311.0 * std::exp2(1.0 / 6.0)) - one(0, 311.0)) < 1.0, "one note bends: the other %.2f dB, itself %.1f", one(1, 220.0) - one(0, 220.0), one(1, 311.0) - one(0, 311.0));
  check(std::fabs(one(2, 220.0) - one(0, 220.0)) < 0.5 && one(2, 311.0) < one(0, 311.0) - 8.0, "one note is let up: the other %.2f dB, itself %.1f", one(2, 220.0) - one(0, 220.0), one(2, 311.0) - one(0, 311.0));
  check(std::fabs(one(3, 440.0) - one(0, 440.0)) < 0.5 && one(3, 622.0) < one(0, 622.0) - 3.0, "one note slides: the other %.2f dB, itself %.1f", one(3, 440.0) - one(0, 440.0), one(3, 622.0) - one(0, 622.0));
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
    if (!finite(s.left) || !finite(s.right)) top = 99.0;
    top = std::max(top, std::max(peak(s.left), peak(s.right)));
  }
  check(top < 1.0, "a thousand random values stay whole (%.2f)", top);
  for (int id = 0; id < 4; ++id) device.note_off(id);
  render(device, 18.0f, kRate);
  EXPECT(peak(render(device, 0.2f, kRate).left) == 0.0, "and it goes to sleep");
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
  for (float gap : {0.2f, 0.24f, 0.26f, 0.28f, 0.3f, 0.32f, 0.34f, 0.36f, 0.38f, 0.42f, 0.9f}) {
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
  test_roll();
  test_other_hand();
  test_line();
  test_tone();
  test_filter();
  test_warmth();
  test_pedal();
  test_foot();
  test_strings();
  test_keys();
  test_levels();
  test_finger();
  test_clicks();
  test_sameness();
  device.init(kRate);
  set({{p::kSecond, 4.0f}, {p::kSecondLevel, 0.8f}, {p::kPedal, 1.0f}, {p::kPedalMix, 0.5f}, {p::kStrings, 0.6f}, {p::kGrain, 0.6f}});
  for (int k = 0; k < 8; ++k) device.note_on(k, key_hz(45.0f + 4.0f * static_cast<float>(k)), 0.7f);
  report_cost("ribbon, eight keys held", 10.0f, kRate, [] { render(device, 10.0f, kRate); });
  return finish("ribbon");
}
