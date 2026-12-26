// What a finger does to one key of the glow organ, as its harness asks it.
// Included by glow_organ_test.cpp alone, behind its `organ` and `bare`.

#pragma once

void fingers_bend() {
  bare();
  organ.note_on(1, 440.0f, 0.7f);
  render(organ, 0.3f, kRate);
  const auto pitch_at = [](float semitones, double hz) {
    organ.note_finger(1, 0, semitones);
    const Stereo s = render(organ, 1.0f, kRate);
    return cents(pitch_near(s.left, hz, 0.2, 1.0), hz);
  };
  const double down = pitch_at(-12.0f, 220.0), up = pitch_at(0.0f, 440.0), third = pitch_at(3.86f, 440.0 * std::pow(2.0, 3.86 / 12.0));
  std::printf("bend: an octave down %.2f cents off, back %.2f, a just third up %.2f\n", down, up, third);
  EXPECT(std::fabs(down) < 0.5 && std::fabs(up) < 0.5 && std::fabs(third) < 0.5, "a bend stops in tune");
  for (float far : {-48.0f, 48.0f, -48.0f, 0.0f}) {
    organ.note_finger(1, 0, far);
    const Stereo s = render(organ, 0.4f, kRate);
    EXPECT(finite(s.left) && loudest(s) < 0.7, "a bend of four octaves stays whole");
  }
  // One note of a chord moves, and the octave it shared an oscillator with stays.
  double level[2][3];
  for (int moves : {0, 1}) {
    bare();
    for (float hz : {220.0f, 440.0f, 554.0f}) organ.note_on(static_cast<int>(hz), hz, 0.7f);
    render(organ, 0.4f, kRate);
    if (moves) organ.note_finger(440, 0, 1.0f);
    const Stereo s = render(organ, 2.0f, kRate);
    int k = 0;
    for (double hz : {220.0, 554.0, 440.0 * std::pow(2.0, 1.0 / 12.0)}) level[moves][k++] = db(tone_level(s.left, hz, kRate, at(0.4), at(2.0)));
  }
  EXPECT_NEAR(level[1][0], level[0][0], 0.3, "the octave under a bent key does not move");
  EXPECT_NEAR(level[1][1], level[0][1], 0.3, "nor does the key beside it");
  EXPECT(level[1][2] > level[0][2] + 30.0, "the bent key is where the finger took it");
  // A key that rings on after its finger has gone still follows it.
  bare();
  organ.set_param(kRelease, 4.0f);
  organ.note_on(1, 440.0f, 0.7f);
  render(organ, 0.3f, kRate);
  organ.note_off(1);
  organ.note_finger(1, 0, 2.0f);
  const Stereo s = render(organ, 1.2f, kRate);
  EXPECT_NEAR(cents(pitch_near(s.left, 493.88, 0.2, 1.2), 493.88), 0.0, 1.0, "a bend reaches a note that rings on");
}

void fingers_press_and_slide() {
  const auto held = [](int axis, float value, double* loud, double* bright) {
    organ.init(kRate);
    organ.set_param(kTab, 4.0f);
    organ.set_param(kVibrato, 0.0f);
    organ.set_param(kClick, 0.0f);
    organ.note_on(1, 262.0f, 0.5f);
    Stereo s = render(organ, 0.5f, kRate);
    if (axis >= 0) organ.note_finger(1, axis, value);
    s = concat(s, render(organ, 1.0f, kRate));
    *loud = db(rms(s.left, at(0.8), at(1.5)));
    *bright = brightness(s.left, 262.0, 0.8, 1.5);
    return s;
  };
  double loud[6], bright[6];
  const Stereo struck = held(-1, 0.0f, &loud[0], &bright[0]);
  EXPECT(held(1, 0.5f, &loud[1], &bright[1]).left == struck.left, "a press as hard as the strike changes nothing");
  EXPECT(held(2, 0.5f, &loud[1], &bright[1]).left == struck.left, "nor does a finger in the middle of its key");
  const Stereo hard = held(1, 1.0f, &loud[2], &bright[2]);
  held(1, 0.0f, &loud[3], &bright[3]);
  held(2, 0.0f, &loud[4], &bright[4]);
  const Stereo back = held(2, 1.0f, &loud[5], &bright[5]);
  std::printf("as struck %.1f dB, brightness %.1f; ", loud[0], bright[0]);
  std::printf("press 0 to 1: %.1f to %.1f dB, brightness %.1f to %.1f; slide: brightness %.1f to %.1f\n", loud[3], loud[2],
              bright[3], bright[2], bright[4], bright[5]);
  EXPECT(loud[2] > loud[0] + 1.5 && loud[0] > loud[3] + 1.0, "a press is louder");
  EXPECT(bright[2] > bright[0] + 3.0 && bright[0] > bright[3] + 2.0, "and brighter");
  EXPECT(bright[5] > bright[0] + 9.0 && bright[0] > bright[4] + 2.0, "a slide goes from hollow to bright");
  EXPECT(jerk(hard.left, 0.45, 0.8) < 1.4 * std::max(jerk(hard.left, 0.2, 0.45), jerk(hard.left, 0.9, 1.4)), "a press does not click");
  EXPECT(jerk(back.left, 0.45, 0.8) < 1.4 * std::max(jerk(back.left, 0.2, 0.45), jerk(back.left, 0.9, 1.4)), "nor does a slide");
}

// A press or a slide on one key of three: on bare tones the others stay where they
// are, and at the defaults only the shared supply lets them dip a little.
void fingers_stay_on_their_key() {
  for (int axis : {1, 2}) {
    for (bool plain : {true, false}) {
      double level[2][2];
      for (int moves = 0; moves < 2; ++moves) {
        if (plain) bare();
        if (!plain) organ.init(kRate);
        organ.set_param(kVibrato, 0.0f);
        for (int midi : {50, 57, 65}) organ.note_on(midi, key(midi), 0.7f);
        render(organ, 0.5f, kRate);
        if (moves) organ.note_finger(57, axis, 1.0f);
        const Stereo s = render(organ, 2.5f, kRate);
        for (int k = 0; k < 2; ++k) level[moves][k] = db(tone_level(s.left, pitch_near(s.left, key(50 + 15 * k), 1.0, 2.5), kRate, at(1.0), at(2.5)));
      }
      const double dip = std::max(std::fabs(level[1][0] - level[0][0]), std::fabs(level[1][1] - level[0][1]));
      std::printf("axis %d on one key of three, %s: the others move by %.2f dB\n", axis, plain ? "bare" : "as it comes", dip);
      EXPECT(dip < (plain ? 0.5 : 1.7), "a finger moves its own key and hardly the others");
    }
  }
}

void fingers_leave_others_alone() {
  const auto phrase = [](bool strays) {
    organ.init(kRate);
    return played(organ, [strays](int n) {
      if (strays && n == 0) organ.note_finger(1, 0, 3.0f);  // asleep
      if (n == 1) organ.note_on(1, 220.0f, 0.7f);
      if (n == 4) organ.note_on(2, 440.0f, 0.4f);
      if (strays && n > 1) {
        organ.note_finger(77, 0, 5.0f);
        organ.note_finger(1, n % 3, std::nanf(""));
        organ.note_finger(1, 7, 0.3f);
        organ.note_finger(2, -1, 0.3f);
      }
      if (n == 20) organ.note_off(1);
    }, 30, kBlock);
  };
  const Stereo plain = phrase(false), strays = phrase(true);
  EXPECT(plain.left == strays.left && plain.right == strays.right, "a note that is sent nothing sounds bit for bit as before");
  // A thousand values from a hand gone wild, 200 a second.
  organ.init(kRate);
  organ.set_param(kClick, 0.0f);
  for (int n = 0; n < 6; ++n) organ.note_on(n, key(48 + 5 * n), 0.7f);
  Stereo s = render(organ, 0.5f, kRate);
  // The sharpest that the same keys are with no finger moving: all at the back
  // of their keys, pressed down, and bent up as far as below.
  for (int n = 0; n < 6; ++n) {
    for (int axis = 0; axis < 3; ++axis) organ.note_finger(n, axis, axis == 0 ? 2.0f : 1.0f);
  }
  render(organ, 0.5f, kRate);
  const double still = jerk(render(organ, 0.5f, kRate).left, 0.0, 0.5);
  kit::Rng rng;
  rng.seed(99u);
  for (int n = 0; n < 1000; ++n) {
    const int axis = static_cast<int>(rng.uniform() * 2.99f);
    organ.note_finger(static_cast<int>(rng.uniform() * 5.99f), axis, axis == 0 ? rng.bipolar() * 2.0f : rng.uniform());
    s = concat(s, render(organ, 0.005f, kRate));
  }
  std::printf("a thousand moves: peak %.1f dBFS, the sharpest corner %.2f times that of the held chord\n", db(loudest(s)), jerk(s.left, 0.5, 5.5) / still);
  EXPECT(finite(s.left) && loudest(s) < 0.5, "a thousand moves stay in bounds");
  EXPECT(jerk(s.left, 0.5, 5.5) < 1.5 * still, "and make no click");
  for (int n = 0; n < 6; ++n) organ.note_off(n);
  render(organ, 9.0f, kRate);
  EXPECT(loudest(render(organ, 0.1f, kRate)) == 0.0, "every bent key lets go");
}

// What a finger did to a note is gone when its key is struck again, held or
// ringing on.
void a_strike_starts_at_rest() {
  const auto again = [](int axis, bool lifted) {
    organ.init(kRate);
    organ.set_param(kClick, 0.0f);
    organ.set_param(kVibrato, 0.0f);
    organ.set_param(kRelease, 1.0f);
    organ.note_on(1, 262.0f, 0.3f);
    render(organ, 0.3f, kRate);
    if (axis >= 0) organ.note_finger(1, axis, 1.0f);
    render(organ, 0.5f, kRate);
    if (lifted) organ.note_off(1);
    render(organ, 0.05f, kRate);
    organ.note_on(1, 262.0f, 0.3f);
    render(organ, 2.5f, kRate);
    return render(organ, 1.0f, kRate);
  };
  for (bool lifted : {false, true}) {
    const Stereo plain = again(-1, lifted);
    for (int axis : {0, 1, 2}) {
      const Stereo s = again(axis, lifted);
      EXPECT_NEAR(db(rms(s.left)), db(rms(plain.left)), 0.1, "a key struck again is as loud as if no finger had moved it");
      EXPECT_NEAR(brightness(s.left, 262.0, 0.1, 1.0), brightness(plain.left, 262.0, 0.1, 1.0), 0.3, "and as bright, and in tune");
    }
  }
  // Bent four octaves down, the bass of the lowest key is under every table.
  organ.init(kRate);
  organ.set_param(kLower, 1.0f);
  organ.note_on(1, 16.4f, 1.0f);
  organ.note_finger(1, 0, -48.0f);
  EXPECT(finite(render(organ, 0.5f, kRate).left), "the lowest key bent down stays whole");
}
