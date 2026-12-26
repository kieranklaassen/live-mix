#pragma once

// How Fingertip takes pressure: that dies to nothing and comes again, that goes
// before its key does, and that is hard or light all along the surface.

#include "fingertip_play.h"

// Pressure that dies to nothing, and comes again.
static void test_press() {
  for (int m = 0; m < 5; ++m) {
    plain(m);
    device.set_param(p::kRing, 0.1f);
    play(220.0f, 0.7f, 0.3f);
    device.note_finger(1, 1, 0.7f);
    on(0.6f);
    const double before = db(rms(on(0.3f)));
    for (int i = 1; i <= 10; ++i) device.note_finger(1, 1, 0.07f * num(10 - i)), on(0.01f);
    on(m >= 3 ? 1.6f : 0.6f);
    const double nothing = db(rms(on(0.3f)));
    for (int i = 1; i <= 10; ++i) device.note_finger(1, 1, 0.07f * num(i)), on(0.01f);
    on(0.8f);
    const double after = db(rms(on(0.3f)));
    tell(nothing < before - 60.0 && std::fabs(after - before) < 1.0, "%s: pressure dies to %.0f dB and comes back to %.1f from %.1f", kNames[m], nothing, after, before);
    // A finger that lifts takes its pressure away just before its key: what
    // rings out is the note, and not what the lifting left of it.
    double left[2];
    for (int lifts = 0; lifts < 2; ++lifts) {
      plain(m);
      device.set_param(p::kRelease, 1.0f);
      play(220.0f, 0.7f, 0.2f);
      device.note_finger(1, 1, 0.7f);
      on(0.8f);
      if (lifts) for (int i = 2; i >= 0; --i) device.note_finger(1, 1, 0.23f * num(i)), on(0.01f);
      else on(0.03f);
      device.note_off(1);
      on(0.05f);
      left[lifts] = db(rms(on(0.1f)));
    }
    tell(left[1] > left[0] - 9.0, "%s: a quick lift leaves %.1f dB less to ring out", kNames[m], left[0] - left[1]);
  }
  // The first pressure of a landing is no jump, and a landing at none is silent.
  plain(Fingertip::kAirPipe);
  device.note_on(1, 220.0f, 0.7f);
  device.note_finger(1, 1, 0.0f);
  check(rms(on(0.4f)) < 1.0e-5, "a finger that has not pressed yet is not heard");
}
// What is caught outlives the finger, whose pressure goes before its key does.
static void test_caught_lift() {
  for (int m = 0; m < 5; ++m) {
    plain(m);
    strike({50.0f, 57.0f});
    for (int id : {1, 2}) device.note_finger(id, 1, 0.6f);
    on(0.8f);
    device.set_param(p::kHold, num(Fingertip::kCaughtNow));
    const double before = db(rms(on(0.3f)));
    for (int i = 2; i >= 0; --i) for (int id : {1, 2}) device.note_finger(id, 1, 0.2f * num(i)), on(0.005f);
    let_go(1, 2);
    on(2.0f);
    const double after = db(rms(on(0.3f)));
    tell(after > before - 4.0 && after < before + 2.0, "%s: a caught chord stands at %.1f dB after the fingers have lifted, %.1f before", kNames[m], after, before);
  }
}
// The note itself is there on every material from the back to the front, and
// what the bow or the finger does between its harmonics is far under it.
static void test_clean() {
  for (int m : {1, 3, 4}) {
    double worst = -200.0, off = 0.0, own = 0.0;
    for (float front : {0.0f, 0.42f, 0.75f, 1.0f}) for (float key : {45.0f, 57.0f, 69.0f}) for (float press : {0.2f, 0.6f, 0.9f}) {
      plain(m);
      set({{p::kFront, front}, {p::kAir, 0.0f}});
      device.note_on(1, note_hz(key), 0.7f);
      device.note_finger(1, 1, press);
      on(0.7f);
      const std::vector<float> x = on(0.75f);
      const std::vector<double> power = spectrum(x, 0, 32768);
      const double hz = note_hz(key);
      double on_it = 0.0, between = 0.0, note = 0.0, all = 0.0;
      for (size_t k = 8; k < 6000; ++k) {
        const double part = static_cast<double>(k) * kRate / 32768.0 / hz, away = std::fabs(part - std::round(part)) * hz;
        all += power[k];
        if (part > 0.6 && part < 1.45) (away < 9.0 ? on_it : between) += power[k];
        if (std::fabs(part - 1.0) < 0.05) note += power[k];
      }
      worst = std::max(worst, 10.0 * std::log10(between / on_it));
      own = std::min(own, 10.0 * std::log10(note / all));
      off = std::max(off, std::fabs(cents(pitch_near(x, hz, 0, at(0.7)), hz)));
    }
    tell(worst < (m == 4 ? -24.0 : m == 1 ? -28.0 : -40.0) && off < 6.0 && own > -20.0, "%s: beside the note %.0f dB at the most, the note itself %.0f under the whole at the least, %.1f cents off", kNames[m], worst, own, off);
  }
}
// No breath at all is still a tone.
static void test_no_air() {
  for (int m = 0; m < 5; ++m) for (float press : {0.0f, 0.5f}) {
    plain(m);
    set({{p::kAir, 0.0f}, {p::kPress, press}});
    const double level = db(rms(play(220.0f, 0.7f, 0.8f), 0));
    check(level > -62.0, "%s: with no air and press %.1f it sounds, %.0f dB", kNames[m], press, level);
  }
}
