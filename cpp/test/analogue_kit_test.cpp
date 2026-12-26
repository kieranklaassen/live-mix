// The four-pole filters (cpp/kit/four_pole.h) and the bucket line
// (cpp/kit/bucket.h), each law of theirs held to a measurement.

#include "../kit/bucket.h"
#include "../kit/four_pole.h"
#include "../kit/oversample.h"
#include "support/test_kit.h"

#include <cstdlib>
#include <new>

using namespace livemix;
using namespace testkit;
using kit::BitingPole;
using kit::BitingPoles;
using kit::BucketLine;
using kit::RoundPole;

static long allocations = 0;
void* operator new(std::size_t size) {
  ++allocations;
  void* p = std::malloc(size);
  if (!p) std::abort();
  return p;
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace {

constexpr float kInner = 96000.0f;

double cents(double hz, double of) { return 1200.0 * std::log2(hz / of); }

// Frequency from the first upward crossing of the mean to the last.
double crossing_pitch(const std::vector<float>& x, double rate) {
  const double middle = mean(x);
  double first = -1.0, last = -1.0;
  int turns = 0;
  for (size_t i = 1; i < x.size(); ++i) {
    const double a = x[i - 1] - middle, b = x[i] - middle;
    if (a < 0.0 && b >= 0.0) {
      const double at = static_cast<double>(i) - 1.0 + a / (a - b);
      if (first < 0.0) {
        first = at;
      } else {
        ++turns;
      }
      last = at;
    }
  }
  return turns > 0 ? turns * rate / (last - first) : 0.0;
}

// What a filter sings by itself, started by a small knock.
template <typename Pole>
std::vector<float> sung(float hz, float resonance, float rate) {
  Pole pole;
  pole.prepare(rate, 64);
  pole.set(hz, resonance);
  const int before = static_cast<int>(rate * 250.0f / hz);
  const int length = static_cast<int>(rate * std::max(0.25f, 40.0f / hz));
  std::vector<float> out(static_cast<size_t>(length));
  for (int i = 0; i < before; ++i) pole.process(i < 8 ? 0.1f : 0.0f);
  for (float& y : out) y = pole.process(0.0f);
  return out;
}

template <typename Pole>
std::vector<float> through(const std::vector<float>& x, float hz, float resonance, float rate) {
  Pole pole;
  pole.prepare(rate, 64);
  pole.set(hz, resonance);
  std::vector<float> out(x.size());
  for (size_t i = 0; i < x.size(); ++i) out[i] = pole.process(x[i]);
  return out;
}

// Level in dB of a quiet or loud sine after the filter, against what went in.
template <typename Pole>
double passed_db(float tone, float gain, float hz, float resonance) {
  const auto x = sine(tone, 0.5f, kInner, gain);
  const auto y = through<Pole>(x, hz, resonance, kInner);
  return db(tone_level(y, tone, kInner, y.size() / 2) / gain);
}

// --- the filters ------------------------------------------------------------------------

template <typename Pole>
void test_singing(const char* name, double low_third, double high_level) {
  for (float rate : {88200.0f, 96000.0f, 192000.0f}) {
    double worst = 0.0, worst_octave = 0.0;
    for (float resonance : {0.94f, 1.0f}) {
      double before = 0.0;
      for (int octave = 0; octave <= 8; ++octave) {
        const float hz = 31.25f * static_cast<float>(1 << octave);
        const double off = cents(crossing_pitch(sung<Pole>(hz, resonance, rate), rate), hz);
        worst = std::max(worst, std::fabs(off));
        if (octave > 0) worst_octave = std::max(worst_octave, std::fabs(off - before));
        before = off;
      }
    }
    std::printf("%s sings within %.2f cents, its octaves within %.2f, at %.0f Hz\n", name, worst,
                worst_octave, rate);
    EXPECT(worst < 5.0, "a filter sings at the cutoff asked for");
    EXPECT(worst_octave < 5.0, "each of eight octaves is an octave");
  }
  const auto y = sung<Pole>(500.0f, 1.0f, kInner);
  const double one = tone_level(y, 500.0, kInner);
  const double second = db(tone_level(y, 1000.0, kInner) / one);
  const double third = db(tone_level(y, 1500.0, kInner) / one);
  std::printf("%s sings at %.3f, second harmonic %.1f dB, third %.1f dB\n", name, one, second, third);
  EXPECT_NEAR(one, high_level, 0.01, "the level a filter sings at");
  EXPECT(second < -50.0 && third < low_third, "a filter sings a clean sine");
}

template <typename Pole>
void test_rest(const char* name) {
  Pole pole;
  pole.prepare(kInner, 64);
  pole.set(1000.0f, 1.0f);
  bool silent = true;
  for (int i = 0; i < 96000; ++i) silent = silent && pole.process(0.0f) == 0.0f;
  EXPECT(silent, "a filter at rest is silent, whatever its resonance");

  // Just under the singing point it dies away, to exact zero, and no number on
  // the way is small enough to be slow.
  for (float hz : {20.0f, 1000.0f, 20000.0f}) {
    pole.reset();
    pole.set(hz, hz < 100.0f ? 0.5f : 0.88f);
    for (int i = 0; i < 960; ++i) pole.process(0.8f);
    int last = 0;
    bool slow = false;
    const int length = 96000 * 4;
    for (int i = 0; i < length; ++i) {
      const float y = pole.process(0.0f);
      if (y != 0.0f) last = i;
      slow = slow || std::fpclassify(y) == FP_SUBNORMAL;
    }
    EXPECT(last < length - 1000 && !slow, "a filter that does not sing comes to exact zero");
  }
  // Over it a knock is enough to start it, and it stays.
  EXPECT(peak(sung<Pole>(400.0f, 0.93f, kInner)) > 0.05, "a filter sings from 0.93");
  EXPECT(peak(sung<Pole>(400.0f, 0.85f, kInner)) < 0.002, "a filter does not sing at 0.85");
  std::printf("%s rests, dies and starts as it should\n", name);
}

template <typename Pole>
void test_slope(const char* name) {
  const double at_corner = passed_db<Pole>(1000.0f, 0.01f, 1000.0f, 0.0f);
  const double two = passed_db<Pole>(4000.0f, 0.01f, 1000.0f, 0.0f);
  const double three = passed_db<Pole>(8000.0f, 0.01f, 1000.0f, 0.0f);
  std::printf("%s: %.1f dB at the cutoff, %.1f and %.1f dB two and three octaves over\n", name,
              at_corner, two, three);
  EXPECT_NEAR(at_corner, -12.0, 0.2, "four poles are 12 dB down at the cutoff");
  EXPECT_NEAR(two - three, 23.8, 0.8, "24 dB an octave");
}

template <typename Pole>
double bass_lost(const char* name) {
  const double open = passed_db<Pole>(50.0f, 0.02f, 2000.0f, 0.0f);
  const double half = passed_db<Pole>(50.0f, 0.02f, 2000.0f, 0.45f);
  // Just under the singing point, and at the top beside its own tone.
  const double edge = passed_db<Pole>(50.0f, 0.02f, 2000.0f, 0.9f);
  const double full = passed_db<Pole>(50.0f, 0.02f, 2000.0f, 1.0f);
  std::printf("%s loses %.1f, %.1f and %.1f dB of bass at resonance 0.45, 0.9 and 1\n", name,
              open - half, open - edge, open - full);
  EXPECT(half < open && edge < half, "bass thins steadily");
  return open - full;
}

// Harmonics of a sine at `gain`, in dB under it.
template <typename Pole>
void harmonics(float tone, float gain, float hz, float resonance, double* second, double* third) {
  const auto y = through<Pole>(sine(tone, 0.5f, kInner, gain), hz, resonance, kInner);
  const size_t from = y.size() / 2;
  const double one = tone_level(y, tone, kInner, from);
  *second = db(tone_level(y, 2.0 * tone, kInner, from) / one);
  *third = db(tone_level(y, 3.0 * tone, kInner, from) / one);
}

void test_bends() {
  double before = -200.0;
  for (float gain : {0.1f, 0.3f, 1.0f, 3.0f}) {
    double second, third;
    harmonics<RoundPole>(200.0f, gain, 4000.0f, 0.0f, &second, &third);
    std::printf("round at %.1f in the bass: second %.1f dB, third %.1f dB\n", gain, second, third);
    EXPECT(third > before, "the ladder bends more the harder it is driven");
    before = third;
    if (gain == 1.0f) {
      EXPECT(third > -40.0 && third < -20.0, "an input of 1 is where the ladder bends");
      EXPECT(second > -55.0 && second < -30.0, "the ladder's input is not quite even");
    }
  }
  before = -200.0;
  for (float gain : {0.1f, 0.3f, 1.0f, 3.0f}) {
    double second, third, low_second, low_third;
    harmonics<BitingPole>(1000.0f, gain, 1000.0f, 0.3f, &second, &third);
    harmonics<BitingPole>(100.0f, gain, 4000.0f, 0.0f, &low_second, &low_third);
    std::printf("biting at %.1f: third %.1f dB at the cutoff, %.1f dB in the bass\n", gain, third,
                low_third);
    EXPECT(third > before, "the four stages bend more the harder they are driven");
    EXPECT(low_third < third - 30.0, "and pass a slow sound straight");
    EXPECT(second < -80.0, "both ways alike");
    before = third;
  }
}

// What a saw leaves between its own harmonics below 19 kHz, in dB under the
// whole, once it has been through the filter at twice the rate and back. The
// saw holds no harmonic over 20 kHz itself.
template <typename Pole>
double folded_db(int tone, float gain, float hz) {
  constexpr int kRate = 48000;
  // One second holds every whole number of Hz exactly.
  const auto turn = [&](int harmonic, int i) {
    return 2.0 * kPi * static_cast<double>((static_cast<long long>(harmonic) * tone * i) % kRate) / kRate;
  };
  std::vector<double> saw(kRate, 0.0), y(kRate);
  for (int n = 1; n * tone < 20000; ++n) {
    for (int i = 0; i < kRate; ++i) saw[static_cast<size_t>(i)] += gain * 2.0 / (kPi * n) * std::sin(turn(n, i));
  }
  Pole pole;
  kit::Halfband2x over;
  over.init();
  pole.prepare(2.0f * kRate, 64);
  pole.set(hz, 0.6f);
  double whole = 0.0;
  for (int i = 0; i < 2 * kRate; ++i) {
    float a, b;
    over.up(static_cast<float>(saw[static_cast<size_t>(i % kRate)]), &a, &b);
    a = pole.process(a);
    b = pole.process(b);
    const double out = over.down(a, b);
    if (i < kRate) continue;
    y[static_cast<size_t>(i - kRate)] = out;
    whole += out * out;
  }
  for (int n = 0; n * tone < kRate / 2; ++n) {
    double re = 0.0, im = 0.0;
    for (int i = 0; i < kRate; ++i) {
      re += y[static_cast<size_t>(i)] * std::cos(turn(n, i));
      im += y[static_cast<size_t>(i)] * std::sin(turn(n, i));
    }
    const double scale = (n == 0 ? 1.0 : 2.0) / kRate;
    for (int i = 0; i < kRate; ++i) {
      y[static_cast<size_t>(i)] -= scale * (re * std::cos(turn(n, i)) + im * std::sin(turn(n, i)));
    }
  }
  // What the way down folds lands over 20 kHz, where nobody hears it.
  std::vector<double> low(401);
  for (int j = -200; j <= 200; ++j) {
    const double window = 0.42 + 0.5 * std::cos(kPi * j / 201.0) + 0.08 * std::cos(2.0 * kPi * j / 201.0);
    const double x = 2.0 * kPi * 19000.0 * j / kRate;
    low[static_cast<size_t>(j + 200)] = window * (j == 0 ? 2.0 * 19000.0 / kRate : std::sin(x) / (kPi * j));
  }
  double left = 0.0;
  for (int i = 0; i < kRate; i += 5) {
    double v = 0.0;
    for (int j = 0; j <= 400; ++j) v += low[static_cast<size_t>(j)] * y[static_cast<size_t>((i + j) % kRate)];
    left += 5.0 * v * v;
  }
  return 0.5 * db(left / whole);
}

template <typename Pole>
void test_folding(const char* name, float hottest) {
  for (float gain : {1.0f, 2.0f}) {
    double worst = -200.0;
    for (int tone : {131, 523, 1047}) {
      for (float hz : {1000.0f, 3000.0f, 16000.0f}) worst = std::max(worst, folded_db<Pole>(tone, gain, hz));
    }
    std::printf("%s: a saw of %.0f up to C6 folds back %.1f dB at most\n", name, gain, worst);
    if (gain <= hottest) EXPECT(worst < -60.0, "at twice the rate next to nothing folds back");
  }
}

// The same laws in doubles, with the true tanh and every tick solved until it
// stands still: what the one pass of the headers is held to.
struct Settled {
  bool round;
  double g, k;
  double s[4] = {0, 0, 0, 0}, y[4] = {0, 0, 0, 0}, side = 0, entered = 0, current = 0;
  static double share(double v) { return std::fabs(v) < 1e-9 ? 1.0 : std::tanh(v) / v; }
  // The ladder's input pair, whose transistors differ by 0.03.
  static double pair(double v) { return std::tanh(v + std::atanh(0.03)) - 0.03; }
  double process(double x) {
    const double pole = std::min(g, std::tan(kPi * 4000.0 / kInner));
    const double slid = (x - side) * pole / (1.0 + pole);
    const double beside = 0.7 * (side + slid);
    side += 2.0 * slid;
    double travel = 0.0;
    for (int pass = 0; pass < 60; ++pass) {
      double r[4], c[4], y4, drive, in, loop;
      if (round) {
        const double v = x - k * y[3];
        drive = std::fabs(v) < 1e-9 ? 1.0 - 0.03 * 0.03 : pair(v) / v;
        travel = g * (4.0 / 3.0) * (pair(0.5 * (v + entered)) - 0.5 * (pair(v) + current));
        in = x, loop = k;
        double b = 0.0, a = drive;
        for (int i = 0; i < 4; ++i) {
          const double d = share(0.5 * y[i]);
          r[i] = 1.0 / (1.0 + g * d);
          c[i] = d * r[i];
          if (i < 3) b = c[i] * (s[i] + (i == 0 ? travel : 0.0) + g * b), a *= c[i] * g;
        }
        y4 = (r[3] * (s[3] + g * b) + r[3] * g * a * x) / (1.0 + r[3] * g * a * k);
        double flow = drive * (in - loop * y4);
        for (int i = 0; i < 4; ++i) {
          const double filled = s[i] + (i == 0 ? travel : 0.0) + g * flow;
          y[i] = r[i] * filled;
          flow = c[i] * filled;
        }
      } else {
        loop = k * share((y[3] - beside) / 0.35);
        in = x + loop * beside;
        double from = in - loop * y[3], b = 0.0, a = 1.0;
        for (int i = 0; i < 4; ++i) {
          const double d = g * share(from - y[i]);
          from = y[i];
          r[i] = 1.0 / (1.0 + d);
          c[i] = d * r[i];
          b = r[i] * s[i] + c[i] * b;
          a *= c[i];
        }
        double v = in - loop * (a * in + b) / (1.0 + a * loop);
        for (int i = 0; i < 4; ++i) y[i] = v = r[i] * s[i] + c[i] * v;
      }
    }
    s[0] += travel;
    for (int i = 0; i < 4; ++i) s[i] = 2.0 * y[i] - s[i];
    if (round) {
      entered = x - k * y[3];
      current = pair(entered);
    }
    return y[3];
  }
};

template <typename Pole>
void test_against_settled(const char* name, bool round) {
  for (float hz : {300.0f, 1500.0f, 6000.0f}) {
    for (float gain : {0.5f, 2.0f}) {
      Pole pole;
      pole.prepare(kInner, 64);
      pole.set(hz, 0.8f);
      Settled settled;
      settled.round = round;
      settled.g = std::tan(kPi * hz / kInner);
      settled.k = 4.4 * 0.8;
      // Three sines a fifth and an octave apart: a chord with edges.
      double error = 0.0, whole = 0.0;
      for (int i = 0; i < 19200; ++i) {
        const double t = i / static_cast<double>(kInner);
        const float x = gain * static_cast<float>(0.5 * std::sin(2 * kPi * 220 * t) +
                                                  0.3 * std::sin(2 * kPi * 330 * t) +
                                                  0.3 * std::sin(2 * kPi * 1760 * t));
        const double want = settled.process(x);
        const double off = pole.process(x) - want;
        error += off * off;
        whole += want * want;
      }
      const double under = db(std::sqrt(error / whole));
      std::printf("%s at %.0f Hz, driven %.1f: %.1f dB from the law solved to the end\n", name, hz,
                  gain, under);
      EXPECT(under < -45.0, "one pass is as good as many");
    }
  }
}

template <typename Pole>
void test_moving(const char* name) {
  // A sweep set every 64 ticks is the sweep moved on every tick.
  Pole glided, moved;
  glided.prepare(kInner, 64);
  moved.prepare(kInner, 64);
  const auto x = sine(220.0f, 1.0f, kInner, 0.7f);
  double error = 0.0, whole = 0.0;
  const auto cutoff = [](double i) { return static_cast<float>(200.0 * std::exp2(5.0 * i / 96000.0)); };
  for (int i = 0; i < 96000; ++i) {
    if (i % 64 == 0) glided.set(i == 0 ? cutoff(0) : cutoff(i + 63.0), 0.7f);
    moved.jump(cutoff(i), 0.7f);
    const float a = glided.process(x[static_cast<size_t>(i)]);
    const float b = moved.process(x[static_cast<size_t>(i)]);
    if (i < 256) continue;
    error += (a - b) * (a - b);
    whole += b * b;
  }
  const double apart = db(std::sqrt(error / whole));
  std::printf("%s: a gliding sweep is %.1f dB from one moved every tick\n", name, apart);
  EXPECT(apart < -50.0, "the cutoff glides between control ticks");

  // Audio rate, over six octaves, singing: it stays a sound of its own size.
  Pole pole;
  pole.prepare(kInner, 64);
  float top = 0.0f;
  for (int i = 0; i < 96000; ++i) {
    pole.jump(1000.0f * std::exp2(3.0f * static_cast<float>(std::sin(2.0 * kPi * 700.0 * i / kInner))), 1.0f);
    top = std::max(top, std::fabs(pole.process(x[static_cast<size_t>(i)])));
  }
  std::printf("%s: moved at 700 Hz over six octaves it peaks at %.2f\n", name, top);
  EXPECT(top < 1.5f && top > 0.1f, "a cutoff moved at audio rate is a sound and no runaway");

  // Everything at once: any cutoff on any tick, far too loud, then no numbers.
  float extreme = 0.0f;
  for (int i = 0; i < 192000; ++i) {
    pole.jump(50000.0f * std::fabs(white()), std::fabs(white()) * 1.2f);
    extreme = std::max(extreme, std::fabs(pole.process(1.0e6f * white())));
  }
  std::printf("%s: at any input it stays under %.1f\n", name, extreme);
  EXPECT(extreme < 200.0f, "no input makes a filter run away");
  pole.jump(NAN, NAN);
  pole.process(NAN);
  pole.process(INFINITY);
  pole.jump(INFINITY, -1.0f);
  bool good = true;
  for (int i = 0; i < 1000; ++i) good = good && std::isfinite(pole.process(0.1f));
  EXPECT(good, "what is no number does no harm");
}

void test_lanes() {
  constexpr int kLanes = 8;
  static BitingPoles<kLanes> lanes;
  BitingPole single[kLanes];
  lanes.prepare(kInner, 64);
  for (BitingPole& one : single) one.prepare(kInner, 64);
  bool same = true;
  for (int i = 0; i < 48000; ++i) {
    float in[kLanes], out[kLanes];
    for (int n = 0; n < kLanes; ++n) {
      if (i % 64 == n) {
        const float hz = 300.0f * static_cast<float>(n + 1) + 0.05f * static_cast<float>(i);
        lanes.set(n, hz, 0.12f * static_cast<float>(n));
        single[n].set(hz, 0.12f * static_cast<float>(n));
      }
      if (i == 20000 + 7 * n) {
        lanes.reset(n);
        single[n].reset();
      }
      in[n] = white();
    }
    lanes.process(in, out);
    for (int n = 0; n < kLanes; ++n) same = same && out[n] == single[n].process(in[n]);
  }
  EXPECT(same, "a lane is the single filter, float for float");
}

// --- the bucket line --------------------------------------------------------------------

using Line = BucketLine<4096>;

// What comes out of a line set to be straight, for the laws of its clock.
std::vector<float> delayed(const std::vector<float>& x, float seconds, int stages, float rate,
                           float tone = 10000.0f) {
  static Line line;
  line.prepare(rate);
  line.set_stages(stages);
  line.set_delay(seconds);
  line.set_tone(tone);
  line.set_bend(0.0f);
  line.set_loss(0.0f);
  std::vector<float> out(x.size());
  for (size_t i = 0; i < x.size(); ++i) out[i] = line.process(x[i]);
  return out;
}

void test_delay_time() {
  double worst = 0.0;
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    for (float ms : {0.5f, 2.0f, 7.3f, 20.0f, 40.0f}) {
      const double tone = 100.0;
      const auto x = sine(static_cast<float>(tone), 0.6f, rate);
      const auto y = delayed(x, ms * 0.001f, 4096, rate);
      const size_t from = static_cast<size_t>(rate * 0.2f), to = static_cast<size_t>(rate * 0.6f);
      double turned = tone_phase(x, tone, rate, from, to) - tone_phase(y, tone, rate, from, to);
      // The filters add 2.613 / (2 pi corner), as they are at this rate, and
      // the blocker of steady level takes a little back.
      const double expected = ms * 0.001 + 2.613 / (2.0 * rate * std::tan(kPi * 10000.0 / rate)) - std::atan(8.0 / tone) / (2.0 * kPi * tone);
      turned += 2.0 * kPi * std::round((expected * tone * 2.0 * kPi - turned) / (2.0 * kPi));
      worst = std::max(worst, std::fabs(turned / (2.0 * kPi * tone) - expected));
    }
  }
  std::printf("bucket: delays are kept within %.2f us from 0.5 to 40 ms\n", worst * 1.0e6);
  EXPECT(worst < 5.0e-6, "the delay is stages over twice the clock");
}

// The frequency at which the line is 3 dB under its level at 200 Hz.
double bandwidth(float seconds, int stages) {
  const auto level = [&](double hz) {
    const auto y = delayed(sine(static_cast<float>(hz), 0.25f, 48000.0f, 0.5f), seconds, stages, 48000.0f);
    return db(tone_level(y, hz, 48000.0, 6000));
  };
  const double low = level(200.0);
  double from = 300.0, to = 20000.0;
  for (int i = 0; i < 12; ++i) {
    const double middle = std::sqrt(from * to);
    (level(middle) > low - 3.0 ? from : to) = middle;
  }
  return from;
}

void test_bandwidth() {
  const double at5 = bandwidth(0.005f, 1024);
  const double at20 = bandwidth(0.02f, 1024);
  const double at40 = bandwidth(0.04f, 1024);
  const double long40 = bandwidth(0.04f, 4096);
  std::printf("bucket: 1024 stages reach %.0f Hz at 5 ms, %.0f at 20 ms, %.0f at 40 ms; 4096 reach %.0f\n",
              at5, at20, at40, long40);
  EXPECT_NEAR(at5, 10000.0, 500.0, "a fast clock leaves the tone's corner");
  EXPECT_NEAR(at20, 1024.0 / 0.04 / 3.0, 450.0, "a slow clock takes the top away");
  EXPECT_NEAR(at20 / at40, 2.0, 0.1, "twice the delay is half the bandwidth");
  EXPECT_NEAR(long40, 10000.0, 500.0, "more stages keep it open");
  // Steep above: an octave over the corner.
  const auto y = delayed(sine(8533.0f, 0.25f, 48000.0f), 0.04f, 1024, 48000.0f);
  EXPECT(db(tone_level(y, 8533.0, 48000.0, 6000)) < -23.0, "24 dB an octave above the corner");
}

void test_clock_change() {
  // 5 ms become 10 at once: what is in the line comes out at half the pace, an
  // octave down, for as long as it takes, and then the pitch is back.
  static Line line;
  line.prepare(48000.0f, 1);
  line.set_stages(4096);
  line.set_bend(0.0f);
  std::vector<float> y;
  for (int i = 0; i < 48000; ++i) {
    if (i == 24000) line.set_delay(0.010f);
    y.push_back(line.process(0.5f * static_cast<float>(std::sin(2.0 * kPi * 3000.0 * i / 48000.0))));
  }
  const auto part = [&](int from, int to) {
    return crossing_pitch(std::vector<float>(y.begin() + from, y.begin() + to), 48000.0);
  };
  const double before = part(23000, 24000), during = part(24050, 24470), after = part(24550, 26000);
  std::printf("bucket: a clock that halves: %.0f Hz, %.0f Hz for one passage, %.0f Hz\n", before, during, after);
  EXPECT_NEAR(before, 3000.0, 3.0, "the pitch before");
  EXPECT_NEAR(during, 1500.0, 5.0, "an octave down while the line empties");
  EXPECT_NEAR(after, 3000.0, 3.0, "and back");
  EXPECT(max_step(y, 23900, 24700) < 1.02 * max_step(y, 20000, 23000), "with no click");

  // A slow oscillator on the clock: the depth of the vibrato is its own swing
  // of the delay times what one passage averages out.
  for (double turn : {0.6, 6.0, 40.0}) {
    line.prepare(48000.0f, 1);
    line.set_stages(4096);
    line.set_bend(0.0f);
    const double delay = 0.015, swing = 0.01;
    std::vector<double> crossings;
    float last = 0.0f;
    double deepest = 0.0;
    const int length = static_cast<int>(48000.0 * std::max(1.0, 2.2 / turn));
    for (int i = 0; i < length; ++i) {
      const double clock = 1.0 + swing * std::sin(2.0 * kPi * turn * i / 48000.0);
      line.set_delay(static_cast<float>(delay / clock));
      const float out = line.process(0.5f * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * i / 48000.0)));
      if (i > 4800 && last < 0.0f && out >= 0.0f) {
        crossings.push_back(i - 1 + last / (last - out));
        const size_t n = crossings.size();
        if (n > 4) {
          deepest = std::max(deepest, std::fabs(4.0 * 48.0 / (crossings[n - 1] - crossings[n - 5]) - 1.0));
        }
      }
      last = out;
    }
    // Pace out over pace in, a passage apart: 2 swing sin(pi turn delay).
    const double expected = 2.0 * swing * std::fabs(std::sin(kPi * turn * delay));
    std::printf("bucket: a clock swung 1 %% at %.1f Hz bends the pitch %.3f %%, by the law %.3f %%\n",
                turn, 100.0 * deepest, 100.0 * expected);
    EXPECT_NEAR(deepest / expected, 1.0, 0.05, "vibrato is the clock now against the clock then");
  }
}

void test_line_colour() {
  static Line line;
  const auto levels = [&](float bend, float gain, double* second, double* third) {
    line.prepare(48000.0f);
    line.set_bend(bend);
    auto y = sine(500.0f, 0.5f, 48000.0f, gain);
    for (float& v : y) v = line.process(v);
    const double one = tone_level(y, 500.0, 48000.0, 12000);
    *second = db(tone_level(y, 1000.0, 48000.0, 12000) / one);
    *third = db(tone_level(y, 1500.0, 48000.0, 12000) / one);
    EXPECT(std::fabs(mean(y, 23040, 24000)) < 0.003, "a bend leaves no steady level behind");
    return db(one / gain);
  };
  double second, third;
  const double straight = levels(0.0f, 0.5f, &second, &third);
  EXPECT_NEAR(straight, -0.5, 0.05, "a passage costs what set_loss says");
  EXPECT(second < -75.0 && third < -90.0, "no bend, no harmonics");
  levels(0.5f, 0.5f, &second, &third);
  std::printf("bucket: at bend 0.5 a sine of 0.5 has a second of %.1f dB and a third of %.1f dB\n", second, third);
  EXPECT_NEAR(second, -37.0, 2.0, "the second harmonic of the bend");
  EXPECT_NEAR(third, -43.0, 2.0, "the third harmonic of the bend");
  // The fifth harmonic of 7003 Hz comes back at 12985: what the bend folds.
  line.prepare(48000.0f);
  auto high = sine(7003.0f, 0.5f, 48000.0f, 0.5f);
  for (float& v : high) v = line.process(v);
  const double folded = db(tone_level(high, 48000.0 - 5.0 * 7003.0, 48000.0, 12000) /
                           tone_level(high, 7003.0, 48000.0, 12000));
  std::printf("bucket: the bend folds %.1f dB back\n", folded);
  EXPECT(folded < -60.0, "the bend at the rate itself folds next to nothing");

  double before = -200.0;
  for (float bend : {0.1f, 0.3f, 0.6f, 1.0f}) {
    levels(bend, 0.8f, &second, &third);
    EXPECT(third > before, "more bend, more harmonics");
    before = third;
  }

  // A loop of far too much gain rings and stays.
  line.prepare(48000.0f);
  line.set_delay(0.003f);
  std::vector<float> loop;
  for (int i = 0; i < 48000 * 5; ++i) loop.push_back(line.process((i < 100 ? 0.5f : 0.0f) + 1.5f * line.tap(0)));
  std::printf("bucket: a loop of 1.5 stands at %.2f\n", peak(loop, 200000));
  EXPECT(peak(loop) < 2.5 && rms(loop, 200000) > 0.1, "the bend holds a loop over 1");
}

void test_line_noise() {
  for (float rate : {48000.0f, 96000.0f}) {
    static Line line;
    line.prepare(rate, 32, 7);
    line.set_noise(0.01f);
    line.set_delay(0.005f);
    std::vector<float> y(static_cast<size_t>(rate));
    for (float& v : y) v = line.process(0.0f);
    // White over 24 kHz, of which the filter leaves about 10.
    std::printf("bucket: hiss of 0.01 leaves the line at %.4f at %.0f Hz\n", rms(y, 4800), rate);
    EXPECT_NEAR(rms(y, 4800), 0.01 * std::sqrt(10.0 / 24.0), 0.0008, "hiss is the same at every rate");
    // 1024 stages at 40 ms: the clock is at 12.8 kHz and is heard.
    line.set_delay(0.04f);
    for (int i = 0; i < 9600; ++i) line.process(0.0f);
    for (float& v : y) v = line.process(0.0f);
    const double whine = tone_level(y, 12800.0, rate);
    const double beside = tone_level(y, 11900.0, rate);
    std::printf("bucket: the clock at 12.8 kHz is %.1f dB of the hiss's setting\n", db(whine / 0.01));
    EXPECT(whine > 4.0 * beside && whine < 0.004, "a slow clock is heard, softly");
  }
  // Exact silence with no noise asked for, after any sound.
  static Line line;
  line.prepare(48000.0f);
  for (int i = 0; i < 4800; ++i) line.process(0.7f * white());
  int last = 0;
  for (int i = 0; i < 96000; ++i) {
    if (line.process(0.0f) != 0.0f) last = i;
  }
  std::printf("bucket: exact silence %.2f s after the sound\n", last / 48000.0);
  EXPECT(last < 80000, "the line comes to exact silence");
}

void test_taps() {
  // Three clocks at thirds of a turn: each tap is what a line alone gives, but
  // for the filter before, which follows the slowest.
  static BucketLine<4096, 3> three;
  static Line alone[3];
  three.prepare(48000.0f);
  for (Line& line : alone) line.prepare(48000.0f);
  bool same = true, differ = false;
  for (int i = 0; i < 48000; ++i) {
    if (i % 32 == 0) {
      for (int t = 0; t < 3; ++t) {
        const double swing = std::sin(2.0 * kPi * (0.6 * i / 48000.0 + t / 3.0));
        three.set_delay(t, static_cast<float>(0.006 + 0.001 * swing));
        alone[t].set_delay(static_cast<float>(0.006 + 0.001 * swing));
      }
    }
    const float x = 0.5f * white();
    three.process(x);
    for (int t = 0; t < 3; ++t) same = same && three.tap(t) == alone[t].process(x);
    differ = differ || std::fabs(three.tap(0) - three.tap(1)) > 0.1f;
  }
  EXPECT(same && differ, "each tap is a line of its own");

  // From the longest to the shortest and back, on any sample, at any setting.
  static BucketLine<256, 2> small;
  small.prepare(48000.0f, 1);
  bool good = true;
  for (int i = 0; i < 200000; ++i) {
    if (i % 5 == 0) small.set_delay(i % 2, (white() + 0.9f) * 0.006f);
    if (i == 100000) small.set_delay(NAN);
    if (i % 977 == 0) small.set_stages(static_cast<int>(5000.0f * white()));
    if (i % 1009 == 0) small.set_tone(30000.0f * white());
    const float y = small.process(white());
    good = good && std::isfinite(y) && std::fabs(y) < 4.0f && std::fabs(small.tap(1)) < 4.0f;
  }
  EXPECT(good, "no setting takes the line out of its memory");

  // The same twice, and the same after a reset.
  std::vector<float> first, second;
  three.prepare(48000.0f, 32, 3);
  three.set_noise(0.01f);
  for (int i = 0; i < 9600; ++i) first.push_back(three.process(i < 500 ? 0.5f : 0.0f));
  three.reset();
  for (int i = 0; i < 9600; ++i) second.push_back(three.process(i < 500 ? 0.5f : 0.0f));
  EXPECT(first == second, "a line does the same from the same seed");
}

// --- cost -------------------------------------------------------------------------------

template <typename Work>
void cost(const char* label, double rate, Work work) {
  double best = 1.0e9;
  constexpr int kTicks = 48000;
  for (int round = 0; round < 5; ++round) {
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kTicks; ++i) work(i, 0.5f * white());
    const std::chrono::duration<double, std::nano> took = std::chrono::steady_clock::now() - start;
    best = std::min(best, took.count() / kTicks);
  }
  std::printf("%s: %.0f ns a tick, %.2f%% of real time at %.0f Hz\n", label, best, best * rate * 1.0e-7, rate);
}

void test_cost() {
  static RoundPole round;
  static BitingPole biting;
  static BitingPoles<8> eight;
  static Line line;
  static BucketLine<4096, 3> three;
  round.prepare(kInner, 64);
  biting.prepare(kInner, 64);
  eight.prepare(kInner, 64);
  line.prepare(48000.0f);
  three.prepare(48000.0f);
  volatile float sink = 0.0f;
  const long before = allocations;
  cost("round", kInner, [&](int i, float x) {
    if (i % 64 == 0) round.set(500.0f + 0.05f * static_cast<float>(i), 0.8f);
    sink = round.process(x);
  });
  cost("biting", kInner, [&](int i, float x) {
    if (i % 64 == 0) biting.set(500.0f + 0.05f * static_cast<float>(i), 0.8f);
    sink = biting.process(x);
  });
  cost("biting, eight lanes", kInner, [&](int i, float x) {
    float in[8], out[8];
    for (int n = 0; n < 8; ++n) {
      if (i % 64 == 0) eight.set(n, 500.0f + 0.05f * static_cast<float>(i), 0.8f);
      in[n] = x;
    }
    eight.process(in, out);
    sink = out[7];
  });
  cost("bucket, one tap", 48000.0, [&](int i, float x) {
    if (i % 32 == 0) line.set_delay(0.005f + 1.0e-8f * static_cast<float>(i));
    sink = line.process(x);
  });
  cost("bucket, three taps", 48000.0, [&](int i, float x) {
    if (i % 32 == 0) three.set_delay(i % 3, 0.005f + 1.0e-8f * static_cast<float>(i));
    sink = three.process(x);
  });
  EXPECT(allocations == before, "nothing is allocated while they run");
}

}  // namespace

int main() {
  test_singing<RoundPole>("round", -55.0, 0.146);
  test_singing<BitingPole>("biting", -48.0, 0.227);
  test_rest<RoundPole>("round");
  test_rest<BitingPole>("biting");
  test_slope<RoundPole>("round");
  test_slope<BitingPole>("biting");
  EXPECT(bass_lost<RoundPole>("round") > 6.0, "the ladder's bass thins as it sings");
  EXPECT(bass_lost<BitingPole>("biting") < 3.0, "the four stages keep their bass");
  test_bends();
  test_folding<RoundPole>("round", 2.0f);
  test_folding<BitingPole>("biting", 1.0f);
  test_against_settled<RoundPole>("round", true);
  test_against_settled<BitingPole>("biting", false);
  test_moving<RoundPole>("round");
  test_moving<BitingPole>("biting");
  test_lanes();
  test_delay_time();
  test_bandwidth();
  test_clock_change();
  test_line_colour();
  test_line_noise();
  test_taps();
  test_cost();
  return finish("analogue kit");
}
