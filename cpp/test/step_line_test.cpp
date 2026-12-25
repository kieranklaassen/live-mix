// Native harness for Step Line (cpp/devices/step-line). The conformance pass
// covers silence, a pile of keys, abuse of the controls and other rates. The
// rest measures what makes it a one-oscillator line machine: four sources of
// one phase, a snapping envelope, a filter that keeps its bass and whistles in
// tune, rows that rest and hold where they say, one clock for the row and the
// slow wave, tuning that is off by a new amount each time, joined keys that
// slide as a hand slides, and fingers.
//
// Nobody has listened to this instrument: every claim below is a number.

#include "step_line_measure.h"

using livemix::StepLine;
using RowStep = livemix::kit::RowStep;

// --- the sound's parts ---------------------------------------------------------

static void one_oscillator_four_ways() {
  const float f = key_hz(48);
  auto saw = heard({}, f, 1.0f);
  const size_t a = at(0.3), b = at(0.9);
  const double first = level_db(saw, f, a, b);
  EXPECT_NEAR(level_db(saw, 2 * f, a, b) - first, -6.0, 1.0, "saw: the second harmonic is a half");
  EXPECT_NEAR(level_db(saw, 5 * f, a, b) - first, -14.0, 1.5, "saw: the fifth is a fifth");
  auto square = heard({{p::kSaw, 0.0f}, {p::kPulse, 1.0f}}, f, 1.0f);
  EXPECT(level_db(square, 2 * f, a, b) < level_db(square, f, a, b) - 35.0, "an even pulse has no even harmonics");
  auto thin = heard({{p::kSaw, 0.0f}, {p::kPulse, 1.0f}, {p::kWidth, 1.0f}}, f, 1.0f);
  EXPECT_NEAR(level_db(thin, 2 * f, a, b), level_db(thin, f, a, b), 1.5, "a thin pulse has them all alike");
  // The sub's kinds, and that the sub is locked: over two far-apart stretches
  // the phase between it and the note's own second harmonic is one.
  const double under[3] = {0.5, 0.25, 0.25};
  for (int shape = 0; shape < 3; ++shape) {
    auto x = heard({{p::kSaw, 0.5f}, {p::kSub, 1.0f}, {p::kSubShape, static_cast<float>(shape)}}, f, 4.0f);
    const double low = f * under[shape];
    EXPECT(level_db(x, low, a, b) > level_db(x, f, a, b) - 6.0, "the sub stands an octave or two under");
    if (shape == 0) EXPECT(level_db(x, f * 0.25, a, b) < -80.0, "one octave down has nothing two down");
    if (shape == 1) EXPECT(level_db(x, f * 0.5, a, b) < level_db(x, low, a, b) - 30.0, "two down is a square");
    if (shape == 2) EXPECT(level_db(x, f * 0.5, a, b) > level_db(x, low, a, b) - 8.0, "the thin one is not");
    const size_t cycle = static_cast<size_t>(std::lround(kRate / low * 4.0));
    const size_t later = a + static_cast<size_t>(std::lround(std::floor(2.9 * low) * kRate / low));
    double apart = tone_phase(x, low, kRate, a, a + cycle) - tone_phase(x, low, kRate, later, later + cycle);
    double note = tone_phase(x, f, kRate, a, a + cycle) - tone_phase(x, f, kRate, later, later + cycle);
    double slip = apart - note * under[shape];
    const double turn = 2.0 * kPi * under[shape];
    slip -= turn * std::round(slip / turn);
    EXPECT(std::fabs(slip) < 0.02, "the sub never slips against the note");
  }
  auto hiss = heard({{p::kSaw, 0.0f}, {p::kNoise, 1.0f}}, f, 1.0f);
  EXPECT(energy_above(hiss, 4000.0, kRate, a, b) > 0.15 && rms(hiss, a, b) > 0.02, "noise is noise");
  // What folds back of a saw and a thin pulse on a high key, filter open.
  for (int source = 0; source < 2; ++source) {
    const float high = key_hz(84) * 1.0037f;
    auto x = heard({{p::kSaw, source ? 0.0f : 1.0f}, {p::kPulse, source ? 1.0f : 0.0f}, {p::kWidth, 0.8f}}, high, 0.7f);
    double worst = -200.0;
    for (int n = 20; n < 40; ++n) {
      const double folded = std::fabs(n * high - std::round(n * high / kRate) * kRate);
      const double beside = std::fabs(folded / high - std::round(folded / high));
      if (beside > 0.08 && folded > 100.0) worst = std::max(worst, level_db(x, folded, at(0.2), at(0.65)));
    }
    std::printf("  fold-back of %s at C6: %.0f dB under the note\n", source ? "a thin pulse" : "a saw",
                level_db(x, high, at(0.2), at(0.65)) - worst);
    EXPECT(worst < level_db(x, high, at(0.2), at(0.65)) - 60.0, "what folds back is 60 dB under the note");
  }
}

static void envelope_snaps() {
  // With the shortest attack the level is up within a few milliseconds, and
  // the envelope moves filter and level; with Hold up the filter alone.
  plain({{p::kAttack, 0.0015f}, {p::kSaw, 0.0f}, {p::kPulse, 1.0f}});
  device.note_on(1, key_hz(72), 1.0f);
  auto x = play(0.3f);
  const double full = peak(x, at(0.05), at(0.1));
  size_t up = 0;
  while (up < x.size() && std::fabs(x[up]) < 0.8 * full) ++up;
  std::printf("  the shortest attack is up after %.1f ms\n", 1000.0 * static_cast<double>(up) / kRate);
  EXPECT(up < at(0.004), "a note is up within 4 ms, the converter's delay included");
  double falls[2];
  for (int hold = 0; hold < 2; ++hold) {
    auto y = heard({{p::kCutoff, 300.0f}, {p::kEnvAmount, 0.6f}, {p::kDecay, 0.4f}, {p::kSustain, 0.0f},
           {p::kHold, static_cast<float>(hold)}}, key_hz(48), 0.6f);
    falls[hold] = db(rms(y, at(0.02), at(0.06))) - db(rms(y, at(0.3), at(0.34)));
    const double high = 12.0 * key_hz(48);
    EXPECT(level_db(y, high, at(0.01), at(0.06)) > level_db(y, high, at(0.3), at(0.4)) + 25.0,
           "the envelope opens the filter and lets it close");
  }
  std::printf("  a pluck falls %.0f dB in 0.3 s, held %.0f dB\n", falls[0], falls[1]);
  EXPECT(falls[0] > 30.0 && falls[1] < 12.0, "Hold keeps the level up while the filter closes");
}

static void filter_squelches_and_keeps_its_bass() {
  const float f = key_hz(36);
  double bass[2], slope[2];
  for (int r = 0; r < 2; ++r) {
    auto x = heard({{p::kCutoff, 500.0f}, {p::kResonance, r ? 1.0f : 0.0f}}, f, 1.2f);
    bass[r] = level_db(x, f, at(0.4), at(1.1));
    if (r == 0) {
      slope[0] = level_db(x, 31 * f, at(0.4), at(1.1)) + db(31.0);
      slope[1] = level_db(x, 62 * f, at(0.4), at(1.1)) + db(62.0);
    }
  }
  std::printf("  bass at full resonance %.1f dB, slope %.1f dB an octave\n", bass[1] - bass[0], slope[1] - slope[0]);
  EXPECT(std::fabs(bass[1] - bass[0]) < 3.5, "the bass stays under full resonance");
  EXPECT_NEAR(slope[1] - slope[0], -24.0, 3.0, "24 dB an octave");
  // With nothing but the filter singing, the keys play it.
  for (int note : {48, 60, 72}) {
    auto x = heard({{p::kSaw, 0.0f}, {p::kCutoff, key_hz(48)}, {p::kResonance, 1.0f}, {p::kKeyFollow, 1.0f}}, key_hz(note), 3.0f);
    const double f0 = pitch(x, key_hz(note), at(2.0), at(0.9));
    EXPECT(db(rms(x, at(2.0), at(2.9))) > -45.0, "the filter whistles by itself");
    EXPECT_NEAR(cents(f0, key_hz(note)), 0.0, 8.0, "the whistle is in tune with the keys");
  }
}

// --- rows ------------------------------------------------------------------------

// Follows a row over two rounds and holds each step to what the row says:
// something sounds in a step that strikes or holds, nothing in one that rests,
// a strike brings the envelope up from the ground and a hold does not.
static void rows_rest_and_hold_as_written() {
  const float bpm = 90.0f;
  const double length = 60.0 / bpm / 4.0;
  for (int r = 0; r < rows::kNumRows; ++r) {
    const rows::Row& row = rows::kRows[r];
    plain({{p::kPlay, 1.0f}, {p::kRow, static_cast<float>(r)}, {p::kRate, bpm}, {p::kGate, 0.5f},
           {p::kSaw, 0.0f}, {p::kPulse, 1.0f}, {p::kHold, 0.0f}, {p::kSustain, 0.55f}, {p::kDecay, 0.08f},
           {p::kRelease, 0.02f}, {p::kAttack, 0.0015f}});
    device.note_on(1, key_hz(60), 0.7f);
    const int steps = row.count * 2;
    auto x = play(static_cast<float>(steps * length + 0.05));
    bool sounding = false;
    int wrong = 0;
    for (int s = 0; s < steps; ++s) {
      const RowStep& step = row.steps[s % row.count];
      const RowStep& next = row.steps[(s + 1) % row.count];
      const double late = (s & 1) ? row.swing / 3.0 : 0.0;
      const double begin = (s + late) * length + 31.0 / kRate, end = (s + 1 + ((s & 1) ? 0.0 : row.swing / 3.0)) * length;
      const double level = rms(x, at(begin + 0.3 * (end - begin)), at(begin + 0.45 * (end - begin)));
      const double start = peak(x, at(begin), at(begin + 0.012));
      const double before = peak(x, at(begin - 0.004), at(begin - 0.0005));
      const bool drawn = step.chance < 1.0f;
      if (drawn) sounding = level > 0.02;
      if (step.kind == RowStep::kRest) sounding = false;
      if (step.kind == RowStep::kPlay && !drawn) sounding = true;
      if (step.kind == RowStep::kSlide && !sounding) sounding = true;
      if (sounding != (level > 0.02)) ++wrong;
      if (step.kind == RowStep::kHold && sounding && start > 1.15 * before) ++wrong;
      // The gate: silent in the last part of a step that nothing takes on.
      const bool carried = next.kind == RowStep::kHold || next.kind == RowStep::kSlide;
      const double tail = rms(x, at(end - 0.12 * length), at(end - 0.02 * length));
      if (carried ? sounding && tail < 0.02 : tail > 0.004) ++wrong;
      if (!carried) sounding = false;
    }
    char label[80];
    std::snprintf(label, sizeof label, "row %d rests, holds and strikes as written (%d wrong)", r, wrong);
    EXPECT(wrong == 0, label);
  }
}

static void rows_play_the_keys_that_are_down() {
  // Three keys, the row that walks: root, third, fifth and on into the octave.
  const float chord[3] = {48, 51, 55};
  plain({{p::kPlay, 1.0f}, {p::kRow, 5.0f}, {p::kRate, 120.0f}});
  for (int i = 0; i < 3; ++i) device.note_on(i, key_hz(chord[2 - i]), 0.7f);
  follows(play(2.1f), {48, 51, 55, 60, 63, 60, 55, 51}, 0.25, 0.05, 0.15, "the walking row goes through the chord and back");
  // The ways of going through three keys.
  const std::vector<float> ways[3] = {{48, 51, 55, 48, 51, 55}, {55, 51, 48, 55, 51, 48}, {48, 51, 55, 60, 63, 67}};
  for (int way = 0; way < 3; ++way) {
    plain({{p::kPlay, 2.0f + static_cast<float>(way)}, {p::kRate, 75.0f}, {p::kGate, 0.9f}});
    for (int i = 0; i < 3; ++i) device.note_on(i, key_hz(chord[i]), 0.7f);
    follows(play(1.3f), ways[way], 0.2, 0.03, 0.13, "up, down, and up over two octaves");
  }
}

static void a_slide_in_a_row_has_no_new_attack() {
  // The long held row moves at its seventh step. Everything stands but the
  // pitch, so nothing in the level may show where.
  auto x = heard({{p::kPlay, 1.0f}, {p::kRow, 11.0f}, {p::kRate, 150.0f}, {p::kGlide, 0.2f}, {p::kSaw, 0.0f},
         {p::kSub, 1.0f}, {p::kSustain, 0.5f}, {p::kHold, 0.0f}, {p::kDecay, 0.1f}}, key_hz(60), 1.2f);
  const double before = db(rms(x, at(0.45), at(0.59)));
  double most = -200.0, least = 200.0;
  for (double t = 0.6; t < 0.8; t += 0.02) {
    const double level = db(rms(x, at(t), at(t + 0.04)));
    most = std::max(most, level), least = std::min(least, level);
  }
  std::printf("  over a slid step the level stays within %+.1f and %+.1f dB\n", least - before, most - before);
  EXPECT(most - before < 1.0 && least - before > -2.5, "a slid step joins with no new attack");
  const double f = pitch(x, key_hz(72), at(0.95), at(0.2));
  EXPECT_NEAR(cents(f, key_hz(72)), 0.0, 4.0, "and arrives at its own note");
}

static void one_clock_for_the_row_and_the_slow_wave() {
  // One held step of the row, the slow wave on the filter: the level of a high
  // partial goes round once a step, at the same place of each, for a hundred.
  const float bpm = 143.0f;
  const double length = 60.0 / bpm / 4.0;
  plain({{p::kPlay, 1.0f}, {p::kRow, 11.0f}, {p::kRate, bpm}, {p::kWobble, 0.6f}, {p::kCutoff, 500.0f}});
  device.note_on(1, key_hz(48), 0.7f);
  render(device, 96.0f * static_cast<float>(length), kRate);
  auto x = play(static_cast<float>(5.0 * length));
  double open = 0.0, shut = 0.0;
  const double start = 96.0 * length - static_cast<double>(at(96.0 * length)) / kRate + 31.0 / kRate;
  for (int s = 1; s < 5; ++s) {
    const double t = start + s * length;
    open += rms(x, at(t + 0.18 * length), at(t + 0.36 * length));
    shut += rms(x, at(t + 0.70 * length), at(t + 0.88 * length));
  }
  std::printf("  the slow wave opens the filter by %.1f dB, at one place of the step after 96 steps\n",
              db(open / shut));
  EXPECT(db(open / shut) > 3.0, "the slow wave stands still against the row");
  EXPECT(device.meter(StepLine::kMeterStep) >= 1.0f && device.meter(StepLine::kMeterStep) <= 16.0f,
         "the step meter reads a step");
  // By hand it turns at the rate of the steps.
  auto y = heard({{p::kRate, 60.0f}, {p::kWobble, 1.0f}, {p::kCutoff, 400.0f}}, key_hz(48), 3.0f);
  std::vector<float> level;
  for (size_t i = 0; i + 240 < y.size(); i += 240) level.push_back(static_cast<float>(rms(y, i, i + 240)));
  const double turns = dominant_frequency(level, kRate / 240.0, 1.5, 12.0, 20, level.size());
  EXPECT_NEAR(turns, 4.0, 0.15, "by hand the slow wave turns four times a beat");
}

static void a_row_is_a_part_of_the_hand() {
  // Rows begin with the first key after silence and stop with the last; the
  // same keys give the same notes; switching the way of playing under a held
  // key goes on and leaves nothing behind.
  plain({{p::kPlay, 2.0f}, {p::kRow, 9.0f}});
  device.note_on(1, key_hz(50), 0.7f);
  play(1.234f);
  let_go(1, 1.0f);
  EXPECT(peak(play(0.5f)) == 0.0, "a row ends with its last key");
  device.note_on(2, key_hz(50), 0.7f);
  auto x = play(0.1f);
  EXPECT(rms(x, at(0.01), at(0.05)) > 0.02, "the first key after silence is answered at once");
  device.set_param(p::kPlay, 0.0f);
  auto y = play(0.6f);
  EXPECT(rms(y, at(0.4), at(0.6)) > 0.05, "from a row to the hand the key plays on");
  device.set_param(p::kPlay, 1.0f);
  play(0.7f);
  let_go(2, 0.6f);
  EXPECT(peak(play(0.3f)) == 0.0, "and nothing is left once it is let go");
}

// --- pitch -----------------------------------------------------------------------

static void off_tune_is_new_each_time_and_centred() {
  double sum = 0.0, square = 0.0, far = 0.0, moved = 0.0;
  const int count = 80;
  setup({{p::kOffTune, 1.0f}, {p::kWobble, 0.0f}, {p::kSaw, 1.0f}, {p::kPulse, 0.0f}, {p::kSub, 0.0f},
         {p::kHold, 1.0f}, {p::kRelease, 0.02f}});
  for (int i = 0; i < count; ++i) {
    auto x = struck(key_hz(60), 0.25f);
    const double off = off_by(x, key_hz(60), 0.02, 0.12);
    const double later = off_by(x, key_hz(60), 0.13, 0.12);
    sum += off, square += off * off, far = std::max(far, std::fabs(off));
    moved += std::fabs(later - off);
    let_go(1, 0.05f);
  }
  const double mean = sum / count, spread = std::sqrt(square / count);
  std::printf("  off tune at the top: mean %+.1f, spread %.1f, farthest %.0f cents\n", mean, spread, far);
  EXPECT(std::fabs(mean) < 5.0, "the mean of the off notes is the pitch");
  EXPECT(spread > 10.0 && far < 60.0, "each starts beside it, and none is another note");
  EXPECT(moved / count > 0.15, "and it wanders after");
  plain();
  for (int note = 36; note <= 84; note += 12) {
    auto x = struck(key_hz(note), 0.7f);
    const double f = pitch(x, key_hz(note), at(0.1), at(0.5));
    EXPECT_NEAR(cents(f, key_hz(note)), 0.0, 0.5, "with none of it every note is in tune");
    let_go(1, 0.1f);
  }
}

// How long after a joined key the pitch is within `near` cents of it for good.
static double arrives(float from, float to, float glide) {
  plain({{p::kGlide, glide}, {p::kSaw, 0.0f}, {p::kSub, 1.0f}, {p::kSubShape, 0.0f}, {p::kCutoff, 1500.0f}});
  device.note_on(1, key_hz(from), 0.7f);
  play(0.3f);
  device.note_on(2, key_hz(to), 0.7f);
  auto x = play(1.2f);
  double last = 0.0;
  for (double t = 0.0; t < 1.0; t += 0.01) {
    const double f = pitch(x, 0.5 * key_hz(to), at(t), at(0.06), 1300.0);
    if (std::fabs(cents(f, 0.5 * key_hz(to))) > 25.0) last = t + 0.03;
  }
  return last;
}

static void joined_keys_slide_as_a_hand_does() {
  const double near = arrives(60, 62, 0.4f), far = arrives(60, 72, 0.4f), down = arrives(72, 60, 0.4f);
  std::printf("  a tone up arrives after %.0f ms, an octave up %.0f, an octave down %.0f\n", 1000 * near, 1000 * far,
              1000 * down);
  EXPECT(near > 0.05 && far > near * 1.3, "far keys take longer than near ones");
  EXPECT(down > far * 1.08, "down is slower than up");
  // Keys played apart do not slide, nor do the keys of a chord.
  plain({{p::kGlide, 0.5f}});
  device.note_on(1, key_hz(60), 0.7f);
  device.note_on(2, key_hz(67), 0.7f);
  auto x = play(0.3f);
  EXPECT_NEAR(off_by(x, key_hz(67), 0.01, 0.1), 0.0, 3.0, "a chord starts on its newest key");
  device.note_off(2);
  auto back = play(1.2f);
  EXPECT_NEAR(off_by(back, key_hz(60), 1.0, 0.15), 0.0, 3.0,
              "the key under it comes back when it is let go");
  let_go(1, 0.005f);
  device.note_on(3, key_hz(72), 0.7f);
  auto y = play(0.3f);
  EXPECT_NEAR(off_by(y, key_hz(72), 0.01, 0.1), 0.0, 3.0, "keys apart start on pitch");
}

static void vibrato_comes_late_and_lies_round_the_note() {
  auto x = heard({{p::kWobble, -0.35f}, {p::kRate, 84.0f}}, key_hz(69), 3.0f);
  double early = 0.0, low = 1e9, high = -1e9, sum = 0.0;
  int n = 0;
  for (double t = 0.02; t < 2.9; t += 0.0119) {
    const double c = off_by(x, key_hz(69), t, 0.03, 90.0);
    if (t < 0.3) early = std::max(early, std::fabs(c));
    if (t < 1.2 || t > 2.8) continue;
    low = std::min(low, c), high = std::max(high, c), sum += c, ++n;
  }
  std::printf("  vibrato from %+.0f to %+.0f cents round %+.1f, under %.1f in the first 0.3 s\n", low, high, sum / n,
              early);
  EXPECT(early < 3.0, "it leaves the start alone");
  EXPECT(high - low > 25.0 && high - low < 160.0, "it is a vibrato");
  EXPECT(std::fabs(sum / n) < 4.0, "its middle is the note");
}

// --- touch, level, fingers ---------------------------------------------------------

static void touch_and_level() {
  double last_level = -200.0, last_high = 0.0;
  for (float gain : {0.05f, 0.3f, 0.55f, 0.8f, 1.0f}) {
    setup({{p::kOffTune, 0.0f}});
    device.note_on(1, key_hz(45), gain);
    auto x = play(0.6f);
    const double level = db(rms(x, at(0.05), at(0.5)));
    const double high = tone_level(x, 14 * key_hz(45), kRate, at(0.05), at(0.5)) / rms(x, at(0.05), at(0.5));
    EXPECT(level > last_level + 1.0 && high > last_high * 1.1, "a harder key is louder and brighter");
    last_level = level, last_high = high;
  }
  for (int note = 36; note <= 84; note += 6) {
    setup({});
    device.note_on(1, key_hz(note), 0.7f);
    const double most = db(peak(play(1.5f)));
    EXPECT(most > -24.0 && most < -10.0, "one note peaks between -24 and -10 dBFS");
  }
  setup({});
  for (int i = 0; i < 10; ++i) device.note_on(i, key_hz(40.0f + 3 * i), 1.0f);
  EXPECT(peak(play(1.0f)) < 0.5, "ten keys struck hard stay under the clip");
}

static void fingers_move_the_note_they_are_on() {
  const Set still = {{p::kOffTune, 0.0f}, {p::kWobble, 0.0f}, {p::kHold, 1.0f}, {p::kSustain, 0.6f}, {p::kRelease, 1.5f},
                     {p::kWidthBy, 0.0f}};
  const float f = key_hz(57);
  setup(still);
  device.note_on(7, f, 0.7f);
  auto alone = play(1.0f);
  setup(still);
  device.note_finger(7, 0, 3.0f);  // asleep
  device.note_on(7, f, 0.7f);
  device.note_finger(8, 0, 5.0f);
  device.note_finger(7, 0, std::nanf(""));
  device.note_finger(7, 3, 1.0f);
  EXPECT(play(1.0f) == alone, "no finger, an unknown one or none at all change not one sample");
  // Bend: an octave down and back, a fifth up, and to the ends of the range.
  setup(still);
  device.note_on(7, f, 0.7f);
  play(0.3f);
  for (float bend : {-12.0f, 0.0f, 7.0f, -24.0f, 24.0f}) {
    for (int i = 1; i <= 20; ++i) {  // two hundred steps a second
      device.note_finger(7, 0, bend * static_cast<float>(i) / 20.0f);
      play(0.005f);
    }
    play(0.1f);
    auto x = play(0.4f);
    const double to = f * std::exp2(bend / 12.0);
    EXPECT_NEAR(cents(pitch(x, to, 0, at(0.4), 60.0), to), 0.0, 1.0, "a bend stops in tune");
  }
  for (float bend : {-48.0f, 48.0f, 99.0f}) {
    device.note_finger(7, 0, bend);
    auto x = play(0.4f);
    EXPECT(finite(x) && rms(x, at(0.2)) > 0.003, "the ends of the bend still sound");
  }
  // Press takes over without a jump and then moves level and tone.
  setup(still);
  device.note_on(7, f, 0.7f);
  auto before = play(0.6f);
  device.note_finger(7, 1, 0.1f);
  auto after = play(0.02f);
  EXPECT_NEAR(db(rms(after)) - db(rms(before, before.size() - at(0.02))), 0.0, 1.6, "the first press is no jump");
  double levels[3], highs[3];
  for (int i = 0; i < 3; ++i) {
    device.note_finger(7, 1, 0.1f + 0.45f * static_cast<float>(i));
    play(0.6f);
    auto x = play(0.4f);
    levels[i] = db(rms(x));
    highs[i] = tone_level(x, 9 * f, kRate) / rms(x);
  }
  std::printf("  press 0.1, 0.55, 1: %.1f %.1f %.1f dB\n", levels[0], levels[1], levels[2]);
  EXPECT(levels[1] > levels[0] + 3.0 && levels[2] > levels[1] + 1.5, "pressing on is louder");
  EXPECT(highs[1] > highs[0] * 1.5 && highs[2] > highs[1] * 1.3, "and brighter");
  // Slide opens the filter from front to back; the middle is as it was.
  double open[3];
  for (int i = 0; i < 3; ++i) {
    setup(still);
    device.note_on(7, f, 0.7f);
    device.note_finger(7, 2, 0.5f * static_cast<float>(i));
    auto x = play(0.6f);
    open[i] = db(tone_level(x, 22 * f, kRate, at(0.2)) / tone_level(x, f, kRate, at(0.2)));
    if (i == 1) EXPECT(std::equal(x.begin(), x.end(), alone.begin()), "the middle of the key is the knob's own place");
  }
  std::printf("  slide front, middle, back: partial 22 at %.0f %.0f %.0f dB\n", open[0], open[1], open[2]);
  EXPECT(open[1] > open[0] + 12.0 && open[2] > open[1] + 6.0, "from front to back the filter opens");
  // A note that rings on after its key still bends.
  let_go(7, 0.03f);
  device.note_finger(7, 0, -5.0f);
  play(0.04f);
  auto ringing = play(0.25f);
  EXPECT_NEAR(cents(pitch(ringing, f * std::exp2(-5 / 12.0), 0, at(0.2)), f * std::exp2(-5 / 12.0)), 0.0, 3.0,
              "a bend on a ringing note is heard");
  // And a new stroke of the same key starts at rest.
  device.note_on(7, f, 0.7f);
  auto anew = play(0.3f);
  EXPECT_NEAR(cents(pitch(anew, f, at(0.05), at(0.2)), f), 0.0, 1.0, "a new stroke starts unbent");
}

static void one_finger_of_a_chord_moves_its_own_steps() {
  plain({{p::kPlay, 2.0f}, {p::kRate, 75.0f}, {p::kGate, 0.9f}});
  for (int i = 0; i < 3; ++i) device.note_on(i, key_hz(50.0f + 5 * i), 0.7f);
  device.note_finger(1, 0, 1.5f);
  follows(play(1.3f), {50, 56.5f, 60, 50, 56.5f, 60}, 0.2, 0.03, 0.13, "one bent key of three bends its own steps alone");
}

// --- faults -----------------------------------------------------------------------

// What bends, by itself: a sine through one of the two soft amplifiers.
static void it_gives_way_before_it_bends() {
  using livemix::step_line_parts::GentleStage;
  static GentleStage stage;
  double third[5], fifth = 0.0, seventh = 0.0, held = 0.0, high_third = 0.0, last_slope = 0.0;
  const float rate = 96000.0f;
  for (int high = 0; high < 2; ++high) {
    const double f = high ? 1500.0 : 90.0;
    for (int i = 0; i < 5; ++i) {
      const float level = livemix::kit::db_to_gain(-18.0f + 6.0f * static_cast<float>(i));
      stage.init(rate, 260.0f, 1.3f, 0.55f);
      auto x = sine(static_cast<float>(f), 1.2f, rate, level);
      for (float& v : x) v = stage.process(v);
      const size_t a = at(0.6, rate);
      const double first = tone_level(x, f, rate, a);
      const double h3 = db(tone_level(x, 3 * f, rate, a) / first);
      if (high) high_third = h3;
      if (high) continue;
      third[i] = h3;
      if (i > 0) last_slope = std::max(last_slope, third[i] - third[i - 1]);
      fifth = db(tone_level(x, 5 * f, rate, a) / first);
      seventh = db(tone_level(x, 7 * f, rate, a) / first);
      held = db(first / level);
    }
  }
  std::printf("  a sine of 90 Hz from -18 to +6: third %.0f %.0f %.0f %.0f %.0f dB; at +6 fifth %.0f, seventh %.0f, "
              "%.1f dB held; the third of 1.5 kHz %.0f\n",
              third[0], third[1], third[2], third[3], third[4], fifth, seventh, held, high_third);
  EXPECT(last_slope < 13.0, "the third harmonic climbs two for one at the most, with no stair");
  EXPECT(fifth < third[4] - 9.0 && seventh < fifth - 8.0, "the orders fall away");
  EXPECT(high_third < third[4] - 25.0, "low notes bend, high ones pass");
}

static void nothing_clicks() {
  // Each control is thrown from one end to the other under a held note, and
  // the sharpest corner is held to the sharpest that either end has by itself.
  for (int id = 0; id < p::kNumParams; ++id) {
    if (id == p::kPlay || id == p::kRow || id == p::kRate || id == p::kGate || id == p::kVolume) continue;
    const float lo = p::kParamMin[id], hi = p::kParamMax[id];
    double usual = 0.0;
    const Set dark = {{p::kSaw, 0.4f}, {p::kPulse, 0.5f}, {p::kCutoff, 300.0f}, {p::kOffTune, 0.0f}};
    for (float end : {lo, hi}) {
      setup(dark);
      device.set_param(id, end);
      device.note_on(1, key_hz(45), 0.8f);
      play(0.15f);
      usual = std::max(usual, corner(play(1.0f), 3, SIZE_MAX));
    }
    setup(dark);
    device.set_param(id, lo);
    device.note_on(1, key_hz(45), 0.8f);
    play(0.15f);
    std::vector<float> x;
    for (int i = 0; i < 12; ++i) {
      device.set_param(id, (i & 1) ? lo : hi);
      add(x, play(0.0831f));
    }
    const double worst = corner(x, 3, SIZE_MAX);
    char label[96];
    std::snprintf(label, sizeof label, "control %d thrown about makes no click (%.2g against %.2g)", id, worst, usual);
    EXPECT(worst < 1.6 * usual + 2e-4, label);
  }
  // A thousand values of a wild hand, and joined keys: no corner that a bright
  // still note does not have.
  setup({{p::kOffTune, 0.0f}});
  device.note_on(1, key_hz(57), 0.8f);
  device.note_finger(1, 1, 1.0f);
  device.note_finger(1, 2, 1.0f);
  play(0.3f);
  const double bright = corner(play(0.7f), 3, SIZE_MAX);
  rng_state() = 0x77777u;
  std::vector<float> wild;
  for (int i = 0; i < 1000; ++i) {
    const int axis = i % 3;
    const float value = axis == 0 ? 4.0f * white() : 0.5f + 0.5f * white();
    device.note_finger(1, axis, value);
    add(wild, play(0.005f, kRate, 64));
  }
  std::printf("  a wild hand's sharpest corner %.3g, a bright still note's %.3g\n", corner(wild, 3, SIZE_MAX), bright);
  EXPECT(finite(wild) && peak(wild) < 0.5 && corner(wild, 3, SIZE_MAX) < 1.7 * bright, "a wild hand does not click");
}

static void keys_and_blocks() {
  // One id at one pitch, at another and at the first again: one note off ends it.
  setup({});
  for (float note : {50.0f, 57.0f, 50.0f}) {
    device.note_on(4, key_hz(note), 0.7f);
    play(0.05f);
  }
  let_go(4, 2.0f);
  EXPECT(peak(play(0.2f)) == 0.0, "keys A, B, A under one id end with one note off");
  // The same whatever the block, across a silence in which it falls asleep,
  // by hand and in a row that rests.
  for (int way = 0; way < 2; ++way) {
    std::vector<float> first;
    for (int block : {128, 1, 2048}) {
      setup({{p::kPlay, way ? 5.0f : 0.0f}, {p::kRow, 9.0f}, {p::kOffTune, 0.7f}, {p::kRelease, 0.1f}});
      std::vector<float> x;
      device.note_on(1, key_hz(45), 0.7f);
      device.note_on(2, key_hz(52), 0.7f);
      add(x, play(0.6f, kRate, block));
      device.note_off(1);
      add(x, play(0.3f, kRate, block));
      device.note_off(2);
      add(x, play(1.3f, kRate, block));
      device.set_param(p::kCutoff, 1500.0f);
      device.note_on(3, key_hz(48), 0.9f);
      add(x, play(0.5f, kRate, block));
      if (first.empty()) first = x;
      EXPECT(x == first, "the same sound at any block size, across a silence");
    }
  }
  // The other rates sound alike.
  double level[3], high[3];
  const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
  for (int r = 0; r < 3; ++r) {
    setup({{p::kNoise, 0.3f}, {p::kOffTune, 0.0f}}, rates[r]);
    device.note_on(1, key_hz(45), 0.7f);
    auto x = render(device, 1.0f, rates[r]).left;
    level[r] = db(rms(x, at(0.1, rates[r]), at(0.9, rates[r])));
    high[r] = db(tone_level(x, 6 * key_hz(45), rates[r], at(0.1, rates[r]), at(0.9, rates[r])));
    EXPECT_NEAR(level[r], level[0], 0.6, "as loud at 44.1, 48 and 96 kHz");
    EXPECT_NEAR(high[r], high[0], 1.5, "and as bright");
  }
}

int main() {
  Conformance spec;
  spec.name = "step-line";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin;
  spec.maxs = p::kParamMax;
  spec.defaults = p::kParamDefault;
  spec.tail_seconds = 2.0f;
  spec.max_peak = 1.01f;
  check_instrument(device, spec, kRate);
  one_oscillator_four_ways();
  envelope_snaps();
  filter_squelches_and_keeps_its_bass();
  rows_rest_and_hold_as_written();
  rows_play_the_keys_that_are_down();
  a_slide_in_a_row_has_no_new_attack();
  one_clock_for_the_row_and_the_slow_wave();
  a_row_is_a_part_of_the_hand();
  off_tune_is_new_each_time_and_centred();
  joined_keys_slide_as_a_hand_does();
  vibrato_comes_late_and_lies_round_the_note();
  touch_and_level();
  fingers_move_the_note_they_are_on();
  one_finger_of_a_chord_moves_its_own_steps();
  it_gives_way_before_it_bends();
  nothing_clicks();
  keys_and_blocks();
  setup({{p::kPlay, 2.0f}, {p::kRow, 9.0f}, {p::kResonance, 0.9f}});
  for (int i = 0; i < 8; ++i) device.note_on(i, key_hz(40.0f + 3 * i), 0.7f);
  report_cost("step-line (a row over 8 held keys)", 10.0f, kRate, [] { render(device, 10.0f, kRate); });
  return finish("step-line");
}
