#pragma once

// The Club Mixer when it is played: loud, pushed, and under two hands.

#include "club_mixer_test_sound.h"

namespace club_mixer_test {

using namespace livemix;
using namespace livemix::club_mixer;

// --- leaned on ---------------------------------------------------------------------------------

// The figure this mixer is known by: a kick stays as big as it is or grows,
// and what is round it leans back and is there again before the next one.
inline void test_lean() {
  double last = 0.0;
  for (float place : {0.0f, 2.0f}) {
    // Kicks on the beat of 120 over three quiet tones.
    std::vector<float> x(static_cast<size_t>(4.0f * kRate));
    for (float hz : {1100.0f, 8000.0f}) {
      const std::vector<float> more = sine(hz, 4.0f, kRate, gain(-34.0f));
      for (size_t i = 0; i < x.size(); ++i) x[i] += more[i];
    }
    const std::vector<float> quiet = x;
    for (size_t i = 0; i < x.size(); ++i) {
      const double t = static_cast<double>(i % 24000) / kRate;
      x[i] += static_cast<float>(0.7 * std::exp(-t / 0.12) * std::sin(2.0 * kPi * 60.0 * t));
    }
    start({{kPlace, place}});
    const std::vector<float> y = run(desk, x).left;
    // 40 ms each, 60 ms after the last kick but one and just before the next.
    const auto moved = [&](double hz, double after) {
      const size_t from = 144000 + 31 + static_cast<size_t>(after * kRate);
      return db(tone_level(y, hz, kRate, from, from + 1920) / tone_level(quiet, hz, kRate, from, from + 1920));
    };
    const double lean = moved(1100.0, 0.06), back = moved(1100.0, 0.44), top = moved(8000.0, 0.06);
    const double kick = db(rms(y, 144000, 150000) / rms(x, 144000, 150000));
    say("place %g, round a kick the middle leans back %.1f dB and stands at %.1f before the next, the top %.1f; the kick %+.1f", place, lean, back,
        top, kick);
    EXPECT(lean < -0.8 && lean > -4.5 && back > lean + 0.5 && top > lean + 0.4 && top < -0.1 && kick > 0.3 && kick < 3.0 && lean < last - 0.5, label);
    last = lean;
  }
  // With the lows gone there is nothing to lean on.
  start({{kPlace, 2.0f}, {kLows, -1.0f}});
  const std::vector<float> bass = sine(60.0f, 1.0f, kRate, 0.7f);
  run(desk, bass);
  say("the lows thrown out: the transformer is drawn down %.2f dB", desk.meter(2));
  EXPECT(desk.meter(2) < 0.05f, label);
}

// What it does to a whole mix that is leaned on: more floor, less middle, and
// the top in between. Each step of Gain does more of it.
inline void test_character() {
  double before = 0.0;
  for (float drive : {-6.0f, 0.0f, 6.0f, 12.0f}) {
    const std::vector<float> x = band_plays(4.0f, -14.0f);
    start({{kPlace, 2.0f}, {kGain, drive}});
    const std::vector<float> y = run(desk, x).left;
    const auto moved = [&](double hz) { return db(tone_level(y, hz, kRate, 48000) / tone_level(x, hz, kRate, 48000)); };
    const double low = moved(55.0), middle = 0.5 * (moved(330.0) + moved(660.0));
    say("gain %g: the floor of a mix moves %+.1f dB and its middle %+.1f", drive, low, middle);
    EXPECT(low - middle > before + 0.3 && low - middle < 8.0, label);
    before = low - middle;
  }
  EXPECT(before > 2.5, "leaned on it is another mixer");
  // Part of what a hot mixer holds is given back, so Gain is no fader.
  const std::vector<float> x = band_plays(4.0f, -14.0f);
  double kept[2];
  for (int hot = 0; hot < 2; ++hot) {
    start({{kPlace, 0.0f}, {kGain, hot ? 10.0f : 0.0f}});
    kept[hot] = db(rms(run(desk, x).left, 48000) / rms(x, 48000));
  }
  say("a mix comes out at %+.1f dB with no gain and at %+.1f with 10 dB of it", kept[0], kept[1]);
  EXPECT(kept[1] - kept[0] > -1.0 && kept[1] - kept[0] < 3.0, label);
}

inline void test_parts_hold() {
  // The same level in each part: the lows grow, the others step back.
  const Setting sum = {{kPlace, 2.0f}};
  const auto held = [&](float hz) { return -6.0 - db(tone_level(tone(sum, hz, -6.0f).left, hz, kRate, kSettled)); };
  const double low = held(80.0f), middle = held(1000.0f), high = held(9000.0f);
  say("a tone at -6 dBFS is held %.1f dB at 80 Hz, %.1f at 1 kHz, %.1f at 9 kHz", low, middle, high);
  EXPECT(low < -0.5 && middle > low + 2.0 && high > low, label);
  double last = -0.1;
  for (float hold : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    tone(with(sum, {{kHold, hold}}), 1000.0f, 0.0f);
    say("hold %g: a full tone is held %.1f dB", hold, desk.meter(0));
    EXPECT(hold == 0.0f ? desk.meter(0) == 0.0f : desk.meter(0) > last + 0.4f, label);
    last = desk.meter(0);
  }
}

// Slowly, and never in step on both sides of a stroke.
inline void test_hold_in_time() {
  const struct {
    float hz;
    int meter;
  } parts[3] = {{80.0f, 1}, {1000.0f, 2}, {9000.0f, 3}};
  double before = 0.0;
  for (const auto& part : parts) {
    start({{kPlace, 1.0f}});
    std::vector<float> x = sine(part.hz, 3.0f, kRate, 1.4f);
    for (size_t i = 48000; i < x.size(); ++i) x[i] = 0.0f;
    std::vector<float> held;
    for (size_t i = 0; i < x.size(); i += 48) {
      run(desk, std::vector<float>(x.begin() + i, x.begin() + i + 48));
      held.push_back(desk.meter(part.meter));
    }
    const float most = held[990];
    int in = 0, out = 1000;
    while (held[in] < 0.63f * most) ++in;
    while (held[out] > 0.37f * most) ++out;
    out -= 1000;
    say("%g Hz: held %.1f dB, there in %d ms and let go in %d", part.hz, most, in, out);
    EXPECT(most > 1.0f && in >= 5 && in <= 60 && out >= 80 && out <= 700 && out > 5 * in, label);
    EXPECT(before == 0.0 || in < before, "the higher the part the quicker its amplifier");
    before = in;
  }
}

inline void test_booth() {
  // Only the sum has it; it takes a quarter of a second and more, holds a few
  // dB and is slow to forget.
  const std::vector<float> loud = band_plays(4.0f, -4.0f);
  const auto end = [&](float place) {
    start({{kPlace, place}});
    const Stereo y = run(desk, loud);
    return db(rms(y.left, 144000) / rms(loud, 144000));
  };
  const double group = end(1.0f), sum = end(2.0f);
  say("a mix at -4 dBFS rms: a group brings it %.1f dB down, the sum %.1f", group, sum);
  EXPECT(sum < group - 0.8 && sum > group - 4.0, label);
  start({{kPlace, 2.0f}});
  std::vector<float> held;
  for (size_t i = 0; i < loud.size(); i += 480) {
    run(desk, std::vector<float>(loud.begin() + i, loud.begin() + i + 480));
    const float most = std::max({desk.meter(1), desk.meter(2), desk.meter(3)});
    held.push_back(desk.meter(0) - most);
  }
  say("the booth's own share: %.1f dB after 0.1 s, %.1f after 0.5 s, %.1f after 3.5 s", held[10], held[50], held[350]);
  EXPECT(held[10] < 0.35f * held[350] && held[350] > 0.8f && held[350] < 5.0f, label);
}

// A push brings up what is quiet by all of it and what is loud by less, with
// no dirt to speak of even with every knob up.
inline void test_push() {
  for (float place : {0.0f, 2.0f}) {
    double rises[2];
    int n = 0;
    for (float level : {-40.0f, -10.0f}) {
      const std::vector<float> x = band_plays(4.0f, level);
      start({{kPlace, place}, {kPush, 12.0f}});
      rises[n++] = db(rms(run(desk, x).left, 96000) / rms(x, 96000));
    }
    say("place %g, a push of 12 dB: a mix at -40 comes up %.1f dB, one at -10 by %.1f", place, rises[0], rises[1]);
    EXPECT(rises[0] > 11.5 && rises[1] < rises[0] - 2.0 && rises[1] > 2.0, label);
    double high;
    const Setting all = {{kPlace, place}, {kPush, 9.0f}, {kLows, 0.7f}, {kMiddle, 0.7f}, {kHighs, 0.7f}};
    const double low = dirt(all, -12.0f, &high);
    say("place %g, everything up by 6 and pushed by 9: a chord at -12 dBFS has dirt %.0f dB, over 3 kHz %.0f", place, low, high);
    EXPECT(low < -26.0 && high < -48.0, label);
  }
  // However hard, it never goes past its rail by more than the trace of the
  // way back from twice the rate.
  start({{kPlace, 2.0f}, {kPush, 12.0f}, {kLows, 1.0f}, {kMiddle, 1.0f}, {kHighs, 1.0f}, {kGain, 6.0f}});
  const double most = peak(run(desk, noise(1.0f, kRate, 1.0f)).left);
  say("noise at full level with all of it up peaks at %+.1f dBFS", db(most));
  EXPECT(db(most) < 17.0, label);
}

// One stroke at full level: its front passes, its body is held after it.
inline void test_stroke() {
  std::vector<float> x = silence(1.0f, kRate);
  for (size_t i = 4800; i < x.size(); ++i) {
    const double t = static_cast<double>(i - 4800) / kRate;
    x[i] = static_cast<float>(1.6 * std::exp(-t / 0.2) * std::sin(2.0 * kPi * 420.0 * t));
  }
  const auto part = [&](const std::vector<float>& y, double from, double to, size_t late) {
    return db(rms(y, 4800 + late + static_cast<size_t>(from * kRate), 4800 + late + static_cast<size_t>(to * kRate)));
  };
  for (float place : {0.0f, 2.0f}) {
    start({{kPlace, place}});
    const std::vector<float> y = run(desk, x).left;
    const double front = part(y, 0.0, 0.005, 31) - part(x, 0.0, 0.005, 0), body = part(y, 0.04, 0.12, 31) - part(x, 0.04, 0.12, 0);
    const double top = db(peak(y) / peak(x));
    say("place %g: a stroke's peak %.1f dB, its first 5 ms %.1f dB, its body %.1f dB", place, top, front, body);
    EXPECT(top > -2.5 && front > -1.6 && body < front - 0.8, label);
  }
}

// --- under a hand ------------------------------------------------------------------------------

// Every knob thrown from end to end and back while a low tone sounds, against
// the same tone with the knob standing at either end.
inline void test_clicks() {
  const std::vector<float> x = sine(110.0f, 1.0f, kRate, 0.35f);
  const Setting busy = {{kLows, 0.2f}, {kHighs, -0.2f}, {kGain, 4.0f}, {kPlace, 2.0f}};
  double worst = -200.0;
  for (int id = 0; id < kNumParams; ++id) {
    const float ends[2] = {kParamMin[id], kParamMax[id]};
    double still = 0.0;
    for (float value : ends) {
      start(with(busy, {{id, value}}));
      still = std::max(still, edge(run(desk, x).left, 24000, 48000));
    }
    start(with(busy, {{id, ends[0]}}));
    Stereo y = run(desk, std::vector<float>(x.begin(), x.begin() + 24000));
    for (int part = 0; part < 4; ++part) {
      desk.set_param(id, ends[1 - part % 2]);
      const auto from = x.begin() + 24000 + part * 6000;
      y = concat(y, run(desk, std::vector<float>(from, from + 6000)));
    }
    const double moved = edge(y.left, 24000, 48000), over = db(std::max(moved - still, 1.0e-9));
    worst = std::max(worst, over);
    std::snprintf(label, sizeof label, "control %d thrown end to end: %.0f dBFS over 5 kHz, %.0f standing still", id, db(moved), db(still));
    EXPECT(over < -58.0, label);
  }
  say("of %d controls thrown end to end the loudest adds %.0f dBFS over 5 kHz", static_cast<int>(kNumParams), worst);
}

// The moves this mixer is there for, as fast as a hand makes them: a drop and
// its return, all three together, the sweep across and back in half a second.
inline void test_hands() {
  const std::vector<float> x = sine(90.0f, 2.0f, kRate, 0.35f);
  const auto across = [](double t) { return static_cast<float>(std::sin(2.0 * kPi * 2.0 * t)); };
  const auto thrown = [](double t) { return std::fmod(t, 0.25) < 0.125 ? -1.0f : 0.0f; };
  for (int id : {kLows, kMiddle, kHighs, kSweep}) {
    for (bool jumps : {false, true}) {
      start({{kSweepPeak, 0.6f}});
      const Stereo y = jumps ? by_hand(x, id, thrown) : by_hand(x, id, across);
      const double heard = db(edge(y.left, 24000, 90000));
      say("control %d %s: %.0f dBFS over 5 kHz, peak %+.1f dB", id, jumps ? "thrown on and off" : "turned across and back", heard,
          db(peak(y.left, 24000) / 0.35));
      EXPECT(heard < -62.0 && peak(y.left, 24000) < 0.35 * 3.4, label);
    }
  }
  // Corners swept while their part is gone.
  for (int id : {kLowCorner, kHighCorner}) {
    start({{id == kLowCorner ? kLows : kHighs, -1.0f}});
    const float low = kParamMin[id], high = kParamMax[id];
    const Stereo y = by_hand(x, id, [&](double t) { return low * static_cast<float>(std::pow(high / low, 0.5 + 0.5 * std::sin(12.6 * t))); });
    say("control %d swept twice a second with its part gone: %.0f dBFS over 5 kHz", id, db(edge(y.left, 24000, 90000)));
    EXPECT(edge(y.left, 24000, 90000) < gain(-70.0f), label);
  }
  // A drop: the bass is gone within 40 ms and back within 40 ms.
  start({});
  const Stereo y = by_hand(x, kLows, [](double t) { return t > 0.7 && t < 1.2 ? -1.0f : 0.0f; });
  const auto at = [&](double t) { const size_t i = static_cast<size_t>(t * kRate); return db(peak(y.left, i, i + 540) / 0.35); };
  say("the lows thrown out: %.1f dB after 40 ms, back to %.1f dB 40 ms after they return", at(0.74), at(1.24));
  EXPECT(at(0.74) < -34.0 && std::fabs(at(1.24) - at(0.66)) < 0.5, label);
}

}  // namespace club_mixer_test
