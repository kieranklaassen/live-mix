// The third part of desk_test.cpp, included inside its namespace: what makes
// a desk of the stages: twice the rate, places, strips, bleed, sums, hiss.

void test_twice_and_places() {
  // A chain at none: the input 31 samples late, bit for bit, to the top.
  kit::Twice twice;
  twice.init();
  kit::Stage stage;
  stage.init(kRate);
  const std::vector<float> x = noise(0.2f, 48000.0f, 0.9f);
  bool same = true;
  for (size_t i = 0; i < x.size(); ++i) {
    float l = x[i], r = -x[i];
    twice.process(&l, &r, [&](float* a, float* b) { stage.process(a, b, kit::Heat::at(0.0f)); });
    if (i >= 31) same = same && l == x[i - 31] && r == -x[i - 31] && twice.dry(0) == x[i - 31];
  }
  EXPECT(same, "a chain at none is the input, late by kLatency, bit for bit");
  // A plain gain of a half inside comes out as a half, in time with the dry.
  twice.reset();
  double worst = 0.0;
  int sample = 0;
  for (float v : sine(9000.0f, 0.3f, 48000.0f, 0.5f)) {
    float l = v, r = v;
    twice.process(&l, &r, [](float* a, float* b) { *a *= 0.5f, *b *= 0.25f; });
    if (++sample > 200) worst = std::max(worst, std::fabs(static_cast<double>(l) - 0.5 * twice.dry(0)) + std::fabs(static_cast<double>(r) - 0.25 * twice.dry(1)));
  }
  EXPECT(db(worst) < -70.0, "what the chain changes is in time with the dry sound");

  // Places: only a channel has an input, only a bus adds, and the turn from
  // one to the other makes no step.
  kit::Places places;
  places.init(48000.0f);
  EXPECT(places.tick().input == 1.0f && places.now().sum == 0.0f && places.now().bus == 0.0f, "a channel has an input and no sum");
  places.set(kit::kPlaceSum, true);
  float last = 0.0f, biggest = 0.0f;
  for (int i = 0; i < 960; ++i) {
    const float now = places.tick().sum;
    biggest = std::max(biggest, now - last);
    last = now;
  }
  EXPECT(biggest < 0.0011f && places.now().sum == 1.0f && places.now().input == 0.0f && places.now().output == 1.0f, "a place fades in over 20 ms and lands");
  places.set(kit::kPlaceGroup, false);
  EXPECT(places.tick().strip == 1.0f && places.now().input == 0.0f && places.now().output == 0.7f, "set before the first sample a place is there at once");
}

void test_strips() {
  double most_gain = 0.0, most_corner = 0.0, most_rail = 0.0, least = 1.0e9;
  for (int a = 1; a <= kit::kStrips; ++a) {
    const kit::StripTolerance one = kit::strip_tolerance(a), again = kit::strip_tolerance(a);
    EXPECT(one.side[0].gain == again.side[0].gain && one.side[1].rail == again.side[1].rail && one.seed == again.seed, "a strip is the same strip every time");
    for (int side = 0; side < 2; ++side) EXPECT(one.side[side].gain != 1.0f && one.side[side].low_corner != 1.0f, "no strip is exact");
    EXPECT(std::fabs(db(one.side[0].gain / one.side[1].gain)) < 0.07, "the two sides of a strip are near each other");
    for (int b = a + 1; b <= kit::kStrips; ++b) {
      const kit::StripTolerance two = kit::strip_tolerance(b);
      const double g = std::fabs(db(one.side[0].gain / two.side[0].gain)), c = std::fabs(one.side[0].low_corner / two.side[0].low_corner - 1.0);
      const double h = std::fabs(one.side[0].high_corner / two.side[0].high_corner - 1.0), r = std::fabs(db(one.side[0].rail / two.side[0].rail));
      most_gain = std::max(most_gain, g), most_corner = std::max(most_corner, std::max(c, h)), most_rail = std::max(most_rail, r);
      least = std::min(least, g / 0.3 + c / 0.03 + h / 0.03 + r);
      EXPECT(one.seed != two.seed, "every strip has a noise of its own");
    }
  }
  std::printf("strips differ by up to %.2f dB in gain, %.1f %% in corners, %.2f dB in rails\n", most_gain, 100.0 * most_corner, most_rail);
  EXPECT(most_gain > 0.12 && most_gain <= 0.3, "two strips differ by up to 0.3 dB");
  EXPECT(most_corner > 0.012 && most_corner <= 0.031, "and by up to 3 % in their corners");
  EXPECT(most_rail > 0.3 && most_rail < 1.05, "and in where they bend");
  EXPECT(least > 0.05, "no two strips are the same");
  const kit::SideTolerance first = kit::strip_tolerance(1).side[0];
  EXPECT(std::fabs(db(first.gain)) < 0.04 && std::fabs(first.low_corner - 1.0f) < 0.004f, "strip 1 is near the middle");
  EXPECT(kit::strip_tolerance(0).seed == kit::strip_tolerance(1).seed && kit::strip_tolerance(99).seed == kit::strip_tolerance(32).seed, "a number outside is held to 1 and 32");
  EXPECT(first.gain_at(kit::Heat::at(0.0f)) == 1.0f && first.gain_at(kit::Heat()) == first.gain, "at none a strip has no error");
}

void test_bleed_and_sum() {
  // Bleed by frequency: a floor, then 6 dB an octave.
  const auto leak = [](float hz) {
    kit::Bleed bleed;
    bleed.init(kRate);
    bleed.set(-60.0f, 1000.0f);
    std::vector<float> l = sine(hz, 0.5f, kRate), r(l.size(), 0.0f);
    for (size_t i = 0; i < l.size(); ++i) bleed.process(&l[i], &r[i], kit::Heat());
    return level_at(r, hz);
  };
  EXPECT_NEAR(leak(100.0f), -60.0, 0.1, "far under its corner bleed is a floor");
  EXPECT_NEAR(leak(1000.0f), -57.0, 0.1, "3 dB more at the corner");
  EXPECT_NEAR(leak(8000.0f) - leak(4000.0f), 6.0, 0.8, "then 6 dB an octave");
  for (int kind = 0; kind < 2; ++kind) {
    kit::SumBus bus;
    bus.init(kRate);
    bus.set(kind ? kit::passive_sum() : kit::earth_sum(32));
    std::vector<float> l = noise(0.2f, kRate, 0.8f), r = l;
    for (size_t i = 0; i < l.size(); ++i) bus.process(&l[i], &r[i], kit::Heat());
    EXPECT(l == r, "a mono sound stays mono through a sum");
  }
  // The two sums: figures at 0 dBFS, and the lean of a passive one.
  const auto third_of = [](const kit::SumSpec& spec, float db_in, int n) {
    kit::SumBus bus;
    bus.init(kRate);
    bus.set(spec);
    std::vector<float> l = sine(1000.0f, 1.0f, kRate, gain(db_in)), r = l;
    for (size_t i = 0; i < l.size(); ++i) bus.process(&l[i], &r[i], kit::Heat());
    return n ? harmonic(l, 1000.0, n) : level_at(l, 1000.0) - db_in;
  };
  EXPECT_NEAR(third_of(kit::earth_sum(32), -6.0f, 3), 0.00025, 0.0001, "an earth sum of 32 has a third harmonic of 0.1 % at 0 dBFS");
  EXPECT(third_of(kit::earth_sum(32), -6.0f, 3) > 6.0 * third_of(kit::earth_sum(4), -6.0f, 3), "and less with fewer channels");
  EXPECT(third_of(kit::passive_sum(), -6.0f, 2) > 0.01, "a passive sum bends evenly and early");
  const double home = third_of(kit::passive_sum(), -18.0f, 0), full = third_of(kit::passive_sum(), 0.0f, 0);
  kit::SumSpec stiff = kit::passive_sum();
  stiff.lean_db = 0.0f;
  const double leaned = full - third_of(stiff, 0.0f, 0);
  std::printf("a passive sum: %.2f dB at home, %.2f at 0 dBFS, %.2f of it the supply\n", home, full, leaned);
  EXPECT(home > -0.35 && leaned < -1.1 && leaned > -1.9, "its supply gives way by about lean_db at full scale and hardly at home");
  EXPECT_NEAR(kit::earth_sum_hiss_db(32) - kit::earth_sum_hiss_db(1), 24.3, 0.1, "an earth sum's hiss grows with its channels");
  // The lean is of both sides: a loud left turns the right down, and it
  // rights itself.
  kit::SumBus bus;
  bus.init(kRate);
  bus.set(kit::passive_sum());
  for (int i = 0; i < 48000; ++i) {
    float l = static_cast<float>(std::sin(0.3 * i)) * 1.5f, r = 0.0f;
    bus.process(&l, &r, kit::Heat());
  }
  const float under = bus.lean();
  for (int i = 0; i < 96000 * 4; ++i) {
    float l = 0.0f, r = 0.0f;
    bus.process(&l, &r, kit::Heat());
  }
  EXPECT(under < -0.8f && bus.lean() > -0.001f, "one side's load leans both, and it comes back");
}

void test_hiss() {
  // As loud as asked at every rate and tilt, over the band one hears.
  for (float rate : {44100.0f, 48000.0f, 96000.0f})
    for (float tilt : {-6.0f, 0.0f, 6.0f}) {
      kit::Hiss hiss;
      hiss.init(rate, 7);
      hiss.set(-70.0f, tilt, false);
      std::vector<float> y(static_cast<size_t>(2.0f * rate));
      for (float& v : y) v = hiss.process(true);
      // Take off what lies over 20 kHz.
      kit::Biquad low[2];
      low[0].set_lowpass(20000.0f, 0.541f, rate), low[1].set_lowpass(20000.0f, 1.307f, rate);
      for (float& v : y) v = low[1].process(low[0].process(v));
      std::snprintf(label, sizeof label, "hiss of -70 dBFS at %g, tilt %g", rate, tilt);
      EXPECT_NEAR(db(rms(y, y.size() / 4)), -70.0, 0.6, label);
    }
  kit::Hiss hiss;
  hiss.init(48000.0f, 3);
  bool still = true;
  for (int i = 0; i < 1000; ++i) still = still && hiss.process(true) == 0.0f;
  EXPECT(still, "at none hiss is exactly 0");
  hiss.set(-60.0f, 0.0f, false);
  hiss.reset();
  std::vector<float> y(static_cast<size_t>(48000 * 5));
  for (size_t i = 0; i < y.size(); ++i) y[i] = hiss.process(i >= 4800 && i < 48000);
  EXPECT(peak(y, 0, 4800) == 0.0, "before the first sound there is no hiss");
  EXPECT(rms(y, 48000, 48000 + 60000) > 0.0009, "it stands on for a while after the last");
  EXPECT(peak(y, 48000 + 144100) == 0.0 && hiss.silent(), "and is exactly gone 3 s after it");
  kit::Hiss left, right;
  left.init(48000.0f, 5), right.init(48000.0f, 6);
  left.set(-40.0f, 0.0f, false), right.set(-40.0f, 0.0f, false);
  std::vector<float> l(48000), r(48000);
  for (size_t i = 0; i < l.size(); ++i) l[i] = left.process(true), r[i] = right.process(true);
  EXPECT(std::fabs(correlation(l, r)) < 0.02, "two seeds are two noises");
}

// A whole desk, as desk.h's example has it, at each place.
void test_desk() {
  for (int place = 0; place < 3; ++place)
    for (float amount : {0.0f, 0.5f, 1.0f, 2.0f}) {
      const auto play = [&](float hz, float level) {
        kit::Twice twice;
        kit::Iron input, output;
        kit::Stage strip;
        kit::SumBus bus;
        twice.init(), input.init(kRate), output.init(kRate), strip.init(kRate), bus.init(kRate);
        const kit::StripTolerance own = kit::strip_tolerance(7);
        input.set(own.side[0].bend(kit::steel_iron(0.5f)), own.side[1].bend(kit::steel_iron(0.5f)));
        output.set(kit::nickel_iron(0.5f));
        strip.set(own.side[0].bend(kit::class_a_stage()), own.side[1].bend(kit::class_a_stage()));
        bus.set(kit::earth_sum(16));
        const kit::Heat heat = kit::Heat::at(amount);
        const kit::PlaceParts at = kit::parts_of(place);
        std::vector<float> y = sine(hz, 0.6f, 48000.0f, gain(level));
        for (float& v : y) {
          float r = v;
          twice.process(&v, &r, [&](float* a, float* b) {
            input.process(a, b, heat.times(at.input));
            strip.process(a, b, heat.times(at.strip));
            bus.process(a, b, heat.times(at.sum));
            output.process(a, b, heat.times(at.output));
          });
        }
        return y;
      };
      double most = 0.0;
      for (float hz : {40.0f, 100.0f, 1000.0f, 10000.0f, 15000.0f})
        most = std::max(most, std::fabs(level_at(play(hz, -18.0f), hz, 48000.0) + 18.0));
      std::snprintf(label, sizeof label, "a desk at place %d and amount %g is flat at home (off by %g dB)", place, amount, most);
      EXPECT(most < (amount == 0.0f ? 0.001 : 0.5), label);
      const std::vector<float> hot = play(100.0f, 0.0f);
      const double bent = harmonic(hot, 100.0, 2, 48000.0) + harmonic(hot, 100.0, 3, 48000.0);
      std::snprintf(label, sizeof label, "and bends at 0 dBFS only as far as it is there (%g %%)", 100.0 * bent);
      EXPECT(amount == 0.0f ? bent < 1.0e-5 : bent > (place == kit::kPlaceChannel ? 0.01 * amount : 0.0002), label);
    }
}

// What each part costs by itself, and a channel of them.
void test_cost() {
  constexpr int kSamples = 480000;
  std::vector<float> in = noise(1.0f, 48000.0f, 0.3f);
  volatile float sink = 0.0f;
  const auto each = [&](const char* name, const std::function<float(float)>& one) {
    double best = 1.0e9;
    for (int pass = 0; pass < 3; ++pass)
      best = std::min(best, seconds_of([&] {
        float sum = 0.0f;
        for (int i = 0; i < kSamples; ++i) sum += one(in[static_cast<size_t>(i % 48000)]);
        sink = sink + sum;
      }));
    std::printf("cost %-28s %5.1f ns a sample\n", name, best * 1.0e9 / kSamples);
    return best / kSamples;
  };
  kit::Heat heat;
  float l = 0.0f, r = 0.0f;
  kit::Stage stage;
  for (int kind = 0; kind < 3; ++kind) {
    stage.init(kRate);
    stage.set(kind == 0 ? kit::class_a_stage() : kind == 1 ? kit::valve_stage() : kit::op_amp_stage());
    each(kind == 0 ? "Stage, class A" : kind == 1 ? "Stage, valve" : "Stage, op amp", [&](float x) { return l = x, r = -x, stage.process(&l, &r, heat), l; });
  }
  kit::Iron iron;
  iron.init(kRate);
  each("Iron", [&](float x) { return l = x, r = -x, iron.process(&l, &r, heat), l; });
  kit::Curve curve;
  curve.init(48000.0f);
  curve.bell(1000.0f, 6.0f, 1.0f);
  kit::Section section;
  each("Section", [&](float x) { return l = x, r = -x, section.process(&l, &r, curve), l; });
  each("Curve::bell, a call", [&](float x) { return curve.bell(1000.0f + x, 6.0f, 1.0f), x; });
  kit::Twice twice;
  twice.init();
  each("Twice", [&](float x) { return l = x, r = -x, twice.process(&l, &r, [](float* a, float* b) { *a *= 0.9f, *b *= 0.9f; }), l; });
  kit::SumBus bus;
  bus.init(kRate);
  bus.set(kit::passive_sum());
  each("SumBus", [&](float x) { return l = x, r = -x, bus.process(&l, &r, heat), l; });
  kit::Hiss hiss;
  hiss.init(48000.0f, 1);
  hiss.set(-80.0f, 0.0f, false);
  each("Hiss, one side", [&](float) { return hiss.process(true); });

  kit::Iron output;
  output.init(kRate);
  stage.set(kit::class_a_stage());
  const double channel = each("a stereo channel, 4 parts", [&](float x) {
    l = x, r = -x;
    twice.process(&l, &r, [&](float* a, float* b) {
      iron.process(a, b, heat);
      stage.process(a, b, heat);
      output.process(a, b, heat);
    });
    return l + r;
  });
  std::printf("  that is %.2f %% of real time at 48 kHz\n", 100.0 * channel * 48000.0);
}
