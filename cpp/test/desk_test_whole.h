#pragma once

// What a whole desk does to the balance of a sound (kit/regions.h), measured on
// the desk itself: each thing is sent through it twice, once as it is and once
// with its circuit alone, and what lies between the two is told. Every desk is
// held to the same promises here: its four meters say what is done, no wave is
// bent by it, nothing clicks, and a mix keeps its loudness. What one desk does
// and another does not is in the test of that desk.

#include <initializer_list>
#include <utility>

#include "../kit/regions.h"
#include "support/test_kit.h"

namespace whole_desk {

using namespace testkit;
using Settings = std::vector<std::pair<int, float>>;

constexpr float kRate = 48000.0f;

template <typename Desk, typename Law>
class Whole {
 public:
  // `deep_by` is the first of the four meters; `still` keeps the desk from
  // wandering, for a tone that is to stand.
  Whole(Desk& desk, const char* name, int place, int gain, int deep_by, Settings still = {})
      : desk_(desk), name_(name), place_(place), gain_(gain), deep_by_(deep_by), still_(std::move(still)) {}

  Stereo through(const Stereo& x, int place, bool whole, const Settings& more = {}) {
    desk_.init(kRate);
    if (!whole) desk_.circuit_alone();
    for (const auto& [id, value] : still_) desk_.set_param(id, value);
    desk_.set_param(place_, static_cast<float>(place));
    for (const auto& [id, value] : more) desk_.set_param(id, value);
    return run(desk_, x.left, x.right);
  }

  // How much a standing tone is turned, in dB; `against` has it the other way
  // round on the right, so that it is only in what tells the sides apart.
  double turned(int place, float hz, float level, bool against = false, float seconds = 2.4f) {
    return turned(place, tone(hz, level, seconds, against), hz);
  }

  // How much more what tells the sides apart is turned at `hz` than what they
  // share, in dB, while something that has nothing to do with it plays at home.
  double wider(int place, float hz) {
    double is[2];
    for (const bool against : {false, true}) {
      Stereo x = tone(hz, -44.0f, 2.4f, against);
      const std::vector<float> plays = sine(700.0f, 2.4f, kRate, gain(-16.0f));
      for (size_t i = 0; i < x.size(); ++i) x.left[i] += plays[i], x.right[i] += plays[i];
      is[against] = turned(place, x, hz);
    }
    return is[1] - is[0];
  }

  // How much a tone that steps up from -42 dBFS to `level` is turned, in dB: in
  // the first 12 ms, and `later` seconds after.
  std::pair<double, double> step(int place, float hz, float level, float later = 0.6f) {
    Stereo x = tone(hz, level, 1.0f + later, false);
    const size_t at = static_cast<size_t>(0.8f * kRate), late = at + static_cast<size_t>(later * kRate), some = static_cast<size_t>(0.012f * kRate);
    for (size_t i = 0; i < at; ++i) x.left[i] *= gain(-42.0f - level), x.right[i] = x.left[i];
    const Stereo whole = through(x, place, true), alone = through(x, place, false);
    const auto between = [&](size_t from, size_t to) { return db(rms(whole.left, from, to) / rms(alone.left, from, to)); };
    const size_t begins = at + 64;
    return {between(begins, begins + some), between(late, late + 4 * some)};
  }

  // Hiss is each strip's own, and each place's and each side's: hisses that were
  // one would add up as one over a desk of forty strips. Of each hiss the steps
  // from sample to sample are compared, where its slow swings do not count, and
  // with the circuit alone, as a desk that is narrow draws both sides together.
  void hisses_by_itself(int strip, int hiss, float most) {
    const Stereo x = tone(400.0f, -60.0f, 1.5f, false);
    std::vector<std::vector<float>> all;
    for (int place = 0; place < 3; ++place) {
      for (const float number : {1.0f, 2.0f, 17.0f}) {
        const Stereo with = through(x, place, false, {{strip, number}, {hiss, most}});
        const Stereo bare = through(x, place, false, {{strip, number}});
        for (const auto side : {&Stereo::left, &Stereo::right}) {
          std::vector<float> steps;
          for (size_t i = 24000; i < x.size(); ++i) {
            const auto alone = [&](size_t at) { return (with.*side)[at] - (bare.*side)[at]; };
            steps.push_back(alone(i) - alone(i - 1));
          }
          all.push_back(steps);
        }
      }
    }
    double alike = 0.0, least = 1.0;
    for (size_t a = 0; a < all.size(); ++a) {
      least = std::min(least, rms(all[a]));
      for (size_t b = 0; b < a; ++b) {
        double both = 0.0;
        for (size_t i = 0; i < all[a].size(); ++i) both += static_cast<double>(all[a][i]) * all[b][i];
        alike = std::max(alike, std::fabs(both / all[a].size()) / (rms(all[a]) * rms(all[b])));
      }
    }
    say("%s, 18 hisses of strips, places and sides: two are alike by %.3f at the most", name_, alike);
    EXPECT(alike < 0.03 && least > 1.0e-7, label_);
  }

  void keeps_its_promises() {
    meters();
    bends_nothing();
    keeps_the_loudness();
    turns_without_a_click();
  }


 private:
  double turned(int place, const Stereo& x, float hz) {
    const size_t from = x.size() * 3 / 4;
    const double whole = tone_level(through(x, place, true).left, hz, kRate, from);
    return db(whole / tone_level(through(x, place, false).left, hz, kRate, from));
  }

  static float gain(float db_) { return livemix::kit::db_to_gain(db_); }

  static Stereo tone(float hz, float level, float seconds, bool against) {
    Stereo x{sine(hz, seconds, kRate, gain(level)), {}};
    x.right = x.left;
    if (against) for (float& v : x.right) v = -v;
    return x;
  }

  // The four meters, put together the way the regions lie, are what a tone gets.
  void meters() {
    for (int place = 0; place < 3; ++place) {
      for (const float hz : {45.0f, 260.0f, 1500.0f, 9000.0f}) {
        const double got = turned(place, hz, -18.0f);
        through(tone(hz, -18.0f, 2.4f, false), place, true);
        double re = 1.0, im = 0.0, under_re = 0.0, under_im = 0.0;
        const float corners[3] = {Law::kLowsHz, Law::kMiddleHz, Law::kHighsHz};
        for (int i = 0; i < 4; ++i) {
          double to_re = 1.0, to_im = 0.0;
          if (i < 3) {
            // The slopes as they are in steps of a sample.
            const double r = std::tan(kPi * hz / kRate) / std::tan(kPi * corners[i] / kRate);
            to_re = 1.0 / (1.0 + r * r), to_im = -r / (1.0 + r * r);
          }
          const double by = std::pow(10.0, desk_.meter(deep_by_ + i) / 20.0) - 1.0;
          re += by * (to_re - under_re), im += by * (to_im - under_im);
          under_re = to_re, under_im = to_im;
        }
        const double said = 10.0 * std::log10(re * re + im * im);
        say("%s place %d, %g Hz: turned by %+.2f dB, the meters say %+.2f", name_, place, hz, got, said);
        EXPECT(std::fabs(got - said) < 0.15, label_);
      }
    }
  }

  // A tone that stands gets no harmonic from it, low or high, soft or loud.
  void bends_nothing() {
    double most = -200.0;
    for (int place = 0; place < 3; ++place) {
      for (const float hz : {50.0f, 220.0f, 1000.0f}) {
        for (const float level : {-18.0f, 0.0f}) {
          const Stereo x = tone(hz, level, 2.4f, false);
          const Stereo whole = through(x, place, true), alone = through(x, place, false);
          for (const int n : {2, 3, 4, 5, 7}) {
            const size_t from = x.size() * 2 / 3;
            const double with = db(tone_level(whole.left, n * hz, kRate, from) / tone_level(whole.left, hz, kRate, from));
            const double without = db(tone_level(alone.left, n * hz, kRate, from) / tone_level(alone.left, hz, kRate, from));
            // It may turn a harmonic up against its tone, as it turns the balance.
            most = std::max(most, with);
            say("%s place %d, %g Hz at %g dBFS: harmonic %d at %.1f dB, %.1f from the circuit alone", name_, place, hz, level, n, with, without);
            EXPECT(with < std::max(without + 5.0, -92.0), label_);
          }
        }
      }
    }
  }

  // Strokes, a bass and two sides that differ, with a mean of -18 dBFS.
  static Stereo music() {
    constexpr float kSeconds = 4.0f;
    Stereo x{std::vector<float>(static_cast<size_t>(kSeconds * kRate)), {}};
    x.right = x.left;
    rng_state() = 2412u;
    double air_l = 0.0, air_r = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
      const double t = i / static_cast<double>(kRate), beat = std::fmod(t, 0.5), off = std::fmod(t + 0.5, 1.0);
      const double noise = white();
      double both = 0.8 * std::sin(2.0 * kPi * (50.0 * beat - 4.0 * std::exp(-30.0 * beat))) * std::exp(-9.0 * beat);
      both += 0.3 * noise * std::exp(-20.0 * off) + 0.3 * std::sin(2.0 * kPi * 65.0 * t) + 0.1 * std::sin(2.0 * kPi * 130.0 * t);
      double left = both, right = both;
      for (const double hz : {220.0, 330.0, 554.0, 880.0, 1760.0}) left += 0.05 * std::sin(2.0 * kPi * hz * t), right += 0.05 * std::sin(2.0 * kPi * 1.004 * hz * t);
      const double l = white(), r = white();
      left += 0.03 * (l - air_l), right += 0.03 * (r - air_r);
      air_l = l, air_r = r;
      x.left[i] = static_cast<float>(left), x.right[i] = static_cast<float>(right);
    }
    const float to = gain(-18.0f) / static_cast<float>(std::sqrt(0.5 * (rms(x.left) * rms(x.left) + rms(x.right) * rms(x.right))));
    for (size_t i = 0; i < x.size(); ++i) x.left[i] *= to, x.right[i] *= to;
    return x;
  }

  // How loud it is after its first second, in dB, with the deep lows counted
  // less, as an ear does.
  static double loud(const Stereo& s) {
    const double pole = 1.0 - std::exp(-2.0 * kPi * 100.0 / kRate);
    double sum = 0.0;
    for (const std::vector<float>* side : {&s.left, &s.right}) {
      double low = 0.0, under = 0.0;
      for (size_t i = 0; i < side->size(); ++i) {
        low += ((*side)[i] - low) * pole;
        const double high = (*side)[i] - low;
        under += (high - under) * pole;
        if (i > static_cast<size_t>(kRate)) sum += (high - under) * (high - under);
      }
    }
    return 10.0 * std::log10(sum);
  }

  // Through all three places in a row a mix is about as loud as it was.
  void keeps_the_loudness() {
    const Stereo x = music();
    for (const float push : {0.0f, 6.0f}) {
      Stereo whole = x, alone = x;
      for (int place = 0; place < 3; ++place) whole = through(whole, place, true, {{gain_, push}}), alone = through(alone, place, false, {{gain_, push}});
      const double of_whole = loud(whole) - loud(x), of_alone = loud(alone) - loud(x);
      say("%s, a mix through channel, group and sum at Gain %+g: %+.2f dB, %+.2f from the circuits alone", name_, push, of_whole, of_alone);
      std::printf("%s\n", label_);
      // A desk that leans on what is loud gives less of a push back.
      EXPECT(std::fabs(of_whole - of_alone) < (push > 0.0f ? 5.0 : 3.0), label_);
    }
  }

  // A turn of the place under a tone goes over and does not jump.
  void turns_without_a_click() {
    double worst[2] = {};
    for (const bool whole : {false, true}) {
      const Stereo x = tone(110.0f, -12.0f, 1.5f, false);
      desk_.init(kRate);
      if (!whole) desk_.circuit_alone();
      for (const auto& [id, value] : still_) desk_.set_param(id, value);
      std::vector<float> l;
      for (const float place : {0.0f, 2.0f, 1.0f}) {
        desk_.set_param(place_, place);
        const size_t from = l.size();
        const std::vector<float> part(x.left.begin() + from, x.left.begin() + from + 24000);
        const Stereo y = run(desk_, part, part);
        l.insert(l.end(), y.left.begin(), y.left.end());
      }
      // What a click has and a low tone has not: a third difference.
      for (size_t i = 12000; i + 3 < l.size(); ++i) worst[whole] = std::max(worst[whole], std::fabs(static_cast<double>(l[i + 3]) - 3.0 * l[i + 2] + 3.0 * l[i + 1] - l[i]));
    }
    say("%s, a turn of the place: %.1f dBFS of a click, %.1f from the circuit alone", name_, db(worst[1]), db(worst[0]));
    EXPECT(worst[1] < 1.5 * worst[0] + 3.0e-4, label_);
  }

  template <typename... Of>
  void say(const char* text, Of... of) {
    std::snprintf(label_, sizeof label_, text, of...);
  }

  Desk& desk_;
  const char* name_;
  int place_, gain_, deep_by_;
  Settings still_;
  char label_[240];
};

}  // namespace whole_desk
