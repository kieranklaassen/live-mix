#pragma once

// Part of broadcast_desk_test.cpp: that the desk gives way before it bends, and
// bends the lows and the middle over a long way and the top hardly at all.

namespace {

double in_db(double per_cent) { return db(per_cent / 100.0); }

void test_smooth() {
  // A tone in the middle, by its peak. Each order falls away under the last.
  struct Most {
    float level;
    double by_order[4];  // the second, third, fifth and seventh harmonic, dB under the tone
  };
  constexpr int kOrders[4] = {2, 3, 5, 7};
  const Most most[3] = {{-18.0f, {-46.0, -70.0, -87.0, -95.0}},
                        {-6.0f, {-38.0, -50.0, -72.0, -84.0}},
                        {0.0f, {-32.0, -36.0, -55.0, -70.0}}};
  for (int place = 0; place < 3; ++place) {
    const float at = static_cast<float>(place);
    for (const Most& m : most) {
      const std::vector<float> y = through({{p::kPlace, at}}, sine(1000.0f, 1.0f, kRate, amp(m.level)));
      for (int i = 0; i < 4; ++i) {
        const double is = in_db(harmonic(y, 1000.0, kOrders[i]));
        std::snprintf(label, sizeof label, "place %d, a tone at %.0f dBFS: harmonic %d at %.0f dB", place, m.level,
                      kOrders[i], is);
        EXPECT(is < m.by_order[i], label);
      }
    }
    // Two high tones: what they make under and beside them.
    std::vector<float> x = sine(5000.0f, 1.0f, kRate, 0.5f);
    const std::vector<float> other = sine(6000.0f, 1.0f, kRate, 0.5f);
    for (size_t i = 0; i < x.size(); ++i) x[i] += other[i];
    const std::vector<float> y = through({{p::kPlace, at}}, x);
    const double tone = db(tone_level(y, 5000.0, kRate, 24000));
    const double under = db(tone_level(y, 1000.0, kRate, 24000)) - tone;
    const double beside = db(tone_level(y, 4000.0, kRate, 24000)) - tone;
    std::printf("  smooth: place %d, 5 and 6 kHz at 0 dBFS make %.0f dB at 1 kHz and %.0f at 4 kHz\n", place, under,
                beside);
    EXPECT(under < -44.0 && beside < -42.0, "two high tones stay two");
    // Of a low note there is an octave, and more of it than of a high one.
    const double low = harmonic(through({{p::kPlace, at}}, sine(80.0f, 1.0f, kRate, 0.5f)), 80.0, 2);
    const double high = harmonic(through({{p::kPlace, at}}, sine(2000.0f, 1.0f, kRate, 0.5f)), 2000.0, 2);
    EXPECT(low > 3.0 * high, "the octave belongs to the lows");
  }
  // The limiter follows how loud a low note is and not its wave, however soon
  // it is told to let go.
  const Knobs held = {{p::kLimit, 24.0f}, {p::kRatio, 10.0f}, {p::kAttack, 0.5f}, {p::kRelease, 0.06f},
                      {p::kIron, 0.0f}, {p::kLean, 0.0f}};
  const double ripple = in_db(harmonic(through(held, sine(90.0f, 1.0f, kRate, amp(-10.0f))), 90.0, 3));
  std::printf("  smooth: a quick limiter 14 dB into a note of 90 Hz makes a third harmonic of %.1f dB\n", ripple);
  EXPECT(ripple < -38.0, "a quick limiter does not bend a low note");
  // Pushed further and further it gets to a roar step by step, with no stair.
  std::printf("  pushed: the third harmonic of 1 kHz at -6 dBFS, by Gain:");
  double last = 0.0;
  for (int gain = 0; gain <= 24; gain += 3) {
    const Knobs hot = {{p::kPlace, 2.0f}, {p::kGain, static_cast<float>(gain)}};
    const double now = in_db(harmonic(through(hot, sine(1000.0f, 1.0f, kRate, 0.5f)), 1000.0, 3));
    std::printf(" %.0f", now);
    if (gain > 0) EXPECT(now > last - 1.0 && now < last + 9.0, "3 dB more is no stair");
    last = now;
  }
  std::printf(" dB\n");
  EXPECT(last > -24.0, "and at the end it does roar");
}

}  // namespace
