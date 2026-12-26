#pragma once

// The two compressors of the Glue Desk: how far they hold and by what law, how
// soon, how they let go, and what that does to a mix.

#include <algorithm>

#include "glue_desk_measure.h"

namespace glue_desk_test {

inline const char* place_name(int place) { return place == 0 ? "channel" : place == 1 ? "group" : "sum"; }
inline Settings with(Settings base, const Settings& more) {
  base.insert(base.end(), more.begin(), more.end());
  return base;
}
// For tones so far under full scale that nothing but the compressor gives way.
inline Settings only_hold(int place, float threshold, float ratio, float attack, float release, float self) {
  return {{kPlace, place}, {kThreshold, threshold}, {kRatio, ratio}, {kAttack, attack}, {kRelease, release}, {kAuto, self}};
}
// A tone at `hz` with a louder stretch in it.
inline std::vector<float> burst(float hz, float seconds, double from, double to, float soft_db, float loud_db) {
  std::vector<float> x = sine(hz, seconds, kRate, 1.0f);
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = static_cast<double>(i) / kRate;
    x[i] *= gain(t >= from && t < to ? loud_db : soft_db);
  }
  return x;
}

inline void test_how_far_it_holds() {
  // Steady tones over a threshold of -30, by 5 and 10 dB more, at each ratio.
  for (int place = 0; place < 3; ++place) {
    double before = 0.0;
    for (float ratio : {2.0f, 4.0f, 10.0f}) {
      const Settings s = only_hold(place, -30.0f, ratio, 5.0f, 0.3f, 0.0f);
      const double under = gain_at(1000.0f, -44.0f, s), over = gain_at(1000.0f, -20.0f, s) - under;
      const double slope = 5.0 / (5.0 + gain_at(1000.0f, -21.0f, s) - gain_at(1000.0f, -26.0f, s));
      std::printf("%s at %.0f:1 holds a tone 10 dB over by %.1f dB; the ratio there is %.1f\n", place_name(place), ratio, -over, slope);
      EXPECT(over < before - 0.8, SAY("a higher ratio holds a %s further (%.1f dB after %.1f)", place_name(place), over, before));
      EXPECT(slope > 0.75 * ratio && slope < 2.6 * ratio, SAY("and by about its number (%.1f for %.0f)", slope, ratio));
      before = over;
    }
    EXPECT(std::fabs(gain_at(1000.0f, -44.0f, only_hold(place, -30.0f, 4.0f, 5.0f, 0.3f, 0.0f)) -
                     gain_at(1000.0f, -50.0f, only_hold(place, -30.0f, 4.0f, 5.0f, 0.3f, 0.0f))) < 0.05,
           "what lies under the threshold is not held");
  }
  // On the bus the ratio grows with what goes over.
  const Settings s = only_hold(2, -36.0f, 2.0f, 5.0f, 0.3f, 0.0f);
  const auto ratio = [&](float level) { return 3.0 / (3.0 + gain_at(1000.0f, level + 1.5f, s) - gain_at(1000.0f, level - 1.5f, s)); };
  const double first = ratio(-32.0f), then = ratio(-20.0f);
  EXPECT(then > first + 0.4, SAY("the bus leans first and stops in the end (%.1f:1, then %.1f:1)", first, then));

  // One gain for both sides: the loud one does not move the picture.
  const std::vector<float> loud = sine(300.0f, 1.0f, kRate, 0.5f), soft = sine(500.0f, 1.0f, kRate, 0.01f);
  for (int place = 0; place < 3; ++place) {
    for (const bool turned : {false, true}) {
      const Stereo y = through(turned ? Stereo{soft, loud} : Stereo{loud, soft}, only_hold(place, -24.0f, 4.0f, 5.0f, 0.3f, 0.0f));
      const double hard = db(tone_level(turned ? y.right : y.left, 300.0, kRate, 24000) / 0.5), light = db(tone_level(turned ? y.left : y.right, 500.0, kRate, 24000) / 0.01);
      EXPECT(desk().meter(0) < -6.0f && std::fabs(hard - light) < 0.6, SAY("both sides of a %s are held alike, the loud one on the %s (%.1f and %.1f dB)", place_name(place), turned ? "right" : "left", hard, light));
    }
  }
}

// Seconds from the start of a loud stretch until so much of the hold is there.
inline double time_to(const Pilot& pilot, double from, double limit, double whole, double part, bool rising) {
  for (double t = 0.0; t < limit; t += 0.0005) {
    const double now = pilot.down(from + t);
    if (rising ? now >= part * whole : now <= part * whole) return t;
  }
  return limit;
}

inline void test_how_soon() {
  // The knob ten times up is about ten times as long, at every place, and the
  // three places keep their order.
  double at_ten[3];
  for (int place = 0; place < 3; ++place) {
    double took[2];
    for (int i = 0; i < 2; ++i) {
      const float attack = i == 0 ? 10.0f : 40.0f;
      const Pilot pilot(burst(200.0f, 0.7f, 0.2, 0.7, -60.0f, -18.0f), only_hold(place, -28.0f, 4.0f, attack, 0.3f, 0.0f));
      took[i] = time_to(pilot, 0.2, 0.4, pilot.down(0.65), 0.63, true);
    }
    at_ten[place] = took[0];
    std::printf("%s: two thirds of the hold after %.1f ms with Attack at 10, %.1f at 40\n", place_name(place), 1000.0 * took[0], 1000.0 * took[1]);
    EXPECT(took[1] > 2.2 * took[0] && took[1] < 7.0 * took[0], SAY("Attack sets how soon a %s takes hold", place_name(place)));
  }
  EXPECT(at_ten[0] < at_ten[1] && at_ten[1] < at_ten[2], "a channel is the quickest and the sum the slowest");
  EXPECT(at_ten[2] > 0.004 && at_ten[2] < 0.02, SAY("the sum takes about what the knob says (%.1f ms for 10)", 1000.0 * at_ten[2]));

  // It grabs: the further over, the sooner it has turned down by the same dB.
  const auto first_three = [](float loud) {
    const Pilot pilot(burst(200.0f, 0.5f, 0.2, 0.5, -60.0f, loud), only_hold(0, -30.0f, 6.0f, 30.0f, 0.3f, 0.0f));
    return time_to(pilot, 0.2, 0.25, 3.0, 1.0, true);
  };
  const double near = first_three(-22.0f), far = first_three(-10.0f);
  EXPECT(far < 0.6 * near, SAY("a channel grabs: 3 dB in %.1f ms when far over, %.1f when near", 1000.0 * far, 1000.0 * near));
}

inline void test_how_it_lets_go() {
  // The time to lose half of the hold after a loud stretch.
  const auto half = [](int place, float release, float self, double length, float loud) {
    const Pilot pilot(burst(200.0f, static_cast<float>(0.2 + length + 2.5), 0.2, 0.2 + length, -70.0f, loud), only_hold(place, -30.0f, 4.0f, 5.0f, release, self));
    return time_to(pilot, 0.2 + length, 2.4, pilot.down(0.2 + length - 0.01), 0.5, false);
  };
  for (int place = 0; place < 3; ++place) {
    const double quick = half(place, 0.1f, 0.0f, 0.4, -16.0f), slow = half(place, 0.8f, 0.0f, 0.4, -16.0f);
    std::printf("%s: half of the hold is gone after %.0f ms with Release at 0.1 s, %.0f at 0.8\n", place_name(place), 1000.0 * quick, 1000.0 * slow);
    EXPECT(slow > 5.0 * quick && slow < 11.0 * quick, SAY("Release sets how soon a %s lets go", place_name(place)));
  }
  // A channel lets go in a straight line, so many dB in a second; a bus gives
  // the same share in the same time, however far it held.
  const double small = half(0, 0.6f, 0.0f, 0.5, -24.0f), large = half(0, 0.6f, 0.0f, 0.5, -8.0f);
  EXPECT(large > 2.0 * small, SAY("a channel lets a small hold go soon and a large one late (%.0f and %.0f ms)", 1000.0 * small, 1000.0 * large));
  const double bus_small = half(2, 0.6f, 0.0f, 0.5, -24.0f), bus_large = half(2, 0.6f, 0.0f, 0.5, -8.0f);
  EXPECT(bus_large < 1.35 * bus_small, SAY("a bus takes the same time for both (%.0f and %.0f ms)", 1000.0 * bus_small, 1000.0 * bus_large));

  // By itself: a stroke is let go at once and a long passage slowly.
  for (int place = 0; place < 3; place += 2) {
    const double stroke = half(place, 0.4f, 1.0f, 0.06, -12.0f), passage = half(place, 0.4f, 1.0f, 3.0, -12.0f);
    const double plain_stroke = half(place, 0.4f, 0.0f, 0.06, -12.0f), plain_passage = half(place, 0.4f, 0.0f, 3.0, -12.0f);
    std::printf("%s by itself: %.0f ms after a stroke and %.0f after a long passage; by the knob %.0f and %.0f\n", place_name(place),
                1000.0 * stroke, 1000.0 * passage, 1000.0 * plain_stroke, 1000.0 * plain_passage);
    EXPECT(stroke < 0.6 * plain_stroke && passage > 3.0 * stroke && plain_passage < 1.5 * plain_stroke, "Auto release tells a stroke from a passage");
  }
}

// The spread of a mix's level in tenths of a second, loud against soft, in dB.
inline double spread(const Stereo& x) {
  std::vector<double> levels;
  for (size_t at = 4800; at + 4800 <= x.size(); at += 1200) levels.push_back(db(std::hypot(rms(x.left, at, at + 4800), rms(x.right, at, at + 4800))));
  std::sort(levels.begin(), levels.end());
  return levels[levels.size() * 9 / 10] - levels[levels.size() / 10];
}

inline void test_it_makes_one_of_a_mix() {
  // The mix at home, and 10 dB over it.
  const auto play = [](float push, double* mean, double* most, Stereo* y) {
    prepare({{kPlace, 2}, {kGain, push}});
    const Stereo x = mix(-6.0f);
    *mean = *most = 0.0;
    int blocks = 0;
    for (size_t n = 0; n + 480 <= x.size(); n += 480, ++blocks) {
      const std::vector<float> l(x.left.begin() + n, x.left.begin() + n + 480), r(x.right.begin() + n, x.right.begin() + n + 480);
      const Stereo out = run(desk(), l, r);
      y->left.insert(y->left.end(), out.left.begin(), out.left.end());
      y->right.insert(y->right.end(), out.right.begin(), out.right.end());
      const double now = -desk().meter(0);
      *mean += now, *most = std::max(*most, now);
    }
    *mean /= blocks;
  };
  double mean, most, home_mean, home_most;
  Stereo home, pushed;
  play(0.0f, &home_mean, &home_most, &home);
  play(10.0f, &mean, &most, &pushed);
  const Stereo x = mix(-6.0f);
  std::printf("the sum holds a mix by %.1f dB on the average and %.1f at the most when it is 10 dB over home, %.1f and %.1f at home; its spread goes from %.1f to %.1f dB\n",
              mean, most, home_mean, home_most, spread(x), spread(pushed));
  EXPECT(home_mean < 0.3 && home_most < 1.5, "a mix at home is hardly held");
  EXPECT(mean > 1.0 && mean < 4.0 && most < 9.0, "10 dB over it the bus holds by one to four dB");
  EXPECT(spread(pushed) < spread(x) - 1.0, "loud and soft come nearer to each other");
  // What tells this desk from a wire: the body of a hot mix is held and
  // its fronts are not, so they stand further out, and the top opens meanwhile.
  const auto over = [](const Stereo& y, double hz) { return db(rms(filtered(filtered(y.left, hz, true), hz, true), 9600)); };
  const double opened = (over(pushed, 6000.0) - over(x, 6000.0)) - (db(rms(pushed.left, 9600)) - db(rms(x.left, 9600)));
  const double out = db(peak(pushed.left) / rms(pushed.left)) - db(peak(x.left) / rms(x.left));
  std::printf("told apart: at 10 dB over home the peaks of a mix stand %.1f dB further out, and what lies over 6 kHz gains %.1f dB on the rest\n", out, opened);
  EXPECT(out > 0.8 && out < 3.0, SAY("the fronts of a held mix stand out a little, and not too far (%.1f dB further)", out));
  EXPECT(opened > 0.2 && opened < 3.0, SAY("a pushed mix opens a little at the top (%.2f dB)", opened));

  // A slow front goes through, a quick one does not: the first 5 ms of a kick
  // on a held chord against what follows it.
  const auto front = [](float attack) {
    std::vector<float> stroke(48000, 0.0f);
    for (size_t i = 0; i < stroke.size(); ++i) {
      const double t = static_cast<double>(i) / kRate, beat = std::fmod(t, 0.5);
      stroke[i] = static_cast<float>(0.5 * std::exp(-6.0 * beat) * std::sin(2.0 * kPi * 180.0 * beat));
    }
    const std::vector<float> y = through(stroke, only_hold(2, -20.0f, 4.0f, attack, 0.1f, 0.0f));
    const size_t at = 24000 + kLate;
    return db(rms(y, at, at + 240) / rms(stroke, 24000, 24240)) - db(rms(y, at + 2400, at + 4800) / rms(stroke, 26400, 28800));
  };
  const double slow = front(20.0f), quick = front(0.3f);
  EXPECT(slow > quick + 2.0 && slow > 2.0, SAY("a front stands %.1f dB over its body with a slow attack, %.1f with a quick one", slow, quick));

  // A kick alone does not pull a whole mix down as it does a group.
  const auto by_low = [](int place) {
    return gain_at(1000.0f, -18.0f, only_hold(place, -28.0f, 4.0f, 5.0f, 0.2f, 0.0f)) - gain_at(45.0f, -18.0f, only_hold(place, -28.0f, 4.0f, 5.0f, 0.2f, 0.0f));
  };
  EXPECT(by_low(2) < by_low(1) - 1.0, SAY("the sum's detector hears less of the lows (%.1f dB less hold, %.1f in a group)", -by_low(2), -by_low(1)));
}

}  // namespace glue_desk_test
