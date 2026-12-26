// The parts of a desk (cpp/kit/desk.h and the four headers it brings): each
// law a header's comment states, measured.

#include <functional>

#include "../kit/kit.h"
#include "../kit/desk.h"
#include "../kit/regions.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace testkit;

namespace {

constexpr float kRate = 96000.0f;  // twice 48 kHz, where stages and iron run
char label[220];

float gain(float db) { return kit::db_to_gain(db); }

template <typename Part>
std::vector<float> through(Part& part, const std::vector<float>& x, const kit::Heat& heat = kit::Heat()) {
  std::vector<float> y(x.size());
  float other = 0.0f;
  for (size_t i = 0; i < x.size(); ++i) {
    y[i] = other = x[i];
    part.process(&y[i], &other, heat);
  }
  return y;
}

// The share of harmonic `n` in the second half of y.
double harmonic(const std::vector<float>& y, double hz, int n, double rate = kRate) {
  const size_t half = y.size() / 2;
  return tone_level(y, hz * n, rate, half) / tone_level(y, hz, rate, half);
}

double level_at(const std::vector<float>& y, double hz, double rate = kRate) {
  return db(tone_level(y, hz, rate, y.size() / 2));
}

// The loudest partial under 20 kHz that is folded back, of a sine at `hz`.
double folded(const std::vector<float>& y, double hz, double rate) {
  double worst = 0.0;
  for (int n = 2; n < 160; ++n) {
    if (n * hz < 0.5 * rate) continue;
    double f = std::fmod(n * hz, rate);
    if (f > 0.5 * rate) f = rate - f;
    if (f < 20000.0 && f > 30.0) worst = std::max(worst, tone_level(y, f, rate, y.size() / 2));
  }
  return db(worst);
}

double seconds_of(const std::function<void()>& work) {
  const std::clock_t start = std::clock();
  work();
  return static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC;
}

// --- amount ------------------------------------------------------------------------------------

void test_amount() {
  // At none every part is its input, bit for bit.
  const kit::Heat none = kit::Heat::at(0.0f);
  const std::vector<float> loud = noise(0.2f, kRate, 3.0f);
  kit::Iron iron;
  iron.init(kRate);
  iron.set(kit::steel_iron(0.0f));
  kit::Stage stage;
  stage.init(kRate);
  stage.set(kit::valve_stage());
  EXPECT(through(iron, loud, none) == loud, "iron at none is the input bit for bit");
  EXPECT(through(stage, loud, none) == loud, "a stage at none is the input bit for bit");
  kit::SumBus bus;
  bus.init(kRate);
  bus.set(kit::passive_sum());
  std::vector<float> l = loud, r = noise(0.2f, kRate, 3.0f);
  const std::vector<float> l0 = l, r0 = r;
  for (size_t i = 0; i < l.size(); ++i) bus.process(&l[i], &r[i], none);
  EXPECT(l == l0 && r == r0, "a sum at none is the input bit for bit");

  // Going there there is no step.
  double worst = 0.0;
  const kit::Heat hair = kit::Heat::at(1.1e-5f);
  const std::vector<float> near = through(stage, through(iron, loud, hair), hair);
  for (size_t i = 0; i < loud.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(near[i]) - loud[i]));
  EXPECT(db(worst / 3.0) < -90.0, "just over none the parts add under -90 dB");

  // Half the amount: half the second harmonic, a quarter of the third.
  kit::StageSpec spec;
  spec.knee = 0.2f, spec.second = 0.03f, spec.third = 0.02f;
  double h2[2], h3[2];
  for (int i = 0; i < 2; ++i) {
    stage.init(kRate);
    stage.set(spec);
    const std::vector<float> y = through(stage, sine(1000.0f, 0.4f, kRate, 0.25f), kit::Heat::at(i ? 0.5f : 1.0f));
    h2[i] = harmonic(y, 1000.0, 2);
    h3[i] = harmonic(y, 1000.0, 3);
    EXPECT_NEAR(level_at(y, 1000.0), db(0.25), 0.05, "the amount does not change the level");
  }
  EXPECT_NEAR(h2[1] / h2[0], 0.5, 0.03, "half the amount is half the second harmonic");
  EXPECT_NEAR(h3[1] / h3[0], 0.25, 0.04, "half the amount is a quarter of the third");

  kit::Amount amount;
  amount.init(48000.0f);
  amount.set(1.0f, false);
  EXPECT(amount.tick().in == 1.0f, "an amount set before the first sample is there at once");
  amount.set(0.0f, true);
  float last = 1.0f, biggest = 0.0f;
  int samples = 0;
  while (!amount.none() && samples < 48000) {
    const float now = amount.tick().in;
    biggest = std::max(biggest, last - now);
    last = now;
    ++samples;
  }
  EXPECT(amount.none() && biggest < 0.006f, "an amount glides to exactly none");
}

// --- a stage -----------------------------------------------------------------------------------

void test_stage_harmonics() {
  // The figures in the spec are what a sine at 0 dBFS makes, and fall by
  // their order.
  kit::Stage stage;
  for (float second : {-0.05f, 0.02f, 0.05f}) {
    for (float db_in : {-18.0f, -12.0f}) {
      stage.init(kRate);
      kit::StageSpec spec;
      spec.up = spec.down = 2.0f, spec.knee = 0.1f, spec.second = second, spec.third = 0.02f;
      stage.set(spec);
      const std::vector<float> y = through(stage, sine(500.0f, 1.2f, kRate, gain(db_in)));
      const double size = gain(db_in);
      std::snprintf(label, sizeof label, "second harmonic %g at %g dBFS", second, db_in);
      EXPECT_NEAR(harmonic(y, 500.0, 2) / (std::fabs(second) * size), 1.0, 0.05, label);
      std::snprintf(label, sizeof label, "third harmonic at %g dBFS", db_in);
      EXPECT_NEAR(harmonic(y, 500.0, 3) / (0.02 * size * size), 1.0, 0.1, label);
      EXPECT(std::fabs(mean(y, y.size() / 2)) < 1.0e-4, "the coupling takes the offset away");
    }
  }
  // Every ready stage always rises and stops at its rails.
  for (const kit::StageSpec& spec : {kit::class_a_stage(), kit::valve_stage(), kit::op_amp_stage()}) {
    kit::StageCurve curve;
    curve.set(0, spec);
    float last = -100.0f;
    double worst = 0.0;
    bool rises = true;
    for (float v = -12.0f; v < 12.0f; v += 0.001f) {
      const float y = curve.bent(0, v);
      rises = rises && y >= last - 2.0e-6f;
      last = y;
      worst = std::max(worst, std::fabs((curve.area(0, v + 1.0e-3) - curve.area(0, v - 1.0e-3)) / 2.0e-3 - curve.bend(0, v)));
    }
    EXPECT(rises, "a stage's curve never turns back");
    EXPECT(worst < 2.0e-4, "area() is the antiderivative of bend()");
    EXPECT_NEAR(curve.bent(0, 50.0f), spec.up, 1.0e-4 * 50, "the upper rail");
    EXPECT_NEAR(curve.bent(0, -50.0f), -spec.down, 1.0e-4 * 50, "the lower rail");
  }
  // The extremes of the spec keep it rising too.
  for (float up : {0.05f, 1.0f, 16.0f})
    for (float down : {0.05f, 2.0f})
      for (float knee : {0.05f, 1.0f})
        for (float second : {-0.1f, 0.1f}) {
          kit::StageSpec spec;
          spec.up = up, spec.down = down, spec.knee = knee, spec.second = second, spec.third = 0.05f;
          kit::StageCurve curve;
          curve.set(0, spec);
          float last = -100.0f;
          bool rises = true;
          for (int i = -4000; i < 4000; ++i) {
            const float y = curve.bent(0, static_cast<float>(i) * 0.001f * (up + down));
            rises = rises && y >= last - 1.0e-5f;
            last = y;
          }
          std::snprintf(label, sizeof label, "rises at up %g down %g knee %g second %g", up, down, knee, second);
          EXPECT(rises, label);
        }
}

void test_stage_fold_back() {
  struct Case {
    const char* name;
    kit::StageSpec spec;
  } cases[] = {{"class A", kit::class_a_stage()}, {"valve", kit::valve_stage()}, {"op amp", kit::op_amp_stage()}};
  for (const Case& c : cases) {
    for (float rate : {44100.0f, 48000.0f}) {
      double worst[4];
      const float drives[4] = {0.0f, 6.0f, 12.0f, 12.0f};
      for (int d = 0; d < 4; ++d) {
        kit::Twice twice;
        twice.init();
        kit::Stage stage;
        stage.init(2.0f * rate);
        kit::StageSpec spec = c.spec;
        spec.guard = d == 3 ? 1.0f : 0.0f;
        stage.set(spec);
        std::vector<float> y = sine(5003.0f, 0.5f, rate, gain(drives[d]));
        for (float& v : y) {
          float r = v;
          twice.process(&v, &r, [&](float* a, float* b) { stage.process(a, b, kit::Heat()); });
        }
        worst[d] = folded(y, 5003.0, rate) - drives[d];
      }
      std::printf("fold-back %-7s at %g: 0 dBFS %.0f, +6 %.0f, +12 %.0f, +12 guarded %.0f dB\n", c.name, rate, worst[0],
                  worst[1], worst[2], worst[3]);
      EXPECT(worst[0] < -70.0, "a 5 kHz sine at 0 dBFS folds back under -70 dB");
      EXPECT(worst[1] < -58.0, "and 6 dB over that under -58 dB");
      EXPECT(worst[3] < worst[2] - 2.0, "the guard takes fold-back away");
    }
  }
}

void test_stage_in_time() {
  // Bias: a burst 14 dB over home turns a valve stage down, and half of that
  // is back within the time given.
  for (float recover : {0.05f, 0.1f, 0.2f}) {
    kit::StageSpec spec = kit::valve_stage();
    spec.recover = recover;
    kit::Stage stage;
    stage.init(kRate);
    stage.set(spec);
    std::vector<float> x = sine(1000.0f, 1.5f, kRate, 1.0f);
    const float quiet = 0.02f;
    for (size_t i = 0; i < x.size(); ++i)
      if (i < 48000 || i >= 72000) x[i] *= quiet;
    const std::vector<float> y = through(stage, x);
    const auto step = [&](double seconds) {
      const size_t at = static_cast<size_t>(seconds * kRate);
      return db(tone_level(y, 1000.0, kRate, at, at + 960) / tone_level(x, 1000.0, kRate, at, at + 960));
    };
    const double before = step(0.45), just = step(0.755), later = step(0.75 + recover), long_after = step(1.45);
    std::printf("bias, %.0f ms: %.2f dB before, %.2f just after, %.2f after that time, %.2f at the end\n",
                1000.0 * recover, before, just, later, long_after);
    EXPECT(before > -0.05 && just < -0.4, "a burst turns the stage down");
    EXPECT(later > just * 0.6 && later < -0.05, "it comes back over the time given");
    EXPECT(long_after > -0.05, "and all the way");
  }
  // Slew: a sine under half the speed is whole; over it, a triangle that
  // falls with the frequency.
  kit::StageSpec spec;
  spec.up = spec.down = 4.0f, spec.slew_hz = 5000.0f;
  kit::Stage stage;
  stage.init(kRate);
  stage.set(spec);
  std::vector<float> y = through(stage, sine(2000.0f, 0.3f, kRate, 1.0f));
  EXPECT(harmonic(y, 2000.0, 3) < 1.0e-4, "under half its speed a stage follows");
  y = through(stage, sine(10000.0f, 0.3f, kRate, 1.0f));
  EXPECT_NEAR(level_at(y, 10000.0), db(8.0 / (kPi * kPi) * kPi / 4.0), 0.6, "at twice its speed it draws a triangle of half the height, 3.8 dB down");
  y = through(stage, sine(10000.0f, 0.3f, kRate, 0.2f));
  EXPECT_NEAR(level_at(y, 10000.0), db(0.2), 0.02, "a quiet top passes the slew limit");
  // Driven absurdly it is bounded, and it comes to exact rest.
  for (const kit::StageSpec& ready : {kit::class_a_stage(), kit::valve_stage(), kit::op_amp_stage()}) {
    stage.init(kRate);
    stage.set(ready);
    std::vector<float> x = noise(0.3f, kRate, 1000.0f);
    x.resize(x.size() + static_cast<size_t>(8.0f * kRate), 0.0f);
    y = through(stage, x);
    std::snprintf(label, sizeof label, "60 dB over the rail is bounded (peak %g)", peak(y));
    EXPECT(finite(y) && peak(y) < 2.5f * (ready.up + ready.down), label);
    EXPECT(peak(y, y.size() - 1000) == 0.0, "a stage comes to exact silence");
  }
}

#include "desk_test_parts.h"
#include "desk_test_regions.h"

}  // namespace

int main() {
  test_amount();
  test_stage_harmonics();
  test_stage_fold_back();
  test_stage_in_time();
  test_iron();
  test_iron_memory();
  test_equaliser();
  test_equaliser_glide();
  test_regions();
  test_what_a_hand_takes();
  test_character();
  test_twice_and_places();
  test_strips();
  test_bleed_and_sum();
  test_hiss();
  test_desk();
  test_cost();
  return finish("desk");
}
