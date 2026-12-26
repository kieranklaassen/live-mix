#pragma once

// How a violin, a viola or a double bass goes from note to note, measured: joins, quick
// lines, chords, harmonics, held notes, plucks, the wood and the levels.

#include "bowed_edges.h"
#include "bowed_family.h"

namespace bowed_measure {

// When each note of a line has come: ms until it has `share` of the power it settles at.
struct Came {
  std::vector<double> half, most, off;
};
inline Came comes(const Knobs& knobs, const std::vector<float>& line, double each, double lasts) {
  std::vector<Event> events;
  const int count = static_cast<int>(line.size());
  for (int i = 0; i < count; ++i) events.push_back(on(0.1 + each * i, 1 + i, line[i], 0.6f + 0.04f * (i % 4))), events.push_back(off(0.1 + each * i + lasts, 1 + i));
  const Stereo s = play(with({{kRoom, 0.0f}, {kVibrato, 0.0f}, {kSympathy, 0.0f}}, knobs), events, 0.2 + each * count);
  Came out;
  const double wide = 0.016;
  for (int i = 1; i < count; ++i) {
    const double from = 0.1 + each * i;
    auto now = [&](double t) { return heard(s, line[i], from + t - 0.5 * wide, from + t + 0.5 * wide); };
    std::vector<double> later;
    for (double t = 0.45 * each; t < 0.9 * each; t += 0.01) later.push_back(now(t));
    const double full = middle(later);
    auto when = [&](double under) {
      double t = 0.0;
      while (t < each && now(t) < full - under) t += 0.002;
      return 1000.0 * t;
    };
    out.half.push_back(when(3.0)), out.most.push_back(when(1.0));
    out.off.push_back(std::fabs(pitch_of(s.left, midi(line[i]), from + 0.4 * each, from + 0.95 * each)));
  }
  return out;
}

// A joined note is there at once, never twice in the same way.
inline void joined_notes_are_there() {
  std::vector<float> steps, leaps;
  const float way[] = {0, 2, 3, 5, 7, 5, 3, 2, 4, 5, 3, 2, 0, 2, 4, 5, 7, 8, 7, 5}, far[] = {0, 5, 0, 7, 3, 10, 5, 12, 7, 2, 9, 4, 12, 7, 3, 8, 0, 5, 10, 5};
  for (float v : way) steps.push_back(over(2, 2.0f + v));
  for (float v : far) leaps.push_back(over(1, 2.0f + v));
  const Came step = comes({}, steps, 0.5, 0.56), leap = comes({}, leaps, 0.5, 0.56);
  std::vector<double> all = step.half;
  all.insert(all.end(), leap.half.begin(), leap.half.end());
  std::sort(all.begin(), all.end());
  EXPECT(middle(step.half) < 60.0 && middle(leap.half) < 60.0 && all[all.size() * 9 / 10] < 150.0,
         SAY("a joined note has half its power after %.0f ms over a step and %.0f over a leap, nine in ten after %.0f", middle(step.half), middle(leap.half), all[all.size() * 9 / 10]));
  EXPECT(all[all.size() * 3 / 4] - all[all.size() / 4] > 5.0, SAY("and no two are alike: %.0f to %.0f ms for the middle half", all[all.size() / 4], all[all.size() * 3 / 4]));
}

// A quick line, in one bow and with a bow for each: every note is there and at its pitch.
inline void quick_lines() {
  std::vector<float> run;
  const float scale[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 14, 12, 11, 9, 7, 5, 4, 2, 0, 4, 7, 12, 16, 12, 7, 4};
  for (float v : scale) run.push_back(over(kin.runs_on, 2.0f + v));
  const double each = 1.0 / kin.quick;
  for (int fresh = 0; fresh < 2; ++fresh) {
    const Came c = comes({{kLeftHand, fresh ? 2.0f : 0.0f}}, run, each, fresh ? 0.8 * each : 1.05 * each);
    int astray = 0;
    for (double v : c.off) astray += v > 40.0;
    EXPECT(astray <= 4 && middle(c.half) < 45.0, SAY("%s, %.0f notes a second: %d of 25 are off by more than 40 cents, half the power after %.0f ms", fresh ? "a bow each" : "in one bow", kin.quick, astray, middle(c.half)));
  }
}

inline void chords_and_harmonics() {
  // Two and three strings, rolled from the low one up.
  const std::vector<float> three = {over(0, 2.0f), over(1, 4.0f), over(2, 5.0f)};
  const Stereo s = play({{kRoom, 0.0f}}, {on(0.05, 1, three[0]), on(0.05, 2, three[1]), on(0.05, 3, three[2])}, 1.8);
  double least = 100.0;
  for (float note : three) least = std::min(least, heard(s, note, 0.7, 1.7) - level(s.left, 0.7, 1.7));
  EXPECT(least > -14.0, SAY("each of three notes is %.1f dB under the whole or more", least));
  // The finger only touches: an octave over the string there is one pure partial.
  const float node = over(1, 12.0f);
  const Stereo light = play(with(kStill, {{kLeftHand, 3.0f}}), {on(0.0, 1, node)}, 1.6), firm = play(kStill, {on(0.0, 1, node)}, 1.6);
  const auto pure = partials(light.left, midi(node), 0.7, 1.5, 8), full = partials(firm.left, midi(node), 0.7, 1.5, 8);
  double less = 0.0;
  for (int k = 1; k < 8; ++k) less += ((full[k] - full[0]) - (pure[k] - pure[0])) / 7.0;
  EXPECT(less > 3.0 && std::fabs(pitch_of(light.left, midi(node), 0.7, 1.5)) < 6.0, SAY("a harmonic is purer by %.1f dB, %.1f cents off", less, pitch_of(light.left, midi(node), 0.7, 1.5)));
}

// A held note is alive: its lowest partials move, each by itself.
inline void held_notes_live() {
  double moves[3] = {};
  for (float note : {over(1, 5.0f), over(2, 3.0f), over(2, 6.0f), over(3, 5.0f)}) {
    const Stereo s = play({{kVibrato, 0.0f}, {kRoom, 0.0f}}, {on(0.0, 1, note)}, 5.0);
    for (int n = 1; n <= 3; ++n) {
      double sum = 0.0, squares = 0.0;
      for (int i = 0; i < 40; ++i) {
        const double v = db(tone_level(s.left, n * midi(note), kRate, at(0.8 + 0.1 * i), at(0.9 + 0.1 * i)));
        sum += v / 40.0, squares += v * v / 40.0;
      }
      moves[n - 1] += std::sqrt(std::max(0.0, squares - sum * sum)) / 4.0;
    }
  }
  EXPECT(moves[0] > 0.9 && moves[1] > 1.2 && moves[2] > 1.2 && moves[0] < 6.0, SAY("under a held note the three lowest partials move by %.1f, %.1f and %.1f dB", moves[0], moves[1], moves[2]));
  const Stereo s = play({{kHand, 0.0f}, {kRoom, 0.0f}, {kVibrato, 0.6f}, {kVibratoDelay, 0.4f}}, {on(0.0, 1, over(2, 5.0f))}, 3.4);
  std::vector<double> early, late;
  const double hz = midi(over(2, 5.0f));
  for (double t = 0.26; t < 0.34; t += 0.02) early.push_back(cents(pitch(s.left, hz, t, t + 0.08), hz));
  for (double t = 1.9; t < 3.3; t += 0.02) late.push_back(cents(pitch(s.left, hz, t, t + 0.08), hz));
  double mean = 0.0;
  for (double c : late) mean += c / late.size();
  EXPECT(spread(late) > 14.0 && spread(early) < 0.6 * spread(late) && std::fabs(mean) < 5.0, SAY("the roll comes late, %.1f and then %.1f cents wide, and its middle is %.1f from the note", spread(early), spread(late), mean));
}

inline void plucks_ring() {
  const float note = over(1, 3.0f);
  const Stereo held = play(with(kStill, {{kStroke, kPlucked}, {kRelease, 2.0f}}), {on(0.0, 1, note)}, 2.0), left = play(with(kStill, {{kStroke, kPlucked}, {kRelease, 2.0f}}), {on(0.0, 1, note), off(0.15, 1)}, 2.0);
  const double fell = (level(held.left, 0.05, 0.15) - level(held.left, 0.65, 0.75)) / 0.6;
  EXPECT(fell > 8.0 && fell < 110.0, SAY("a plucked note falls %.0f dB a second", fell));
  double swells = -100.0;
  for (double t = 0.15; t < 0.35; t += 0.01) swells = std::max(swells, level(left.left, t, t + 0.02) - level(held.left, t, t + 0.02));
  EXPECT(swells < 1.0, SAY("and does not swell when the key is let go: %.1f dB", swells));
  const Stereo soft = play(with(kStill, {{kStroke, kPlucked}}), {on(0.0, 1, note, 0.2f)}, 1.0), hard = play(with(kStill, {{kStroke, kPlucked}}), {on(0.0, 1, note, 1.0f)}, 1.0);
  EXPECT(loudest(hard) > 5.0 * loudest(soft), SAY("a hard pluck is %.1f dB louder than a soft one", db(loudest(hard) / loudest(soft))));
}

inline void wood_and_strings() {
  std::vector<std::vector<double>> woods, strings;
  for (int k = 0; k < 3; ++k) {
    std::vector<double> all;
    for (float note : {over(0, 5.0f), over(1, 4.0f), over(2, 3.0f), over(3, 6.0f)}) {
      for (double v : partials(play(with(kStill, {{kWoodKnob, static_cast<float>(k)}}), {on(0.0, 1, note)}, 1.2).left, midi(note), 0.5, 1.1, 10)) all.push_back(v);
    }
    woods.push_back(all);
  }
  const double least = std::min({apart(woods[0], woods[1]), apart(woods[0], woods[2]), apart(woods[1], woods[2])});
  EXPECT(least > 2.5, SAY("three woods are %.1f dB apart, partial by partial, or more", least));
  for (int k = 1; k <= 4; ++k) strings.push_back(partials(play(with(kStill, {{kString, static_cast<float>(k)}}), {on(0.0, 1, over(3, 1.0f))}, 1.5).left, midi(over(3, 1.0f)), 0.6, 1.4, 14));
  double close = 100.0;
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j) close = std::min(close, apart(strings[i], strings[j]));
  EXPECT(close > 1.0, SAY("one note on four strings: %.1f dB apart or more", close));
  const double wild = std::max({beating(1.0f, kin.wolf - 0.3f), beating(1.0f, kin.wolf), beating(1.0f, kin.wolf + 0.3f)}), tame = beating(0.0f, kin.wolf);
  EXPECT(wild > 4.0 * tame && wild > 0.03, SAY("the wolf beats by %.3f of the level, %.3f when it is tamed", wild, tame));
}

inline void the_levels() {
  std::vector<Event> chord;
  for (int i = 0; i < 10; ++i) chord.push_back(on(0.0, 1 + i, kin.open[0] + 5.0f * i, 1.0f));
  EXPECT(loudest(play({}, chord, 2.0)) < 0.6, SAY("ten hard keys stay under the bend of the clip: %.2f", loudest(play({}, chord, 2.0))));
  double most = -100.0, least = 100.0, high = -100.0, low = 100.0;
  for (float note = kin.open[0]; note <= kin.goes_to; note += 4.0f) {
    const Stereo s = play({}, {on(0.0, 1, note), off(1.5, 1), on(2.2, 2, note), off(3.7, 2)}, 3.9);
    const double p = db(loudest(s)), l = 0.5 * (level(s.left, 0.3, 1.5) + level(s.left, 2.5, 3.7));
    most = std::max(most, p), least = std::min(least, p), high = std::max(high, l), low = std::min(low, l);
  }
  EXPECT(least > -24.0 && most < -10.0, SAY("one note peaks between %.1f and %.1f dB", least, most));
  EXPECT(high - low < 7.0, SAY("the notes of one touch lie within %.1f dB", high - low));
}

template <class Spec>
inline int all_of(const Spec& spec) {
  least_of = spec.mins, most_of = spec.maxs, hardly_heard = -60.0;
  check_instrument(player, spec);
  sings(), in_tune(), from_a_breath_to_all(), thrown_notes(), ends_of_the_place();
  joined_notes_are_there(), quick_lines(), chords_and_harmonics(), held_notes_live(), plucks_ring(), wood_and_strings(), the_levels();
  every_note_speaks(), fingers_on_glass(), the_bow_turns(), nothing_clicks(), the_same_in_every_block(), keys_come_and_go();
  player.init(kRate);
  for (int i = 0; i < 8; ++i) player.note_on(1 + i, midi(kin.open[0] + 2.0f + 5.0f * i), 0.8f);
  report_cost(kin.name, 4.0f, kRate, [] { render(player, 4.0f, kRate); });
  return 0;
}

}  // namespace bowed_measure
