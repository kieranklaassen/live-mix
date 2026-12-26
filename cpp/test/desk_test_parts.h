// The second half of desk_test.cpp, included inside its namespace: iron,
// equaliser, places, strips, bleed, sums, hiss and what each part costs.

// --- iron --------------------------------------------------------------------------------------

std::vector<float> iron_of(const kit::IronSpec& spec, float hz, float db_in, float rate = kRate, float seconds = 1.0f) {
  kit::Iron iron;
  iron.init(rate);
  iron.set(spec);
  return through(iron, sine(hz, seconds, rate, gain(db_in)));
}

void test_iron() {
  // Hysteresis: the third harmonic doubles with each octave down, and with
  // each 6 dB, and stands where the spec says.
  for (int core = 0; core < 2; ++core) {
    const kit::IronSpec spec = core ? kit::nickel_iron(0.5f) : kit::steel_iron(0.5f);
    const char* name = core ? "nickel" : "steel";
    double last = 0.0;
    std::printf("%s, third harmonic at -14 dBFS:", name);
    for (float hz : {800.0f, 400.0f, 200.0f, 100.0f, 50.0f}) {
      const double third = harmonic(iron_of(spec, hz, -14.0f), hz, 3);
      std::printf(" %g Hz %.4f %%", hz, 100.0 * third);
      if (last > 0.0) {
        std::snprintf(label, sizeof label, "%s: the third harmonic doubles from %g to %g Hz", name, 2.0f * hz, hz);
        EXPECT_NEAR(third / last, 2.0, 0.16, label);
      }
      last = third;
    }
    std::printf("\n");
    const double loud = harmonic(iron_of(spec, 200.0f, -8.0f), 200.0, 3), soft = harmonic(iron_of(spec, 200.0f, -14.0f), 200.0, 3);
    EXPECT_NEAR(loud / soft, 2.0, 0.1, "the third harmonic doubles with 6 dB");
    EXPECT_NEAR(harmonic(iron_of(spec, 100.0f, -20.0f), 100.0, 3) / (0.1 * spec.lag), 1.0, 0.05, "lag is the third harmonic at 100 Hz and 0 dBFS");
    EXPECT(harmonic(iron_of(spec, 50.0f, 0.0f), 50.0, 2) < 1.0e-4, "iron makes no even harmonics");
    // Filling: an octave down it begins at half the level.
    const double high = harmonic(iron_of(spec, 60.0f, 6.0f), 60.0, 3), low = harmonic(iron_of(spec, 30.0f, 0.0f), 30.0, 3);
    std::snprintf(label, sizeof label, "%s: 60 Hz at +6 bends as 30 Hz at 0 dBFS (%g and %g)", name, high, low);
    EXPECT(high / low > 0.4 && high / low < 1.1, label);
  }
  // Steel bends before nickel, and nickel, once full, at once.
  double third[2][3];
  for (int core = 0; core < 2; ++core)
    for (int i = 0; i < 3; ++i)
      third[core][i] = harmonic(iron_of(core ? kit::nickel_iron(0.5f) : kit::steel_iron(0.5f), 30.0f, 6.0f * static_cast<float>(i) - 6.0f), 30.0, 3);
  std::printf("30 Hz at -6, 0, +6 dBFS: steel %.2f %.2f %.2f %%, nickel %.2f %.2f %.2f %%\n", 100 * third[0][0], 100 * third[0][1],
              100 * third[0][2], 100 * third[1][0], 100 * third[1][1], 100 * third[1][2]);
  EXPECT(third[0][0] > 8.0 * third[1][0], "at -6 dBFS steel bends far more than nickel");
  EXPECT(third[1][2] / third[1][1] > 2.0 * third[0][2] / third[0][1], "nickel fills faster than steel");

  // Highs ride on a bent low note: 25 Hz at +6 dBFS and a quiet 3 kHz.
  kit::Iron iron;
  iron.init(kRate);
  iron.set(kit::steel_iron(0.5f));
  std::vector<float> both = sine(25.0f, 1.0f, kRate, 2.0f), top = sine(3000.0f, 1.0f, kRate, 0.05f);
  for (size_t i = 0; i < both.size(); ++i) both[i] += top[i];
  const std::vector<float> bent = through(iron, both);
  EXPECT(level_at(bent, 25.0) < db(2.0) - 2.0, "the low note is cut down");
  EXPECT_NEAR(level_at(bent, 3000.0), db(0.05), 0.3, "the high one on it is not");

  // Flat: two irons in a row stay within 0.5 dB from 40 Hz to 15 kHz, at
  // every rate a device runs them at.
  for (float rate : {88200.0f, 96000.0f, 192000.0f})
    for (int core = 0; core < 2; ++core)
      for (float hz : {40.0f, 80.0f, 1000.0f, 8000.0f, 15000.0f}) {
        const double off = level_at(iron_of(core ? kit::nickel_iron(0.5f) : kit::steel_iron(0.5f), hz, -18.0f, rate), hz, rate) + 18.0;
        std::snprintf(label, sizeof label, "iron %d at %g and %g Hz is flat (%g dB)", core, rate, hz, off);
        EXPECT(std::fabs(off) < 0.25, label);
      }
  kit::IronSpec spec;
  spec.low_hz = 30.0f, spec.low_q = 1.0f, spec.lag = 0.0f;
  EXPECT_NEAR(level_at(iron_of(spec, 30.0f * 1.4142f, -40.0f), 30.0 * 1.4142), -40.0 + 1.25, 0.1, "q 1 bumps by 1.2 dB");
  spec.ring_hz = 34000.0f, spec.ring_q = 1.2f;
  EXPECT(level_at(iron_of(spec, 28000.0f, -40.0f), 28000.0) > -39.0, "the resonance over the band lifts");
}

// What a core's loop takes out of a sine: the area the flux that comes out
// draws over the flux that goes in, negative for a loss.
double loop_area(float lag) {
  kit::IronSpec spec = kit::steel_iron(0.5f);
  spec.lag = lag, spec.low_hz = 2.0f, spec.ring_hz = 0.0f;
  const std::vector<float> x = sine(100.0f, 0.5f, kRate, 0.7f), y = iron_of(spec, 100.0f, static_cast<float>(db(0.7)), kRate, 0.5f);
  double in = 0.0, out = 0.0, area = 0.0;
  for (size_t i = 0; i < x.size(); ++i) {
    if (i >= x.size() / 2) area += (out + 0.5 * y[i]) * x[i];
    in += x[i];
    out += y[i];
  }
  return area / (in * in + 1.0e5);
}

void test_iron_memory() {
  // At one flux going in, the flux that comes out is higher on the way down
  // than on the way up: a core gives back less than it was given. Twice the
  // lag is twice the loop.
  const double none = loop_area(0.0f), some = loop_area(0.004f), twice = loop_area(0.008f);
  std::snprintf(label, sizeof label, "the core's loop turns the way a loss does (%g, %g, %g)", none, some, twice);
  EXPECT(some < none && std::fabs((twice - none) / (some - none) - 2.0) < 0.05, label);

  // The law of the core, sample by sample: what is lost is the square of how
  // far the flux stands past where the current begins.
  kit::Iron iron;
  iron.init(kRate);
  kit::IronSpec spec = kit::steel_iron(0.5f);
  spec.lag = 0.0f;
  iron.set(spec);
  kit::Heat bare;
  bare.share = 0.0f;
  double worst = 0.0, furthest = 0.0;
  for (float x : sine(30.0f, 0.3f, kRate, 2.0f)) {
    float l = x, r = x;
    iron.process(&l, &r, bare);
    const double flux = std::fabs(static_cast<double>(iron.flux(0)));
    const double past = std::max(0.0, flux - (1.0 - 0.7 * spec.soft)) / (1.7 * spec.soft);
    worst = std::max(worst, std::fabs(std::fabs(static_cast<double>(x) - l) - past * past));
    furthest = std::max(furthest, flux);
  }
  EXPECT(worst < 1.0e-5 && furthest > 1.5, "what the core loses follows its law");

  // Rest: exact silence, whatever went through; and bounded at the absurd.
  for (int core = 0; core < 2; ++core) {
    iron.init(kRate);
    iron.set(core ? kit::nickel_iron(0.0f) : kit::steel_iron(0.0f));
    std::vector<float> rough = noise(0.5f, kRate, 1000.0f);
    for (size_t i = 0; i < 10000; ++i) rough.push_back(500.0f);
    rough.resize(rough.size() + static_cast<size_t>(8.0f * kRate), 0.0f);
    const std::vector<float> done = through(iron, rough);
    EXPECT(finite(done) && peak(done) < 2500.0, "60 dB over full scale stays finite and bounded");
    EXPECT(peak(done, done.size() - 1000) == 0.0, "iron comes to exact silence");
  }

  // The drive turned down, and off, under a loud low note: the full core does
  // not throw out what it held.
  for (float to : {0.0f, 0.05f, 1.0f}) {
    for (float seconds : {0.0f, 0.005f, 0.02f}) {
      iron.init(kRate);
      iron.set(kit::steel_iron(0.4f));
      const std::vector<float> note = sine(40.0f, 2.0f, kRate, 2.0f);
      const size_t begin = note.size() / 2, turn = static_cast<size_t>(seconds * kRate);
      double most = 0.0;
      for (size_t i = 0; i < note.size(); ++i) {
        const float way = i < begin ? 0.0f : i - begin < turn ? static_cast<float>(i - begin) / static_cast<float>(turn) : 1.0f;
        float l = note[i], r = note[i];
        iron.process(&l, &r, kit::Heat::at(4.0f + (to - 4.0f) * way));
        most = std::max(most, std::fabs(static_cast<double>(l)));
      }
      EXPECT(most < 2.2, "a drive that falls leaves no more in the core than it can hold");
    }
  }
}

// --- the equaliser -----------------------------------------------------------------------------

// The circuit's own level in dB, written out in s.
double circuit(int kind, double hz, double g, double q, double f) {
  const double x = f / hz, x2 = x * x, w2 = 1.0 / (q * q), full = std::pow(10.0, g / 20.0);
  if (kind == 2) return 10.0 * std::log10(((1 - x2) * (1 - x2) + x2 * w2 * full) / ((1 - x2) * (1 - x2) + x2 * w2 / full));
  const double r2 = std::sqrt(full);
  const auto part = [&](double r) { return (r - x2) * (r - x2) + w2 * r * x2; };
  if (kind == 0) return 10.0 * std::log10(part(r2) / part(1 / r2));
  return 20.0 * std::log10(full) + 10.0 * std::log10(part(1 / r2) / part(r2));
}

void draw(kit::Curve& curve, int kind, float hz, float g, float q) {
  if (kind == 0) curve.low_shelf(hz, g, q);
  if (kind == 1) curve.high_shelf(hz, g, q);
  if (kind == 2) curve.bell(hz, g, q);
}

void test_equaliser() {
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    double worst[3] = {}, plain = 0.0;
    kit::Curve curve;
    curve.init(rate);
    for (int kind = 0; kind < 3; ++kind)
      for (float hz : {60.0f, 360.0f, 1600.0f, 4800.0f, 8000.0f, 12000.0f})
        for (float g : {-16.0f, -6.0f, 3.0f, 9.0f, 16.0f}) {
          draw(curve, kind, hz, g, kind == 2 ? 1.0f : kit::kSqrtHalf);
          for (double f = 20.0; f < 20000.0; f *= 1.07)
            worst[kind] = std::max(worst[kind], std::fabs(curve.db_at(static_cast<float>(f)) - circuit(kind, hz, g, kind == 2 ? 1.0 : 0.70710678, f)));
        }
    // The plain section of filters.h, for the same shelf at 12 kHz.
    for (double f = 1000.0; f < 20000.0; f *= 1.07) {
      const double t = std::tan(kPi * f / rate) / std::tan(kPi * 12000.0 / rate) * 12000.0;
      plain = std::max(plain, std::fabs(circuit(1, 12000.0, 16.0, 0.70710678, t) - circuit(1, 12000.0, 16.0, 0.70710678, f)));
    }
    std::printf("equaliser at %g: from the circuit by at most %.2f (low shelf), %.2f (high shelf), %.2f dB (bell); a plain shelf at 12 kHz by %.2f\n",
                rate, worst[0], worst[1], worst[2], plain);
    EXPECT(worst[0] < 0.7 && worst[1] < 0.7 && worst[2] < 0.9, "every section keeps the circuit's curve up to 20 kHz");
  }
  // db_at says what the section does, and boost and cut give the input back.
  const std::vector<float> x = noise(0.5f, 48000.0f, 0.5f);
  for (int kind = 0; kind < 3; ++kind)
    for (float hz : {80.0f, 1000.0f, 12000.0f}) {
      kit::Curve up, down;
      up.init(48000.0f), down.init(48000.0f);
      draw(up, kind, hz, 12.0f, 0.9f), draw(down, kind, hz, -12.0f, 0.9f);
      up.snap(), down.snap();
      draw(up, kind, hz, 12.0f, 0.9f), draw(down, kind, hz, -12.0f, 0.9f);
      kit::Section a, b;
      double worst = 0.0;
      for (float v : x) {
        float l = v, r = -v;
        a.process(&l, &r, up);
        b.process(&l, &r, down);
        worst = std::max(worst, std::max(std::fabs(static_cast<double>(l) - v), std::fabs(static_cast<double>(r) + v)));
      }
      EXPECT(worst < 1.0e-5, "a boost and the same cut give the input back");
      kit::Section c;
      std::vector<float> tone = sine(hz * 1.3f, 0.5f, 48000.0f, 0.1f);
      float spare = 0.0f;
      for (float& v : tone) c.process(&v, &spare, up);
      EXPECT_NEAR(level_at(tone, hz * 1.3f, 48000.0), up.db_at(hz * 1.3f) - 20.0, 0.02, "db_at is what is heard");
    }
  kit::Curve cut;
  cut.init(48000.0f);
  cut.low_cut(75.0f);
  EXPECT_NEAR(cut.db_at(75.0f), -3.01, 0.05, "a low cut is 3 dB down at its corner");
  EXPECT_NEAR(cut.db_at(18.75f), -24.1, 0.3, "and falls 12 dB an octave");
  EXPECT_NEAR(cut.db_at(15000.0f), 0.0, 0.05, "and leaves the top alone");
  cut.one_pole_low_cut(100.0f);
  EXPECT_NEAR(cut.db_at(100.0f), -3.01, 0.05, "one pole is 3 dB down at its corner");
  EXPECT_NEAR(cut.db_at(12.5f), -18.1, 0.2, "and falls 6 dB an octave");
  cut.high_cut(15000.0f);
  EXPECT_NEAR(cut.db_at(15000.0f), -3.01, 0.05, "a high cut is 3 dB down at its corner");
  EXPECT_NEAR(cut.db_at(20000.0f), -10.0 * std::log10(1.0 + std::pow(20.0 / 15.0, 4.0)), 0.8, "and keeps its slope over 15 kHz at 48");
  for (const float hz : {16000.0f, 17000.0f, 18200.0f, 19500.0f}) {
    kit::Curve near_top;
    near_top.init(44100.0f);
    near_top.high_cut(hz);
    double worst = 0.0;
    for (float f = 100.0f; f < 12500.0f; f *= 1.05f) worst = std::max(worst, std::fabs(near_top.db_at(f) + 10.0 * std::log10(1.0 + std::pow(f / hz, 4.0))));
    EXPECT(worst < 0.2, "a high cut close to half the rate leaves what is under it as the circuit does");
  }
  cut.high_cut(1000.0f, 20.0f);
  EXPECT_NEAR(cut.db_at(1000.0f), 26.0, 0.1, "a singing corner stands as high as its q");
  EXPECT_NEAR(kit::bell_q(3.0f, 12.0f, 12.0f, 1.0f), 3.0, 1.0e-6, "a bell is narrowest at full gain");
  EXPECT_NEAR(kit::bell_q(3.0f, -1.2f, 12.0f, 1.0f), 1.2, 1.0e-3, "broad near none, for a cut as for a boost");
  EXPECT(kit::coil_q(1.0f, 4000.0f, 0.5f) > 1.9f * kit::coil_q(1.0f, 1000.0f, 0.5f), "a coil's bell is narrower higher up");
}

void test_equaliser_glide() {
  // Turned from -15 to 15 dB over 0.2 s on the control clock, a shelf adds no
  // click: what is left over 5 kHz of a 200 Hz tone is under -90 dB.
  kit::Curve curve;
  curve.init(48000.0f);
  kit::Section section;
  std::vector<float> y = sine(200.0f, 0.6f, 48000.0f, 0.2f);
  for (size_t i = 0; i < y.size(); ++i) {
    if (i % 32 == 0) curve.low_shelf(150.0f, kit::clamp(static_cast<float>(i) / 9600.0f - 1.0f, 0.0f, 1.0f) * 30.0f - 15.0f);
    curve.tick();
    float other = 0.0f;
    section.process(&y[i], &other, curve);
  }
  double hiss = 0.0;
  for (double f = 5000.0; f < 20000.0; f += 500.0) hiss = std::max(hiss, tone_level(y, f, 48000.0, 9600, 19200));
  std::snprintf(label, sizeof label, "a shelf turns without zipper (%g dB)", db(hiss));
  EXPECT(db(hiss) < -90.0, label);
  // At 0 dB it is the input bit for bit, and a silence is exact.
  curve.high_shelf(9000.0f, 6.0f);
  curve.high_shelf(9000.0f, 0.0f);
  for (int i = 0; i < 64; ++i) curve.tick();
  bool same = true;
  for (float v : noise(0.1f, 48000.0f)) {
    float l = v, r = -v;
    section.process(&l, &r, curve);
    same = same && l == v && r == -v;
  }
  EXPECT(same, "at 0 dB a section is the input bit for bit");
  curve.bell(30.0f, 12.0f, 4.0f);
  float l = 1.0f, r = 1.0f;
  for (int i = 0; i < 48000 * 5; ++i) l = r = 0.0f, curve.tick(), section.process(&l, &r, curve);
  EXPECT(l == 0.0f && r == 0.0f, "a section comes to exact silence");
}

#include "desk_test_bus.h"
