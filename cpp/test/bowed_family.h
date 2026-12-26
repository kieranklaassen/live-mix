#pragma once

// What makes a violin, a viola and a double bass each a played instrument, measured:
// the way from a breath to all there is, the strokes, the ends of the bow's place, joins,
// quick lines, chords and the wood. `Kin` says of one of them where it lies.

#include "bowed_hands.h"

namespace bowed_measure {

struct Kin {
  const char* name;
  float open[4];           // the strings, as keys
  float lowest;            // the lowest key there is
  float goes_to;           // how high it is played here
  float wolf;              // the key of the body's own note
  double early, late;      // cents a note may be off from 0.3 s and from 0.7 s
  double builds, longest;  // ms a thrown note takes on the lowest string, least and most
  int runs_on;             // the string a quick line begins on
  double quick;            // separate notes a second that still each have their pitch
};
inline Kin kin;
inline float over(int string, float semitones) { return kin.open[string] + semitones; }

// The level of a note by its first partials, whatever else sounds.
inline double heard(const Stereo& s, float note, double from, double to) {
  double sum = 0.0;
  for (int k = 1; k <= 4; ++k) sum += std::pow(tone_level(s.left, k * midi(note), kRate, at(from), at(to)), 2);
  return 10.0 * std::log10(sum + 1.0e-20);
}
// Where the middle of the partials lies, in hertz.
inline double middle_of(const Stereo& s, float note, double from, double to) {
  double sum = 0.0, weights = 0.0;
  for (int k = 1; k * midi(note) < 12000.0f; ++k) {
    const double p = std::pow(tone_level(s.left, k * midi(note), kRate, at(from), at(to)), 2);
    sum += p * k * midi(note), weights += p;
  }
  return sum / weights;
}
inline std::vector<float> band(std::vector<float> x, float low, float high) {
  for (int twice = 0; twice < 2; ++twice) {
    kit::Svf under, above;
    under.set(low, 0.7f, kRate), above.set(high, 0.7f, kRate);
    for (float& v : x) v = above.lowpass(under.highpass(v));
  }
  return x;
}

inline void sings() {
  double worst = 1.0;
  int turned = 0, all = 0;
  for (float note = kin.open[0]; note <= kin.goes_to; note += 4.0f) {
    for (float gain : {0.3f, 0.65f, 1.0f}) {
      Watch watch;
      play({}, {on(0.0, 1, note, gain)}, 1.4, kRate, 32, &watch);
      int good = 0, seen = 0;
      for (size_t i = at(0.4) / 32; i < watch.slips.size(); ++i, ++seen) good += std::fabs(watch.slips[i] - 1.0f) < 0.35f;
      const double share = static_cast<double>(good) / seen;
      worst = std::min(worst, share), ++all, turned += share < 0.9;
    }
  }
  EXPECT(turned <= all / 10 && worst > 0.5, SAY("one slip a period all over it, soft and hard: %d of %d notes under nine tenths, worst %.2f", turned, all, worst));
}

inline void in_tune() {
  double early = 0.0, late = 0.0;
  for (float note = kin.lowest; note <= kin.goes_to; note += 3.0f) {
    const Stereo s = play(kStill, {on(0.0, 1, note)}, 1.6);
    early = std::max(early, std::fabs(pitch_of(s.left, midi(note), 0.3, 0.7)));
    late = std::max(late, std::fabs(pitch_of(s.left, midi(note), 0.7, 1.5)));
  }
  EXPECT(early < kin.early && late < kin.late, SAY("in tune from 0.3 s on: %.2f cents at most, %.2f later", early, late));
  double off = 0.0;
  const float note = over(2, 5.0f);
  for (float rate : {44100.0f, 96000.0f}) {
    const Stereo s = play(kStill, {on(0.0, 1, note)}, 1.2, rate);
    off = std::max(off, std::fabs(cents(pitch(s.left, midi(note), 0.5, 1.1, rate), midi(note))));
  }
  EXPECT(off < 3.0, SAY("in tune at other sample rates: %.2f cents", off));
}

// From a breath to all there is: by the key, and by a finger inside one note.
inline void from_a_breath_to_all() {
  const Knobs dry = {{kHand, 0.0f}, {kRoom, 0.0f}};
  double keyed = 100.0, pressed = 100.0, first = 0.0, last = 0.0;
  std::vector<double> colour;
  for (float note : {over(1, 3.0f), over(2, 5.0f), over(3, 7.0f)}) {
    const Stereo soft = play(with(dry, {{kPress, 0.3f}, {kVibrato, 0.0f}}), {on(0.0, 1, note, 0.1f)}, 1.8), hard = play(with(dry, {{kVibrato, 0.0f}}), {on(0.0, 1, note, 1.0f)}, 1.8);
    keyed = std::min(keyed, level(hard.left, 0.8, 1.7) - level(soft.left, 0.8, 1.7));
    colour.push_back(middle_of(hard, note, 0.8, 1.7) / middle_of(soft, note, 0.8, 1.7));
    const Stereo swell = play(with(dry, {{kVibrato, 0.0f}}), {on(0.0, 1, note), finger(0.1, 1, 1, 0.1f), finger(1.2, 1, 1, 1.0f)}, 2.4);
    pressed = std::min(pressed, level(swell.left, 1.8, 2.3) - level(swell.left, 0.7, 1.15));
  }
  EXPECT(keyed > 34.0 && pressed > 35.0, SAY("from the softest key to the hardest it is %.1f dB louder or more, under one finger %.1f", keyed, pressed));
  EXPECT(middle(colour) > 0.75 && middle(colour) < 1.35, SAY("and the middle of its partials stays where it is: %.2f times", middle(colour)));
  // The roll goes along.
  const float note = over(2, 5.0f);
  for (float gain : {0.15f, 1.0f}) {
    const Stereo s = play({{kHand, 0.0f}, {kRoom, 0.0f}, {kVibratoDelay, 0.1f}}, {on(0.0, 1, note, gain)}, 2.4);
    std::vector<double> bends;
    for (double t = 1.2; t < 2.3; t += 0.02) bends.push_back(cents(pitch(s.left, midi(note), t, t + 0.07), midi(note)));
    (gain < 0.5f ? first : last) = spread(bends);
  }
  EXPECT(last > 2.0 * first, SAY("a soft note is rolled %.1f cents wide, a loud one %.1f", first, last));
  // Slowly pressed it has no steps.
  std::vector<Event> slow = {on(0.0, 1, note)};
  for (int i = 0; i <= 200; ++i) slow.push_back(finger(0.2 + 0.01 * i, 1, 1, 0.1f + 0.0045f * i));
  const Stereo s = play(with(dry, {{kVibrato, 0.0f}}), slow, 2.4);
  double jump = 0.0;
  for (double t = 0.7; t < 2.1; t += 0.05) jump = std::max(jump, std::fabs(level(s.left, t + 0.05, t + 0.1) - level(s.left, t, t + 0.05)));
  EXPECT(jump < 4.5, SAY("a slow press grows without a step: %.1f dB in a twentieth of a second at most", jump));
}

// The bow flies: one touch for a key, which builds and is left to ring.
inline void thrown_notes() {
  struct Seen {
    double builds, falls, click, varies;
  };
  auto flies = [](float note, double rate) {
    std::vector<Event> events;
    const int count = 14;
    for (int k = 0; k < count; ++k) events.push_back(on(0.1 + k / rate, 1 + k, note)), events.push_back(off(0.1 + k / rate + 0.6 / rate, 1 + k));
    const Stereo s = play({{kStroke, kThrown}, {kRoom, 0.0f}}, events, 0.1 + count / rate);
    const std::vector<float> top = band(s.left, 3000.0f, 9000.0f);
    std::vector<double> builds, falls, click, tops;
    double mean = 0.0, squares = 0.0;
    for (int k = 2; k < count - 1; ++k) {
      const double from = 0.1 + k / rate;
      double best = -200.0, when = 0.0, begun = -1.0, there = 0.0, low = 0.0, early = -200.0;
      for (double t = 0.0; t < std::min(0.13, 1.0 / rate); t += 0.002) {
        const double v = level(s.left, from + t - 0.005, from + t + 0.01);
        if (v > best) best = v, when = t;
      }
      for (double t = when; t >= 0.0; t -= 0.002) {
        const double v = level(s.left, from + t - 0.005, from + t + 0.01);
        if (v > best - 1.0) there = t;
        if (v < best - 10.0) break;
        begun = t;
      }
      for (double t = when; t < 1.0 / rate + 0.03; t += 0.002) low = std::min(low, level(s.left, from + t - 0.006, from + t + 0.006) - best);
      for (double t = 0.0; t < std::min(0.03, when - 0.01); t += 0.002) early = std::max(early, level(top, from + t - 0.003, from + t + 0.005));
      builds.push_back(1000.0 * (there - begun)), falls.push_back(-low), tops.push_back(best);
      click.push_back(early - level(top, from + when, from + when + 0.03));
      mean += best;
    }
    for (double v : tops) squares += std::pow(v - mean / tops.size(), 2) / tops.size();
    return Seen{middle(builds), middle(falls), middle(click), std::sqrt(squares)};
  };
  const Seen low = flies(over(0, 3.0f), 5.0), high = flies(over(3, 5.0f), 5.0), quick = flies(over(1, 2.0f), 8.0);
  EXPECT(low.builds >= kin.builds && low.builds <= kin.longest && high.builds > 12.0, SAY("a thrown note builds over %.0f ms on the low string, %.0f on the high one", low.builds, high.builds));
  EXPECT(low.click < 13.0 && high.click < 9.0, SAY("over 3 kHz it starts %.0f and %.0f dB over what it then has", low.click, high.click));
  EXPECT(quick.falls > 5.0 && quick.falls < 18.0, SAY("eight a second fall %.1f dB before the next: the string rings on", quick.falls));
  EXPECT(quick.varies > 0.6 && quick.varies < 4.5, SAY("no throw is like the last: %.1f dB apart", quick.varies));
  // Short: from the string, and on the string it ends.
  const Stereo bite = play({{kStroke, kShort}, {kRoom, 0.0f}, {kSympathy, 0.0f}}, {on(0.1, 1, over(1, 2.0f)), off(0.2, 1)}, 1.0);
  const Stereo flight = play({{kStroke, kThrown}, {kRoom, 0.0f}, {kSympathy, 0.0f}}, {on(0.1, 1, over(1, 2.0f)), off(0.2, 1)}, 1.0);
  const double stops = level(bite.left, 0.14, 0.2) - level(bite.left, 0.4, 0.5), rings = level(flight.left, 0.14, 0.2) - level(flight.left, 0.4, 0.5);
  EXPECT(stops > rings + 8.0, SAY("a short stroke is stopped, %.0f dB down where a thrown one is %.0f", stops, rings));
  // The bow comes back only as long as the key is down.
  auto touches = [](double until) {
    const Stereo s = play({{kStroke, kThrown}, {kStrokeRate, 7.0f}, {kHand, 0.0f}, {kRoom, 0.0f}, {kSympathy, 0.0f}}, {on(0.0, 1, over(2, 2.0f)), off(until, 1)}, 1.0);
    int count = 0;
    bool rising = false;
    double low = 0.0, high = 0.0;
    for (double t = 0.0; t < 0.95; t += 0.004) {
      const double v = rms(s.left, at(t), at(t + 0.012));
      if (!rising && v > 1.35 * low) rising = true, ++count, high = v;
      high = std::max(high, v);
      if (rising && v < 0.75 * high) rising = false, low = v;
      low = rising ? low : std::min(low, v);
    }
    return count;
  };
  const int once = touches(0.05), often = touches(1.0);
  EXPECT(once == 1 && often >= 4, SAY("a key let go is one touch (%d), a key held bounces %d times", once, often));
}

// Over the board it is a flute, at the bridge glass: a weak and unsteady lowest partial.
inline void ends_of_the_place() {
  double board = 0.0, glass = 0.0, breaks = 0.0;
  for (float note : {over(1, 2.0f), over(2, 3.0f), over(3, 2.0f)}) {
    Watch watch;
    const Stereo far = play(with(kStill, {{kPlace, 0.0f}}), {on(0.0, 1, note)}, 1.6), usual = play(kStill, {on(0.0, 1, note)}, 1.6), near = play(with(kStill, {{kPlace, 1.0f}}), {on(0.0, 1, note)}, 1.6, kRate, 32, &watch);
    board += middle_of(far, note, 0.6, 1.5) / middle_of(usual, note, 0.6, 1.5) / 3.0;
    auto low = [&](const Stereo& s) { return db(tone_level(s.left, midi(note), kRate, at(0.6), at(1.5))) - level(s.left, 0.6, 1.5); };
    glass += (low(usual) - low(near)) / 3.0;
    int good = 0, seen = 0;
    for (size_t i = at(0.4) / 32; i < watch.slips.size(); ++i, ++seen) good += std::fabs(watch.slips[i] - 1.0f) < 0.35f;
    breaks += 1.0 - static_cast<double>(good) / seen;
  }
  EXPECT(board < 0.95, SAY("over the board the middle of the partials lies at %.2f of its usual place", board));
  EXPECT(glass > 3.0 && breaks / 3.0 > 0.3, SAY("at the bridge the lowest partial loses %.1f dB, and the one slip a period is gone for %.2f of the time", glass, breaks / 3.0));
}

}  // namespace bowed_measure
