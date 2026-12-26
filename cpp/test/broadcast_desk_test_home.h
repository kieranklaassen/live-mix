#pragma once

// Part of broadcast_desk_test.cpp: what a mix at home gets from the desk. It is
// plainly there, and gentle: weight under it, one hand round it, and no dirt.

namespace {

// Side against middle over 600 Hz, in dB: what an ear takes for width.
double width_of(const Stereo& s) {
  double middle = 0.0, side = 0.0, low_m = 0.0, low_s = 0.0;
  const double pole = 1.0 - std::exp(-2.0 * kPi * 600.0 / kRate);
  for (size_t i = 0; i < s.size(); ++i) {
    const double m = s.left[i] + s.right[i], d = s.left[i] - s.right[i];
    low_m += (m - low_m) * pole, low_s += (d - low_s) * pole;
    middle += (m - low_m) * (m - low_m), side += (d - low_s) * (d - low_s);
  }
  return 10.0 * std::log10(side / middle);
}

void test_home() {
  // Without iron nothing moves. With it the lows are lifted, most in the sum,
  // and what is over them stays.
  constexpr double kDeep[3] = {0.45, 0.5, 0.75};
  for (int place = 0; place < 3; ++place) {
    const float at = static_cast<float>(place);
    for (float hz : {30.0f, 60.0f, 250.0f, 1000.0f, 5000.0f, 11300.0f, 16000.0f}) {
      std::snprintf(label, sizeof label, "without iron it is flat at %.0f Hz (place %d)", hz, place);
      EXPECT_NEAR(gain_at({{p::kPlace, at}, {p::kIron, 0.0f}}, hz), 0.0, 0.25, label);
    }
    const double middle = gain_at({{p::kPlace, at}}, 1000.0f), deep = gain_at({{p::kPlace, at}}, 45.0f) - middle;
    const double low = gain_at({{p::kPlace, at}}, 110.0f) - middle, body = gain_at({{p::kPlace, at}}, 300.0f) - middle;
    std::printf("  home: place %d lifts 45 Hz by %.2f dB, 110 Hz by %.2f, 300 Hz by %.2f; 1 kHz stands at %+.2f\n", place,
                deep, low, body, middle);
    EXPECT_NEAR(deep, kDeep[place], 0.12, "the iron gives a mix at home its weight");
    EXPECT(low > 0.45 * deep && low < 0.75 * deep, "which comes in over three octaves");
    EXPECT(body < 0.3, "and is no mud");
    EXPECT_NEAR(middle, 0.0, 0.25, "the middle stands where it stood");
    EXPECT_NEAR(gain_at({{p::kPlace, at}}, 15000.0f), middle, 0.2, "and so does the top");
  }
  // A low note that stands in the core grows: the louder, the more it is lifted.
  const auto lift = [](float level) { return gain_at({{p::kPlace, 2.0f}, {p::kLean, 0.0f}, {p::kLimit, 0.0f}}, 55.0f, level); };
  const double soft = lift(-40.0f), loud = lift(-14.0f);
  std::printf("  home: a note at 55 Hz is lifted by %.2f dB when soft and %.2f when loud\n", soft, loud);
  EXPECT(loud > soft + 0.05 && loud < soft + 1.2, "a loud low note blooms");
  // Channel, group and sum in a row.
  for (float hz : {40.0f, 80.0f, 1000.0f, 8000.0f, 15000.0f}) {
    std::vector<float> x = sine(hz, 0.8f, kRate, amp(-18.0f));
    for (int place = 0; place < 3; ++place) x = through({{p::kPlace, static_cast<float>(place)}}, x);
    const double gain = db(tone_level(x, hz, kRate, x.size() / 2)) + 18.0;
    EXPECT(hz < 100.0f ? gain > 0.9 && gain < 2.5 : std::fabs(gain) < 0.7, "three desks in a row: weight, and no more");
  }
  // A mix: as loud as it was, as wide as it was, and held together. What
  // stands between two strokes comes nearer to them.
  const Stereo dry = mix(4.0f, -18.0f);
  Stereo wet = dry;
  for (int place = 0; place < 3; ++place) {
    wet = through({{p::kPlace, static_cast<float>(place)}}, wet.left, wet.right);
    EXPECT_NEAR(level_of(wet), level_of(dry), 0.8, "a mix at home keeps its level, but for its lows");
  }
  std::printf("  home: a mix through three desks %+.2f dB, its width over 600 Hz %+.2f dB\n", level_of(wet) - level_of(dry),
              width_of(wet) - width_of(dry));
  EXPECT_NEAR(width_of(wet), width_of(dry), 1.1, "and hardly anything of its width is lost");
  std::vector<float> x = sine(400.0f, 2.0f, kRate, amp(-6.0f));
  for (size_t i = 0; i < x.size(); ++i) x[i] *= (i / 12000) % 2 ? 0.1f : 1.0f;  // loud and soft by turns, 0.25 s each
  for (int place = 0; place < 3; ++place) {
    const std::vector<float> y = through({{p::kPlace, static_cast<float>(place)}, {p::kIron, 0.0f}, {p::kLimit, 0.0f}}, x);
    const double held = 20.0 - db(rms(y, 72000 + 3000, 84000) / rms(y, 84000 + 9000, 96000));
    std::printf("  home: place %d brings soft and loud %.2f dB nearer\n", place, held);
    EXPECT(held > 0.15 + 0.12 * place && held < 3.0, "the supply holds a mix together at home");
  }
}

}  // namespace
