// Punch Desk, measured: what a stroke, a tone and a mix look like after it.

#include <algorithm>
#include <ctime>
#include <functional>

#include "../devices/punch-desk/punch_desk.h"
#include "desk_test_whole.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace livemix::punch_desk;
using namespace testkit;

namespace {

constexpr float kRate = 48000.0f;
constexpr int kLate = PunchDesk::kLatency;
const char* const kPlaces[3] = {"channel", "group", "sum"};
PunchDesk device;

struct Knob { int id; float value; };
using Knobs = std::vector<Knob>;

// Most tests measure the circuit by itself; what the desk does to the balance on
// top of that is measured in desk_test_whole.h, and what has to hold for all of
// it is run a second time with this off.
bool circuit_alone = true;

void lay(const Knobs& knobs, float rate = kRate) {
  device.init(rate);
  if (circuit_alone) device.circuit_alone();
  for (const Knob& knob : knobs) device.set_param(knob.id, knob.value);
}
Stereo through(const Knobs& knobs, const std::vector<float>& left, const std::vector<float>& right, float rate = kRate) {
  lay(knobs, rate);
  return run(device, left, right);
}
std::vector<float> through(const Knobs& knobs, const std::vector<float>& x, float rate = kRate) {
  return through(knobs, x, x, rate).left;
}
Knobs with(Knobs knobs, const Knobs& more) {
  knobs.insert(knobs.end(), more.begin(), more.end());
  return knobs;
}
Knobs in(int place, const Knobs& more = {}) { return with({{kPlace, static_cast<float>(place)}}, more); }

// A line of the report, which is also what fails if it is not so.
char label[240];
template <typename... Values>
const char* say(const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values...);
  std::printf("%s\n", label);
  return label;
}

float gain(float level) { return kit::db_to_gain(level); }
std::vector<float> plus(std::vector<float> x, const std::vector<float>& y, float by = 1.0f) {
  for (size_t i = 0; i < x.size() && i < y.size(); ++i) x[i] += by * y[i];
  return x;
}
std::vector<float> scaled(const std::vector<float>& x, float by) { return plus(std::vector<float>(x.size(), 0.0f), x, by); }
std::vector<float> then(std::vector<float> x, const std::vector<float>& y) {
  x.insert(x.end(), y.begin(), y.end());
  return x;
}
// The output with the device's delay taken off, as long as the input was.
std::vector<float> on_time(const std::vector<float>& y) { return then(std::vector<float>(y.begin() + kLate, y.end()), std::vector<float>(kLate, 0.0f)); }
double level_at(const std::vector<float>& y, double hz, double rate = kRate) {
  return db(tone_level(y, hz, rate, y.size() / 2));
}
// What the desk does to a sine, in dB.
double response(const Knobs& knobs, float hz, float level, float rate = kRate) {
  return level_at(through(knobs, sine(hz, hz < 100.0f ? 0.7f : 0.35f, rate, gain(level)), rate), hz, rate) - level;
}
// Harmonic n of a sine, in dB under it.
double harmonic(const std::vector<float>& y, double hz, int n, double rate = kRate) {
  return level_at(y, hz * n, rate) - level_at(y, hz, rate);
}
size_t at(double seconds) { return static_cast<size_t>(seconds * kRate); }

// A drum: a few milliseconds of stick, then a body at `hz` that rings.
std::vector<float> stroke(float hz, float level, float seconds = 0.5f) {
  std::vector<float> x(at(seconds));
  kit::Rng rng;
  rng.seed(11u);
  for (size_t i = 0; i < x.size(); ++i) {
    const float t = static_cast<float>(i) / kRate;
    const float stick = 0.55f * rng.bipolar() * std::exp(-t / 0.003f);
    const float body = std::sin(6.2831853f * (hz * t + 0.5f * (1.0f - std::exp(-t / 0.012f)))) * std::exp(-t / 0.14f);
    x[i] = level * (stick + 0.7f * body * (1.0f - std::exp(-t / 0.0007f)));
  }
  return x;
}

struct Blow {
  double front, body;  // the peak of the first 5 ms and of 25 to 120 ms, in dB
};
Blow blow(const std::vector<float>& x) { return {db(peak(x, 0, at(0.005))), db(peak(x, at(0.025), at(0.12)))}; }

// The input, late, bit for bit.
bool untouched(const Stereo& y, const std::vector<float>& left, const std::vector<float>& right) {
  bool same = true;
  for (size_t i = kLate; i < left.size(); ++i) same = same && y.left[i] == left[i - kLate] && y.right[i] == right[i - kLate];
  return same;
}

void test_none() {
  const std::vector<float> left = noise(0.4f, kRate, 0.9f), right = noise(0.4f, kRate, 0.9f);
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through(in(place, {{kAmount, 0.0f}, {kStrip, 9.0f}, {kGain, 18.0f}, {kSnap, 1.0f}, {kIron, 1.0f}, {kHiss, 1.0f}}), left, right);
    EXPECT(untouched(y, left, right), "with no amount a desk is the input, bit for bit, whatever else is set");
  }
  // Taken off and put on while it sounds, it comes back to the bit.
  device.init(kRate);
  run(device, left, right);
  device.set_param(kAmount, 0.0f);
  run(device, left, right);
  EXPECT(untouched(run(device, left, right), left, right), "a desk turned to none is the input bit for bit");
}

void test_home() {
  double least = 0.0, most = 0.0;
  for (float hz : {40.0f, 63.0f, 125.0f, 400.0f, 1000.0f, 3000.0f, 5700.0f, 10000.0f, 15000.0f}) {
    double all = 0.0;
    for (int place = 0; place < 3; ++place) {
      const double y = response(in(place, {{kStrip, 7.0f}}), hz, -18.0f);
      std::snprintf(label, sizeof label, "a %s is flat within half a decibel at %g Hz: %+.2f", kPlaces[place], hz, y);
      EXPECT(std::fabs(y) < 0.5, label);
      all += y;
    }
    least = std::min(least, all), most = std::max(most, all);
  }
  EXPECT(most - least < 1.2, say("channel, group and sum in a row at home, 40 Hz to 15 kHz: %+.2f to %+.2f dB", least, most));
  for (float drive : {-6.0f, 6.0f}) {
    EXPECT_NEAR(response({{kGain, drive}}, 1000.0f, -18.0f), response({}, 1000.0f, -18.0f + drive), 0.03, "a tone driven is held as one that much louder");
    EXPECT_NEAR(response({{kGain, drive}}, 1000.0f, -18.0f), 0.0, 0.35, "the gain is given back at home");
  }
}

void test_harmonics() {
  // A level, and the most the harmonics 2, 3, 5 and 7 may stand at there. At
  // the top this desk may bend further than a gentle one, but no harder.
  const double limits[3][5] = {{-18.0, -46.0, -70.0, -95.0, -110.0}, {-6.0, -38.0, -50.0, -72.0, -88.0}, {0.0, -32.0, -30.0, -55.0, -70.0}};
  double nearest = 100.0;
  for (int place = 0; place < 3; ++place) {
    for (float hz : {200.0f, 1000.0f, 3000.0f}) {
      std::printf("%s, %4g Hz, harmonics 2 3 5 7 at -18, -6, 0 dBFS:", kPlaces[place], hz);
      for (const double* limit : limits) {
        const std::vector<float> y = through(in(place), sine(hz, 0.8f, kRate, gain(static_cast<float>(limit[0]))));
        const double h[4] = {harmonic(y, hz, 2), harmonic(y, hz, 3), harmonic(y, hz, 5), harmonic(y, hz, 7)};
        std::printf(" %.0f %.0f %.0f %.0f;", h[0], h[1], h[2], h[3]);
        std::snprintf(label, sizeof label, "%s: at %g dBFS %g Hz bends no further than a smooth circuit does", kPlaces[place], limit[0], hz);
        const double core = hz < 300.0f ? 4.0 : 0.0;  // over -95 dB the lows may have this much more, of the core
        EXPECT(h[0] < limit[1] && h[1] < limit[2] && h[2] < limit[3] + core && h[3] < limit[4] + core, label);
      }
      std::printf("\n");
    }
    const double full = harmonic(through(in(place), sine(500.0f, 0.6f, kRate)), 500.0, 3);
    EXPECT(full > -44.0, "pushed to the top it steps forward: a third harmonic one can hear");
    // Step by step: no stair in the third harmonic up to 12 dB over full scale.
    double before = 0.0, steepest = 0.0;
    for (float level = -15.0f; level <= 12.0f; level += 3.0f) {
      const double now = harmonic(through(in(place), sine(500.0f, 0.6f, kRate, gain(level))), 500.0, 3);
      if (now > -60.0) steepest = std::max(steepest, now - before);
      before = now;
    }
    EXPECT(steepest < 9.5, say("%s: the bend comes in along a slope, third harmonic up by %.1f dB at the most for 3 dB more", kPlaces[place], steepest));
  }
  for (int strip = 1; strip <= 32; ++strip) {
    for (float level : {-6.0f, 3.0f}) {
      const std::vector<float> y = through({{kStrip, static_cast<float>(strip)}}, sine(500.0f, 0.5f, kRate, gain(level)));
      nearest = std::min(nearest, harmonic(y, 500.0, 3) - harmonic(y, 500.0, 2));
    }
  }
  EXPECT(nearest > 2.0, say("the third harmonic stands over the second by %.1f dB or more, on every strip", nearest));
}

// A chord of four notes with their partials: what comes out beside them is
// dirt. All of them turn a whole number of times in the stretch measured.
void test_chord() {
  const int length = 32768;
  std::vector<double> turns;
  std::vector<float> x(static_cast<size_t>(3 * length), 0.0f);
  for (double note : {98.0, 147.2, 233.5, 349.7}) {
    for (int k = 1; k <= 14; ++k) {
      const double turn = std::round(note * k * length / kRate);
      if (std::find(turns.begin(), turns.end(), turn) == turns.end()) turns.push_back(turn);
      for (size_t i = 0; i < x.size(); ++i) x[i] += static_cast<float>(std::sin(2.0 * kPi * turn * static_cast<double>(i) / length + 2.4 * turn) / std::pow(k, 1.3));
    }
  }
  const double level[3] = {-18.0, -12.0, -8.0}, most[3] = {-46.0, -38.0, -30.0};  // rms, and the most dirt
  for (int place = 0; place < 3; ++place) {
    for (int i = 0; i < 3; ++i) {
      const std::vector<float> y = through(in(place), scaled(x, gain(static_cast<float>(level[i])) / static_cast<float>(rms(x))));
      const size_t from = y.size() - static_cast<size_t>(length);
      const double all = rms(y, from) * rms(y, from);
      double tones = 0.0;
      for (double turn : turns) {
        double re = 0.0, im = 0.0;
        for (int n = 0; n < length; ++n) re += y[from + static_cast<size_t>(n)] * std::cos(2.0 * kPi * turn * n / length), im += y[from + static_cast<size_t>(n)] * std::sin(2.0 * kPi * turn * n / length);
        tones += 2.0 * (re * re + im * im) / (static_cast<double>(length) * length);
      }
      const double dirt = 10.0 * std::log10(std::max(all - tones, 1.0e-20) / all);
      EXPECT(dirt < most[i], say("%s: the dirt under a chord at %.0f dBFS is %.0f dB down", kPlaces[place], level[i], -dirt));
    }
  }
}

void test_overload() {
  // It comes back from an overload along one slope: no step, no thump.
  std::vector<float> x = sine(1000.0f, 1.2f, kRate, 0.05f);
  for (size_t i = 0; i < at(0.3); ++i) x[i] *= 60.0f;
  const std::vector<float> y = on_time(through({}, x));
  const auto held = [&](double when) { return db(rms(y, at(when), at(when + 0.01)) / rms(x, at(when), at(when + 0.01))); };
  double most = 0.0;
  for (double when = 0.31; when < 1.1; when += 0.01) most = std::max(most, std::fabs(held(when + 0.01) - held(when)));
  const double thump = db(std::fabs(mean(y, at(0.31), at(0.35))) / 3.0);
  std::printf("after an overload of 9 dB over full scale: %+.2f, %+.2f, %+.2f and %+.2f dB after 10, 100, 400 and 800 ms, %.0f dB left standing\n", held(0.31), held(0.4), held(0.7), held(1.1), thump);
  EXPECT(held(0.31) < -1.0 && most < 0.8 && thump < -50.0, "it recovers without a step or a thump");
  EXPECT(std::fabs(held(0.7)) < 0.7 && std::fabs(held(1.1)) < 0.2, "and is back within a second");
}

// Two high tones at once, and what is folded back from one.
void test_highs() {
  for (int place = 0; place < 3; ++place) {
    const std::vector<float> two = through(in(place), plus(sine(5000.0f, 0.5f, kRate, 0.5f), sine(6000.0f, 0.5f, kRate, 0.5f)));
    const double third = std::max(level_at(two, 4000.0), level_at(two, 7000.0)) - level_at(two, 5000.0), low = level_at(two, 1000.0) - level_at(two, 5000.0);
    double worst = 0.0;
    for (double hz : {5010.0, 9010.0, 13010.0}) {
      const std::vector<float> y = through(in(place), sine(static_cast<float>(hz), 0.5f, kRate, 1.0f));
      for (int n = 2; n < 40; ++n) {
        double f = std::fmod(n * hz, 48000.0);
        if (f > 24000.0) f = 48000.0 - f;
        if (n * hz > 24000.0 && f > 40.0 && f < 20000.0) worst = std::max(worst, tone_level(y, f, kRate, y.size() / 2));
      }
    }
    EXPECT(third < -30.0 && low < -44.0 && db(worst) < -80.0, say("%s at 0 dBFS: 5 and 6 kHz make %.0f dB beside them and %.0f at 1 kHz; 5, 9 and 13 kHz fold back at %.0f dBFS", kPlaces[place], third, low, db(worst)));
  }
}

// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<PunchDesk, punch_desk::Front> whole(device, "punch-desk", kPlace, kGain, 6);
  whole.keeps_its_promises();
  whole.hisses_by_itself(kStrip, kHiss, 1.0f);
  // Fronts step out and what falls behind them is kept short.
  for (int place = 0; place < 3; ++place) {
    const auto [front, later] = whole.step(place, 700.0f, -8.0f);
    std::snprintf(label, sizeof label, "%s: a stroke has %+.2f dB in its first moment and %+.2f later", kPlaces[place], front, later);
    EXPECT(front > later + (place == 2 ? 0.4 : 1.0) && front < later + 3.0, label);
  }
  std::vector<float> stroke = sine(60.0f, 1.0f, kRate, 0.5f);
  for (size_t i = 0; i < stroke.size(); ++i) stroke[i] *= static_cast<float>(std::exp(-9.0 * i / kRate));
  const Stereo with = whole.through({stroke, stroke}, 1, true), without = whole.through({stroke, stroke}, 1, false);
  const auto at = [&](float from) { const size_t i = static_cast<size_t>(from * kRate); return db(rms(with.left, i, i + 2400) / rms(without.left, i, i + 2400)); };
  std::snprintf(label, sizeof label, "a low that falls away in a group has %+.2f dB as it begins and %+.2f a third of a second on", at(0.0f), at(0.33f));
  EXPECT(at(0.0f) > at(0.33f) + 2.0, label);
  const double low = whole.turned(0, 45.0f, -18.0f), middle = whole.turned(0, 1500.0f, -18.0f);
  std::snprintf(label, sizeof label, "the lows of a channel are dry, %+.2f dB, and its middle is firm, %+.2f", low, middle);
  EXPECT(middle - low > 1.8, label);
}

}  // namespace

#include "punch_desk_test_music.h"
#include "punch_desk_test_faults.h"

int main() {
  Conformance spec{"punch-desk", kNumParams, kParamMin, kParamMax, kParamDefault};
  spec.tail_seconds = 7.0f;
  spec.max_peak = 120.0f;  // 24 dB of output, 12 of a band and 6 of the ring: no more than what is asked for
  check_effect(device, spec, 48000.0f);
  for (void (*test)() : {test_none, test_home, test_harmonics, test_chord, test_overload, test_highs, test_strokes, test_pushed, test_iron, test_tight_lows,
                         test_equaliser, test_places_and_strips, test_hiss, test_clicks, test_bad_input, test_blocks_and_rates}) {
    test();
  }
  circuit_alone = false;
  for (void (*test)() : {test_none, test_hiss, test_clicks, test_bad_input, test_blocks_and_rates, test_the_whole_desk, test_cost}) test();
  return finish("punch-desk");
}
