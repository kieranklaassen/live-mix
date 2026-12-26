// Native harness for Two Echoes (cpp/devices/two-echoes): the conformance pass,
// then every promise of the device as a measurement.

#include "two_echoes_test_parts.h"

static void times_and_places() {
  // Both hear the same knock, and each answers at its own time and place.
  still(kOld, 480.0f);
  device.set_param(p::kBalance, 0.5f);
  device.set_param(p::kNewTime, 360.0f);
  device.set_param(p::kSides, 0.0f);
  device.set_param(p::kOldRepeats, 0.6f);
  device.set_param(p::kNewRepeats, 0.6f);
  device.set_param(p::kNewThrow, 1.0f);
  Stereo out = run(device, knock(1.6f));
  const size_t centre = at_ms(1.0);
  const size_t old_at = peak_index(out.left, at_ms(420), at_ms(540));
  const size_t new_at = peak_index(out.right, at_ms(300), at_ms(420));
  EXPECT_NEAR(old_at / 48.0, 480.0 + centre / 48.0, 0.4, "the old one answers at Old Time");
  EXPECT_NEAR(new_at / 48.0, 360.0 + centre / 48.0, 0.4, "the new one answers at New Time");
  EXPECT(peak(out.left, at_ms(470), at_ms(490)) > 2.5 * peak(out.right, at_ms(470), at_ms(490)),
         "Old left: the old one stands on the left");
  EXPECT(peak(out.left, at_ms(955), at_ms(970)) > 0.02, "the old one's second repeat comes at twice its time");
  device.set_param(p::kSides, 1.0f);
  render(device, 12.0f, kRate);
  out = run(device, knock(0.6f));
  EXPECT(peak(out.right, at_ms(470), at_ms(490)) > 2.5 * peak(out.left, at_ms(470), at_ms(490)),
         "Old right: the old one stands on the right");

  // The heads: uneven on the old one, even on the new one, thrown in turn.
  still(kOld, 680.0f);
  device.set_param(p::kOldHeads, 5.0f);
  out = run(device, knock(0.8f));
  for (double ms : {200.0, 420.0, 680.0}) {
    const size_t found = peak_index(out.left, at_ms(ms - 40), at_ms(ms + 40));
    EXPECT_NEAR(found / 48.0, ms + 1.0, 0.5, "old heads stand 1 to 2.1 to 3.4");
  }
  EXPECT(peak(out.left, at_ms(230), at_ms(400)) < 1e-3, "and nothing sounds between them");
  // A dark tone holds a sound back; the machine makes up for it and stays on time.
  still(kOld, 480.0f);
  device.set_param(p::kOldTone, 0.0f);
  std::vector<float> hum = silence(0.6f, kRate);
  for (size_t i = 0; i < 1920; ++i) hum[i] = 0.2f * static_cast<float>(std::sin(kPi * i / 60.0) * std::pow(std::sin(kPi * i / 1920.0), 2.0));
  out = run(device, hum);
  double best = 0.0;
  size_t late = 0;
  for (size_t shift = at_ms(479); shift < at_ms(481); ++shift) {
    double alike = 0.0;
    for (size_t i = 0; i < 1920; ++i) alike += static_cast<double>(hum[i]) * out.left[i + shift];
    if (alike > best) best = alike, late = shift;
  }
  EXPECT_NEAR(late / 48.0, 480.0, 0.25, "a dark repeat is on time");
  for (int set : {0, 1, 3}) {
    still(kNew, 800.0f);
    device.set_param(p::kSides, 3.0f);
    device.set_param(p::kNewThrow, 1.0f);
    device.set_param(p::kNewRepeats, 0.8f);
    device.set_param(p::kNewHeads, static_cast<float>(set));
    out = run(device, knock(3.4f));
    const double step = set == 0 ? 800.0 : (set == 1 ? 400.0 : 200.0);
    bool turns = true;
    for (int k = 1; k <= 4; ++k) {
      const double l = peak(out.left, at_ms(k * step - 5), at_ms(k * step + 15));
      const double r = peak(out.right, at_ms(k * step - 5), at_ms(k * step + 15));
      turns = turns && std::max(l, r) > 0.03 && (k % 2 == 1 ? l > 20.0 * r : r > 20.0 * l);
    }
    EXPECT(turns, "the new one's heads and repeats take turns left and right");
  }
  still(kNew, 800.0f);
  device.set_param(p::kNewHeads, 3.0f);
  out = run(device, knock(1.0f));
  EXPECT(correlation(out.left, out.right) > 0.999, "Throw at none leaves them in the middle");

  // Tie takes the new one's time from the old one's.
  const float shares[] = {0.0f, 1.0f, 2.0f / 3.0f, 0.75f, 0.5f, 1.5f};
  for (int tie = 1; tie < 6; ++tie) {
    still(kNew, 400.0f);
    device.set_param(p::kNewTime, 1000.0f);
    device.set_param(p::kTie, static_cast<float>(tie));
    out = run(device, knock(0.7f));
    EXPECT_NEAR(peak_index(out.left, 2000, out.left.size()) / 48.0, 400.0 * shares[tie] + 1.0, 0.5,
                "Tie sets the share of the old one's time");
  }

  // Cross: a knock that only the new one's tape gives the old one.
  still(kOld, 500.0f);
  device.set_param(p::kNewTime, 300.0f);
  out = run(device, knock(1.0f));
  EXPECT(peak(out.left, at_ms(795), at_ms(805)) < 1e-4, "without Cross the two tapes are apart");
  still(kOld, 500.0f);
  device.set_param(p::kNewTime, 300.0f);
  device.set_param(p::kCross, 0.6f);
  out = run(device, knock(1.0f));
  EXPECT(peak(out.left, at_ms(795), at_ms(805)) > 0.03, "Cross lays the new one's repeat on the old tape");
}

// As it is when it is first heard: both at once, one on each side, as loud.
static void at_the_defaults() {
  device.init(kRate);
  device.set_param(p::kMix, 1.0f);
  Stereo out = run(device, knock(0.6f));
  const auto level = [&](const std::vector<float>& x, double ms) { return db(rms(x, at_ms(ms - 2), at_ms(ms + 8))); };
  EXPECT(level(out.left, 480) > level(out.right, 480) + 10.0, "at rest the old one answers on the left");
  EXPECT(level(out.right, 360) > level(out.left, 360) + 10.0, "and the new one throws its last head right");
  EXPECT_NEAR(level(out.left, 480), level(out.right, 360), 4.0, "the two are as loud as each other");
  // The throw moves the new one and does not turn it down.
  for (int sides = 0; sides < 4; ++sides) {
    double least = 1e9, most = -1e9;
    for (float thrown : {0.0f, 0.5f, 1.0f}) {
      device.init(kRate);
      device.set_param(p::kMix, 1.0f);
      device.set_param(p::kBalance, 1.0f);
      device.set_param(p::kSides, static_cast<float>(sides));
      device.set_param(p::kNewThrow, thrown);
      rng_state() = 3u;
      out = run(device, noise(2.0f, kRate, 0.2f));
      const double both = db(std::hypot(rms(out.left, 48000), rms(out.right, 48000)));
      least = std::min(least, both), most = std::max(most, both);
    }
    EXPECT(most - least < 1.2, "New Throw keeps the level at every choice of Sides");
  }
}

static void colour_and_age() {
  // The old one dark, the new one clear, each darker with age, and a slow
  // tape darker than a quick one.
  const double mid[2] = {response(kOld, 0.0f, 500.0f), response(kNew, 0.0f, 500.0f)};
  const double high[2] = {response(kOld, 0.0f, 8000.0f) - mid[0], response(kNew, 0.0f, 8000.0f) - mid[1]};
  EXPECT(high[0] < -10.0, "the old one is dark at 8 kHz");
  EXPECT(high[1] > -3.0, "the new one is clear at 8 kHz");
  EXPECT(response(kOld, 1.0f, 4000.0f) < response(kOld, 0.0f, 4000.0f) - 8.0, "age takes the old one's highs");
  EXPECT(response(kOld, 0.0f, 4000.0f, 1100.0f) < response(kOld, 0.0f, 4000.0f, 200.0f) - 5.0,
         "a slow tape loses its highs");
  // A worn new one is an old one: the two are nearer at 8 kHz than when new.
  const double worn = response(kNew, 1.0f, 8000.0f) - response(kNew, 1.0f, 500.0f);
  const double older = response(kOld, 0.8f, 8000.0f) - response(kOld, 0.8f, 500.0f);
  EXPECT(std::fabs(worn - older) < 4.0, "a worn new one sounds as an old one does");

  // Each wavers by its age, and not at all at none.
  double swing[2][3];
  for (int side = 0; side < 2; ++side) {
    for (int k = 0; k < 3; ++k) {
      still(static_cast<Side>(side), 500.0f);
      device.set_param(side == kOld ? p::kOldAge : p::kNewAge, 0.5f * k);
      Stereo out = run(device, sine(1000.0f, 9.0f, kRate, 0.1f));
      swing[side][k] = pitch(out.left, 1000.0, at_ms(700), at_ms(9000)).swing();
    }
  }
  EXPECT(swing[0][0] < 0.5 && swing[1][0] < 0.5, "a machine with no age is steady");
  EXPECT(swing[0][1] > 8.0 && swing[0][2] > 1.5 * swing[0][1], "the old one wavers more as it ages");
  EXPECT(swing[1][2] > 15.0, "the new one learns to waver");
  EXPECT(swing[0][2] < 90.0, "and neither gets seasick");
  still(kOld, 480.0f);
  device.set_param(p::kOldAge, p::kParamDefault[p::kOldAge]);
  const double rest_swing = pitch(run(device, sine(1000.0f, 9.0f, kRate, 0.1f)).left, 1000.0, at_ms(700), at_ms(9000)).swing();
  EXPECT(rest_swing > 6.0 && rest_swing < 18.0, "at rest the old one sways by some hundredths of a semitone");
  std::printf("  waver, cents from low to high at age 0, half, full: old %.1f %.1f %.1f, new %.1f %.1f %.1f\n",
              swing[0][0], swing[0][1], swing[0][2], swing[1][0], swing[1][1], swing[1][2]);

  // Worn tape has thin places and a join, which come back with each turn of
  // the loop (4.2 lengths), and holds a trace of the last turn.
  still(kOld, 250.0f);
  device.set_param(p::kOldAge, 1.0f);
  Stereo out = run(device, sine(700.0f, 5.0f, kRate, 0.2f));
  const double turn = 4.2 * 250.0;
  // A dip: 10 ms that are 4 dB under the 150 ms on both sides of them. A dip
  // counts as the same when one is found a turn later, within 20 ms.
  const auto dip = [&](double ms) {
    const double here = rms(out.left, at_ms(ms), at_ms(ms + 10));
    return db(here / rms(out.left, at_ms(ms - 150), at_ms(ms + 160)));
  };
  const auto deepest_near = [&](double ms) {
    double least = 0.0;
    for (double at = ms - 20.0; at <= ms + 20.0; at += 5.0) least = std::min(least, dip(at));
    return least;
  };
  double deepest = 0.0, same = 0.0, other = 0.0;
  int holes = 0;
  for (double ms = 800.0; ms + turn < 4700.0; ms += 10.0) {
    if (dip(ms) > -4.0) continue;
    deepest = std::min(deepest, dip(ms));
    same += deepest_near(ms + turn);
    other += deepest_near(ms + 0.63 * turn);
    ++holes;
  }
  std::printf("  %d holes, down to %.1f dB; a turn later %.1f dB on the mean, elsewhere %.1f\n", holes, deepest,
              same / holes, other / holes);
  EXPECT(holes > 3 && deepest < -5.0, "worn tape has holes");
  EXPECT(same / holes < -3.5 && same < 1.8 * other, "the same holes come round with every turn");
  std::vector<float> burst = silence(3.0f, kRate);
  for (size_t i = 0; i < at_ms(60); ++i) burst[i] = 0.3f * static_cast<float>(std::sin(2.0 * kPi * 500.0 * i / kRate));
  double ghost[2];
  for (int k = 0; k < 2; ++k) {
    still(kOld, 250.0f);
    device.set_param(p::kOldAge, static_cast<float>(k));
    out = run(device, burst);
    ghost[k] = db(rms(out.left, at_ms(turn + 255), at_ms(turn + 310)) / rms(out.left, at_ms(255), at_ms(310)));
  }
  EXPECT(ghost[0] < -90.0, "a good erase head leaves nothing");
  EXPECT(ghost[1] > -30.0 && ghost[1] < -10.0, "a worn one leaves a trace of the last turn");

  // Hiss only while there is something to hear.
  still(kOld, 250.0f);
  device.set_param(p::kOldAge, 1.0f);
  out = run(device, sine(200.0f, 1.0f, kRate, 0.2f));
  Stereo rest = render(device, 12.0f, kRate);
  EXPECT(rms(rest.left, at_ms(600), at_ms(800)) > 1e-5, "a worn machine hisses after the sound");
  EXPECT(peak(rest.left, at_ms(11000)) == 0.0, "and is silent when all is over");
}

static double dirt_at(Side side, float input, float level, int order, double* gain = nullptr) {
  still(side, 400.0f);
  device.set_param(p::kOldInput, input);
  Stereo out = run(device, sine(250.0f, 2.0f, kRate, level));
  if (gain != nullptr) *gain = db(rms(out.left, at_ms(1200)) / (level * std::sqrt(0.5)));
  return harmonic(out.left, 250.0, order, at_ms(1200));
}

static void bends() {
  // Smooth: at the resting settings the harmonics are low and fall away with
  // the level, and the tape gives way before the wave is bent.
  for (int side = 0; side < 2; ++side) {
    const Side s = static_cast<Side>(side);
    double loud, quiet;
    const double top = dirt_at(s, 0.4f, 1.0f, 3, &loud);
    const double home = dirt_at(s, 0.4f, 0.126f, 3, &quiet);
    EXPECT(top < -36.0, "third harmonic at full scale under -36 dB");
    EXPECT(home < -68.0, "at home level under -68");
    EXPECT(dirt_at(s, 0.4f, 0.5f, 3) < -48.0, "and at half under -48");
    EXPECT(dirt_at(s, 0.4f, 1.0f, 5) < top - 15.0, "the fifth is far under the third");
    EXPECT(dirt_at(s, 0.4f, 1.0f, 7) < -70.0, "the seventh is not to be heard");
    EXPECT(loud < quiet - 3.5, "a loud tone is held back by the gain");
  }
  // The old amplifier bends one side: its second harmonic leads and grows
  // with Old Input, and a loud start sinks and comes back.
  const double soft = dirt_at(kOld, 0.1f, 0.3f, 2), pushed = dirt_at(kOld, 0.95f, 0.3f, 2);
  EXPECT(pushed > soft + 12.0, "Old Input thickens");
  EXPECT(pushed > dirt_at(kOld, 0.95f, 0.3f, 3) + 7.0, "the second harmonic leads the third");
  double before = dirt_at(kOld, 0.4f, 0.126f, 2);
  for (float input : {0.6f, 0.8f, 1.0f}) {
    const double now = dirt_at(kOld, input, 0.126f, 2);
    EXPECT(now > before + 5.0 && now < before + 15.0, "it thickens step by step");
    before = now;
  }
  EXPECT(before > -38.0 && before < -28.0, "at its top it is thick and not torn");
  EXPECT(dirt_at(kOld, 1.0f, 1.0f, 5) < -65.0, "and its fifth harmonic is not to be heard");
  double low, high;
  dirt_at(kOld, 0.0f, 0.18f, 2, &low);
  dirt_at(kOld, 1.0f, 0.18f, 2, &high);
  EXPECT(std::fabs(low - high) < 2.5, "and a sound at home level keeps its level");
  EXPECT(dirt_at(kNew, 0.95f, 0.3f, 2) < -90.0, "the new one does not hear of it");
  // Two high tones make next to nothing under them, and nothing folds back.
  for (int side = 0; side < 2; ++side) {
    still(static_cast<Side>(side), 400.0f);
    std::vector<float> two = sine(5000.0f, 1.5f, kRate, 0.5f), b = sine(6000.0f, 1.5f, kRate, 0.5f);
    for (size_t i = 0; i < two.size(); ++i) two[i] += b[i];
    Stereo out = run(device, two);
    const double tone = db(tone_level(out.left, 5000.0, kRate, at_ms(900)));
    EXPECT(db(tone_level(out.left, 1000.0, kRate, at_ms(900))) - tone < -44.0, "5 and 6 kHz: no 1 kHz");
    EXPECT(db(tone_level(out.left, 4000.0, kRate, at_ms(900))) - tone < -60.0, "5 and 6 kHz: no 4 kHz");
    still(static_cast<Side>(side), 400.0f);
    out = run(device, sine(13000.0f, 1.5f, kRate, 1.0f));
    EXPECT(db(tone_level(out.left, 9000.0, kRate, at_ms(900))) < -80.0, "13 kHz: nothing folds back");
  }
}

static void motor() {
  // A new speed is reached by a glide. What was recorded at the old speed is
  // heard bent, by the one speed over the other, and in tune once it is past.
  still(kOld, 800.0f);
  run(device, sine(500.0f, 1.5f, kRate, 0.2f));
  device.set_param(p::kOldTime, 400.0f);
  std::vector<float> tone = sine(500.0f, 2.5f, kRate, 0.2f);
  Stereo out = run(device, tone);
  const Pitch bent = pitch(out.left, 500.0, at_ms(20), at_ms(900));
  const Pitch after = pitch(out.left, 500.0, at_ms(1700), at_ms(2500));
  EXPECT(bent.high > 700.0 && bent.high <= 1215.0, "twice the speed bends up towards an octave");
  EXPECT(bent.low > -30.0, "and never the wrong way");
  EXPECT(std::fabs(after.low) < 1.5 && std::fabs(after.high) < 1.5, "in tune when the motor has found its speed");
  EXPECT(max_step(out.left) < 0.05, "no click on the way");
  // Pulled fifteen times faster, what is on the tape goes over all hearing: a
  // head does not read that, and it does not fold back.
  still(kNew, 1500.0f);
  run(device, sine(7000.0f, 2.0f, kRate, 0.2f));
  device.set_param(p::kNewTime, 100.0f);
  out = run(device, silence(0.2f, kRate));
  EXPECT(rms(out.left, at_ms(50), at_ms(120)) < 0.004, "a tape that races does not whistle");
  // The new one's motor is quicker.
  double reached[2];
  for (int side = 0; side < 2; ++side) {
    still(static_cast<Side>(side), 1000.0f);
    run(device, sine(500.0f, 1.4f, kRate, 0.2f));
    device.set_param(side == kOld ? p::kOldTime : p::kNewTime, 700.0f);
    out = run(device, sine(500.0f, 1.0f, kRate, 0.2f));
    reached[side] = pitch(out.left, 500.0, at_ms(60), at_ms(110)).high;
  }
  EXPECT(reached[1] > reached[0] + 100.0, "the new motor gets there first");
}

static void singing() {
  // Repeats at their top grow, stay at one level for a minute and never run
  // away; well under it they die.
  for (int side = 0; side < 2; ++side) {
    still(static_cast<Side>(side), 300.0f);
    const int id = side == kOld ? p::kOldRepeats : p::kNewRepeats;
    device.set_param(id, 1.1f);
    rng_state() = 77u;
    run(device, noise(0.3f, kRate, 0.3f));
    render(device, 20.0f, kRate);
    const Stereo early = render(device, 5.0f, kRate);
    render(device, 30.0f, kRate);
    const Stereo late = render(device, 5.0f, kRate);
    const double a = db(rms(early.left)), b = db(rms(late.left));
    std::printf("  %s sings at %.1f dB after 20 s and %.1f after a minute, peak %.2f\n", side ? "new" : "old", a, b,
                peak(late.left));
    EXPECT(a > -26.0 && a < -10.0, "it sings, not too loud");
    EXPECT(std::fabs(a - b) < 1.5, "it stays where it is");
    EXPECT(peak(late.left) < 0.8, "it does not run away");
    const double share = energy_above(late.left, 3000.0, kRate);
    EXPECT(share < 0.25, "what sings is in the middle");
    device.set_param(id, 0.5f);
    render(device, 6.0f, kRate);
    EXPECT(peak(render(device, 0.5f, kRate).left) < 1e-3, "turned down it dies away");
  }
  // Crossed, they keep each other alive; with no repeats of their own they do not.
  for (float again : {0.0f, 0.9f}) {
    device.init(kRate);
    device.set_param(p::kCross, 1.0f);
    device.set_param(p::kOldRepeats, again);
    device.set_param(p::kNewRepeats, again);
    run(device, noise(0.3f, kRate, 0.3f));
    render(device, 14.0f, kRate);
    const double late = db(rms(render(device, 2.0f, kRate).left));
    EXPECT(again > 0.0f ? late > -40.0 && late < -12.0 : late < -65.0, "Cross can keep them alive, with repeats");
  }
  // A repeat gets darker each time round.
  for (int side = 0; side < 2; ++side) {
    still(static_cast<Side>(side), 300.0f);
    device.set_param(side == kOld ? p::kOldRepeats : p::kNewRepeats, 0.9f);
    rng_state() = 5u;
    std::vector<float> burst = noise(0.1f, kRate, 0.3f);
    burst.resize(static_cast<size_t>(1.7f * kRate), 0.0f);
    Stereo out = run(device, burst);
    double last = 1e9;
    bool darker = true;
    for (int k = 1; k <= 5; ++k) {
      const size_t from = at_ms(300.0 * k), to = at_ms(300.0 * k + 110);
      const double share = db(energy_above(out.left, 2000.0, kRate, from, to));
      darker = darker && share < last - 0.3;
      last = share;
    }
    EXPECT(darker, "each repeat is darker than the one before");
  }
}

static void chorus_and_spring() {
  // With no head the old one is chorus and spring, and the chorus moves.
  still(kOld, 480.0f);
  device.set_param(p::kOldHeads, 6.0f);
  Stereo out = run(device, sine(1000.0f, 3.0f, kRate, 0.1f));
  EXPECT(peak(out.left) < 1e-6, "no head, no chorus, no spring: nothing");
  double swing[2];
  for (int k = 0; k < 2; ++k) {
    still(kOld, 480.0f);
    device.set_param(p::kOldHeads, 6.0f);
    device.set_param(p::kChorus, k == 0 ? 0.3f : 1.0f);
    out = run(device, sine(1000.0f, 5.0f, kRate, 0.1f));
    swing[k] = pitch(out.left, 1000.0, at_ms(200), at_ms(5000)).swing();
  }
  EXPECT(swing[0] > 4.0 && swing[1] > 2.0 * swing[0] && swing[1] < 60.0, "Chorus moves, and more with the knob");
  // Wide, it is turned over on one side: one speaker hears the echo alone.
  double sum[2];
  for (int k = 0; k < 2; ++k) {
    still(kOld, 480.0f);
    device.set_param(p::kSides, 3.0f);
    device.set_param(p::kChorus, static_cast<float>(k) * 0.6f);
    rng_state() = 9u;
    out = run(device, noise(1.5f, kRate, 0.2f));
    EXPECT(correlation(out.left, out.right, at_ms(600)) < 0.75, "Both wide spreads the old one");
    std::vector<float> mono = out.left;
    for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (out.left[i] + out.right[i]);
    sum[k] = rms(mono, at_ms(600));
  }
  EXPECT(std::fabs(db(sum[0] / sum[1])) < 1.5, "and in one speaker its chorus cancels itself");

  // The spring answers a knock with a tail that rings on and dies.
  still(kOld, 480.0f);
  device.set_param(p::kOldHeads, 6.0f);
  device.set_param(p::kSpring, 0.8f);
  out = run(device, knock(6.0f));
  EXPECT(peak(out.left, 0, at_ms(28)) < 1e-3, "the first echo of the spring comes after one crossing");
  EXPECT(rms(out.left, at_ms(200), at_ms(400)) > 1e-4, "the spring rings");
  const double decay = rt60(out.left, kRate, 0.2, 0.1, -100.0);
  EXPECT(decay > 0.7 && decay < 2.5, "and dies in a second or two");
  double loud[2];
  for (int k = 0; k < 2; ++k) {
    device.init(kRate);
    device.set_param(p::kBalance, 0.0f);
    device.set_param(p::kMix, 1.0f);
    device.set_param(p::kSpring, static_cast<float>(k));
    rng_state() = 9u;
    loud[k] = db(rms(run(device, noise(2.0f, kRate, 0.2f)).left, 48000));
  }
  EXPECT(std::fabs(loud[1] - loud[0]) < 2.5, "Spring changes what is heard and hardly how loud it is");
}

// How sharp the sharpest corner of a sound is: its fourth difference, which a
// low tone hardly has and a click is full of.
static double corner(const std::vector<float>& x, size_t from) {
  double worst = 0.0;
  for (size_t i = std::max<size_t>(from, 4); i < x.size(); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 4.0 * x[i - 1] + 6.0 * x[i - 2] - 4.0 * x[i - 3] + x[i - 4]));
  }
  return worst;
}

// With a brighter Tone the sound is held back less, and the head steps back to
// where it has been: there is always sound there.
static void a_head_steps_back() {
  static livemix::two_echoes_parts::Tape<4096, 1> tape;
  tape.restart();
  livemix::two_echoes_parts::Tape<4096, 1>::Head head;
  int blank = 0;
  for (int i = 0; i < 48000; ++i) {
    if (tape.due()) tape.run(1.0);
    tape.write(0, 1.0f);
    const double distance = i % 11 < 5 ? 1000.0 : 1003.5;
    if (i > 2000 && tape.read(tape.find(head, distance), 0) < 0.99f) ++blank;
    tape.advance();
  }
  char label[80];
  std::snprintf(label, sizeof label, "a head that steps back finds the sound again (%d samples lost)", blank);
  EXPECT(blank == 0, label);
}

static void no_clicks() {
  const std::vector<float> tone = sine(110.0f, 1.0f, kRate, 0.3f);
  // It fades in: a hard start on the tape is a corner of its own, and a tape
  // that speeds up fifteen times makes it a sharp one.
  std::vector<float> long_tone = sine(110.0f, 4.0f, kRate, 0.3f);
  for (size_t i = 0; i < 48000; ++i) long_tone[i] *= 0.5f - 0.5f * static_cast<float>(std::cos(kPi * i / 48000.0));
  const size_t event = 144000;  // two seconds after it is whole, so it is all there is on the tape
  char label[120];
  double worst = 0.0;
  for (int id = 0; id < p::kNumParams; ++id) {
    for (int way = 0; way < 2; ++way) {
      const float from = way == 0 ? p::kParamMin[id] : p::kParamMax[id];
      const float to = way == 0 ? p::kParamMax[id] : p::kParamMin[id];
      // Without the event: each end by itself. With it: from one to the other.
      double rest = 0.0;
      for (float value : {from, to}) {
        device.init(kRate);
        device.set_param(id, value);
        rest = std::max(rest, corner(run(device, std::vector<float>(long_tone.begin(), long_tone.begin() + 96000)).left, 60000));
      }
      device.init(kRate);
      device.set_param(id, from);
      const std::vector<float> first(long_tone.begin(), long_tone.begin() + event);
      const std::vector<float> second(long_tone.begin() + event, long_tone.end());
      run(device, first);
      device.set_param(id, to);
      Stereo out = run(device, second);
      const double moved = std::max(corner(out.left, 0), corner(out.right, 0));
      std::snprintf(label, sizeof label, "param %d moved while it sounds does not click (%.5f, at rest %.5f)", id, moved, rest);
      EXPECT(moved < 3.0 * rest + 0.0012, label);
      worst = std::max(worst, moved);
    }
  }
  std::printf("  sharpest corner of any knob thrown from end to end: %.5f\n", worst);
  // Every step of every choice.
  for (int id : {p::kOldHeads, p::kNewHeads, p::kTie, p::kSides}) {
    device.init(kRate);
    run(device, tone);
    std::vector<float> all;
    for (int k = 0; k <= static_cast<int>(p::kParamMax[id]); ++k) {
      device.set_param(id, static_cast<float>(k));
      Stereo out = run(device, std::vector<float>(long_tone.begin() + k * 24000 % 96000, long_tone.begin() + k * 24000 % 96000 + 24000));
      all.insert(all.end(), out.left.begin() + 8, out.left.end());
      EXPECT(corner(out.left, 8) < 0.0012, "a choice changed while it sounds does not click");
    }
  }
}

template <typename Input>
static Stereo in_blocks(const Input& input, int block) {
  device.init(kRate);
  device.set_param(p::kOldTime, 150.0f);
  device.set_param(p::kNewTime, 120.0f);
  device.set_param(p::kOldAge, 0.45f);
  device.set_param(p::kSpring, 0.3f);
  return run(device, input, block);
}

static void housekeeping() {
  // The same at any block size, across a silence long enough to fall asleep.
  std::vector<float> input = silence(17.0f, kRate);
  rng_state() = 3u;
  for (size_t i = 0; i < 9000; ++i) input[i + 501] = 0.3f * white();
  for (size_t i = 0; i < 9000; ++i) input[i + 16 * 48000 + 777] = 0.3f * white();
  const Stereo whole = in_blocks(input, 128);
  EXPECT(peak(whole.left, 15 * 48000, 16 * 48000) == 0.0, "asleep in the silence");
  for (int block : {1, 2048}) {
    const Stereo other = in_blocks(input, block);
    double apart = 0.0;
    for (size_t i = 0; i < input.size(); ++i) {
      apart = std::max(apart, static_cast<double>(std::fabs(whole.left[i] - other.left[i])));
      apart = std::max(apart, static_cast<double>(std::fabs(whole.right[i] - other.right[i])));
    }
    EXPECT(apart < 1e-6, "block sizes 1, 128 and 2048 sound alike across a silence");
  }

  // The same at 44.1, 48 and 96 kHz: when a repeat comes, and how loud.
  double level[3], when[3];
  int n = 0;
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    still(kOld, 350.0f, rate);
    Stereo out = run(device, knock(0.6f, 0.4f, rate));
    const size_t found = peak_index(out.left, at_ms(300, rate), at_ms(400, rate));
    when[n] = found * 1000.0 / rate;
    level[n++] = db(std::fabs(out.left[found]));
  }
  EXPECT(std::fabs(when[0] - when[1]) < 0.1 && std::fabs(when[2] - when[1]) < 0.1, "a repeat comes at the same time at every rate");
  EXPECT(std::fabs(level[0] - level[1]) < 0.4 && std::fabs(level[2] - level[1]) < 0.4, "and as loud");

  // Knobs moved in the sleep are there at the first sound.
  still(kOld, 1000.0f);
  run(device, knock(0.1f));
  render(device, 9.0f, kRate);
  device.set_param(p::kOldTime, 200.0f);
  Stereo out = run(device, knock(0.4f));
  EXPECT_NEAR(peak_index(out.left, 2000, out.left.size()) / 48.0, 201.0, 0.4, "a time set in the sleep does not glide");

  // Bad input leaves nothing behind.
  device.init(kRate);
  std::vector<float> bad = noise(0.2f, kRate, 0.3f);
  bad[100] = std::nanf("");
  bad[200] = INFINITY;
  bad[300] = -1e30f;
  out = run(device, bad);
  const Stereo rest = render(device, 25.0f, kRate);
  EXPECT(finite(out.left) && finite(rest.left) && finite(rest.right), "a NaN and an infinite sample are survived");
  EXPECT(peak(rest.left, 24 * 48000) == 0.0, "and are gone in the end");

  // Mix at none is the dry sound itself.
  device.init(kRate);
  device.set_param(p::kMix, 0.0f);
  const std::vector<float> dry = noise(0.5f, kRate, 0.5f);
  out = run(device, dry);
  double apart = 0.0;
  for (size_t i = 0; i < dry.size(); ++i) apart = std::max(apart, std::fabs(static_cast<double>(out.left[i]) - dry[i]));
  EXPECT(apart < 1e-6, "Mix at none is the dry sound");
}

int main() {
  Conformance spec;
  spec.name = "two-echoes";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin;
  spec.maxs = p::kParamMax;
  spec.defaults = p::kParamDefault;
  spec.tail_seconds = 24.0f;
  spec.max_peak = 10.0f;  // Output adds 12 dB to a full dry sound and two machines
  check_effect(device, spec, kRate);
  times_and_places();
  at_the_defaults();
  colour_and_age();
  bends();
  motor();
  singing();
  chorus_and_spring();
  a_head_steps_back();
  no_clicks();
  housekeeping();

  device.init(kRate);
  device.set_param(p::kOldHeads, 5.0f);
  device.set_param(p::kNewHeads, 3.0f);
  device.set_param(p::kOldAge, 1.0f);
  device.set_param(p::kNewAge, 1.0f);
  rng_state() = 0xBEEFu;
  const std::vector<float> input = noise(10.0f, kRate, 0.25f);
  report_cost("two-echoes, all heads, worn", 10.0f, kRate, [&] { run(device, input); });
  return finish("two-echoes");
}
