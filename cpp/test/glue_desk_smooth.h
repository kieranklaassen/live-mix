#pragma once

// How smoothly the desk bends. Pushed, it is to give way slowly and as a
// whole, and the wave itself is to lose little: the harmonics by order, what
// two high tones make between them, what a chord gets that was not in it, what
// folds back, and which part of what is held is the slow hand's.

#include "glue_desk_test_holds.h"

namespace glue_desk_test {

// The most of the second, third, fifth and seventh harmonic, in dB under the
// tone, at the desk's defaults. Under 100 Hz the compressor's own
// ripple counts, not the amplifier.
inline void test_harmonics_fall_away() {
  struct Row {
    float level, second, third, fifth, seventh;
  };
  const Row rows[3] = {{-18, -46, -70, -95, -110}, {-6, -38, -50, -72, -88}, {0, -32, -36, -55, -70}};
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
  double before = std::max(-70.0, harmonic(200.0f, -18.0f, 3, {{kPlace, 2}, {kGain, 4}}));
  for (float push = 8.0f; push <= 24.0f; push += 4.0f) {
    const double third = std::max(-70.0, harmonic(200.0f, -18.0f, 3, {{kPlace, 2}, {kGain, push}}));
    std::snprintf(label, sizeof label, "4 dB more gain is a step and not a stair (third from %.1f to %.1f dB)", before, third);
    // Turned right up it may roar.
    EXPECT(third - before < 13.0 && third < (push < 18.0f ? -34.0 : -30.0), label);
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
    EXPECT(at(1000.0) < -56.0 && third < -60.0, label);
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

// The line gives its highs back after the bend, so what a push makes of a
// 2 kHz tone comes out duller than it was made.
inline void test_a_push_stays_dull() {
  for (int place : {0, 2}) {
    const double third = harmonic(2000.0f, 0.0f, 3, {{kPlace, place}, {kGain, 14.0f}});
    EXPECT(third < (place == 0 ? -35.0 : -38.5), SAY("a pushed 2 kHz tone keeps its third down in a %s (%.1f dB)", place_name(place), third));
  }
}

// Four notes with their partials, at an effective level; what comes out that
// is none of them, in dB under the whole: in all, and over 3 kHz.
inline void chord_dirt(float level, const Settings& settings, double* all, double* top) {
  const int notes[4] = {98, 147, 233, 349};
  std::vector<int> tones;
  std::vector<float> x(4 * 48000, 0.0f);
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
  // The last second, a whole number of turns of each: by then the slow stores
  // stand, and what is left is what bends.
  y.erase(y.begin(), y.end() - 48000);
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
  const double most[3] = {-46.0, -38.0, -30.0};
  for (int place = 0; place < 3; ++place) {
    double all, top;
    for (int i = 0; i < 3; ++i) {
      chord_dirt(levels[i], {{kPlace, place}}, &all, &top);
      std::snprintf(label, sizeof label, "a chord at %.0f dBFS in a %s: dirt at %.0f dB, over 3 kHz at %.0f", levels[i], place_name(place), all, top);
      if (i == 1) std::printf("%s\n", label);
      EXPECT(all < most[i] && top < most[i] - 20.0, label);
    }
    // Gain 8 dB up and the chord 8 dB down is as loud in the desk, and may
    // bend 6 dB more.
    for (int i = 1; i < 3; ++i) {
      chord_dirt(levels[i] - 8.0f, {{kPlace, place}, {kGain, 8}}, &all, &top);
      std::snprintf(label, sizeof label, "with 8 dB of gain a chord at %.0f dBFS in a %s: dirt at %.0f dB, over 3 kHz at %.0f", levels[i] - 8.0f, place_name(place), all, top);
      EXPECT(all < most[i] + 6.0 && top < most[i] - 14.0, label);
    }
  }
}

}  // namespace glue_desk_test
