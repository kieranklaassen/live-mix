#pragma once

// What the desk is for: a whole mix comes out warmer and rounder than it went
// in, more so when it is pushed, and not merely louder or cleaner. And what is
// left of the level when knobs are turned up.

#include "iron_desk_measure.h"

namespace iron_desk_test {

// By how much the balance of a mix moves: lows and top against the middle.
struct Tilt {
  double lows, top, crest, level;
};
inline Tilt tilt_of(const Stereo& x, const Stereo& y) {
  const auto change = [&](double low, double high) { return band(y.left, low, high) - band(x.left, low, high); };
  const double middle = change(200.0, 2000.0);
  const auto crest = [](const Stereo& s) { return db(peak(s.left) / rms(s.left)); };
  return {change(30.0, 90.0) - middle, change(6000.0, 16000.0) - middle, crest(y) - crest(x), db(rms(y.left) / rms(x.left))};
}

inline void test_a_mix_gets_warmer() {
  const Stereo x = mix(-3.0f);
  Tilt home[3], pushed[3];
  for (int place = 0; place < 3; ++place) {
    home[place] = tilt_of(x, through(x, {{kPlace, place}}));
    pushed[place] = tilt_of(x, through(x, {{kPlace, place}, {kGain, 8}}));
    std::printf("a mix in place %d: lows %+.2f, top %+.2f, crest %+.2f, level %+.2f dB; and 8 dB hotter %+.2f, %+.2f, %+.2f, %+.2f\n", place,
                home[place].lows, home[place].top, home[place].crest, home[place].level, pushed[place].lows, pushed[place].top,
                pushed[place].crest, pushed[place].level);
    std::snprintf(label, sizeof label, "place %d takes a little of the top of a mix, and more when pushed (%.2f and %.2f dB)", place,
                  home[place].top, pushed[place].top);
    EXPECT(home[place].top < -0.2 && home[place].top > -1.5 && pushed[place].top < home[place].top - 0.6 && pushed[place].top > -5.0, label);
    std::snprintf(label, sizeof label, "and its strokes stand out no more than before (%.2f and %.2f dB)", home[place].crest, pushed[place].crest);
    EXPECT(home[place].crest < 0.25 && pushed[place].crest < 0.6, label);
  }
  EXPECT(pushed[2].lows > home[2].lows + 0.6, "a sum that is pushed gives more lows");
  EXPECT(pushed[2].crest < -0.5, "and rounds the whole");
}

inline void test_gain_keeps_the_loudness() {
  const Stereo x = mix(-9.0f);
  for (int place = 0; place < 3; ++place) {
    double at[5] = {};
    int next = 0;
    for (float g : {-6.0f, 6.0f, 12.0f, 18.0f, 24.0f}) {
      const double level = tilt_of(x, through(x, {{kPlace, place}, {kGain, g}})).level;
      std::snprintf(label, sizeof label, "gain %.0f leaves a mix as loud as it was, within a few dB (%.1f in place %d)", g, level, place);
      EXPECT(level < 2.5 && level > -2.5, label);
      at[next++] = level;
    }
    std::printf("a mix in place %d with gain at -6, 6, 12, 18 and 24: %+.2f, %+.2f, %+.2f, %+.2f and %+.2f dB\n", place, at[0], at[1], at[2], at[3], at[4]);
  }
}

// A loud, high front is let down within some milliseconds, by gain.
inline void test_a_sharp_front_turns_soft() {
  std::vector<float> x = sine(9000.0f, 0.3f, kRate, 1.0f);
  const std::vector<float> y = through(x, {{kGain, 6}}), soft = through(sine(9000.0f, 0.3f, kRate, 0.01f), {{kGain, 6}});
  const double first = db(rms(y, kLate + 240, kLate + 480) / rms(soft, kLate + 240, kLate + 480)) - 40.0;
  std::snprintf(label, sizeof label, "a loud front at 9 kHz loses %.1f dB in its first 5 ms", -first);
  EXPECT(first < -1.5 && first > -6.0, label);
}

inline void test_low_cut_spares_the_iron() {
  const auto third = [](float at) {
    const std::vector<float> y = through(sine(40.0f, 1.2f, kRate, 1.0f), {{kLowCut, at}, {kGain, 6}});
    return db(tone_level(y, 120.0, kRate, y.size() / 2));
  };
  const double without = third(0.0f), with = third(2.0f);
  std::snprintf(label, sizeof label, "what is cut away no longer fills the iron (its third harmonic at %.0f dBFS, %.0f without the cut)", with, without);
  EXPECT(with < without - 20.0, label);
}

// Full noise, and one knob after the other at each of its ends.
inline void test_no_knob_runs_away() {
  const std::vector<float> x = noise(0.5f, kRate, 1.0f);
  EXPECT(peak(through(x, {})) < 1.2, "full noise stays full noise at home");
  for (int id = 0; id < kNumParams; ++id) {
    for (float value : {kParamMin[id], kParamMax[id]}) {
      const double most = peak(through(x, {{id, value}}));
      std::snprintf(label, sizeof label, "control %d at %.1f leaves full noise at a peak of %.2f", id, value, most);
      EXPECT(most < (id == kOutput ? 4.6 : id == kMiddle || id == kHigh ? 3.6 : 1.6), label);
    }
  }
}

}  // namespace iron_desk_test
