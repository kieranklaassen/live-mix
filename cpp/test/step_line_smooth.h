#pragma once
// How smooth Step Line is: what its bends do to a sine at three levels, what a
// held note does by itself, and that no two joins of a line are the same.
#include "step_line_measure.h"

// A sine through all that bends in the voice, the filter open or squelching.
static void it_gives_way_before_it_bends() {
  using namespace livemix::step_line_parts;
  static GentleStage mixer, last;
  static livemix::kit::BitingPole filter;
  const float rate = 96000.0f;
  struct Limit {
    float level;
    double second, third, fifth, seventh;
  };
  const Limit limits[] = {{-18, -46, -70, -95, -110}, {-6, -37, -50, -72, -88}, {0, -32, -36, -55, -70}};
  for (int squelch = 0; squelch < 2; ++squelch) {
    for (float f : {60.0f, 200.0f, 1000.0f}) {
      double third[3];
      for (int i = 0; i < 3; ++i) {
        const Limit& l = limits[i];
        const float in = livemix::kit::db_to_gain(l.level);
        mixer.init_mixer(rate);
        last.init_last(rate);
        filter.prepare(rate, 16);
        filter.set(squelch ? 2000.0f : 20000.0f, squelch ? 0.54f : 0.0f);
        auto x = sine(f, 1.2f, rate, in);
        for (float& v : x) v = last.process(filter.process(mixer.process(v) * kIntoFilter));
        const size_t a = at(0.6, rate);
        const double first = tone_level(x, f, rate, a);
        auto under = [&](int n) { return db(tone_level(x, n * f, rate, a) / first); };
        third[i] = under(3);
        std::printf("  %4.0f Hz at %3.0f%s: second %.0f, third %.0f, fifth %.0f, seventh %.0f dB\n", f, l.level,
                    squelch ? ", squelching" : "", under(2), third[i], under(5), under(7));
        EXPECT(under(2) < l.second && third[i] < l.third && under(5) < l.fifth && under(7) < l.seventh,
               "what a sine gets is under the limits of a smooth circuit");
        if (i == 2 && f < 100.0f) {
          EXPECT(db(first / in / kIntoFilter) < -4.0, "it gives way");
          EXPECT(under(2) > third[i] + 8.0 && under(2) > -45.0, "the octave is the first thing it adds");
        }
      }
      EXPECT((third[2] - third[1]) / 6.0 < 2.3 && (third[1] - third[0]) / 12.0 < 2.3, "with no stair on the way");
    }
  }
}

// How the second harmonic of a pulse goes in twentieths of a second.
static std::vector<float> second_over_first(float by) {
  plain({{p::kSaw, 0.0f}, {p::kPulse, 1.0f}, {p::kWidth, 0.7f}, {p::kWidthBy, by}, {p::kRate, 30.0f},
         {p::kSustain, 0.0f}, {p::kDecay, 3.0f}});
  const float f = key_hz(69);
  device.note_on(1, f, 0.7f);
  play(0.1f);
  auto x = play(3.0f);
  std::vector<float> out;
  for (size_t i = 0; i + 1600 < x.size(); i += 800) {
    out.push_back(static_cast<float>(db(tone_level(x, 2 * f, kRate, i, i + 1600) / tone_level(x, f, kRate, i, i + 1600))));
  }
  return out;
}
static void the_pulse_is_moved_by_what_it_says() {
  auto hand = second_over_first(0.0f), envelope = second_over_first(1.0f), wave = second_over_first(2.0f);
  auto reach = [](const std::vector<float>& x) {
    return *std::max_element(x.begin(), x.end()) - *std::min_element(x.begin(), x.end());
  };
  std::printf("  the pulse's second harmonic moves by %.1f dB by hand, %.1f by envelope, %.1f by the slow wave\n",
              reach(hand), reach(envelope), reach(wave));
  EXPECT(reach(hand) < 0.5, "by hand the width stands");
  EXPECT(envelope.front() > envelope.back() + 6.0f, "with the envelope the pulse widens as the note falls");
  EXPECT(reach(wave) > 6.0, "the slow wave moves it");
  const float mean_of = static_cast<float>(mean(wave));
  for (float& v : wave) v -= mean_of;
  EXPECT_NEAR(dominant_frequency(wave, 60.0, 0.8, 5.0), 2.0, 0.12, "once a step");
}

static void a_held_note_has_a_shape() {
  setup({});
  device.note_on(1, key_hz(50), 0.7f);
  auto x = play(14.0f);
  auto level = [&](double from, double to, double& least, double& most) {
    least = 200.0, most = -200.0;
    for (double t = from; t + 0.2 < to; t += 0.2) {
      const double l = db(rms(x, at(t), at(t + 0.2)));
      least = std::min(least, l), most = std::max(most, l);
    }
  };
  double least, most, low, high;
  level(0.2, 3.0, least, most);
  level(4.0, 14.0, low, high);
  std::printf("  a held note goes over %.1f dB in three seconds, and over %.1f in the ten after\n", most - least, high - low);
  EXPECT(most - least > 4.0 && most - least < 9.0, "a slow note grows and gives way");
  EXPECT(high - low > 1.5 && high - low < 7.0, "and a very long one goes on breathing");
}

// The same two keys joined again and again: how long the pitch is on its way.
static void no_two_joins_are_alike() {
  for (int row = 0; row < 2; ++row) {
    plain({{p::kGlide, 0.3f}, {p::kPlay, row ? 1.0f : 0.0f}, {p::kRow, 11.0f}, {p::kRate, 180.0f}});
    std::vector<double> gone;
    if (row) device.note_on(1, key_hz(60), 0.7f);
    const double step = 60.0 / 180.0 / 4.0;
    for (int i = 0; i < 8; ++i) {
      std::vector<float> x;
      if (row) {
        x = play(static_cast<float>(16.0 * step));
        x.erase(x.begin(), x.begin() + static_cast<long>(at(6.0 * step)));
      } else {
        device.note_on(1, key_hz(60), 0.7f);
        play(0.2f);
        device.note_on(2, key_hz(72), 0.7f);
        x = play(0.4f);
        device.note_off(2);
        device.note_off(1);
        play(0.2f);
      }
      gone.push_back(cents(pitch(x, key_hz(66), at(0.03), at(0.05), 700.0), key_hz(60)));
    }
    const double least = *std::min_element(gone.begin(), gone.end()), most = *std::max_element(gone.begin(), gone.end());
    std::printf("  a twentieth of a second into the same octave %s, eight times: %.0f to %.0f cents\n",
                row ? "in a row" : "by hand", least, most);
    EXPECT(most - least > (row ? 40.0 : 150.0), "no two joins go alike");
  }
  // A chord rolled within the time of one hand's grip is struck and not slid.
  plain({{p::kGlide, 0.5f}});
  device.note_on(1, key_hz(60), 0.7f);
  play(0.045f);
  device.note_on(2, key_hz(67), 0.7f);
  EXPECT_NEAR(off_by(play(0.2f), key_hz(67), 0.02, 0.1), 0.0, 3.0, "keys of one rolled chord do not slide");
}

static void the_cutoff_is_heard_to_its_top() {
  // Each quarter of the range lets more of the top through, with the envelope
  // up: a partial far over where the filter stood is heard where it stands now.
  EXPECT(p::kParamMax[p::kCutoff] == 8000.0f, "the range ends where a filter with its envelope up is open");
  const int partials[4] = {4, 12, 40, 95};
  for (int i = 0; i < 4; ++i) {
    double level[2];
    for (int up = 0; up < 2; ++up) {
      setup({{p::kCutoff, 25.0f * std::pow(320.0f, 0.25f * static_cast<float>(i + up))}, {p::kOffTune, 0.0f},
             {p::kSaw, 1.0f}, {p::kPulse, 0.0f}, {p::kWobble, 0.0f}, {p::kEnvAmount, 0.6f}});
      device.note_on(1, key_hz(50), 0.7f);
      level[up] = level_db(play(3.0f), partials[i] * key_hz(50), at(2.0), at(2.9));
    }
    std::printf("  quarter %d of Cutoff lifts partial %d by %.0f dB\n", i + 1, partials[i], level[1] - level[0]);
    EXPECT(level[1] > level[0] + 6.0, "every quarter of Cutoff opens the filter further");
  }
}

// A finger told a hundred times a second leaves no stairs: nothing stands
// beside a steady tone at the rate of the steps.
static void a_finger_leaves_no_stairs() {
  const float f = key_hz(57);
  for (int axis = 1; axis < 3; ++axis) {
    plain({{p::kSaw, 0.0f}, {p::kSub, 1.0f}, {p::kCutoff, 300.0f}});
    device.note_on(1, 2.0f * f, 0.7f);
    device.note_finger(1, axis, 0.2f);
    play(1.2f);
    std::vector<float> x;
    for (int i = 0; i < 100; ++i) {
      device.note_finger(1, axis, 0.2f + 0.008f * static_cast<float>(i));
      add(x, play(0.01f));
    }
    const double tone = level_db(x, f, at(0.2), at(0.8));
    double worst = -200.0;
    for (double beside : {-100.0, 100.0, 200.0, 300.0}) worst = std::max(worst, level_db(x, f + beside, at(0.2), at(0.8)));
    std::printf("  a hundred steps a second of axis %d leave %.0f dB beside the tone\n", axis, worst - tone);
    EXPECT(worst < tone - 85.0, "a finger's steps are not heard");
  }
}

static void strikes_and_joins_go_on_from_what_sounds() {
  // The same key again on a note that sounds: the level never falls to the ground.
  plain({{p::kSaw, 0.0f}, {p::kSub, 1.0f}, {p::kHold, 0.0f}, {p::kSustain, 0.7f}, {p::kAttack, 0.02f}});
  device.note_on(1, key_hz(84), 0.7f);
  auto before = play(0.5f);
  device.note_on(1, key_hz(84), 0.7f);
  auto after = play(0.1f);
  EXPECT(rms(after, 0, at(0.004)) > 0.7 * rms(before, at(0.48)), "a new stroke starts from what is left of the last");
  EXPECT(corner(after, 3, at(0.03)) < 2.0 * corner(before, at(0.45), at(0.5)) + 1e-4, "and does not click");
  // Joined keys: the level gives way for a moment, by another amount each time.
  double least = 200.0, most = -200.0;
  plain({{p::kSaw, 0.0f}, {p::kSub, 1.0f}});
  device.note_on(1, key_hz(84), 0.7f);
  play(0.5f);
  for (int i = 0; i < 8; ++i) {
    auto still = play(0.2f);
    device.note_on(2, key_hz(91), 0.7f);
    auto x = play(0.3f);
    double low = 200.0;
    for (double t = 0.005; t < 0.08; t += 0.004) low = std::min(low, db(rms(x, at(t), at(t + 0.008))));
    const double dip = db(rms(still)) - low;
    least = std::min(least, dip), most = std::max(most, dip);
    device.note_off(2);
    play(0.3f);
  }
  std::printf("  where joined keys change the level dips by %.1f to %.1f dB\n", least, most);
  EXPECT(least > 0.3 && most < 6.0 && most > least + 0.7, "a hand's change of key, never twice the same");
  // An accented step of a row is louder than the plain one after it.
  auto x = heard({{p::kPlay, 1.0f}, {p::kRow, 0.0f}, {p::kRate, 90.0f}}, key_hz(60), 0.7f);
  const double step = 60.0 / 90.0 / 4.0;
  EXPECT(db(rms(x, at(0.03), at(0.09)) / rms(x, at(step + 0.03), at(step + 0.09))) > 1.2, "an accent is heard");
}
