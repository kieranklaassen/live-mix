// Solo Cello: what the player and the instrument have to do, measured.

#include "solo_cello_measure.h"

using namespace solo_cello_measure;

namespace {

// One slip in every period: what makes a bowed string sing. Counted while the
// note is held, over the compass and from soft to hard keys.
void sings_from_soft_to_hard() {
  double worst = 1.0;
  int turned = 0, all = 0;
  for (float note : {36.0f, 40.0f, 43.0f, 47.0f, 50.0f, 55.0f, 58.0f, 62.0f, 65.0f, 69.0f}) {
    for (float gain : {0.3f, 0.65f, 1.0f}) {
      Watch watch;
      play({}, {on(0.0, 1, note, gain)}, 1.4, kRate, 32, &watch);
      int good = 0, seen = 0;
      for (size_t i = at(0.35) / 32; i < watch.slips.size(); ++i, ++seen) good += std::fabs(watch.slips[i] - 1.0f) < 0.35f;
      const double share = static_cast<double>(good) / seen;
      worst = std::min(worst, share), all += 1, turned += share < 0.9;
    }
  }
  EXPECT(turned <= 3 && worst > 0.5, SAY("one slip a period from C2 to A4 and from soft to hard: %d of %d notes under nine tenths, worst %.2f", turned, all, worst));
}

void is_in_tune() {
  double early = 0.0, late = 0.0;
  for (float note : {36.0f, 37.0f, 39.0f, 41.0f, 43.0f, 46.0f, 50.0f, 55.0f, 60.0f, 64.0f, 69.0f, 74.0f, 81.0f}) {
    const Stereo s = play({{kVibrato, 0.0f}, {kRoom, 0.0f}, {kHand, 0.0f}}, {on(0.0, 1, note)}, 1.6);
    early = std::max(early, std::fabs(pitch_of(s.left, midi(note), 0.3, 0.7)));
    late = std::max(late, std::fabs(pitch_of(s.left, midi(note), 0.7, 1.5)));
  }
  EXPECT(early < 3.0 && late < 1.5, SAY("in tune from 0.3 s on: %.2f cents at most, %.2f later", early, late));

  // At other rates of the machine as well.
  double off = 0.0;
  for (float rate : {22050.0f, 44100.0f, 96000.0f}) {
    const Stereo s = play(kStill, {on(0.0, 1, 57.0f)}, 1.2, rate);
    off = std::max(off, std::fabs(cents(pitch(s.left, 220.0, 0.5, 1.1, rate), 220.0)));
  }
  EXPECT(off < 3.0, SAY("in tune at every sample rate: %.2f cents", off));
}

// A start is scratch first and then a note: the time until it has a pitch, and
// how much more there is between the partials meanwhile.
void speaks_like_a_string() {
  std::vector<double> times;
  double slowest = 0.0, quickest = 1.0, scratch = 0.0;
  int k = 0;
  for (float note : {38.0f, 43.0f, 48.0f, 53.0f, 57.0f, 62.0f, 67.0f, 72.0f}) {
    const Stereo s = play({}, {on(0.0, 1, note)}, 0.9);
    const double full = level(s.left, 0.3, 0.8);
    double t = 0.0;
    while (t < 0.5 && level(s.left, t, t + 0.02) < full - 10.0) t += 0.005;
    times.push_back(t + 0.01);
    slowest = std::max(slowest, t + 0.01);
    quickest = std::min(quickest, t + 0.01);
    // Between the partials: the sound against itself one period later.
    auto rough = [&](double from, double to) {
      const double lag = kRate / midi(note);
      const int whole = static_cast<int>(lag);
      const double part = lag - whole;
      double odd = 0.0, sum = 0.0;
      for (size_t i = at(from); i < at(to); ++i) {
        const double later = s.left[i + whole] * (1.0 - part) + s.left[i + whole + 1] * part;
        odd += (s.left[i] - later) * (s.left[i] - later);
        sum += s.left[i] * s.left[i] + later * later;
      }
      return 10.0 * std::log10(odd / sum);
    };
    scratch += rough(0.01, 0.06) - rough(0.5, 0.8);
    ++k;
  }
  EXPECT(slowest < 0.2 && quickest > 0.02 && middle(times) > 0.04, SAY("speaks after %.0f to %.0f ms, %.0f in the middle", 1000 * quickest, 1000 * slowest, 1000 * middle(times)));
  EXPECT(scratch / k > 5.0, SAY("a start is rough and settles: %.1f dB", scratch / k));
}

// The hand rolls under the note, late, and the note stays where it is.
void vibrato_comes_late_and_lies_right() {
  const Stereo s = play({{kHand, 0.0f}, {kRoom, 0.0f}, {kVibrato, 0.6f}, {kVibratoDelay, 0.4f}}, {on(0.0, 1, 57.0f)}, 3.4);
  std::vector<double> early, late;
  for (double t = 0.24; t < 0.34; t += 0.02) early.push_back(cents(pitch(s.left, 220.0, t, t + 0.08), 220.0));
  for (double t = 1.9; t < 3.3; t += 0.02) late.push_back(cents(pitch(s.left, 220.0, t, t + 0.08), 220.0));
  auto width = [](std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() * 19 / 20] - v[v.size() / 20];
  };
  double mean = 0.0;
  for (double c : late) mean += c / late.size();
  EXPECT(width(early) < 9.0 && width(late) > 18.0, SAY("the roll comes late: %.1f then %.1f cents wide", width(early), width(late)));
  EXPECT(std::fabs(mean) < 4.0, SAY("the middle of the roll is the note: %.1f cents", mean));
}

// The heavy strings find their one slip a period soon, and no note stands still:
// its partials come and go apart from one another.
void low_strings_settle_and_notes_live() {
  double worst = 1.0;
  for (float note : {36.0f, 37.0f, 39.0f, 41.0f}) {
    for (float gain : {0.3f, 0.65f, 1.0f}) {
      Watch watch;
      play({}, {on(0.0, 1, note, gain)}, 0.7, kRate, 32, &watch);
      int good = 0, seen = 0;
      for (size_t i = at(0.3) / 32; i < watch.slips.size(); ++i, ++seen) good += std::fabs(watch.slips[i] - 1.0f) < 0.35f;
      worst = std::min(worst, static_cast<double>(good) / seen);
    }
  }
  EXPECT(worst > 0.7, SAY("the lowest notes sing after 0.3 s: %.2f of the time at worst", worst));
  const Stereo s = play({{kVibrato, 0.0f}}, {on(0.0, 1, 52.0f)}, 4.0);
  double wander = 0.0;
  for (int n = 2; n <= 7; ++n) {
    double sum = 0.0, squares = 0.0;
    for (int i = 0; i < 30; ++i) {
      const double t = 0.8 + 0.1 * i, v = db(tone_level(s.left, n * midi(52.0f), kRate, at(t), at(t + 0.1))) - level(s.left, t, t + 0.1);
      sum += v / 30.0, squares += v * v / 30.0;
    }
    wander += std::sqrt(std::max(0.0, squares - sum * sum)) / 4.0;
  }
  EXPECT(wander > 1.6 && wander < 7.0, SAY("a partial wanders %.1f dB against the whole while a note is held", wander));
}

// A line goes somewhere: the note it goes to is louder and rolled more widely
// than its keys alone would have it, and what comes behind it less.
void a_line_has_a_goal() {
  const std::vector<float> line = {50, 52, 53, 57, 60, 62, 57, 53, 50}, one_touch = {0.65f};
  double loud = 0.0, wide = 0.0, plain = 0.0;
  for (int turn = 0; turn < 4; ++turn) {
    std::vector<float> more(static_cast<size_t>(turn), 50.0f);  // other draws each time
    more.insert(more.end(), line.begin(), line.end());
    const auto t = told({{kVibratoDelay, 0.1f}}, more, one_touch, 1.1), flat = told({{kHand, 0.0f}, {kSwell, 0.0f}, {kVibratoDelay, 0.1f}}, more, one_touch, 1.1);
    auto goal = [&](const std::vector<Told>& v, double Told::*what) { return (v[turn + 4].*what + v[turn + 5].*what) / 2.0 - (v[turn + 7].*what + v[turn + 8].*what) / 2.0; };
    loud += goal(t, &Told::loud) / 4.0, wide += goal(t, &Told::wide) / 4.0, plain += goal(flat, &Told::loud) / 4.0;
  }
  EXPECT(loud > plain + 1.5 && wide > 3.0, SAY("the goal of a line is %.1f dB over what follows it, %.1f without a hand, and rolled %.1f cents wider", loud, plain, wide));
}

// No two long notes are alike: when the roll begins, how wide it is, how the
// note rises and sinks. With no hand and no swell they are all one.
void long_notes_are_each_their_own() {
  const std::vector<float> line = {57, 59, 60, 59, 57, 55, 57, 60, 62, 60, 59, 57, 55, 57}, touch = {0.65f};
  // Four times over, since each time it is drawn anew.
  std::vector<float> long_line;
  for (int k = 0; k < 4; ++k) long_line.insert(long_line.end(), line.begin(), line.end());
  const auto t = told({}, long_line, touch, 1.8), still = told({{kVibrato, 0.0f}}, line, touch, 1.8), held = told({{kHand, 0.0f}, {kSwell, 0.0f}}, line, touch, 1.8);
  std::vector<double> wide, begins, first, last, none, same;
  for (size_t i = 0; i < line.size(); ++i) {
    none.push_back(still[i].wide), same.push_back(held[i].first);
  }
  for (const Told& one : t) {
    wide.push_back(one.wide), first.push_back(one.first), last.push_back(one.last);
    if (one.begins < 8.0) begins.push_back(one.begins);
  }
  EXPECT(begins.size() >= 36 && middle(wide) > 13.0 && middle(wide) < 45.0 && middle(none) < 0.45 * middle(wide),
         SAY("%d of %d long notes are rolled, %.0f cents wide in the middle, %.1f with the knob at none", static_cast<int>(begins.size()), static_cast<int>(long_line.size()), middle(wide), middle(none)));
  EXPECT(middle(begins) > 0.14 && spread(begins) > 0.15 && spread(wide) > 7.0, SAY("the roll begins after %.2f s in the middle, over a span of %.2f, and its width over %.0f cents", middle(begins), spread(begins), spread(wide)));
  // A joined note does not grow out of nothing: it is there at once, each a little other.
  EXPECT(middle(first) > -1.5 && middle(first) < 1.5 && spread(first) > 1.2 && spread(last) > 2.0,
         SAY("joined notes begin %.1f dB from themselves over a span of %.1f, %.1f without a hand, and end over one of %.1f", middle(first), spread(first), spread(same), spread(last)));
}

// A slow note is not laid on an open string, which nobody can roll. A quick one may be.
void slow_notes_are_stopped() {
  int open = 0;
  Watch watch;
  std::vector<Event> events;
  for (int i = 0; i < 6; ++i) events.push_back(on(1.2 * i, 1 + i, i & 1 ? 57.0f : 50.0f)), events.push_back(off(1.2 * i + 1.0, 1 + i));
  play({}, events, 7.2, kRate, 32, &watch);
  for (int i = 0; i < 6; ++i) open += watch.finger[at(1.2 * i + 0.6) / 32] < 0.01f;
  EXPECT(open == 0, SAY("D3 and A3 played slowly are stopped with a finger: %d of 6 are open", open));
}

// The hair is heard as far as the bow is drawn and pressed, more where a hard
// bow bites, and never without the bow.
void hair_is_heard_with_the_bow() {
  const Knobs dry = {{kRoom, 0.0f}, {kVibrato, 0.0f}, {kSympathy, 0.0f}, {kHand, 0.0f}, {kRosin, 0.5f}};
  auto noise = [&](const Knobs& more, float gain, double from, double to) {
    double sum = 0.0;
    for (float note : {50.3f, 55.2f, 59.4f}) sum += hair(play(with(dry, more), {on(0.0, 1, note, gain)}, 1.6).left, midi(note), 2500.0, 9000.0, from, to) / 3.0;
    return sum;
  };
  const double steady = noise({}, 0.7f, 0.8, 1.5), smooth = noise({{kRosin, 0.0f}}, 0.7f, 0.8, 1.5), rough = noise({{kRosin, 1.0f}}, 0.7f, 0.8, 1.5);
  const double bites = noise({{kAttack, 0.02f}}, 1.0f, 0.02, 0.09), creeps = noise({{kAttack, 0.5f}}, 0.4f, 0.1, 0.17);
  const Stereo rung = play(with(dry, {{kRelease, 2.0f}}), {on(0.0, 1, 55.2f), off(0.7, 1)}, 3.0);
  const double after = hair(rung.left, midi(55.2f), 2500.0, 9000.0, 2.3, 2.6) + level(rung.left, 2.3, 2.6), under = hair(rung.left, midi(55.2f), 2500.0, 9000.0, 0.4, 0.65) + level(rung.left, 0.4, 0.65);
  EXPECT(steady > -72.0 && steady < -46.0 && rough > smooth + 22.0, SAY("the hair between the partials lies at %.1f dB, %.1f with smooth rosin and %.1f with grit", steady, smooth, rough));
  EXPECT(bites > steady + 8.0 && bites > creeps + 1.0, SAY("a hard start bites at %.1f dB, a soft one at %.1f", bites, creeps));
  EXPECT(after < under - 30.0, SAY("and it goes with the bow: %.1f dB down when that is off", under - after));
}

// The bow turns without choking the string, and a trembling one is in tune.
void turns_of_the_bow() {
  std::vector<double> dips;
  for (float note : {45.0f, 52.0f, 59.0f, 66.0f}) {
    const Stereo s = play({{kRoom, 0.0f}, {kVibrato, 0.0f}, {kSpeed, 0.75f}}, {on(0.0, 1, note, 0.8f)}, 9.0);
    // The way of the bow is in no meter: a hole that heals within a moment is a turn.
    double deepest = 0.0;
    for (double t = 1.0; t < 8.6; t += 0.01) {
      const double around = std::min(level(s.left, t - 0.16, t - 0.06), level(s.left, t + 0.1, t + 0.2));
      deepest = std::max(deepest, around - level(s.left, t, t + 0.03));
    }
    dips.push_back(deepest);
  }
  EXPECT(middle(dips) > 1.0 && middle(dips) < 9.0 && *std::max_element(dips.begin(), dips.end()) < 13.0, SAY("a turn of the bow in a held note is %.1f dB deep in the middle, %.1f at most", middle(dips), *std::max_element(dips.begin(), dips.end())));
  std::vector<double> off;
  for (float rate : {5.0f, 8.5f, 12.0f})
    for (float note : {43.0f, 50.0f, 57.0f, 64.0f, 71.0f}) {
      const Stereo s = play(with(kStill, {{kStroke, kTremolo}, {kStrokeRate, rate}}), {on(0.0, 1, note)}, 4.4);
      off.push_back(pitch_of(s.left, midi(note), 0.4, 4.3));
    }
  std::sort(off.begin(), off.end());
  EXPECT(off.front() > -12.0 && off.back() < 12.0 && std::fabs(middle(off)) < 4.0, SAY("a trembling bow is %.1f to %.1f cents off, %.1f in the middle", off.front(), off.back(), middle(off)));
}

// A finger that shakes on the glass is the roll: the player's own goes under it.
void a_shaking_finger_leads() {
  std::vector<Event> shaken = {on(0.0, 1, 57.0f)};
  for (int i = 0; i < 700; ++i) shaken.push_back(finger(0.8 + 0.004 * i, 1, 0, 0.35f * std::sin(2.0 * M_PI * 3.0 * 0.004 * i)));
  auto swing = [](const std::vector<Event>& e, double hz) {
    const Stereo s = play({{kHand, 0.0f}, {kRoom, 0.0f}, {kVibrato, 0.6f}, {kVibratoDelay, 0.1f}}, e, 3.6);
    double re = 0.0, im = 0.0;
    int n = 0;
    for (double t = 1.5; t < 3.4999; t += 0.01, ++n) {
      const double c = cents(pitch(s.left, 220.0, t - 0.03, t + 0.03), 220.0);
      re += c * std::cos(2.0 * M_PI * hz * t), im += c * std::sin(2.0 * M_PI * hz * t);
    }
    return 4.0 * std::sqrt(re * re + im * im) / n;
  };
  const double own = std::max(swing({on(0.0, 1, 57.0f)}, 5.0), swing({on(0.0, 1, 57.0f)}, 5.5)), left = std::max(swing(shaken, 5.0), swing(shaken, 5.5)), led = swing(shaken, 3.0);
  EXPECT(led > 45.0 && left < 0.75 * own, SAY("a finger's shake of 70 cents is %.0f wide and the player's own falls from %.1f to %.1f", led, own, left));
}

void wolf_howls_and_is_tamed() {
  double wild = 0.0, tame = 0.0;
  for (float note : {52.6f, 52.8f, 53.0f, 53.2f}) wild = std::max(wild, beating(1.0f, note)), tame = std::max(tame, beating(0.0f, note));
  const double away = beating(1.0f, 47.0f);
  EXPECT(wild > 0.12 && wild > 10.0 * tame && wild > 3.0 * away, SAY("the wolf beats 3 to 8 times a second by %.2f of the level, %.3f when tamed, %.3f elsewhere", wild, tame, away));
}

// The strings nobody plays answer the notes they hold.
void open_strings_ring_along() {
  auto left_over = [](float sympathy, float note) {
    const Knobs k = with(kStill, {{kSympathy, sympathy}, {kString, 3.0f}, {kRelease, 0.03f}});
    const Stereo s = play(k, {on(0.0, 1, note), off(1.0, 1)}, 2.6);
    return level(s.left, 1.6, 2.4) - level(s.left, 0.4, 0.9);
  };
  // G3 is the octave of the G string and in the C string; G sharp is in neither.
  const double octave = left_over(1.0f, 55.0f), damped = left_over(0.0f, 55.0f), between = left_over(1.0f, 56.0f);
  EXPECT(octave > -45.0 && octave > damped + 15.0 && octave > between + 6.0, SAY("the open G rings under its octave at %.1f dB, damped %.1f, a semitone up %.1f", octave, damped, between));
}

void strings_have_their_own_voice() {
  std::vector<std::vector<double>> heard;
  for (int string = 1; string <= 4; ++string) {
    const Stereo s = play(with(kStill, {{kString, static_cast<float>(string)}}), {on(0.0, 1, 58.0f)}, 1.5);
    heard.push_back(partials(s.left, midi(58.0f), 0.6, 1.4, 16));
  }
  double least = 100.0;
  for (int i = 0; i < 4; ++i)
    for (int j = i + 1; j < 4; ++j) least = std::min(least, apart(heard[i], heard[j]));
  EXPECT(least > 1.5 && apart(heard[0], heard[3]) > 5.0, SAY("one note on four strings: %.1f dB apart at least, %.1f from C to A", least, apart(heard[0], heard[3])));
}

void other_strokes() {
  // Plucked: loudest at once, and it dies.
  const Stereo pluck = play({{kStroke, kPlucked}}, {on(0.0, 1, 43.0f)}, 2.0);
  const double fell = level(pluck.left, 0.02, 0.12) - level(pluck.left, 1.0, 1.4);
  EXPECT(fell > 6.0 && fell < 45.0 && level(pluck.left, 0.0, 0.3) > -40.0, SAY("a plucked string falls %.1f dB in a second", fell));

  // A free string is stiff: its high partials run ahead. The bow would lock them.
  const Stereo free = play(with(kStill, {{kStroke, kPlucked}, {kString, 1.0f}}), {on(0.0, 1, 43.0f)}, 1.0);
  const double base = pitch(free.left, midi(43.0f), 0.1, 0.5);
  // The strongest there is about the tenth partial, while it still sounds.
  double ahead = 0.0, most = 0.0;
  for (double c = -40.0; c <= 60.0; c += 0.5) {
    const double there = tone_level(free.left, 10.0 * base * std::exp2(c / 1200.0), kRate, at(0.02), at(0.2));
    if (there > most) most = there, ahead = c;
  }
  EXPECT(ahead > 5.0 && ahead < 40.0, SAY("the tenth partial of a plucked string runs %.1f cents ahead", ahead));

  // Tremolo: the level swings at the rate that is asked for.
  const Stereo shake = play({{kStroke, kTremolo}, {kStrokeRate, 8.0f}, {kHand, 0.0f}, {kRoom, 0.0f}, {kVibrato, 0.0f}}, {on(0.0, 1, 57.0f)}, 2.4);
  std::vector<float> envelope;
  for (double t = 0.4; t < 2.3; t += 0.005) envelope.push_back(static_cast<float>(rms(shake.left, at(t), at(t + 0.01))));
  double mean = 0.0;
  for (float v : envelope) mean += v / envelope.size();
  for (float& v : envelope) v -= static_cast<float>(mean);
  const double beat = dominant_frequency(envelope, 200.0, 3.0, 20.0);
  EXPECT(std::fabs(beat - 8.0) < 0.8, SAY("tremolo at 8 strokes a second: %.2f", beat));

  // Short strokes and a thrown bow leave the string to ring while the key is down.
  const Stereo bite = play({{kStroke, kShort}}, {on(0.0, 1, 50.0f)}, 1.4);
  EXPECT(level(bite.left, 0.05, 0.2) - level(bite.left, 0.8, 1.2) > 8.0, "a short stroke is over while the key is held");
  const Stereo thrown = play({{kStroke, kThrown}, {kStrokeRate, 8.0f}, {kHand, 0.0f}, {kRoom, 0.0f}}, {on(0.0, 1, 50.0f)}, 1.0);
  int bounces = 0;
  double low = 1.0, high = 0.0;
  bool up = false;
  for (double t = 0.0; t < 0.9; t += 0.004) {
    const double v = rms(thrown.left, at(t), at(t + 0.012));
    if (!up && v > 1.35 * low) up = true, ++bounces, high = v;
    high = std::max(high, v);
    if (up && v < 0.75 * high) up = false, low = v;
    low = up ? low : std::min(low, v);
  }
  EXPECT(bounces >= 4, SAY("a thrown bow bounces: %d times in 0.9 s", bounces));
}

// Two and three keys lie on as many strings, and each is heard.
void several_strings_at_once() {
  const Stereo two = play({}, {on(0.0, 1, 43.0f), on(0.0, 2, 52.0f)}, 1.6);
  const Stereo three = play({}, {on(0.0, 1, 38.0f), on(0.0, 2, 45.0f), on(0.0, 3, 54.0f)}, 1.6);
  auto least = [](const Stereo& s, std::vector<float> notes) {
    double out = 100.0;
    for (float n : notes) {
      double sum = 0.0;
      for (int k = 1; k <= 4; ++k) sum += std::pow(tone_level(s.left, k * midi(n), kRate, at(0.5), at(1.5)), 2);
      out = std::min(out, 10.0 * std::log10(sum) - level(s.left, 0.5, 1.5));
    }
    return out;
  };
  EXPECT(least(two, {43.0f, 52.0f}) > -16.0 && least(three, {38.0f, 45.0f, 54.0f}) > -20.0,
         SAY("each of two notes %.1f dB under the whole or more, of three %.1f", least(two, {43.0f, 52.0f}), least(three, {38.0f, 45.0f, 54.0f})));
}

// A line of joined notes: no two pairs of them go over in the same way.
void joins_are_all_different() {
  const float line[] = {50, 52, 53, 55, 57, 55, 53, 52, 54, 55, 57, 59, 60, 59, 57, 56, 54, 52, 51, 53, 55, 56, 58, 57, 55};
  std::vector<Event> events;
  int id = 1;
  double t = 0.0;
  for (float note : line) {
    events.push_back(on(t, id, note, 0.55f + 0.03f * (id % 4)));
    events.push_back(off(t + 0.56, id));
    t += 0.5;
    ++id;
  }
  Watch watch;
  const Stereo s = play({{kVibrato, 0.0f}, {kString, 3.0f}}, events, t, kRate, 32, &watch);
  // How long the finger is on its way, from the meter that shows it.
  std::vector<double> ways, dips;
  for (int i = 1; i < id - 1; ++i) {
    const size_t a = at(0.5 * i) / 32, b = at(0.5 * i + 0.4) / 32;
    const float from = watch.finger[a > 3 ? a - 3 : 0], to = watch.finger[b], way = std::fabs(to - from) > 1.0e-4f ? to - from : 1.0f;
    int moving = 0;
    for (size_t j = a; j < b; ++j) moving += std::fabs((watch.finger[j] - from) / way - 0.5f) < 0.4f;
    ways.push_back(moving * 32.0 * 1000.0 / kRate);
    double low = 1.0;
    for (double u = 0.0; u < 0.12; u += 0.005) low = std::min(low, rms(s.left, at(0.5 * i + u), at(0.5 * i + u + 0.02)));
    dips.push_back(level(s.left, 0.5 * i - 0.15, 0.5 * i - 0.03) - db(low));
  }
  std::sort(ways.begin(), ways.end()), std::sort(dips.begin(), dips.end());
  const size_t n = ways.size();
  EXPECT(ways[n / 10] < 14.0 && ways[n * 9 / 10] > 28.0 && ways[n / 2] > 8.0 && ways[n / 2] < 60.0,
         SAY("the finger's way takes %.0f, %.0f and %.0f ms: one in ten, half, nine in ten", ways[n / 10], ways[n / 2], ways[n * 9 / 10]));
  EXPECT(dips[n * 9 / 10] - dips[n / 10] > 3.0 && dips[n / 2] < 8.0 && dips[n * 9 / 10] < 12.0,
         SAY("the breath between two notes: %.1f, %.1f and %.1f dB", dips[n / 10], dips[n / 2], dips[n * 9 / 10]));
}

void levels_are_kept() {
  std::vector<Event> chord;
  for (int i = 0; i < 10; ++i) chord.push_back(on(0.0, 1 + i, 36.0f + 5.0f * i, 1.0f));
  const double ten = loudest(play({}, chord, 2.0));
  EXPECT(ten < 0.5, SAY("ten hard keys stay under the bend of the clip: %.2f", ten));
  double most = -100.0, least = 100.0, high = -100.0, low = 100.0;
  for (float note = 36.0f; note <= 84.0f; note += 4.0f) {
    // Three times over: no two are drawn alike, and it is the note that counts.
    const Stereo s = play({}, {on(0.0, 1, note), off(1.9, 1), on(2.6, 2, note), off(4.5, 2), on(5.2, 3, note)}, 7.2);
    const double p = db(loudest(s)), l = (level(s.left, 0.3, 1.9) + level(s.left, 2.9, 4.5) + level(s.left, 5.5, 7.1)) / 3.0;
    most = std::max(most, p), least = std::min(least, p);
    high = std::max(high, l), low = std::min(low, l);
  }
  EXPECT(least > -24.0 && most < -8.0, SAY("one note peaks between %.1f and %.1f dB", least, most));
  EXPECT(high - low < 5.0, SAY("the notes of one touch lie within %.1f dB", high - low));
  // A key's strength is the bow's: it is loud or soft, and hardly another colour.
  const Stereo soft = play(kStill, {on(0.0, 1, 50.0f, 0.3f)}, 1.5), hard = play(kStill, {on(0.0, 1, 50.0f, 1.0f)}, 1.5);
  const double louder = level(hard.left, 0.5, 1.4) - level(soft.left, 0.5, 1.4);
  const double colour = apart(partials(soft.left, midi(50.0f), 0.5, 1.4, 20), partials(hard.left, midi(50.0f), 0.5, 1.4, 20));
  EXPECT(louder > 6.0 && colour < 3.0, SAY("a hard key is %.1f dB louder and of nearly the same colour, %.1f dB apart", louder, colour));
}

}  // namespace

int main() {
  least_of = kParamMin, most_of = kParamMax;
  Conformance spec;
  spec.name = "solo-cello";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 14.0f;
  spec.max_peak = 1.01f;
  check_instrument(cello, spec);

  sings_from_soft_to_hard();
  is_in_tune();
  speaks_like_a_string();
  vibrato_comes_late_and_lies_right();
  low_strings_settle_and_notes_live();
  a_line_has_a_goal();
  long_notes_are_each_their_own();
  slow_notes_are_stopped();
  hair_is_heard_with_the_bow();
  turns_of_the_bow();
  a_shaking_finger_leads();
  wolf_howls_and_is_tamed();
  open_strings_ring_along();
  strings_have_their_own_voice();
  every_note_speaks();
  other_strokes();
  several_strings_at_once();
  joins_are_all_different();
  fingers_on_glass();
  nothing_clicks();
  the_same_in_every_block();
  the_bow_turns();
  keys_come_and_go();
  levels_are_kept();
  edges(livemix::solo_cello::Cello::kIs, 36.0f, 36.0f);

  cello.init(kRate);
  for (int i = 0; i < 8; ++i) cello.note_on(1 + i, midi(38.0f + 5.0f * i), 0.8f);
  report_cost("solo-cello, eight keys held", 4.0f, kRate, [] { render(cello, 4.0f, kRate); });
  return finish("solo-cello");
}
