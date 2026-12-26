#pragma once

// How smoothly the desk bends. Pushed, it is to give way slowly and as a
// whole, and the wave itself is to lose little: the harmonics by order, what
// two high tones make between them, what a chord gets that was not in it, what
// folds back, and which part of what is held is the slow hand's.

#include "iron_desk_measure.h"

namespace iron_desk_test {

inline const char* place_name(int place) { return place == 0 ? "channel" : place == 1 ? "group" : "sum"; }

// The most of the second, third, fifth and seventh harmonic, in dB under the
// tone, at the desk's defaults. Under 100 Hz the core counts, not the pair.
inline void test_harmonics_fall_away() {
  struct Row {
    float level, second, third, fifth, seventh;
  };
  const Row rows[3] = {{-18, -46, -70, -92, -100}, {-6, -38, -50, -72, -88}, {0, -32, -36, -55, -68}};
  for (int place = 0; place < 3; ++place) {
    for (const Row& row : rows) {
      double most[4] = {-200, -200, -200, -200};
      for (float hz : {60.0f, 200.0f, 1000.0f, 3000.0f}) {
        const std::vector<float> y = through(sine(hz, hz < 100.0f ? 1.2f : 0.4f, kRate, gain(row.level)), {{kPlace, place}});
        const double tone = tone_level(y, hz, kRate, y.size() / 2);
        const int orders[4] = {2, 3, 5, 7};
        for (int i = 0; i < 4; ++i) {
          if (orders[i] * hz < 20000.0f) most[i] = std::max(most[i], db(tone_level(y, orders[i] * hz, kRate, y.size() / 2) / tone));
        }
      }
      std::snprintf(label, sizeof label, "%s at %.0f dBFS bends in low orders: second %.0f, third %.0f, fifth %.0f, seventh %.0f dB",
                    place_name(place), row.level, most[0], most[1], most[2], most[3]);
      if (row.level == 0.0f) std::printf("%s\n", label);
      EXPECT(most[0] < row.second && most[1] < row.third && most[2] < row.fifth && most[3] < row.seventh, label);
    }
  }
  // Pushed on, it gets there step by step: no level at which it breaks.
  double before = harmonic(200.0f, -18.0f, 3, {{kPlace, 2}, {kGain, 4}});
  for (float push = 8.0f; push <= 24.0f; push += 4.0f) {
    const double third = harmonic(200.0f, -18.0f, 3, {{kPlace, 2}, {kGain, push}});
    std::snprintf(label, sizeof label, "4 dB more gain is a step and not a stair (third from %.1f to %.1f dB)", before, third);
    EXPECT(third - before < 13.0 && third < -34.0, label);
    before = third;
  }
}

inline void test_the_top_stays_clean() {
  for (int place = 0; place < 3; ++place) {
    std::vector<float> x = sine(5000.0f, 0.5f, kRate, 0.5f);
    const std::vector<float> other = sine(6000.0f, 0.5f, kRate, 0.5f);
    for (size_t i = 0; i < x.size(); ++i) x[i] += other[i];
    const std::vector<float> y = through(x, {{kPlace, place}});
    const auto at = [&](double hz) { return db(tone_level(y, hz, kRate, 12000) / tone_level(y, 5000.0, kRate, 12000)); };
    const double third = std::max(at(4000.0), at(7000.0));
    std::snprintf(label, sizeof label, "two high tones make next to nothing in a %s: %.0f dB under them, %.0f beside", place_name(place), at(1000.0), third);
    EXPECT(at(1000.0) < -56.0 && third < -70.0, label);
    // Nothing folds back.
    for (float hz : {9000.0f, 13000.0f}) {
      const std::vector<float> z = through(sine(hz, 0.5f, kRate, 1.0f), {{kPlace, place}});
      double worst = 0.0;
      for (double under = 250.0; under < hz - 200.0; under += 250.0) worst = std::max(worst, tone_level(z, under, kRate, 12000));
      std::snprintf(label, sizeof label, "nothing lies under a loud %.0f Hz tone in a %s (%.0f dB)", hz, place_name(place), db(worst));
      EXPECT(db(worst) < -80.0, label);
    }
  }
}

// Four notes with their partials, at an effective level; what comes out that
// is none of them, in dB under the whole: in all, and over 3 kHz.
inline void chord_dirt(float level, const Settings& settings, double* all, double* top) {
  const int notes[4] = {98, 147, 233, 349};
  std::vector<int> tones;
  std::vector<float> x(96000, 0.0f);
  for (int note : notes) {
    for (int k = 1; k <= 12; ++k) {
      tones.push_back(note * k);
      for (size_t i = 0; i < x.size(); ++i) {
        x[i] += static_cast<float>(std::sin(2.0 * kPi * std::fmod(note * k * static_cast<double>(i) / kRate, 1.0) + 2.4 * note * k) / std::pow(k, 1.3));
      }
    }
  }
  const float scale = gain(level) / static_cast<float>(rms(x, 0, 48000));
  for (float& v : x) v *= scale;
  std::vector<float> y = through(x, settings);
  y.erase(y.begin(), y.begin() + 48000);  // one second, a whole number of turns of each
  const double whole = rms(y);
  for (int hz : tones) {
    double c = 0.0, s = 0.0;
    for (size_t i = 0; i < y.size(); ++i) {
      const double a = 2.0 * kPi * std::fmod(static_cast<double>(hz) * i / kRate, 1.0);
      c += y[i] * std::cos(a), s += y[i] * std::sin(a);
    }
    c *= 2.0 / y.size(), s *= 2.0 / y.size();
    for (size_t i = 0; i < y.size(); ++i) {
      const double a = 2.0 * kPi * std::fmod(static_cast<double>(hz) * i / kRate, 1.0);
      y[i] -= static_cast<float>(c * std::cos(a) + s * std::sin(a));
    }
  }
  *all = db(rms(y) / whole);
  *top = db(rms(filtered(filtered(y, 3000.0, true), 3000.0, true), 4800) / whole);
}

inline void test_a_chord_stays_a_chord() {
  const float levels[3] = {-18.0f, -12.0f, -8.0f};
  const double most[3] = {-46.0, -38.0, -32.0};
  double pushed[3], top_pushed = 0.0;
  for (int place = 0; place < 3; ++place) {
    double all, top;
    for (int i = 0; i < 3; ++i) {
      chord_dirt(levels[i], {{kPlace, place}}, &all, &top);
      std::snprintf(label, sizeof label, "a chord at %.0f dBFS in a %s: dirt at %.0f dB, over 3 kHz at %.0f", levels[i], place_name(place), all, top);
      if (i == 1) std::printf("%s\n", label);
      EXPECT(all < most[i] && top < most[i] - 20.0, label);
    }
    chord_dirt(-12.0f, {{kPlace, place}, {kGain, 8}}, &pushed[place], &top);
    if (place == 0) top_pushed = top;
  }
  std::snprintf(label, sizeof label, "group and sum bend less than a channel (%.0f and %.0f against %.0f dB)", pushed[1], pushed[2], pushed[0]);
  std::printf("%s when pushed by 8 dB\n", label);
  EXPECT(pushed[0] < -32.0 && top_pushed < -55.0, "a chord into a pushed channel stays a chord");
  EXPECT(pushed[1] < pushed[0] - 1.0 && pushed[2] < pushed[0] - 2.0, label);
}

// A tone that is far too soft and too high to be bent tells the slow hand's
// part of what a loud note loses.
inline void test_it_gives_way_before_it_bends() {
  std::vector<float> x = sine(200.0f, 2.0f, kRate, 1.0f);
  const std::vector<float> small = sine(7000.0f, 2.0f, kRate, 0.003f);
  for (size_t i = 0; i < x.size(); ++i) x[i] = (i < 48000 ? x[i] : 0.0f) + small[i];
  const std::vector<float> y = through(x, {{kGain, 4}});
  const double rest = db(tone_level(through(small, {{kGain, 4}}), 7000.0, kRate, 48000));
  const auto held = [&](double seconds) {
    const size_t at = static_cast<size_t>(seconds * kRate);
    return db(tone_level(std::vector<float>(y.begin() + at, y.begin() + at + 480), 7000.0, kRate, 0)) - rest;
  };
  const double whole = db(tone_level(std::vector<float>(y.begin(), y.begin() + 48000), 200.0, kRate, 24000)), slow = held(0.8);
  std::printf("a loud note at 200 Hz is held by %.1f dB, %.1f of them slowly; %.1f over the first 10 ms, %.1f after 5 ms, and %.1f is left 0.1 s after it, %.1f after 0.6 s\n",
              -whole, -slow, -held(0.001), -held(0.005), -held(1.1), -held(1.6));
  EXPECT(whole < -2.0 && slow < 0.66 * whole, "two thirds of what is held go slowly and not by the wave");
  EXPECT(held(0.001) > 0.6 * slow && held(1.1) < 0.4 * slow && held(1.6) > 0.25 * slow, "it takes some milliseconds and comes back in some tenths of a second");
}

}  // namespace iron_desk_test
