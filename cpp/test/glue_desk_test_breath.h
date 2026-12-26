#pragma once

// How the Glue Desk moves a whole mix, beat by beat, and what it is like after
// a silence: that it breathes and does not pump, that a push is given back,
// that nothing leaps out while a drive falls, that it wakes as it began, and
// whose noise its hiss is.

#include <tuple>

#include "glue_desk_test_holds.h"

namespace glue_desk_test {

// By how many dB the whole sinks and comes back within a beat: the middle one
// of the beats of eight seconds, by the desk's own readings, from the third
// second on.
inline double breath(const Settings& settings) {
  const Stereo x = mix(-6.0f);
  prepare(settings);
  std::vector<double> beats;
  for (int turn = 0; turn < 4; ++turn) {
    for (size_t beat = 0; beat < 4; ++beat) {
      double least = 99.0, most = -99.0;
      for (size_t n = beat * 24000; n < (beat + 1) * 24000; n += 240) {
        run(desk(), std::vector<float>(x.left.begin() + n, x.left.begin() + n + 240), std::vector<float>(x.right.begin() + n, x.right.begin() + n + 240));
        const double now = desk().meter(1) - desk().meter(0);
        least = std::min(least, now), most = std::max(most, now);
      }
      if (turn > 0) beats.push_back(most - least);
    }
  }
  std::sort(beats.begin(), beats.end());
  return beats[beats.size() / 2];
}

inline void test_it_does_not_pump() {
  for (int place = 1; place < 3; ++place) {
    const double rest = breath({{kPlace, place}, {kGain, 10}});
    const double knob = breath({{kPlace, place}, {kGain, 10}, {kThreshold, -14}, {kAuto, 0}}), self = breath({{kPlace, place}, {kGain, 10}, {kThreshold, -14}, {kAuto, 1}});
    std::printf("%s: a mix 10 dB over home sinks and comes back by %.1f dB in a beat; held hard by %.1f with Auto release at none and %.1f with all of it\n",
                place_name(place), rest, knob, self);
    EXPECT(rest > 0.4 && rest < 3.5, SAY("a pushed mix breathes in a %s and does not pump (%.1f dB in a beat)", place_name(place), rest));
    EXPECT(self < 0.72 * knob, SAY("Auto release steadies a %s (%.1f dB in a beat after %.1f)", place_name(place), self, knob));
  }
}

inline void test_gain_is_given_back() {
  const Stereo x = mix(-6.0f);
  for (int place = 0; place < 3; ++place) {
    const auto level = [&](float gain, float amount) { return db(rms(through(x, {{kPlace, place}, {kGain, gain}, {kAmount, amount}}).left) / rms(x.left)); };
    const double home = level(0.0f, 1.0f), pushed = level(12.0f, 1.0f), hotter = level(12.0f, 2.0f);
    EXPECT(std::fabs(home) < 0.6 && std::fabs(pushed) < 2.2 && std::fabs(hotter) < 3.5,
           SAY("a push is given back in a %s (%.1f dB at home, %.1f pushed by 12, %.1f with Amount up as well)", place_name(place), home, pushed, hotter));
  }
}

// A stroke with a sharp front on a ringing body, twice a second.
inline void test_the_shortest_attack_flattens() {
  std::vector<float> x(96000, 0.0f);
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = std::fmod(static_cast<double>(i) / kRate, 0.5);
    x[i] = static_cast<float>(0.8 * std::exp(-9.0 * t) * std::sin(2.0 * kPi * 160.0 * t));
  }
  for (int place = 0; place < 3; ++place) {
    const auto top = [&](float attack) { return db(peak(through(x, only_hold(place, -20.0f, 8.0f, attack, 0.1f, 0.0f)), 48000)); };
    const double quick = top(0.3f), slow = top(40.0f);
    EXPECT(quick < slow - 6.0, SAY("the shortest attack flattens a stroke in a %s (its peak at %.1f dBFS, %.1f with the longest)", place_name(place), quick, slow));
    EXPECT(quick < -5.4, SAY("and little of its front goes by (%.1f dBFS)", quick));
  }
}

// 40 Hz at +6 dBFS, and the drive goes: nothing that was stored comes out.
inline void test_a_drive_that_falls() {
  const std::vector<float> x = sine(40.0f, 1.5f, kRate, 2.0f);
  double worst = -99.0;
  for (int place = 0; place < 3; ++place) {
    for (const auto& [id, from, to] : {std::tuple<int, float, float>{kGain, 24.0f, 0.0f}, {kGain, 24.0f, -12.0f}, {kAmount, 2.0f, 0.0f}, {kAmount, 1.0f, 0.05f}}) {
      const double before = peak(through(x, {{kPlace, place}, {id, from}}), 48000), after = peak(through(x, {{kPlace, place}, {id, to}}), 48000);
      for (float seconds : {0.0f, 0.005f, 0.05f}) {
        prepare({{kPlace, place}, {id, from}});
        double most = 0.0;
        for (size_t n = 0; n < x.size(); n += 32) {
          const float way = n < 48000 ? 0.0f : seconds == 0.0f ? 1.0f : std::min(1.0f, static_cast<float>(n - 48000) / (seconds * kRate));
          if (n >= 48000) desk().set_param(id, from + (to - from) * way);
          const double now = peak(run(desk(), std::vector<float>(x.begin() + n, x.begin() + n + 32)).left);
          if (n >= 47000) most = std::max(most, now);
        }
        worst = std::max(worst, db(most / std::max(before, after)));
      }
    }
  }
  EXPECT(worst < 0.5, SAY("a drive that falls under a loud low note lets nothing out (%.2f dB over where it stands)", worst));
}

// After a silence, however long, the first sound is what the first of all was.
inline void test_it_wakes_as_it_began() {
  const Stereo x = mix(-3.0f);
  for (int place = 0; place < 3; ++place) {
    prepare({{kPlace, place}, {kGain, 9}, {kMakeup, 4}, {kThreshold, -20}});
    const Stereo first = run(desk(), x.left, x.right);
    render(desk(), 20.0f, kRate);
    EXPECT(desk().asleep() && desk().meter(0) == 0.0f, "it is at rest");
    const Stereo again = run(desk(), x.left, x.right);
    EXPECT(first.left == again.left && first.right == again.right, SAY("a %s wakes as it began, to the last bit", place_name(place)));
  }
}

inline void test_hiss_is_each_strips_own() {
  const std::vector<float> x = sine(100.0f, 1.0f, kRate, 1.0e-6f);
  std::vector<std::vector<float>> all;
  for (const auto& [place, strip] : {std::pair<int, int>{0, 1}, {0, 2}, {0, 32}, {1, 1}, {2, 1}}) {
    const Stereo y = through(Stereo{x, x}, {{kHiss, 1}, {kPlace, place}, {kStrip, strip}});
    all.push_back(y.left), all.push_back(y.right);
  }
  double most = 0.0;
  for (size_t a = 0; a < all.size(); ++a) {
    for (size_t b = 0; b < a; ++b) {
      double both = 0.0, one = 0.0, other = 0.0;
      for (size_t i = 9600; i < x.size(); ++i) both += all[a][i] * all[b][i], one += all[a][i] * all[a][i], other += all[b][i] * all[b][i];
      most = std::max(most, std::fabs(both) / std::sqrt(one * other));
    }
  }
  EXPECT(most < 0.04, SAY("no two of ten noises, by strip, place and side, are alike (%.3f at the most)", most));
  // Turned while it sounds, a strip takes the noise of its new number.
  prepare({{kHiss, 1}});
  run(desk(), x);
  desk().set_param(kStrip, 2.0f);
  const Stereo turned = run(desk(), x);
  EXPECT(std::fabs(db(rms(turned.left, 9600) / rms(all[0], 9600))) < 0.5, "and it is as loud as the one before");
}

}  // namespace glue_desk_test
