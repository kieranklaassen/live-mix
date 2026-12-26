#pragma once

// What a real finger does to Fingertip: it bends, presses and slides one note
// of many, crosses another, lets go, and leaves what is caught to sound on.

#include "fingertip_play.h"

static void test_real_finger() {
  // No word from a finger, and words that say nothing, change nothing at all.
  Stereo silent[2];
  for (int told = 0; told < 2; ++told) {
    device.init(kRate);
    strike({57.0f, 64.0f});
    if (told) device.note_finger(9, 0, 3.0f), device.note_finger(1, 0, std::nanf("")), device.note_finger(1, 5, 1.0f), device.note_finger(1, 0, 0.0f), device.note_finger(2, 2, 0.5f);
    silent[told] = render(device, 1.5f, kRate);
  }
  EXPECT(silent[0].left == silent[1].left && silent[0].right == silent[1].right, "a note no finger moves is the same to the last bit");
  for (int m = 0; m < 5; ++m) {
    // An octave down and up again in steps of 5 ms, and where it stops.
    plain(m), device.set_param(p::kRing, 0.7f);
    play(440.0f, 0.7f, 0.5f);
    std::vector<float> x;
    double off[2] = {};
    for (int way = 0; way < 2; ++way) {
      for (int i = 1; i <= 60; ++i) {
        device.note_finger(1, 0, -12.0f * (way ? 1.0f - num(i) / 60.0f : num(i) / 60.0f));
        add(x, on(0.005f));
      }
      const std::vector<float> rest = on(0.5f), stop = on(0.7f);
      add(x, rest), add(x, stop);
      off[way] = cents(pitch_near(stop, way ? 440.0 : 220.0, 0, at(0.6)), way ? 440.0 : 220.0);
    }
    plain(m), device.set_param(p::kRing, 0.7f);
    const std::vector<float> still = play(440.0f, 0.7f, 1.0f);
    const double moved = corner(x, 0, x.size()), calm = corner(still, at(0.4), at(1.0));
    tell(std::fabs(off[0]) < 3.0 && std::fabs(off[1]) < 3.0, "%s: a bend stops in tune, %.2f and %.2f cents", kNames[m], off[0], off[1]);
    check(moved < 3.0 * calm + 0.004, "%s: a bend in 200 steps a second makes no click (%.4f, %.4f)", kNames[m], moved, calm);
    // Pressure from nothing to all, and the way from the front to the back.
    plain(m);
    play(220.0f, 0.7f, 0.5f);
    double level[2], light[2];
    for (int hard = 0; hard < 2; ++hard) {
      device.note_finger(1, 1, hard ? 1.0f : 0.15f);
      on(0.6f);
      const std::vector<float> y = on(0.5f);
      level[hard] = db(rms(y)), light[hard] = above(y, 800.0, 0);
    }
    plain(m);
    play(220.0f, 0.7f, 0.5f);
    double turned[2];
    for (int back = 0; back < 2; ++back) {
      device.note_finger(1, 2, num(back));
      on(0.6f);
      turned[back] = above(on(0.5f), 800.0, 0);
    }
    tell(level[1] - level[0] > 9.0 && light[1] > light[0] + 2.0, "%s: pressure opens level and tone, %.1f and %.1f dB", kNames[m], level[1] - level[0], light[1] - light[0]);
    tell(turned[0] > turned[1] + 5.0, "%s: front to back turns the tone by %.1f dB", kNames[m], turned[0] - turned[1]);
  }
  // Pressure takes over from the key without a jump.
  plain(Fingertip::kAirPipe);
  play(220.0f, 0.7f, 0.6f);
  std::vector<float> x = on(0.2f);
  device.note_finger(1, 1, 0.3f);
  add(x, on(0.25f));
  double jump = 0.0;
  for (size_t i = at(0.18); i + at(0.02) < at(0.4); i += at(0.01)) jump = std::max(jump, std::fabs(db(rms(x, i, i + at(0.01))) - db(rms(x, i + at(0.01), i + at(0.02)))));
  check(jump < 4.0 && corner(x, at(0.19), at(0.4)) < 1.5 * corner(x, 0, at(0.19)) + 0.002, "pressure takes over without a jump, %.1f dB in 10 ms", jump);
  // In a chord one note alone moves.
  plain(Fingertip::kGlass);
  strike({50.0f, 57.0f, 64.0f}, 0);
  on(0.5f);
  device.note_finger(1, 0, 2.0f);
  on(0.5f);
  x = on(0.6f);
  check(tone_of(x, 59.0f) > -45.0 && tone_of(x, 57.0f) < tone_of(x, 59.0f) - 20.0 && tone_of(x, 50.0f) > -45.0 && tone_of(x, 64.0f) > -45.0, "one note of a chord bends alone");
  // One that is let go still bends.
  plain(Fingertip::kAirPipe);
  device.set_param(p::kRelease, 4.0f);
  play(220.0f, 0.7f, 0.5f);
  device.note_off(1);
  device.note_finger(1, 0, 3.0f);
  on(0.3f);
  x = on(0.5f);
  const double let_go = cents(pitch_near(x, 220.0 * std::exp2(0.25), 0, at(0.4)), 220.0 * std::exp2(0.25));
  check(std::fabs(let_go) < 5.0, "a note that rings out bends, %.1f cents off", let_go);
  // A thousand moves of any size.
  uint32_t seed = 77;
  const auto any = [&seed] { return static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 16777216.0f; };
  for (int m = 0; m < 5; ++m) {
    born(m);
    strike({40.0f, 53.0f, 66.0f, 79.0f}, 0);
    double top = 0.0;
    bool whole = true;
    for (int i = 0; i < 1000; ++i) {
      device.note_finger(static_cast<int>(4.9f * any()), static_cast<int>(3.0f * any()), i % 50 == 0 ? 1.0e9f * (any() - 0.5f) : 96.0f * any() - 48.0f);
      if (i % 3 == 0) device.note_finger(1, 1, any());
      const Stereo out = render(device, 0.004f, kRate);
      whole = whole && finite(out.left) && finite(out.right), top = std::max(top, loudest(out));
    }
    tell(whole && top <= 1.0, "%s: a thousand moves stay whole and in bounds, peak %.2f", kNames[m], top);
  }
}

// Bends one note over, `to` semitones away, a hundred steps a second.
static void bend(int id, float from, float to, float seconds) {
  const int steps = static_cast<int>(100.0f * seconds);
  for (int i = 1; i <= steps; ++i) device.note_finger(id, 0, from + (to - from) * num(i) / num(steps)), on(0.01f);
}
// Two fingers go through each other, each on its own note.
static void test_crossing() {
  for (int m = 0; m < 5; ++m) {
    plain(m);
    device.set_param(p::kFingers, num(Fingertip::kEach));
    strike({57.0f, 66.0f});
    on(0.5f);
    for (int i = 1; i <= 60; ++i) device.note_finger(1, 0, 0.15f * num(i)), device.note_finger(2, 0, -0.15f * num(i)), on(0.01f);
    on(0.8f);
    const std::vector<float> x = on(1.0f);
    const double low = cents(pitch_near(x, note_hz(57.0f), 0, at(0.9)), note_hz(57.0f)), high = cents(pitch_near(x, note_hz(66.0f), 0, at(0.9)), note_hz(66.0f));
    tell(std::fabs(low) < 3.0 && std::fabs(high) < 3.0 && tone_of(x, 57.0f) > -45.0 && tone_of(x, 66.0f) > -45.0, "%s: two fingers cross and stop %.1f and %.1f cents off", kNames[m], low, high);
  }
}
// A note bent to a place is as loud there as one that was struck there, and as
// full: what evens out the keys follows the finger.
static void test_bent_there() {
  for (int m = 0; m < 5; ++m) {
    double worst = 0.0;
    for (float key : {50.0f, 62.0f, 74.0f}) for (float by : {-7.0f, 5.0f, 12.0f}) {
      double level[2];
      for (int bent = 0; bent < 2; ++bent) {
        plain(m);
        device.set_param(p::kAir, 0.0f);
        device.note_on(1, note_hz(bent ? key : key + by), 0.7f);
        device.note_finger(1, 1, 0.6f);
        on(0.4f);
        if (bent) bend(1, 0.0f, by, 0.2f); else on(0.2f);
        on(1.6f);
        level[bent] = db(rms(on(0.4f)));
      }
      worst = std::max(worst, std::fabs(level[1] - level[0]));
    }
    tell(worst < 1.5, "%s: a note bent there is as loud as one struck there, %.1f dB apart at the most", kNames[m], worst);
  }
}
// Steps a hundred times a second leave no line of their own beside the tone.
static void test_steps() {
  for (int m : {0, 3, 4}) {
    plain(m);
    device.set_param(p::kAir, 0.0f);
    play(220.0f, 0.7f, 0.5f);
    std::vector<float> x;
    for (int i = 0; i < 150; ++i) device.note_finger(1, 0, 0.5f * static_cast<float>(std::sin(2.0 * kPi * 5.5 * i / 100.0))), add(x, on(0.01f));
    const std::vector<double> power = spectrum(x, at(0.3), 32768);
    double line = 0.0, tone = 0.0;
    for (size_t k = 2; k < 400; ++k) {
      const double hz = static_cast<double>(k) * kRate / 32768.0, off = std::fabs(std::fabs(hz - 220.0) - 100.0);
      if (off < 10.0) line += power[k];
      if (std::fabs(hz - 220.0) < 50.0) tone += power[k];
    }
    const double under = 10.0 * std::log10(line / tone);
    tell(under < -70.0, "%s: a finger that shakes in a hundred steps a second leaves %.0f dB of them", kNames[m], under);
  }
}
// While one note of a chord moves in any way the others keep their level.
static void test_others() {
  for (int m = 0; m < 5; ++m) for (int axis = 0; axis < 3; ++axis) {
    double level[2][2];
    for (int moved = 0; moved < 2; ++moved) {
      plain(m);
      device.set_param(p::kFingers, num(Fingertip::kEach));
      strike({45.0f, 56.0f, 66.0f});
      for (int id = 1; id < 4; ++id) device.note_finger(id, 1, 0.6f);
      on(0.8f);
      if (moved) device.note_finger(2, axis, axis == 0 ? 4.0f : 1.0f);
      on(0.8f);
      const std::vector<float> x = on(0.5f);
      level[moved][0] = tone_of(x, 45.0f), level[moved][1] = tone_of(x, 66.0f);
    }
    const double off = std::max(std::fabs(level[1][0] - level[0][0]), std::fabs(level[1][1] - level[0][1]));
    check(off < 0.6, "%s: axis %d of one finger moves the others by %.2f dB", kNames[m], axis, off);
  }
}
// The nearest finger is the one that is nearest now, not where it was struck;
// and one that is felt on its key is not drawn away from it.
static void test_which() {
  plain(Fingertip::kAirPipe);
  strike({48.0f, 64.0f});
  on(0.3f);
  bend(1, 0.0f, 12.0f, 0.2f);
  bend(2, 0.0f, -12.0f, 0.2f);
  on(0.2f);
  device.note_on(3, note_hz(59.0f), 0.7f);
  on(0.6f);
  const double first = cents(device.meter(0), note_hz(59.0f)), second = cents(device.meter(2), note_hz(52.0f));
  tell(std::fabs(first) < 3.0 && std::fabs(second) < 3.0, "the finger that was bent nearest goes, %.1f and %.1f cents off", first, second);
  plain(Fingertip::kAirPipe);
  strike({60.0f});
  device.note_finger(1, 2, 0.5f);
  on(0.3f);
  device.note_on(2, note_hz(65.0f), 0.7f);
  on(0.4f);
  const std::vector<float> x = on(0.4f);
  check(tone_of(x, 60.0f) > -45.0 && tone_of(x, 65.0f) > -45.0, "a finger that is felt on its key stays there (%.0f, %.0f dB)", tone_of(x, 60.0f), tone_of(x, 65.0f));
}
