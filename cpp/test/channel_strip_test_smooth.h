// A part of channel_strip_test.cpp, included inside its namespace: how
// smoothly the strip bends and holds, and that it is heard as it comes.

// As it is put on, it is heard at once: a loud and a quiet note come nearer.
void test_defaults_are_heard() {
  const auto out_at = [](float level) {
    strip.init(kRate);
    return db(tone_level(run(strip, sine(500.0f, 1.5f, kRate, gain_of(level))).left, 500.0, kRate, 36000));
  };
  const double held = 24.0 - (out_at(-6.0f) - out_at(-30.0f));
  EXPECT(held > 7.0 && held < 14.0, "of 24 dB between two notes the defaults take 7 to 14");
  EXPECT_NEAR(out_at(-14.0f), -14.0, 2.0, "and an ordinary note comes out about as loud");
}

// The damping gives way with the swing: a loud note leaves no harmonics, and
// when it stops the ring goes on.
void test_ring_after_a_note() {
  at_rest();
  strip.set_param(kLowPass, 880.0f);
  strip.set_param(kLowPeak, 1.0f);
  std::vector<float> in = sine(880.0f, 1.0f, kRate, 0.25f);
  in.resize(96000, 0.0f);
  const Stereo out = run(strip, in);
  const double note = tone_level(out.left, 880.0, kRate, 24000, 48000);
  EXPECT(db(tone_level(out.left, 2640.0, kRate, 24000, 48000) / note) < -60.0, "a loud note is held down and not bent");
  EXPECT(db(tone_level(out.left, 880.0, kRate, 53000, 57800)) > -20.0, "a tenth of a second after it the corner sings on");
}

// The power of a stretch of a sound, bin by bin, under a window that hides
// what is 80 dB down three bins from a tone.
std::vector<double> powers(const std::vector<float>& x, size_t from, size_t size) {
  std::vector<double> re(size), im(size, 0.0);
  for (size_t i = 0; i < size; ++i) {
    const double shape = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(size));
    re[i] = x[from + i] * shape * shape;
  }
  for (size_t i = 1, j = 0; i < size; ++i) {
    size_t bit = size >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(re[i], re[j]);
  }
  for (size_t span = 2; span <= size; span *= 2) {
    for (size_t k = 0; k < span / 2; ++k) {
      const double turn = -2.0 * kPi * static_cast<double>(k) / static_cast<double>(span), c = std::cos(turn), s = std::sin(turn);
      for (size_t a = k; a < size; a += span) {
        const size_t b = a + span / 2;
        const double r = re[b] * c - im[b] * s, i = re[b] * s + im[b] * c;
        re[b] = re[a] - r, im[b] = im[a] - i;
        re[a] += r, im[a] += i;
      }
    }
  }
  std::vector<double> out(size / 2);
  for (size_t k = 0; k < out.size(); ++k) out[k] = re[k] * re[k] + im[k] * im[k];
  return out;
}

// A chord as a mix has it, four notes with their partials: what comes out
// between them, more than 12 Hz from any, was not played. dB under the whole.
double dirt(std::initializer_list<Knob> knobs, float level_db, bool as_it_comes = false) {
  constexpr int kWindow = 32768;
  static std::vector<float> chord;
  static std::vector<bool> played(kWindow / 2, false);
  if (chord.empty()) {
    chord.assign(3 * kWindow, 0.0f);
    int note = 0;
    for (double hz : {98.0, 146.8, 233.1, 349.2}) {
      for (int n = 1; n <= 14; ++n) {
        const int bin = static_cast<int>(std::lround(hz * n * (1.0 + 0.0007 * note) * kWindow / kRate));
        for (int k = -8; k <= 8; ++k) played[static_cast<size_t>(bin + k)] = true;
        for (size_t i = 0; i < chord.size(); ++i) {
          const double round = std::fmod(static_cast<double>(bin) * static_cast<double>(i) / kWindow, 1.0);
          chord[i] += static_cast<float>(std::pow(n, -1.3) * std::sin(2.0 * kPi * round + bin * 2.399));
        }
      }
      ++note;
    }
    const float whole = static_cast<float>(rms(chord));
    for (float& value : chord) value /= whole;
  }
  std::vector<float> in = chord;
  for (float& value : in) value *= gain_of(level_db);
  if (as_it_comes) {
    strip.init(kRate);
  } else {
    at_rest();
  }
  for (const Knob& knob : knobs) strip.set_param(knob.id, knob.value);
  const std::vector<double> out = powers(run(strip, in).left, 2 * kWindow, kWindow);
  double all = 0.0, between = 0.0;
  for (size_t k = 14; k < out.size(); ++k) {
    all += out[k];
    if (!played[k]) between += out[k];
  }
  return 10.0 * std::log10(between / all + 1e-20);
}

void test_a_chord_stays_a_chord() {
  for (float ms : {0.1f, 2.0f, 6.0f, 20.0f}) {
    const double here = dirt({{kThreshold, -30.0f}, {kBehaviour, 0.5f}, {kAttack, ms}}, -18.0f);
    EXPECT(here < -44.0, "no attack makes the gain shake with the beating of a chord");
  }
  EXPECT(dirt({{kThreshold, -30.0f}, {kBehaviour, 0.5f}, {kAttack, 0.1f}, {kRelease, 40.0f}}, -18.0f) < -32.0, "nor does a short release, much");
  EXPECT(dirt({{kLowPass, 880.0f}, {kLowPeak, 0.7f}}, -18.0f) < -44.0, "a chord in a peak is not bent");
  EXPECT(dirt({{kLowPass, 880.0f}, {kLowPeak, 0.86f}}, -18.0f) < -29.0, "nor in one that is about to sing, much");
  EXPECT(dirt({}, -18.0f, true) < -46.0, "at the defaults the dirt of a chord is 46 dB down");
  EXPECT(dirt({}, -12.0f, true) < -38.0, "and of a loud one 38");
}

// At the defaults, by the peak at the input: the second, third, fifth and
// seventh harmonic lie far down and fall away in their order.
void test_smooth() {
  const float levels[3] = {-18.0f, -6.0f, 0.0f};
  const double most[3][4] = {{-46.0, -70.0, -95.0, -110.0}, {-38.0, -50.0, -72.0, -88.0}, {-32.0, -36.0, -55.0, -70.0}};
  for (float hz : {60.0f, 200.0f, 1000.0f}) {
    for (int i = 0; i < 3; ++i) {
      strip.init(kRate);
      const Stereo out = run(strip, sine(hz, 2.0f, kRate, gain_of(levels[i])));
      const double note = tone_level(out.left, hz, kRate, 48000);
      const float orders[4] = {2.0f, 3.0f, 5.0f, 7.0f};
      for (int n = 0; n < 4; ++n)
        EXPECT(db(tone_level(out.left, hz * orders[n], kRate, 48000) / note) < most[i][n], "the default bends smoothly");
    }
  }
  // Two high tones at full level make next to nothing between them or beside.
  std::vector<float> two = sine(5000.0f, 1.0f, kRate, 0.5f);
  const std::vector<float> other = sine(6000.0f, 1.0f, kRate, 0.5f);
  for (size_t i = 0; i < two.size(); ++i) two[i] += other[i];
  strip.init(kRate);
  const Stereo out = run(strip, two);
  const double tone = tone_level(out.left, 5000.0, kRate, 24000);
  EXPECT(db(tone_level(out.left, 1000.0, kRate, 24000) / tone) < -44.0, "two high tones leave no low one");
  EXPECT(db(tone_level(out.left, 4000.0, kRate, 24000) / tone) < -42.0, "nor one beside them");
  // It gives way before it bends: a loud note comes in high and settles down,
  // and what it loses so is more than the wave loses.
  const Stereo loud = through(sine(200.0f, 1.0f, kRate, 0.5f), {{kDrive, 0.6f}});
  const double front = tone_level(loud.left, 200.0, kRate, kLate, kLate + 240), held = tone_level(loud.left, 200.0, kRate, 24000);
  const double lost = db(0.5 / held) + bent(0.6f, 0.25f, -40.0f).level;
  EXPECT(lost > 2.0 && db(front / held) > 0.6 * lost, "driven hard, it sinks under a loud note more than it flattens it");
}
