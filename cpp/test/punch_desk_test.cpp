// Punch Desk, measured: what a stroke, a tone and a mix look like after it.

#include <algorithm>
#include <ctime>
#include <functional>
#include <initializer_list>
#include <memory>

#include "../devices/punch-desk/punch_desk.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace livemix::punch_desk;
using namespace testkit;

namespace {

constexpr float kRate = 48000.0f;
constexpr int kLate = PunchDesk::kLatency;
const char* const kPlaces[3] = {"channel", "group", "sum"};
char label[240];
PunchDesk device;

struct Knob {
  int id;
  float value;
};
using Knobs = std::vector<Knob>;

Stereo through(const Knobs& knobs, const std::vector<float>& left, const std::vector<float>& right, float rate = kRate,
               int block = kBlock) {
  device.init(rate);
  for (const Knob& knob : knobs) device.set_param(knob.id, knob.value);
  return run(device, left, right, block);
}
std::vector<float> through(const Knobs& knobs, const std::vector<float>& x, float rate = kRate) {
  return through(knobs, x, x, rate).left;
}
Knobs with(Knobs knobs, const Knobs& more) {
  knobs.insert(knobs.end(), more.begin(), more.end());
  return knobs;
}

float gain(float level) { return kit::db_to_gain(level); }
std::vector<float> scaled(std::vector<float> x, float by) {
  for (float& v : x) v *= by;
  return x;
}
// The output with the device's delay taken off, as long as the input was.
std::vector<float> on_time(const std::vector<float>& y) {
  std::vector<float> out(y.begin() + kLate, y.end());
  out.resize(y.size(), 0.0f);
  return out;
}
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
  for (size_t i = kLate; i < left.size(); ++i)
    if (y.left[i] != left[i - kLate] || y.right[i] != right[i - kLate]) return false;
  return true;
}

void test_none() {
  const std::vector<float> left = noise(0.4f, kRate, 0.9f), right = noise(0.4f, kRate, 0.9f);
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through({{kPlace, static_cast<float>(place)}, {kAmount, 0.0f}, {kStrip, 9.0f}, {kGain, 18.0f}, {kSnap, 1.0f}, {kIron, 1.0f}, {kHiss, 1.0f}}, left, right);
    std::snprintf(label, sizeof label, "with no amount a %s is the input, bit for bit, whatever else is set", kPlaces[place]);
    EXPECT(untouched(y, left, right), label);
  }
  // Taken off and put on while it sounds, it comes back to the bit.
  device.init(kRate);
  run(device, left, right);
  device.set_param(kAmount, 0.0f);
  run(device, left, right);
  EXPECT(untouched(run(device, left, right), left, right), "a desk turned to none is the input bit for bit");
}

void test_home() {
  double three_low = 0.0, three_high = 0.0;
  for (float hz : {40.0f, 63.0f, 125.0f, 400.0f, 1000.0f, 3000.0f, 6500.0f, 10000.0f, 15000.0f}) {
    double all = 0.0;
    for (int place = 0; place < 3; ++place) {
      const double y = response({{kPlace, static_cast<float>(place)}, {kStrip, 7.0f}}, hz, -18.0f);
      std::snprintf(label, sizeof label, "a %s is flat within half a decibel at %g Hz: %+.2f", kPlaces[place], hz, y);
      EXPECT(std::fabs(y) < 0.5, label);
      all += y;
    }
    three_low = std::min(three_low, all), three_high = std::max(three_high, all);
  }
  std::printf("channel, group and sum in a row at home, 40 Hz to 15 kHz: %+.2f to %+.2f dB\n", three_low, three_high);
  EXPECT(three_high - three_low < 1.0, "three desks in a row are flat within a decibel");
  // The gain is given back: a tone driven by 6 dB is held as one 6 dB louder.
  for (float drive : {-6.0f, 6.0f}) {
    EXPECT_NEAR(response({{kGain, drive}}, 1000.0f, -18.0f), response({}, 1000.0f, -18.0f + drive), 0.03, "gain is given back at home");
    EXPECT_NEAR(response({{kGain, drive}}, 1000.0f, -18.0f), 0.0, 0.25, "and home keeps its level");
  }
}

// A level and the most each harmonic may stand at there, in dB under the tone.
struct Limit {
  float level;
  double second, third, fifth, seventh;
};

void test_harmonics() {
  const Limit limits[3] = {{-18.0f, -46.0, -70.0, -95.0, -110.0}, {-6.0f, -38.0, -50.0, -72.0, -88.0}, {0.0f, -32.0, -36.0, -55.0, -70.0}};
  double nearest = 100.0;
  for (int place = 0; place < 3; ++place) {
    for (float hz : {200.0f, 1000.0f, 3000.0f}) {
      std::printf("%s, %4g Hz: 2nd, 3rd, 5th and 7th harmonic", kPlaces[place], hz);
      for (const Limit& limit : limits) {
        const std::vector<float> y = through({{kPlace, static_cast<float>(place)}}, sine(hz, 0.8f, kRate, gain(limit.level)));
        const double h[4] = {harmonic(y, hz, 2), harmonic(y, hz, 3), harmonic(y, hz, 5), harmonic(y, hz, 7)};
        std::printf("%s at %g dBFS %.0f %.0f %.0f %.0f", limit.level < -10.0f ? "" : ",", limit.level, h[0], h[1], h[2], h[3]);
        std::snprintf(label, sizeof label, "%s: at %g dBFS %g Hz bends no further than a smooth circuit does", kPlaces[place], limit.level, hz);
        const double core = hz < 300.0f ? 4.0 : 0.0;  // over -95 dB the lows may have this much more, of the core
        EXPECT(h[0] < limit.second && h[1] < limit.third && h[2] < limit.fifth + core && h[3] < limit.seventh + core, label);
      }
      std::printf("\n");
    }
    // Step by step: no stair in the third harmonic up to 12 dB over full scale.
    double before = 0.0, steepest = 0.0;
    for (float level = -15.0f; level <= 12.0f; level += 3.0f) {
      const double now = harmonic(through({{kPlace, static_cast<float>(place)}}, sine(500.0f, 0.6f, kRate, gain(level))), 500.0, 3);
      if (now > -60.0) steepest = std::max(steepest, now - before);
      before = now;
    }
    std::snprintf(label, sizeof label, "%s: the third harmonic grows by %.1f dB at the most for 3 dB more, once it is over -60", kPlaces[place], steepest);
    std::printf("%s\n", label);
    EXPECT(steepest < 7.5, label);
  }
  for (int strip = 1; strip <= 32; ++strip) {
    for (float level : {-12.0f, -6.0f, 3.0f}) {
      const std::vector<float> y = through({{kStrip, static_cast<float>(strip)}}, sine(500.0f, 0.5f, kRate, gain(level)));
      const double second = harmonic(y, 500.0, 2), third = harmonic(y, 500.0, 3);
      if (std::max(second, third) > -90.0) nearest = std::min(nearest, third - second);  // under it neither is there
    }
  }
  std::printf("the third harmonic stands over the second by %.1f dB or more, on every strip\n", nearest);
  EXPECT(nearest > 2.0, "more third harmonic than second, at every level and on every strip");
  // Iron: at one level the lows bend first, and the knob takes it away.
  const auto low = [](float hz, float iron) {
    return harmonic(through({{kPlace, 2.0f}, {kIron, iron}}, sine(hz, 1.0f, kRate, gain(-6.0f))), hz, 3);
  };
  const double deep = low(50.0f, 0.5f), high = low(300.0f, 0.5f), bare = low(50.0f, 0.0f), bare_high = low(300.0f, 0.0f), hot = low(150.0f, 1.0f);
  std::printf("sum at -6 dBFS, third harmonic of 50 and 300 Hz: %.0f and %.0f dB; with no iron %.0f and %.0f; of 150 Hz with all of it %.0f\n", deep, high, bare, bare_high, hot);
  EXPECT(deep > high + 6.0, "the iron bends the deepest first");
  EXPECT(bare < bare_high + 1.0, "with no iron it does not");
  EXPECT(hot > low(150.0f, 0.5f) + 12.0, "hit hard, the iron is full in the middle lows");
}

// A chord of four notes with their partials: what comes out beside them is
// dirt. All of them turn a whole number of times in the stretch measured.
void test_chord() {
  const int length = 32768;
  std::vector<double> turns;
  std::vector<float> x(static_cast<size_t>(3 * length), 0.0f);
  const double notes[4] = {98.0, 147.0, 233.0, 349.0};
  for (int n = 0; n < 4; ++n) {
    for (int k = 1; k <= 14; ++k) {
      const double bin = std::round(notes[n] * k * (1.0 + 0.0007 * n) * length / kRate);
      if (std::find(turns.begin(), turns.end(), bin) == turns.end()) turns.push_back(bin);
      for (size_t i = 0; i < x.size(); ++i)
        x[i] += static_cast<float>(std::sin(2.0 * kPi * bin * static_cast<double>(i) / length + 2.4 * bin) / std::pow(k, 1.3));
    }
  }
  const double level[3] = {-18.0, -12.0, -8.0}, most[3] = {-46.0, -38.0, -30.0};  // rms, and the most dirt
  for (int place = 0; place < 3; ++place) {
    std::printf("%s: dirt under a chord at -18, -12 and -8 dBFS", kPlaces[place]);
    for (int i = 0; i < 3; ++i) {
      const std::vector<float> y = through({{kPlace, static_cast<float>(place)}}, scaled(x, gain(static_cast<float>(level[i])) / static_cast<float>(rms(x))));
      const std::vector<float> end(y.end() - length, y.end());
      const double all = rms(end) * rms(end);
      double tones = 0.0;
      for (double bin : turns) {
        double re = 0.0, im = 0.0;
        for (int n = 0; n < length; ++n) re += end[n] * std::cos(2.0 * kPi * bin * n / length), im += end[n] * std::sin(2.0 * kPi * bin * n / length);
        tones += 2.0 * (re * re + im * im) / (static_cast<double>(length) * length);
      }
      const double dirt = 10.0 * std::log10(std::max(all - tones, 1.0e-20) / all);
      std::printf(" %.0f", dirt);
      EXPECT(dirt < most[i], "a chord stays clean, however loud it is played");
    }
    std::printf(" dB\n");
  }
}

void test_overload() {
  // It comes back from an overload along one slope: no step, no thump.
  std::vector<float> x = sine(1000.0f, 1.2f, kRate, 0.05f);
  for (size_t i = 0; i < at(0.3); ++i) x[i] *= 60.0f;
  const std::vector<float> y = on_time(through({{kSnap, 0.5f}}, x));
  const auto held = [&](double when) { return db(rms(y, at(when), at(when + 0.01)) / rms(x, at(when), at(when + 0.01))); };
  std::printf("after an overload of 9 dB over full scale: %+.2f, %+.2f and %+.2f dB after 10, 100 and 400 ms\n", held(0.31), held(0.4), held(0.7));
  double most = 0.0;
  for (double when = 0.31; when < 1.1; when += 0.01) most = std::max(most, std::fabs(held(when + 0.01) - held(when)));
  EXPECT(held(0.31) < -1.0 && most < 0.7, "it recovers without a step");
  EXPECT(std::fabs(held(0.7)) < 0.15, "and is back within four tenths of a second");
  const double thump = db(std::fabs(mean(y, at(0.31), at(0.35))) / 3.0);
  std::printf("what it leaves standing is %.0f dB under it\n", thump);
  EXPECT(thump < -50.0, "and leaves no thump");
}

// Two high tones at once, and what is folded back from one.
void test_highs() {
  for (int place = 0; place < 3; ++place) {
    const Knobs here = {{kPlace, static_cast<float>(place)}};
    std::vector<float> x = sine(5000.0f, 0.5f, kRate, 0.5f);
    const std::vector<float> second = sine(6000.0f, 0.5f, kRate, 0.5f);
    for (size_t i = 0; i < x.size(); ++i) x[i] += second[i];
    const std::vector<float> two = through(here, x);
    const double third = std::max(level_at(two, 4000.0), level_at(two, 7000.0)) - level_at(two, 5000.0), low = level_at(two, 1000.0) - level_at(two, 5000.0);
    double worst = 0.0;
    for (double hz : {5010.0, 9010.0, 13010.0}) {
      const std::vector<float> y = through(here, sine(static_cast<float>(hz), 0.5f, kRate, 1.0f));
      for (int n = 2; n < 40; ++n) {
        double f = std::fmod(n * hz, 48000.0);
        if (f > 24000.0) f = 48000.0 - f;
        if (n * hz > 24000.0 && f > 40.0 && f < 20000.0) worst = std::max(worst, tone_level(y, f, kRate, y.size() / 2));
      }
    }
    std::snprintf(label, sizeof label, "%s at 0 dBFS: 5 and 6 kHz make %.0f dB beside them and %.0f at 1 kHz; 5, 9 and 13 kHz fold back at %.0f dBFS", kPlaces[place], third, low, db(worst));
    std::printf("%s\n", label);
    EXPECT(third < -42.0 && low < -44.0 && db(worst) < -80.0, label);
  }
}

}  // namespace

#include "punch_desk_test_music.h"
#include "punch_desk_test_faults.h"

int main() {
  Conformance spec;
  spec.name = "punch-desk";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 7.0f;
  spec.max_peak = 150.0f;  // 24 dB of output over 12 dB of each band, and highs meet no rail
  check_effect(device, spec, 48000.0f);
  test_none();
  test_home();
  test_harmonics();
  test_chord();
  test_overload();
  test_highs();
  test_strokes();
  test_tight_lows();
  test_equaliser();
  test_places_and_strips();
  test_hiss();
  test_clicks();
  test_bad_input();
  test_blocks_and_rates();
  test_cost();
  return finish("punch-desk");
}
