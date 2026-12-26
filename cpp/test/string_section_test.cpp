// String Section: what forty players have to do together, measured.

#include <ctime>

#include "string_section_measure.h"

using namespace string_section_measure;

namespace {

int group_of(int chair) { return (chair >> 2) / kRowsOfGroup; }
bool plays(int chair) { return section.chair(chair).sounds(); }

// Who has which note a moment after a chord goes down.
std::vector<double> dealt(const Knobs& knobs, const std::vector<Event>& events, double when) {
  play(knobs, events, when);
  std::vector<double> notes(kGroups * kPlayersOfGroup, 0.0);
  for (int i = 0; i < static_cast<int>(notes.size()); ++i) {
    if (plays(i)) notes[i] = std::round(section.chair(i).goal());
  }
  return notes;
}

// Everybody shares the keys out: none is left alone, the tune is with the firsts,
// nobody plays what the instrument has not got, and no two voices cross.
void keys_are_dealt() {
  const std::vector<std::vector<float>> chords = {{48, 55, 64, 72}, {43, 59, 62, 74}, {38, 57, 65, 69, 74}, {60, 64, 67}, {36, 43, 48, 55, 60, 64, 67, 72}, {72, 76, 79, 84}, {52, 76}};
  int alone = 0, crossed = 0, tune = 0, outside = 0;
  for (const auto& notes : chords) {
    const auto who = dealt({}, chord(0.0, notes, 9.0), 0.5);
    for (float n : notes) alone += std::count(who.begin(), who.end(), n) < 4;
    // In each group the back row has the lower voice.
    std::vector<double> up;
    for (int row = 0; row < kRowsInAll; ++row) up.insert(up.end(), who.begin() + 4 * (row ^ 1), who.begin() + 4 * (row ^ 1) + 4);
    up.erase(std::remove(up.begin(), up.end(), 0.0), up.end());
    for (size_t i = 1; i < up.size(); ++i) crossed += up[i] < up[i - 1];
    for (int i = 0; i < static_cast<int>(who.size()); ++i) outside += who[i] > 0.0 && (who[i] < kKinds[group_of(i)].low || who[i] > kKinds[group_of(i)].high);
    tune += who[33] == notes.back();
  }
  EXPECT(alone == 0 && crossed == 0 && outside == 0 && tune == static_cast<int>(chords.size()),
         SAY("%d chords: %d keys with nobody, %d voices crossed, %d notes out of reach, the front desk of the firsts has the tune in %d", static_cast<int>(chords.size()), alone, crossed, outside, tune));

  const std::vector<Event> four = chord(0.0, {48, 55, 64, 72}, 9.0);
  const auto written = dealt({}, four, 0.5), below = dealt({{kBasses, 1.0f}}, four, 0.5), resting = dealt({{kBasses, 2.0f}}, four, 0.5);
  EXPECT(written[0] == 48.0 && below[0] == 36.0 && below[4] == 36.0 && below[8] == 48.0 && resting[0] == 0.0 && resting[8] == 48.0, "the basses go an octave down, or rest, only when they are asked to");
  // One group alone shares any number of keys, and the others are still.
  bool only = true;
  for (int part = 1; part <= 5; ++part) {
    const float low = kKinds[kGroups - part].easy_low;
    const auto who = dealt({{kPart, static_cast<float>(part)}}, chord(0.0, {low, low + 4.0f, low + 7.0f}, 9.0), 0.5);
    for (int i = 0; i < static_cast<int>(who.size()); ++i) only = only && (who[i] > 0.0) == (group_of(i) == kGroups - part);
    for (float n : {low, low + 4.0f, low + 7.0f}) only = only && std::count(who.begin(), who.end(), n) >= 2;
  }
  EXPECT(only, "one group alone plays every key itself");
  const auto five = dealt({{kSeats, 0.0f}}, chord(0.0, {38, 57, 65, 69, 74}, 9.0), 0.5);
  EXPECT(std::count_if(five.begin(), five.end(), [](double n) { return n > 0.0; }) == 5, "one each is a band of five");
}

// How many of a group want a note near this one.
int wants(int group, double note) {
  int count = 0;
  for (int i = group * kPlayersOfGroup; i < (group + 1) * kPlayersOfGroup; ++i) {
    const Player& one = section.chair(i);
    count += plays(i) && !one.lifting() && std::fabs(one.goal() - note) < 0.5;
  }
  return count;
}

// Who a key let go leaves over, and to whom a line is handed on.
void keys_are_handed_on() {
  const Knobs firsts = {{kPart, 1.0f}, {kSeats, 0.0f}};
  play(firsts, {on(0.0, 1, 72), on(0.6, 2, 74), off(0.8, 2)}, 1.2);
  const bool back = wants(4, 72) == 1;
  // Over a chord that others hold they wait, and then come back to it.
  std::vector<Event> taps = {on(0.0, 1, 60)};
  for (int i = 0; i < 8; ++i) taps.push_back(on(0.8 + 0.3 * i, 2 + i, 64)), taps.push_back(off(0.95 + 0.3 * i, 2 + i));
  play({}, taps, 3.15);
  const int soon = wants(4, 60);
  play({}, taps, 4.6);
  const int later = wants(4, 60);
  EXPECT(back && soon == 0 && later == 8, SAY("a key held under a passing one gets its players back: %d of the firsts just after, %d a second later", soon, later));

  // A chord let go one key after the other does not run together.
  play({}, {on(0.0, 1, 60), on(0.01, 2, 64), on(0.02, 3, 67), off(1.0, 3)}, 2.0);
  EXPECT(wants(4, 60) + wants(4, 64) == 0, "those whose key of a chord is let go rest while the others hold");

  auto line = [](std::vector<float> notes) {
    std::vector<Event> out;
    for (int i = 0; i < static_cast<int>(notes.size()); ++i) out.push_back(on(0.5 * i, i + 1, notes[i])), out.push_back(off(0.5 * i + 0.6, i + 1));
    out.pop_back();
    return out;
  };
  const std::vector<Event> tune = line({67, 69, 71, 72, 71, 69});
  auto left = [&](int id, float value) {
    play({}, tune + std::vector<Event>{knob(0.2, id, value)}, 3.4);
    int sound = 0;
    for (int i = 0; i < kGroups * kPlayersOfGroup; ++i) sound += plays(i);
    return sound;
  };
  const int part = left(kPart, 1.0f), seats = left(kSeats, 0.0f);
  play({}, line({40, 43, 45}) + std::vector<Event>{knob(0.2, kBasses, 2.0f)}, 1.9);
  int resting = 0;
  for (int i = 0; i < kPlayersOfGroup; ++i) resting += plays(i);
  EXPECT(part == 8 && seats <= 5 && resting == 0, SAY("who is to play can be changed in a line: %d firsts alone, %d with one each, %d basses at rest", part, seats, resting));
  play({{kBasses, 1.0f}}, line({40, 43, 45}), 1.9);
  EXPECT(wants(0, 33) == 8, "basses an octave below stay there when a line goes up");

  // Two keys in one block, the first let go before anybody had it.
  auto quick = [](bool second) {
    return play({{kWay, static_cast<float>(kPlucked)}}, second ? std::vector<Event>{on(0.0, 1, 60), off(0.0, 1), on(0.0, 2, 79)} : std::vector<Event>{on(0.0, 1, 60), off(0.0, 1)}, 0.5);
  };
  const double alone = tone_level(quick(false).left, midi(60), kRate, 0, at(0.4)), beside = tone_level(quick(true).left, midi(60), kRate, 0, at(0.4));
  EXPECT(beside > 0.2 * alone, SAY("a key that is let go at once is played beside the next one: %.4f of %.4f", beside, alone));

  int outside = 0;
  for (float basses : {1.0f, 2.0f}) {
    for (float chairs : {1.0f, 2.0f}) {
      const auto who = dealt({{kBasses, basses}, {kSeats, chairs}}, chord(0.0, {36, 43, 48, 52}, 9.0), 0.5);
      for (int i = 0; i < static_cast<int>(who.size()); ++i) outside += who[i] > 0.0 && who[i] < kKinds[group_of(i)].low;
    }
  }
  EXPECT(outside == 0, SAY("with the basses apart %d players have a note under their lowest string", outside));
}

// The moment each of them is first heard to bow.
std::vector<double> starts(const Knobs& knobs, float gain, double before) {
  std::vector<Event> events;
  int id = 1;
  double t = 0.0;
  for (int i = 0; i < 5; ++i, t += before) events = events + chord(t, {48, 55, 64, 72}, before * 0.7, gain, id), id += 4;
  events = events + chord(t, {48, 55, 64, 72}, 2.0, gain, id);
  std::vector<double> first(kGroups * kPlayersOfGroup, 0.0);
  play(with({{kRelease, 0.03f}}, knobs), events, t + 0.4, kRate, 32, [&](double now) {
    for (int i = 0; now >= t && i < static_cast<int>(first.size()); ++i) {
      const Player& one = section.chair(i);
      if (first[i] == 0.0 && one.bows() && !one.lifting() && one.key >= 0 && !one.waits()) first[i] = now - t + 1.0e-4;
    }
  });
  return first;
}
void nobody_starts_together() {
  const auto slow = starts({}, 0.5f, 1.4), quick = starts({}, 0.9f, 0.22), tight = starts({{kApart, 0.0f}}, 0.7f, 1.4), wide = starts({{kApart, 1.0f}}, 0.5f, 1.4);
  auto reach = [](std::vector<double> v) { return std::sort(v.begin(), v.end()), 1000.0 * (v[v.size() - 2] - v[1]); };
  // A group is together, and where there is time the groups are not.
  std::vector<double> within, groups;
  for (int g = 0; g < kGroups; ++g) {
    const std::vector<double> own(slow.begin() + g * kPlayersOfGroup, slow.begin() + (g + 1) * kPlayersOfGroup);
    within.push_back(reach(own)), groups.push_back(1000.0 * middle(own));
  }
  const double gap = *std::max_element(groups.begin(), groups.end()) - *std::min_element(groups.begin(), groups.end());
  EXPECT(middle(within) > 8.0 && middle(within) < 60.0 && gap > 40.0 && gap < 250.0, SAY("slow and soft, a group is together within %.0f ms and the groups come %.0f ms apart", middle(within), gap));
  EXPECT(reach(slow) < 250.0 && reach(quick) > 6.0 && reach(quick) < 40.0, SAY("so all lie within %.0f ms, and within %.0f when it is quick and hard", reach(slow), reach(quick)));
  EXPECT(reach(tight) < 9.0 && reach(wide) > 1.5 * reach(slow), SAY("and within %.0f and %.0f ms at the ends of the knob", reach(tight), reach(wide)));
}

// What the eight first violins do on one held note, read off their hands.
struct Hands {
  std::vector<std::vector<double>> bent = std::vector<std::vector<double>>(8);  // cents, each hundredth of a second
  std::vector<int> strings;
  std::vector<double> turns;
};
Hands watch(const Knobs& knobs, float note, double seconds) {
  Hands h;
  std::vector<float> way(8, 0.0f);
  play(with({{kPart, 1.0f}}, knobs), {on(0.0, 1, note, 0.5f)}, seconds, kRate, 480, [&](double now) {
    for (int p = 0; p < 8; ++p) {
      const Player& one = section.chair(32 + p);
      if (now > 1.2) h.bent[p].push_back(cents(one.hz, midi(note)));
      if (way[p] != 0.0f && one.way() != way[p]) h.turns.push_back(now);
      way[p] = one.way();
    }
  });
  for (int p = 0; p < 8; ++p) h.strings.push_back(section.chair(32 + p).string());
  return h;
}
double average(const std::vector<double>& v) {
  double sum = 0.0;
  for (double x : v) sum += x / v.size();
  return sum;
}
void eight_are_not_one_copied() {
  const Hands h = watch({}, 76.0f, 9.0), same = watch({{kTuning, 0.0f}, {kHand, 0.0f}}, 76.0f, 3.0), sour = watch({{kTuning, 1.0f}}, 76.0f, 3.0);
  std::vector<double> sits, close, far;
  for (int p = 0; p < 8; ++p) sits.push_back(average(h.bent[p])), close.push_back(average(same.bent[p])), far.push_back(average(sour.bent[p]));
  EXPECT(deviation(sits) > 4.0 && deviation(sits) < 10.0 && std::fabs(average(sits)) < 4.0 && deviation(close) < 1.5 && deviation(far) > 2.0 * deviation(sits),
         SAY("eight violins lie %.1f cents about a note %.1f beside it, %.1f with the knob at none and %.1f at the top", deviation(sits), average(sits), deviation(close), deviation(far)));
  std::vector<double> alike;
  double wide = 0.0;
  for (int a = 0; a < 8; ++a) {
    wide += deviation(h.bent[a]) * 2.83 / 8.0;
    for (int b = a + 1; b < 8; ++b) {
      double sum = 0.0;
      for (size_t i = 0; i < h.bent[a].size(); ++i) sum += (h.bent[a][i] - sits[a]) * (h.bent[b][i] - sits[b]) / h.bent[a].size();
      alike.push_back(std::fabs(sum / (deviation(h.bent[a]) * deviation(h.bent[b]))));
    }
  }
  const double most = *std::max_element(alike.begin(), alike.end());
  EXPECT(middle(alike) < 0.2 && most < 0.65 && wide > 12.0 && wide < 45.0, SAY("each rolls %.0f cents wide; any two agree by %.2f, the two most alike by %.2f", wide, middle(alike), most));
  int together = 0;
  for (size_t i = 1; i < h.turns.size(); ++i) together += h.turns[i] - h.turns[i - 1] < 0.02;
  EXPECT(h.turns.size() >= 4 && together <= static_cast<int>(h.turns.size()) / 3, SAY("%d turns of the bow in a note of nine seconds, %d of them with somebody else's", static_cast<int>(h.turns.size()), together));
  int mixed = 0;
  for (float note = 67.0f; note < 88.0f; note += 1.0f) {
    const std::vector<int> on_string = watch({}, note, 0.1).strings;
    mixed += *std::max_element(on_string.begin(), on_string.end()) != *std::min_element(on_string.begin(), on_string.end());
  }
  EXPECT(mixed >= 7, SAY("the eight share out two strings or more for %d of 21 notes", mixed));
}

// Each turns the bow at a moment of their own, sooner when it is loud, and one hears it:
// the player's level sinks for a moment and the pitch stays.
void bows_are_heard_to_turn() {
  const auto count = [](float swell) { return watch({{kSwell, swell}}, 76.0f, 12.0).turns; };
  const auto soft = count(0.2f), loud = count(1.0f);
  double last = -1.0, near = 0.0;
  for (double t : loud) near += t - last < 0.03, last = t;
  EXPECT(8.0 * 12.0 / soft.size() > 3.5 && 8.0 * 12.0 / loud.size() < 2.8 && near < 0.3 * loud.size(), SAY("a bow lasts %.1f s when it is soft and %.1f s when it is loud, and %.0f of %d turns fall together", 96.0 / soft.size(), 96.0 / loud.size(), near, static_cast<int>(loud.size())));
  std::vector<double> sinks, moves;
  for (float note : {64.0f, 69.0f, 74.0f}) {
    std::vector<double> turns;
    float way = 0.0f;
    const Stereo s = play({{kPart, 1.0f}, {kSeats, 0.0f}, {kRoom, 0.0f}, {kVibrato, 0.0f}}, {on(0.0, 1, note)}, 12.0, kRate, 128, [&](double now) {
      const float is = section.chair(32).way();
      if (now > 0.6 && now < 11.5 && way * is < 0.0f) turns.push_back(now);
      way = is;
    });
    for (double t : turns) {
      double low = 100.0;
      for (double u = -0.01; u < 0.13; u += 0.01) low = std::min(low, level(s.left, t + u, t + u + 0.025));
      sinks.push_back(level(s.left, t - 0.2, t - 0.02) - low), moves.push_back(std::fabs(cents(pitch(s.left, midi(note), t + 0.12, t + 0.42), pitch(s.left, midi(note), t - 0.32, t - 0.02))));
    }
  }
  EXPECT(middle(sinks) > 2.5 && middle(sinks) < 9.0 && middle(moves) < 8.0, SAY("%d turns of one player: the level sinks by %.1f dB and the pitch moves by %.1f cents", static_cast<int>(sinks.size()), middle(sinks), middle(moves)));
}

void is_in_tune() {
  double worst = 0.0;
  for (float note : {36.0f, 43.0f, 47.0f, 52.0f, 56.0f, 60.0f, 65.0f, 70.0f, 77.0f, 84.0f}) worst = std::max(worst, std::fabs(cents_off(play(kStill, {on(0.0, 1, note)}, 1.7).left, midi(note), 0.7, 1.6)));
  double other = 0.0;
  for (float rate : {44100.0f, 96000.0f}) other = std::max(other, std::fabs(cents_off(play(kStill, {on(0.0, 1, 64.0f)}, 1.4, rate).left, midi(64.0f), 0.7, 1.3, rate)));
  EXPECT(worst < 3.0 && other < 3.0, SAY("in tune from C2 to C6 within %.2f cents, %.2f at other rates", worst, other));
  // Forty people wander about a note, and on the whole they are on it.
  std::vector<double> beside;
  for (float note : {48.0f, 55.0f, 62.0f, 69.0f, 76.0f, 81.0f}) beside.push_back(cents_off(play({}, {on(0.0, 1, note)}, 4.0).left, midi(note), 1.0, 3.9));
  double furthest = 0.0;
  for (double c : beside) furthest = std::max(furthest, std::fabs(c));
  EXPECT(std::fabs(average(beside)) < 3.5 && furthest < 7.0, SAY("forty people at the defaults are %.1f cents beside the note, %.1f at most", average(beside), furthest));
}

// From nothing to everything by one knob, in one colour as violins keep theirs.
void swells() {
  const std::vector<Event> held = chord(0.0, {38, 57, 65, 69, 74}, 9.0);
  double last = -200.0, worst = 100.0, soft = 0.0, full = 0.0;
  for (float x : {0.0f, 0.15f, 0.3f, 0.5f, 0.75f, 1.0f}) {
    const Stereo s = play({{kSwell, x}}, held, 2.0);
    const double l = level(s.left, 1.0, 1.9);
    if (x == 0.0f) EXPECT(l < -90.0, SAY("a swell of nothing is silence: %.0f dB", l));
    if (x > 0.2f) worst = std::min(worst, l - last);
    if (x == 0.15f) soft = above(s.left, 1500.0, 1.0, 1.9) , full -= l;
    if (x == 1.0f) soft = above(s.left, 1500.0, 1.0, 1.9) - soft, full += l;
    last = l;
  }
  EXPECT(worst > 2.0 && full > 18.0 && std::fabs(soft) < 2.5, SAY("from very soft to full it is %.1f dB louder, never less than %.1f a step, and the colour stays: %.1f dB over 1.5 kHz", full, worst, soft));
  // Six chords of each, since nobody plays one twice alike.
  double louder = 0.0, brighter = 0.0;
  for (int hard : {0, 1}) {
    std::vector<Event> events;
    for (int i = 0; i < 6; ++i) events = events + chord(1.6 * i, {38.0f + 2 * i, 53.0f + 2 * i, 62.0f + 2 * i, 69.0f + 2 * i}, 1.3, hard ? 1.0f : 0.3f, 1 + 4 * i);
    const Stereo s = play({}, events, 9.6);
    louder += (hard ? 1.0 : -1.0) * level(s.left, 0.0, 9.6), brighter += (hard ? 1.0 : -1.0) * above(s.left, 1500.0, 0.0, 9.6);
  }
  EXPECT(louder > 5.0 && std::fabs(brighter) < 2.0, SAY("hard keys are %.1f dB louder than soft ones and of one colour, %.1f dB", louder, brighter));
}

// How far a chord that is held for two seconds rises over its own start and its own end,
// over ten of them.
std::vector<double> rise(float breath) {
  std::vector<Event> events;
  const std::vector<float> roots = {50, 53, 48, 55, 51, 52, 49, 54, 50, 47};
  int id = 1;
  for (size_t i = 0; i < roots.size(); ++i) events = events + chord(2.4 * i, {roots[i], roots[i] + 7, roots[i] + 16, roots[i] + 24}, 2.1, 0.65f, id), id += 4;
  const Stereo s = play({{kBreath, breath}, {kRoom, 0.0f}}, events, 2.4 * roots.size());
  double start = 0.0, best = 0.0, end = 0.0;
  for (size_t i = 0; i < roots.size(); ++i) start += level(s.left, 2.4 * i + 0.25, 2.4 * i + 0.4) / 10.0, best += level(s.left, 2.4 * i + 0.7, 2.4 * i + 1.3) / 10.0, end += level(s.left, 2.4 * i + 1.8, 2.4 * i + 2.05) / 10.0;
  return {best - start, best - end};
}
void a_slow_note_breathes() {
  const auto flat = rise(0.0f), usual = rise(0.5f), deep = rise(1.0f);
  EXPECT(std::fabs(flat[0]) < 1.8 && usual[0] > flat[0] + 1.0 && deep[0] > flat[0] + 3.0 && deep[0] < 9.0, SAY("a slow chord grows by %.1f dB, %.1f with no breath and %.1f with all of it", usual[0], flat[0], deep[0]));
}

// A slow progression in four voices: no join is like the one before it.
void joins_are_unlike() {
  const std::vector<std::vector<float>> chords = {{50, 57, 65, 69}, {46, 58, 65, 74}, {43, 58, 67, 74}, {41, 60, 65, 72}, {46, 58, 65, 74}, {48, 55, 67, 76}, {49, 57, 64, 76}, {50, 57, 65, 77}, {43, 58, 67, 74}, {45, 57, 64, 73}, {50, 57, 66, 74}};
  std::vector<Event> events;
  int id = 1;
  for (size_t i = 0; i < chords.size(); ++i) events = events + chord(1.4 * i, chords[i], 1.43, 0.6f + 0.02f * (i % 4), id), id += 4;
  auto told = [&](const Knobs& knobs, std::vector<double>* dips, int* sliding) {
    int seen = 0;
    std::vector<bool> slid(40, false);
    size_t note = 0;
    const Stereo s = play(with({{kRoom, 0.0f}}, knobs), events, 1.4 * chords.size(), kRate, 480, [&](double now) {
      if (static_cast<size_t>(now / 1.4) != note) note = static_cast<size_t>(now / 1.4), slid.assign(40, false);
      for (int p = 0; p < 40; ++p) {
        if (!slid[p] && section.chair(p).slides()) slid[p] = true, ++seen;
      }
    });
    *sliding = seen;
    for (size_t i = 1; i < chords.size(); ++i) {
      const double t = 1.4 * i;
      double low = 100.0;
      for (double u = 0.0; u < 0.16; u += 0.02) low = std::min(low, level(s.left, t + u, t + u + 0.05));
      dips->push_back(level(s.left, t - 0.15, t - 0.02) - low);
    }
  };
  std::vector<double> dips, turned, even, still;
  int slides = 0, none = 0, all = 0, few = 0;
  told({}, &dips, &slides);
  told({{kWay, 1.0f}}, &turned, &none);
  told({{kSlide, 1.0f}}, &even, &all);
  told({{kBreath, 0.0f}, {kSlide, 0.0f}}, &still, &few);
  EXPECT(average(dips) > 0.0 && average(dips) < 5.0 && spread(dips) > 1.5, SAY("a join is %.1f dB deep, over a span of %.1f", average(dips), spread(dips)));
  EXPECT(average(turned) > average(dips) + 1.0, SAY("and %.1f with a bow for each", average(turned)));
  EXPECT(slides > 4 && slides < all / 5 && few <= 2 && all > 150, SAY("%d hands slide in ten slow changes, %d at the top of the knob and %d at the bottom", slides, all, few));
}

// Everything they can do with their hands is another sound.
void ways_are_far_apart() {
  std::vector<Event> phrase;
  const float notes[4][5] = {{50, 57, 65, 72, 76}, {43, 58, 65, 69, 74}, {48, 55, 64, 70, 74}, {41, 57, 64, 67, 72}};
  for (int i = 0; i < 4; ++i) phrase = phrase + chord(1.2 * i, {notes[i][0], notes[i][1], notes[i][2], notes[i][3], notes[i][4]}, 1.24, 0.7f, 1 + 5 * i);
  auto heard = [&](const Knobs& k) { return print_of(play(with({{kBreath, 1.0f}, {kRoom, 0.1f}}, k), phrase, 5.4)); };
  const std::vector<Print> ways = {heard({}), heard({{kWay, 1.0f}}), heard({{kWay, 2.0f}}), heard({{kWay, 3.0f}}), heard({{kWay, 4.0f}, {kStrokes, 13.0f}}), heard({{kWay, 5.0f}}), heard({{kFingers, 1.0f}})};
  double least = 100.0;
  int a = 0, b = 0;
  for (int i = 0; i < 7; ++i)
    for (int j = i + 1; j < 7; ++j)
      if (apart(ways[i], ways[j]) < least) least = apart(ways[i], ways[j]), a = i, b = j;
  EXPECT(least > 3.0, SAY("six ways to play and harmonics are %.1f dB apart or more, the nearest %d and %d", least, a, b));
  const Print bridge = heard({{kPlace, 1.0f}}), board = heard({{kPlace, 0.0f}}), muted = heard({{kMute, 1.0f}});
  EXPECT(apart(bridge, board) > 3.0 && apart(ways[0], muted) > 1.8, SAY("board and bridge are %.1f dB apart, a mute %.1f", apart(bridge, board), apart(ways[0], muted)));
  double nearest = 100.0;
  std::vector<Print> groups;
  for (int part = 1; part <= 5; ++part) groups.push_back(print_of(play({{kPart, static_cast<float>(part)}, {kRoom, 0.1f}}, {on(0.0, 1, 50.0f + 3.0f), on(1.0, 2, 57.0f), off(1.0, 1)}, 2.0)));
  for (int i = 0; i < 5; ++i)
    for (int j = i + 1; j < 5; ++j) nearest = std::min(nearest, apart(groups[i], groups[j]));
  EXPECT(nearest > 1.0, SAY("one line by each of the five groups: %.1f dB apart or more", nearest));
}

// Under trembling bows the level shakes and the note stays; a plucked string is
// loudest at once; a short bow is over while the key is still down.
void ways_do_what_they_say() {
  const Stereo pluck = play({{kWay, 5.0f}}, {on(0.0, 1, 55.0f)}, 1.6), bite = play({{kWay, 2.0f}}, {on(0.0, 1, 55.0f)}, 1.6);
  const double fell = level(pluck.left, 0.03, 0.13) - level(pluck.left, 0.9, 1.3), over = level(bite.left, 0.03, 0.2) - level(bite.left, 0.8, 1.2);
  EXPECT(fell > 12.0 && over > 20.0, SAY("a second later a plucked chord is %.0f dB down and a short bow %.0f", fell, over));
  int turns = 0;
  std::vector<float> way(8, 0.0f);
  const Stereo shake = play({{kWay, 4.0f}, {kPart, 1.0f}, {kStrokes, 8.0f}}, {on(0.0, 1, 69.0f)}, 3.0, kRate, 64, [&](double) {
    for (int p = 0; p < 8; ++p) turns += way[p] * section.chair(32 + p).way() < 0.0f, way[p] = section.chair(32 + p).way();
  });
  EXPECT(turns > 8 * 3 * 6 && turns < 8 * 3 * 10 && std::fabs(cents_off(shake.left, 440.0, 0.5, 2.9)) < 8.0, SAY("trembling bows turn %.1f times a second, %.1f cents off", turns / 24.0, cents_off(shake.left, 440.0, 0.5, 2.9)));
}

// The whole reach of a section: the same chord from hardly there to everything, and a
// swell of eight seconds that never stands still.
void has_a_wide_reach() {
  const std::vector<float> five = {50, 57, 65, 72, 76};
  const Stereo faint = play({{kSwell, 0.05f}}, chord(0.0, five, 9.0, 0.1f), 2.5), full = play({{kSwell, 1.0f}}, chord(0.0, five, 9.0, 1.0f), 2.5);
  const double reach = level(full.left, 1.2, 2.4) - level(faint.left, 1.2, 2.4), tops = above(full.left, 2000.0, 1.2, 2.4) - above(faint.left, 2000.0, 1.2, 2.4);
  EXPECT(reach > 35.0 && std::fabs(tops) < 6.0, SAY("from faint to full the same chord grows by %.1f dB and its colour hardly changes, %.1f dB over 2 kHz", reach, tops));
  // Four chords after more or fewer silent ones, so that nobody's hands do the same
  // again, since forty strings that beat against each other never rise by a ruler.
  std::vector<double> steps(16, 0.0);
  double back = 0.0;
  for (float up : {0.0f, -3.0f, 2.0f, 5.0f}) {
    std::vector<Event> rise = chord(0.2, {50 + up, 57 + up, 65 + up, 72 + up, 76 + up}, 9.0);
    for (int i = 0; i < 4 + static_cast<int>(up); ++i) rise.push_back(on(0.02 * i, 50 + i, 60.0f + 5 * i)), rise.push_back(off(0.02 * i + 0.01, 50 + i));
    for (int i = 0; i <= 800; ++i) rise.push_back(knob(0.01 * i, kSwell, i / 800.0f));
    const Stereo s = play({{kSwell, 0.0f}}, rise, 8.0);
    double last = -200.0;
    for (int i = 0; i < 16; ++i) {
      const double l = 0.5 * (level(s.left, 0.5 * i, 0.5 * i + 0.5) + level(s.right, 0.5 * i, 0.5 * i + 0.5));
      back = std::max(back, last - l), steps[i] += 0.25 * l, last = l;
    }
  }
  double least = 100.0;
  for (int i = 1; i < 16; ++i) least = std::min(least, steps[i] - steps[i - 1]);
  EXPECT(least > 0.0 && back < 2.0, SAY("over eight seconds of swelling every half second is louder than the last, by %.1f dB at least, and no chord sinks by more than %.1f", least, back));
}

// Over the board there is hardly any top and near the bridge hardly any ground, drawn
// long and trembling.
void the_place_is_heard() {
  const std::vector<Event> five = chord(0.0, {50, 57, 65, 72, 76}, 9.0);
  for (float way : {0.0f, 4.0f}) {
    double top[3];
    for (int i = 0; i < 3; ++i) {
      const double share = std::pow(10.0, 0.1 * above(play({{kWay, way}, {kPlace, std::vector<float>{0.0f, 0.4f, 1.0f}[i]}}, five, 2.2).left, 2000.0, 0.8, 2.1));
      top[i] = 10.0 * std::log10(share / (1.0 - share));
    }
    EXPECT(top[1] > top[0] + 3.0 && top[2] > top[1] + 5.0, SAY("what lies over 2 kHz is, against what lies under it, %.0f dB over the board, %.0f as usual and %.0f at the bridge, way %.0f", top[0], top[1], top[2], way));
  }
}

// High violins are strings and no horns: the tone does not slope away evenly but lifts
// again from 2 to 4 kHz, soft and loud alike, every note has a pattern of its own, and
// the hair is heard, most of all before the string has found its note.
void high_violins_are_bowed() {
  const std::vector<float> notes = {72.0f, 74.0f, 76.0f, 79.0f, 81.0f, 83.0f};
  double lifts[2], tops[2], hair = 0.0, unlike = 0.0, front = 0.0;
  for (int hard : {0, 1}) {
    const float x = hard ? 0.95f : 0.35f;
    std::vector<Event> events;
    for (int i = 0; i < 6; ++i) events.push_back(on(3.0 * i, 1 + i, notes[i], x)), events.push_back(off(3.0 * i + 2.5, 1 + i));
    const Stereo s = play({{kPart, 1.0f}, {kSwell, x}, {kRoom, 0.0f}, {kVibrato, 0.6f}}, events, 18.0);
    std::vector<double> last;
    lifts[hard] = tops[hard] = 0.0;
    for (int i = 0; i < 6; ++i) {
      const Note n = look(s.left, midi(notes[i]), 3.0 * i + 0.9, 65536);
      lifts[hard] += n.share(2000.0, 4000.0) / 6.0, tops[hard] += n.share(4000.0, 8000.0) / 6.0, hair += n.between(1000.0, 6000.0) / 12.0;
      if (i) for (int k = 1; k < 6; ++k) unlike += std::fabs(n.partial[k] - last[k]) / 50.0;
      last = n.partial;
      for (double t : {0.04, 0.9}) front += (t < 0.1 ? 1.0 : -1.0) * look(s.left, midi(notes[i]), 3.0 * i + t, 1024).between(1000.0, 6000.0) / 12.0;
    }
  }
  EXPECT(lifts[0] > -14.0 && lifts[1] > -14.0 && tops[0] > -25.0 && tops[1] > -25.0, SAY("high violins hold %.0f dB from 2 to 4 kHz softly and %.0f loudly, %.0f and %.0f from 4 to 8", lifts[0], lifts[1], tops[0], tops[1]));
  EXPECT(std::fabs(lifts[1] - lifts[0]) < 3.0 && std::fabs(tops[1] - tops[0]) < 3.5, SAY("so loud is no brighter than soft: %.1f and %.1f dB", lifts[1] - lifts[0], tops[1] - tops[0]));
  EXPECT(unlike > 4.0, SAY("from one note to another a partial moves by %.1f dB", unlike));
  EXPECT(hair > -36.0 && hair < -20.0 && front > 6.0, SAY("the hair lies %.0f dB under the tone and %.0f dB higher at the front of a stroke", hair, front));
}

// The level of the loudest moment of each of a row of strokes, and how far it falls
// before the next.
void row_of_strokes(float way, float note, float part, std::vector<double>* tops, std::vector<double>* falls) {
  std::vector<Event> events;
  for (int i = 0; i < 22; ++i) events.push_back(on(0.143 * i, 1 + i, note)), events.push_back(off(0.143 * i + 0.1, 1 + i));
  const Stereo s = play({{kWay, way}, {kPart, part}, {kRoom, 0.0f}, {kSeats, 0.0f}}, events, 3.4);
  for (int i = 2; i < 21; ++i) {
    double top = -200.0, low = 200.0;
    for (double u = 0.0; u < 0.15; u += 0.006) {
      const double l = level(s.left, 0.143 * i + u, 0.143 * i + u + 0.016);
      if (l > top) top = l, low = l;
      low = std::min(low, l);
    }
    tops->push_back(top), falls->push_back(top - low);
  }
}
void thrown_bows_and_plucks() {
  std::vector<double> tops, falls, short_tops, short_falls;
  row_of_strokes(3.0f, 48.0f, 4.0f, &tops, &falls);
  row_of_strokes(2.0f, 48.0f, 4.0f, &short_tops, &short_falls);
  // Thrown bows are kept as they sounded in the piece that was approved. There a low
  // cello falls by a little under five decibels between strokes.
  EXPECT(deviation(tops) > 0.7 && deviation(tops) < 4.5 && middle(falls) > 4.0 && middle(falls) < 14.0, SAY("seven thrown strokes a second of one cello are %.1f dB unlike and fall by %.0f dB between", deviation(tops), middle(falls)));
  EXPECT(middle(short_falls) > 6.0, SAY("where short bows on the string fall by %.0f", middle(short_falls)));

  const auto pluck = [](float gain, float note, float part) { return play({{kWay, 5.0f}, {kPart, part}, {kRoom, 0.0f}}, {on(0.05, 1, note, gain)}, 1.6); };
  const Stereo thumb = pluck(0.2f, 43.0f, 4.0f), finger = pluck(0.9f, 43.0f, 4.0f), slap = pluck(1.0f, 43.0f, 4.0f), basses = pluck(0.7f, 40.0f, 5.0f), firsts = pluck(0.7f, 76.0f, 1.0f);
  const double knock = above(slap.left, 2000.0, 0.05, 0.3) - above(finger.left, 2000.0, 0.05, 0.3), wider = level(finger.left, 0.05, 0.3) - level(thumb.left, 0.05, 0.3), rings = level(basses.left, 0.1, 0.2) - level(basses.left, 0.9, 1.0), stops = level(firsts.left, 0.1, 0.2) - level(firsts.left, 0.9, 1.0);
  EXPECT(wider > 10.0 && knock > 6.0 && stops > rings + 10.0, SAY("a finger plucks %.0f dB over a thumb, a slap knocks %.0f dB over that, and in 0.8 s basses fall %.0f dB and firsts %.0f", wider, knock, rings, stops));
}

// How much of its power a new note has at each moment after its key, against what
// it has a third of a second later.
double there_after(const std::vector<float>& x, double key, double hz, double share) {
  auto power = [&](double t) {
    double sum = 0.0;
    for (int n = 1; n <= 5; ++n) sum += std::pow(tone_level(x, n * hz, kRate, at(t - 0.012), at(t + 0.012)), 2);
    return sum;
  };
  double later = 0.0;
  for (int i = 0; i < 8; ++i) later += power(key + 0.3 + 0.02 * i) / 8.0;
  double t = 0.0;
  while (t < 0.5 && power(key + t) < share * later) t += 0.004;
  return 1000.0 * t;
}
// In a line the new note is there with its key: no note swells up from below again.
void joined_notes_are_there_at_once() {
  std::vector<double> half, most, fresh;
  for (float each : {0.5f, 0.9f}) {
    std::vector<Event> events;
    const std::vector<float> line = {69, 71, 72, 76, 74, 72, 77, 76, 74, 79, 77, 72, 74, 71, 72, 69};
    for (size_t i = 0; i < line.size(); ++i) events.push_back(on(each * i, 1 + static_cast<int>(i), line[i])), events.push_back(off(each * (i + 1) + 0.03, 1 + static_cast<int>(i)));
    const Stereo s = play({{kPart, 1.0f}, {kRoom, 0.0f}}, events, each * line.size() + 0.2);
    for (size_t i = 1; i < line.size(); ++i) half.push_back(there_after(s.left, each * i, midi(line[i]), 0.5)), most.push_back(there_after(s.left, each * i, midi(line[i]), 0.8));
  }
  std::sort(most.begin(), most.end());
  EXPECT(middle(half) < 50.0 && middle(most) < 70.0, SAY("a joined note has half its power after %.0f ms and four fifths after %.0f, three in four within %.0f", middle(half), middle(most), most[most.size() * 3 / 4]));
  for (float note : {48.0f, 55.0f, 62.0f, 69.0f, 76.0f}) fresh.push_back(there_after(play({{kRoom, 0.0f}}, {on(0.1, 1, note)}, 0.8).left, 0.1, midi(note), 0.1));
  EXPECT(middle(fresh) < 110.0, SAY("and a fresh one is within 10 dB of its best after %.0f ms", middle(fresh)));
}

void fingers_on_glass() {
  const std::vector<Event> keys = chord(0.0, {50, 69}, 1.2);
  // The blocks are cut at the same places: forty players are added up in the order of the blocks.
  const auto nothing = [](double t) { return Event{t, [](StringSection&) {}}; };
  const Stereo plain = play({}, keys + std::vector<Event>{nothing(0.5), nothing(1.5)}, 2.0);
  const Stereo same = play({}, keys + std::vector<Event>{finger(0.5, 7, 0, 5.0f), finger(0.5, 1, 0, std::nanf("")), finger(0.5, 1, 3, 1.0f), finger(0.5, -1, 1, 1.0f), finger(1.5, 9, 1, 1.0f)}, 2.0);
  EXPECT(same.left == plain.left && same.right == plain.right, "a note no finger speaks to sounds bit for bit as before");

  double worst = 0.0;
  for (float bend : {-12.0f, 12.0f, 24.0f, 2.0f}) {
    const Stereo s = play(kStill, {on(0.0, 1, 62.0f), finger(0.6, 1, 0, bend)}, 1.8);
    worst = std::max(worst, std::fabs(cents_off(s.left, midi(62.0f + bend), 1.1, 1.7)));
  }
  const Stereo back = play(kStill, {on(0.0, 1, 62.0f), finger(0.5, 1, 0, -12.0f), finger(0.9, 1, 0, 0.0f)}, 2.0);
  EXPECT(worst < 3.0 && std::fabs(cents_off(back.left, midi(62.0f), 1.3, 1.9)) < 3.0, SAY("a bent note is in tune where it stops within %.2f cents, and %.2f when it is back", worst, cents_off(back.left, midi(62.0f), 1.3, 1.9)));
  for (float bend : {-48.0f, 48.0f}) {
    const Stereo s = play({}, {on(0.0, 1, 40.0f), on(0.0, 2, 76.0f), finger(0.3, 1, 0, bend), finger(0.3, 2, 0, bend), off(1.0, 1), off(1.0, 2)}, 1.4);
    EXPECT(finite(s.left) && loudest(s) < 1.0, SAY("a bend of %.0f semitones stays whole: %.2f", bend, loudest(s)));
  }

  const Stereo none = play({}, {on(0.0, 1, 62.0f), finger(0.4, 1, 1, 0.0f)}, 2.2), soft = play({}, {on(0.0, 1, 62.0f), finger(0.4, 1, 1, 0.2f)}, 1.8), hard = play({}, {on(0.0, 1, 62.0f), finger(0.4, 1, 1, 1.0f)}, 1.8);
  const double louder = level(hard.left, 0.9, 1.7) - level(soft.left, 0.9, 1.7), brighter = above(hard.left, 1500.0, 0.9, 1.7) - above(soft.left, 1500.0, 0.9, 1.7);
  EXPECT(level(none.left, 1.7, 2.1) < level(hard.left, 0.9, 1.7) - 50.0 && louder > 12.0 && brighter > -1.0, SAY("a finger leads from nothing, %.0f dB, to full: %.1f dB louder than a soft one and %.1f brighter", level(none.left, 1.7, 2.1), louder, brighter));
  const Stereo board = play({}, {on(0.0, 1, 62.0f), finger(0.3, 1, 2, 0.0f)}, 1.6), bridge = play({}, {on(0.0, 1, 62.0f), finger(0.3, 1, 2, 1.0f)}, 1.6), centre = play({}, {on(0.0, 1, 62.0f), finger(0.3, 1, 2, 0.5f)}, 1.6), untouched = play({}, {on(0.0, 1, 62.0f), nothing(0.3)}, 1.6);
  EXPECT(above(bridge.left, 2500.0, 0.7, 1.5) > above(board.left, 2500.0, 0.7, 1.5) + 8.0 && centre.left == untouched.left, SAY("from board to bridge under a finger the top rises by %.1f dB", above(bridge.left, 2500.0, 0.7, 1.5) - above(board.left, 2500.0, 0.7, 1.5)));

  const Stereo pair = play(kStill, {on(0.0, 1, 48.0f), on(0.0, 2, 69.0f), finger(0.6, 2, 0, 3.0f)}, 1.8);
  EXPECT(std::fabs(cents_off(pair.left, midi(48.0f), 1.0, 1.7)) < 4.0 && tone_level(pair.left, midi(72.0f), kRate, at(1.0), at(1.7)) > 8.0 * tone_level(pair.left, midi(69.0f), kRate, at(1.0), at(1.7)), "one finger of two moves its own note alone");
  const Stereo tail = play(with(kStill, {{kRelease, 3.0f}}), {on(0.0, 1, 69.0f), off(0.8, 1), finger(0.9, 1, 0, -2.0f)}, 1.8);
  EXPECT(tone_level(tail.left, midi(67.0f), kRate, at(1.1), at(1.6)) > 5.0 * tone_level(tail.left, midi(69.0f), kRate, at(1.1), at(1.6)), "a note that is let go still bends");

  kit::Rng rng;
  rng.seed(77u);
  std::vector<Event> wild = {on(0.0, 1, 45.0f), on(0.0, 2, 69.0f)};
  for (int i = 0; i < 1000; ++i) {
    const int axis = static_cast<int>(rng.uniform() * 2.999f);
    wild.push_back(finger(0.05 + 0.002 * i, 1 + (i & 1), axis, axis == 0 ? 12.0f * rng.bipolar() : rng.uniform()));
  }
  const Stereo storm = play({}, wild, 2.4);
  EXPECT(finite(storm.left) && loudest(storm) < 1.0, SAY("a thousand values: %.2f at most", loudest(storm)));
}

void nothing_clicks() {
  const std::vector<Event> held = chord(0.0, {38, 57, 65, 69, 74}, 9.0);
  double usual = 0.0;
  for (float place : {0.4f, 1.0f}) usual = std::max(usual, jolt(play({{kPlace, place}, {kSwell, 1.0f}}, held, 2.0).left, 0.3, 2.0));
  std::vector<Event> steals, again, choices = held;
  for (int i = 0; i < 40; ++i) steals.push_back(on(0.05 * i, 1 + i, 40.0f + 3.0f * (i * 7 % 13)));
  for (int i = 0; i < 12; ++i) again.push_back(on(0.12 * i, 1, i % 3 == 1 ? 74.0f : 69.0f));
  for (int i = 0; i < 16; ++i) choices.push_back(knob(0.2 + 0.1 * i, std::vector<int>{kWay, kFingers, kSeats, kPart, kBasses}[i % 5], static_cast<float>(i % 3)));
  const double stolen = jolt(play({}, steals, 2.2).left, 0.1, 2.2), struck = jolt(play({}, again, 1.6).left, 0.1, 1.6), chosen = jolt(play({}, choices, 2.0).left, 0.1, 2.0);
  EXPECT(stolen < 1.5 * usual && struck < 1.5 * usual && chosen < 1.5 * usual, SAY("no clicks: %.3f as it sounds, %.3f stealing, %.3f striking again, %.3f choosing", usual, stolen, struck, chosen));
  double worst = 0.0;
  int which = 0;
  for (int id = 0; id < kNumParams; ++id) {
    std::vector<Event> sweep = held;
    for (int i = 0; i <= 60; ++i) sweep.push_back(knob(0.3 + 0.01 * i, id, kParamMin[id] + (kParamMax[id] - kParamMin[id]) * (id == kVolume ? 0.6f : 1.0f) * i / 60.0f));
    const Stereo s = play({}, sweep, 1.0);
    const double jump = jolt(s.left, 0.25, 1.0);
    if (jump > worst) worst = jump, which = id;
    EXPECT(finite(s.left) && loudest(s) < 1.01, SAY("knob %d swept while it sounds stays whole", id));
  }
  EXPECT(worst < 2.0 * usual, SAY("no knob clicks when it is swept: %.3f at knob %d", worst, which));
}

void the_same_in_every_block() {
  const std::vector<Event> music = {on(0.0, 1, 50.0f), on(0.02, 2, 69.0f), on(0.3, 3, 71.0f), off(0.33, 2), off(0.6, 1), off(0.7, 3)};
  std::vector<Event> twice = music;
  for (const Event& e : music) twice.push_back({e.seconds + 4.5, e.act});
  const Stereo whole = play({}, twice, 6.0);
  EXPECT(peak(whole.left, at(4.0), at(4.45)) == 0.0, "it falls quite silent between");
  for (int block : {1, 2048}) {
    const Stereo other = play({}, twice, 6.0, kRate, block);
    EXPECT(std::max(difference(whole.left, other.left), difference(whole.right, other.right)) < 1.0e-5, SAY("blocks of %d give the same sound: %g", block, difference(whole.left, other.left)));
  }
  const Stereo first = play({}, music, 1.6);
  play({{kWay, 4.0f}}, chord(0.0, {43, 60, 64, 79}, 0.2), 0.3);
  EXPECT(play({}, music, 1.6).left == first.left, "an init leaves nothing behind");
  const Stereo s = play({{kRoom, 0.0f}}, {on(0.0, 5, 69.0f), on(0.3, 5, 74.0f), on(0.6, 5, 69.0f), off(1.0, 5)}, 4.0);
  EXPECT(level(s.left, 0.7, 1.0) > -45.0 && peak(s.left, at(3.6), at(4.0)) == 0.0, "one id used three times ends with one release");
}

// Its level is a promise to whoever has written for it: a change of colour moves nobody
// up or down. How loud seven notes were, each way they can be played, when a whole piece
// was balanced with them.
constexpr int kAgreed[7][kLadders][kRungs] = {
    {{25, 20, 30, 30, 32, 30, 31}, {49, 48, 56, 60, 58, 56, 56}, {38, 39, 44, 50, 51, 52, 52}, {48, 47, 55, 58, 55, 48, 40}},
    {{28, 28, 35, 36, 34, 34, 31}, {56, 55, 64, 66, 61, 59, 54}, {41, 43, 48, 51, 53, 55, 51}, {49, 49, 56, 59, 60, 55, 46}},
    {{17, 18, 24, 29, 27, 26, 25}, {40, 40, 44, 51, 48, 50, 51}, {33, 35, 41, 48, 48, 47, 44}, {44, 44, 47, 51, 46, 36, 27}},
    {{11, 14, 26, 29, 28, 32, 27}, {46, 45, 53, 56, 54, 58, 48}, {31, 32, 48, 51, 54, 54, 50}, {43, 41, 55, 52, 48, 38, 28}},
    {{24, 27, 31, 37, 32, 35, 28}, {55, 55, 61, 67, 62, 60, 57}, {37, 38, 44, 52, 51, 55, 51}, {44, 44, 52, 55, 57, 56, 47}},
    {{-4, -9, 0, -3, 3, 3, -4}, {52, 50, 60, 62, 57, 55, 49}, {36, 34, 43, 46, 43, 50, 42}, {44, 39, 52, 52, 46, 40, 31}},
    {{17, 15, 22, 28, 29, 27, 18}, {41, 39, 45, 52, 53, 54, 50}, {36, 33, 40, 43, 48, 45, 44}, {32, 30, 40, 43, 32, 25, 24}}};
void levels_are_as_agreed() {
  const char* names[7] = {"long", "a bow for each", "short", "thrown", "tremolo", "plucked", "harmonics"};
  for (int way = 0; way < 7; ++way) {
    double worst = 0.0, note = 0.0, rung[kRungs] = {};
    for (int which = 0; which < kLadders; ++which) {
      const std::vector<double> now = ladder(way, which);
      double off = 0.0;
      for (int i = 0; i < kRungs; ++i) off += (now[i] - kAgreed[way][which][i]) / kRungs, rung[i] += (now[i] - kAgreed[way][which][i]) / kLadders;
      worst = std::fabs(off) > std::fabs(worst) ? off : worst;
    }
    for (double r : rung) note = std::fabs(r) > std::fabs(note) ? r : note;
    EXPECT(std::fabs(worst) < 2.0 && std::fabs(note) < 3.5, SAY("%s: %.1f dB from the agreed level at most, one note %.1f", names[way], worst, note));
  }
}

void levels_and_cost() {
  std::vector<float> ten;
  for (int i = 0; i < 10; ++i) ten.push_back(36.0f + 5.0f * i);
  const double most = loudest(play({}, chord(0.0, ten, 9.0, 1.0f), 2.5));
  EXPECT(most < 0.5, SAY("ten hard keys stay under the bend of the clip: %.2f", most));
  double high = -100.0, low = 100.0, tops = -100.0, bottoms = 100.0;
  for (float note = 36.0f; note <= 84.0f; note += 4.0f) {
    double p = 0.0, power = 0.0;
    const Stereo s = play({}, {on(0.0, 1, note), off(1.5, 1), on(2.5, 2, note), off(4.0, 2), on(5.0, 3, note), off(6.5, 3)}, 6.6);
    for (double t : {0.0, 2.5, 5.0}) {
      p += db(std::max(peak(s.left, at(t), at(t + 1.5)), peak(s.right, at(t), at(t + 1.5)))) / 3.0;
      power += (std::pow(rms(s.left, at(t + 0.4), at(t + 1.5)), 2) + std::pow(rms(s.right, at(t + 0.4), at(t + 1.5)), 2)) / 6.0;
    }
    const double l = 10.0 * std::log10(power);
    high = std::max(high, l), low = std::min(low, l), tops = std::max(tops, p), bottoms = std::min(bottoms, p);
  }
  EXPECT(bottoms > -24.0 && tops < -10.0 && high - low < 7.0, SAY("one note peaks between %.1f and %.1f dB, and all lie within %.1f dB", bottoms, tops, high - low));
  // A held chord of five with all forty at work.
  section.init(kRate);
  int id = 1;
  for (float n : {38.0f, 57.0f, 65.0f, 69.0f, 74.0f}) section.note_on(id++, midi(n), 0.7f);
  const std::clock_t from = std::clock();
  for (int i = 0; i < 1500; ++i) section.process(128);
  const double share = 100.0 * static_cast<double>(std::clock() - from) / CLOCKS_PER_SEC / (1500.0 * 128.0 / kRate);
  EXPECT(share < 25.0, SAY("forty bows cost %.1f %% of the time they play", share));
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "string-section";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 6.0f;
  spec.max_peak = 1.01f;
  check_instrument(section, spec);

  keys_are_dealt();
  keys_are_handed_on();
  nobody_starts_together();
  eight_are_not_one_copied();
  bows_are_heard_to_turn();
  is_in_tune();
  swells();
  a_slow_note_breathes();
  joins_are_unlike();
  joined_notes_are_there_at_once();
  ways_are_far_apart();
  ways_do_what_they_say();
  has_a_wide_reach();
  the_place_is_heard();
  high_violins_are_bowed();
  thrown_bows_and_plucks();
  fingers_on_glass();
  nothing_clicks();
  the_same_in_every_block();
  levels_are_as_agreed();
  levels_and_cost();
  return finish("string-section");
}
