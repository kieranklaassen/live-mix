// Solo Cello: what the player and the instrument have to do, measured.

#include <functional>

#include "../devices/solo-cello/solo_cello.h"
#include "support/test_kit.h"

using namespace testkit;
using namespace livemix;
using namespace livemix::solo_cello;

namespace {

constexpr float kRate = 48000.0f;
SoloCello cello;

float midi(float note) { return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f); }
double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
size_t at(double seconds, float rate = kRate) { return static_cast<size_t>(seconds * rate); }

// Something that happens at a moment: a key, a finger, a knob.
struct Event {
  double seconds;
  std::function<void(SoloCello&)> act;
};
Event on(double t, int id, float note, float gain = 0.7f) {
  return {t, [=](SoloCello& d) { d.note_on(id, midi(note), gain); }};
}
Event off(double t, int id) { return {t, [=](SoloCello& d) { d.note_off(id); }}; }
Event finger(double t, int id, int axis, float value) { return {t, [=](SoloCello& d) { d.note_finger(id, axis, value); }}; }
Event knob(double t, int id, float value) { return {t, [=](SoloCello& d) { d.set_param(id, value); }}; }

using Knobs = std::vector<std::pair<int, float>>;

// Renders with the events on the grid of the blocks, and reads the meters.
struct Watch {
  std::vector<float> slips, finger;
};
Stereo play(const Knobs& knobs, const std::vector<Event>& events, double seconds, float rate = kRate, int block = 32,
            Watch* watch = nullptr) {
  cello.init(rate);
  for (const auto& k : knobs) cello.set_param(k.first, k.second);
  Stereo out;
  std::vector<bool> done(events.size(), false);
  const size_t total = at(seconds, rate);
  while (out.left.size() < total) {
    const double now = static_cast<double>(out.left.size()) / rate;
    double next = seconds;
    for (size_t i = 0; i < events.size(); ++i) {
      if (done[i]) continue;
      if (events[i].seconds <= now + 1.0e-9) {
        events[i].act(cello);
        done[i] = true;
      } else {
        next = std::min(next, events[i].seconds);
      }
    }
    const size_t until = std::max<size_t>(1, static_cast<size_t>(std::ceil((next - now) * rate - 1.0e-6)));
    const int frames = static_cast<int>(std::min({static_cast<size_t>(block), total - out.left.size(), until}));
    cello.process(frames);
    for (int i = 0; i < frames; ++i) {
      out.left.push_back(cello.out_left()[i]);
      out.right.push_back(cello.out_right()[i]);
    }
    if (watch) {
      watch->slips.push_back(cello.meter(6));
      watch->finger.push_back(cello.meter(4));
    }
  }
  return out;
}

// The pitch over a stretch, from how far the phase of the tone near `hz` turns
// between its first and its second half.
double pitch(const std::vector<float>& x, double hz, double from, double to, float rate = kRate) {
  double found = hz;
  for (int pass = 0; pass < 3; ++pass) {
    const size_t a = at(from, rate), b = at(to, rate), half = (b - a) / 2;
    const double first = tone_phase(x, found, rate, a, a + half), second = tone_phase(x, found, rate, a + half, b);
    double turned = second - first;
    while (turned > M_PI) turned -= 2.0 * M_PI;
    while (turned < -M_PI) turned += 2.0 * M_PI;
    found += turned / (2.0 * M_PI * half / rate);
  }
  return found;
}

// The first `count` partials, in dB.
std::vector<double> partials(const std::vector<float>& x, double hz, double from, double to, int count) {
  std::vector<double> out;
  for (int n = 1; n <= count; ++n) out.push_back(db(tone_level(x, hz * n, kRate, at(from), at(to))));
  return out;
}
double apart(const std::vector<double>& a, const std::vector<double>& b) {
  double level = 0.0, sum = 0.0;
  for (size_t i = 0; i < a.size(); ++i) level += (a[i] - b[i]) / a.size();
  for (size_t i = 0; i < a.size(); ++i) sum += std::fabs(a[i] - b[i] - level) / a.size();
  return sum;
}
double level(const std::vector<float>& x, double from, double to, float rate = kRate) {
  return db(rms(x, at(from, rate), at(to, rate)));
}
double loudest(const Stereo& s) { return std::max(peak(s.left), peak(s.right)); }
double middle(std::vector<double> v) {
  return std::sort(v.begin(), v.end()), v.empty() ? 0.0 : v[v.size() / 2];
}
char text[240];
#define SAY(...) (std::snprintf(text, sizeof text, __VA_ARGS__), text)

// Without what the player's body adds: the instrument alone.
const Knobs kStill = {{kHand, 0.0f}, {kVibrato, 0.0f}, {kRoom, 0.0f}};
Knobs with(Knobs base, const Knobs& more) {
  base.insert(base.end(), more.begin(), more.end());
  return base;
}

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

// The same from all of the first partials, each by what it has to say: the lowest
// one of a low string is weak and half the wood's.
double pitch_of(const std::vector<float>& x, double hz, double from, double to) {
  double sum = 0.0, weights = 0.0;
  for (int n = 1; n <= 5; ++n) {
    const double w = tone_level(x, n * hz, kRate, at(from), at(to));
    sum += w * cents(pitch(x, n * hz, from, to), n * hz), weights += w;
  }
  return sum / weights;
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
    wander += std::sqrt(std::max(0.0, squares - sum * sum)) / 6.0;
  }
  EXPECT(wander > 1.6 && wander < 7.0, SAY("a partial wanders %.1f dB against the whole while a note is held", wander));
}

// Two notes to and fro between string and wood at the body's own note.
double beating(float wolf, float note) {
  const Stereo s = play({{kHand, 0.0f}, {kVibrato, 0.0f}, {kRoom, 0.0f}, {kSwell, 0.0f}, {kSympathy, 0.0f}, {kString, 2.0f}, {kWolf, wolf}}, {on(0.0, 1, note, 0.6f)}, 3.2);
  // The level in steps of 10 ms, and how much of it swings 3 to 8 times a second.
  std::vector<double> v;
  double mean = 0.0;
  for (double t = 1.0; t < 3.0; t += 0.01) v.push_back(rms(s.left, at(t), at(t + 0.02)));
  for (double x : v) mean += x / v.size();
  double most = 0.0;
  for (double hz = 3.0; hz <= 8.0; hz += 0.25) {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < v.size(); ++i) {
      const double w = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / v.size());
      re += w * (v[i] / mean - 1.0) * std::cos(2.0 * M_PI * hz * i * 0.01);
      im += w * (v[i] / mean - 1.0) * std::sin(2.0 * M_PI * hz * i * 0.01);
    }
    most = std::max(most, 4.0 * std::sqrt(re * re + im * im) / v.size());
  }
  return most;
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

// Whatever is asked of the player within reason, a note comes.
void every_note_speaks() {
  kit::Rng rng;
  rng.seed(20251u);
  int silent = 0, off_pitch = 0;
  for (int i = 0; i < 200; ++i) {
    const float note = 36.0f + std::floor(rng.uniform() * 40.0f);
    const Knobs k = {{kPress, 0.25f + 0.5f * rng.uniform()}, {kSpeed, 0.2f + 0.7f * rng.uniform()},
                     {kPlace, 0.9f * rng.uniform()},         {kAttack, 0.02f + 0.3f * rng.uniform()},
                     {kSwell, rng.uniform()},                {kVibrato, 0.7f * rng.uniform()},
                     {kRosin, 0.8f * rng.uniform()},         {kSympathy, rng.uniform()},
                     {kWolf, 0.5f * rng.uniform()},          {kMute, 0.6f * rng.uniform()},
                     {kString, std::floor(rng.uniform() * 4.99f)}};
    const Stereo s = play(k, {on(0.0, 1, note, 0.35f + 0.6f * rng.uniform())}, 0.9);
    if (level(s.left, 0.45, 0.88) < -50.0) ++silent;
    double near = 0.0, away = 0.0;
    for (int n = 1; n <= 5; ++n) {
      near += std::pow(tone_level(s.left, n * midi(note), kRate, at(0.5), at(0.88)), 2);
      away += std::pow(tone_level(s.left, (n + 0.5) * midi(note), kRate, at(0.5), at(0.88)), 2);
    }
    if (near < 4.0 * away) ++off_pitch;
  }
  // A bow that is only thrown at the string sounds however light the hand is.
  const double light = level(play({{kStroke, kThrown}, {kPress, 0.12f}}, {on(0.0, 1, 50.0f)}, 0.8).left, 0.02, 0.6);
  EXPECT(light > -42.0, SAY("a light thrown bow is heard: %.1f dB", light));
  EXPECT(silent == 0 && off_pitch <= 4, SAY("200 random players: %d notes do not speak, %d have no clear pitch", silent, off_pitch));
}

void other_strokes() {
  // Plucked: loudest at once, and it dies.
  const Stereo pluck = play({{kStroke, kPlucked}}, {on(0.0, 1, 43.0f)}, 2.0);
  const double fell = level(pluck.left, 0.02, 0.12) - level(pluck.left, 1.0, 1.4);
  EXPECT(fell > 6.0 && fell < 45.0 && level(pluck.left, 0.0, 0.3) > -40.0, SAY("a plucked string falls %.1f dB in a second", fell));

  // A free string is stiff: its high partials run ahead. The bow would lock them.
  const Stereo free = play(with(kStill, {{kStroke, kPlucked}, {kString, 1.0f}}), {on(0.0, 1, 43.0f)}, 1.0);
  const double base = pitch(free.left, midi(43.0f), 0.1, 0.5), ahead = cents(pitch(free.left, 10.06 * base, 0.1, 0.3) / 10.0, base);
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

double difference(const std::vector<float>& a, const std::vector<float>& b) {
  double most = 0.0;
  for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) most = std::max(most, std::fabs(static_cast<double>(a[i]) - b[i]));
  return most;
}

void fingers_on_glass() {
  const std::vector<Event> keys = {on(0.0, 1, 50.0f), off(1.2, 1)};
  auto and_then = [&](std::vector<Event> more) {
    std::vector<Event> all = keys;
    all.insert(all.end(), more.begin(), more.end());
    return all;
  };
  const Stereo plain = play({}, keys, 2.0);

  // What is not for this note, or is no number, changes nothing.
  const Stereo same = play({}, and_then({finger(0.5, 7, 0, 5.0f), finger(0.5, 1, 0, std::nanf("")), finger(0.5, 1, 3, 1.0f), finger(0.5, -1, 1, 1.0f), finger(1.5, 9, 1, 1.0f)}), 2.0);
  EXPECT(same.left == plain.left && same.right == plain.right, "a note no finger speaks to sounds bit for bit as before");

  // The bend: an octave each way and two octaves, on the note where it stops.
  double worst = 0.0;
  for (float bend : {-12.0f, 12.0f, 24.0f, 2.0f}) {
    const Stereo s = play(kStill, {on(0.0, 1, 52.0f), finger(0.6, 1, 0, bend)}, 1.8);
    worst = std::max(worst, std::fabs(cents(pitch(s.left, midi(52.0f + bend), 1.1, 1.7), midi(52.0f + bend))));
  }
  EXPECT(worst < 3.0, SAY("a bent note is in tune where it stops: %.2f cents", worst));
  for (float bend : {-48.0f, 48.0f}) {
    const Stereo s = play({}, {on(0.0, 1, 40.0f), on(0.0, 2, 76.0f), finger(0.3, 1, 0, bend), finger(0.3, 2, 0, bend), off(1.0, 1), off(1.0, 2)}, 1.4);
    EXPECT(finite(s.left) && loudest(s) < 1.0, SAY("a bend of %.0f semitones stays whole: %.2f", bend, loudest(s)));
  }

  // The press: from a whisper to a full bow, louder and brighter, and no jump.
  const Stereo soft = play(kStill, {on(0.0, 1, 50.0f), finger(0.4, 1, 1, 0.1f)}, 1.6);
  const Stereo hard = play(kStill, {on(0.0, 1, 50.0f), finger(0.4, 1, 1, 1.0f)}, 1.6);
  const double louder = level(hard.left, 0.8, 1.5) - level(soft.left, 0.8, 1.5);
  const double brighter = db(energy_above(hard.left, 1500.0, kRate, at(0.8), at(1.5))) - db(energy_above(soft.left, 1500.0, kRate, at(0.8), at(1.5)));
  EXPECT(louder > 14.0 && brighter > 1.5, SAY("a hard finger is %.1f dB louder than a soft one and %.1f brighter", louder, brighter));
  const Stereo taken = play(kStill, {on(0.0, 1, 50.0f), finger(0.8, 1, 1, 0.7f)}, 1.4), left = play(kStill, {on(0.0, 1, 50.0f)}, 1.4);
  EXPECT(max_step(taken.left, at(0.79), at(0.85)) < 1.5 * max_step(left.left, at(0.7), at(0.9)), "the finger takes over without a jump");

  // The place on the key is the place of the bow.
  auto bright = [](float slide) {
    const Stereo s = play(kStill, {on(0.0, 1, 50.0f), finger(0.3, 1, 2, slide)}, 1.6);
    return partials(s.left, midi(50.0f), 0.8, 1.5, 20);
  };
  const auto board = bright(0.0f), middle_of_it = bright(0.5f), bridge = bright(1.0f), untouched = partials(play(kStill, {on(0.0, 1, 50.0f)}, 1.6).left, midi(50.0f), 0.8, 1.5, 20);
  EXPECT(apart(board, bridge) > 4.0 && apart(middle_of_it, untouched) < 0.1, SAY("from board to bridge under one finger: %.1f dB apart", apart(board, bridge)));

  // One note of two moves and the other stays.
  const Stereo pair = play(kStill, {on(0.0, 1, 45.0f), on(0.0, 2, 57.4f), finger(0.6, 2, 0, 3.0f)}, 1.8);
  EXPECT(std::fabs(cents(pitch(pair.left, midi(45.0f), 1.0, 1.7), midi(45.0f))) < 4.0 && tone_level(pair.left, midi(60.4f), kRate, at(1.0), at(1.7)) > 8.0 * tone_level(pair.left, midi(57.4f), kRate, at(1.0), at(1.7)),
         "one finger of two moves its own note alone");

  // A key that is up still rings, and its finger still moves it.
  const Stereo tail = play(with(kStill, {{kRelease, 3.0f}}), {on(0.0, 1, 57.5f), off(0.8, 1), finger(0.9, 1, 0, -2.0f)}, 1.8);
  EXPECT(tone_level(tail.left, midi(55.5f), kRate, at(1.1), at(1.6)) > 5.0 * tone_level(tail.left, midi(57.5f), kRate, at(1.1), at(1.6)), "a ringing note bends");

  kit::Rng rng;
  rng.seed(77u);
  std::vector<Event> wild = {on(0.0, 1, 45.0f), on(0.0, 2, 60.0f)};
  for (int i = 0; i < 1000; ++i) {
    const int axis = static_cast<int>(rng.uniform() * 2.999f);
    wild.push_back(finger(0.05 + 0.002 * i, 1 + (i & 1), axis, axis == 0 ? 12.0f * rng.bipolar() : rng.uniform()));
  }
  const Stereo storm = play({}, wild, 2.4);
  EXPECT(finite(storm.left) && loudest(storm) < 1.0, SAY("a thousand values a note: %.2f at most", loudest(storm)));
}

// A jump in the wave, against what the same music does where nothing happens.
double jolt(const std::vector<float>& x, double from, double to) {
  double most = 0.0;
  for (size_t i = at(from) + 2; i < at(to) && i < x.size(); ++i) most = std::max(most, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  return most;
}
void nothing_clicks() {
  const Stereo quiet = play({}, {on(0.0, 1, 50.0f), on(0.0, 2, 57.0f)}, 2.0);
  const double usual = jolt(quiet.left, 0.2, 2.0);
  std::vector<Event> steals;
  for (int i = 0; i < 12; ++i) steals.push_back(on(0.15 * i, 1 + i, 45.0f + 5.0f * (i % 6)));
  const double stolen = jolt(play({}, steals, 2.0).left, 0.2, 2.0);
  std::vector<Event> again;
  for (int i = 0; i < 12; ++i) again.push_back(on(0.12 * i, 1, i % 3 == 1 ? 53.0f : 50.0f));
  const double struck = jolt(play({}, again, 1.6).left, 0.2, 1.6);
  std::vector<Event> choices = {on(0.0, 1, 50.0f), on(0.0, 2, 57.0f)};
  for (int i = 0; i < 12; ++i) choices.push_back(knob(0.2 + 0.1 * i, i % 3 == 0 ? kStroke : (i % 3 == 1 ? kString : kLeftHand), static_cast<float>(i % 3)));
  const double chosen = jolt(play({}, choices, 1.8).left, 0.2, 1.8);
  EXPECT(stolen < 4.0 * usual && struck < 4.0 * usual && chosen < 4.0 * usual, SAY("no clicks: %.3f as it sounds, %.3f stealing, %.3f striking again, %.3f choosing", usual, stolen, struck, chosen));

  // Every knob from end to end while two strings sound.
  double worst = 0.0;
  int which = 0;
  for (int id = 0; id < kNumParams; ++id) {
    std::vector<Event> sweep = {on(0.0, 1, 48.0f), on(0.0, 2, 57.0f)};
    for (int i = 0; i <= 60; ++i) {
      const float u = i / 60.0f;
      sweep.push_back(knob(0.3 + 0.01 * i, id, kParamMin[id] + (kParamMax[id] - kParamMin[id]) * (id == kVolume ? 0.8f * u : u)));
    }
    const Stereo s = play({}, sweep, 1.0);
    const double jump = jolt(s.left, 0.2, 1.0) / std::max(loudest(s), 0.05);
    if (jump > worst) worst = jump, which = id;
    EXPECT(finite(s.left) && loudest(s) < 1.01, SAY("knob %d swept while it sounds stays whole", id));
  }
  EXPECT(worst < 1.6, SAY("no knob clicks when it is swept: %.2f at knob %d", worst, which));
}

void the_same_in_every_block() {
  const std::vector<Event> music = {on(0.0, 1, 50.0f), on(0.3, 2, 55.0f), off(0.5, 1), off(0.8, 2)};
  // A silence long enough to fall asleep in, and the same again after it.
  std::vector<Event> twice = music;
  for (const Event& e : music) twice.push_back({e.seconds + 4.0, e.act});
  const Stereo whole = play({{kRoom, 0.1f}, {kSympathy, 0.1f}}, twice, 5.6, kRate, 128);
  EXPECT(peak(whole.left, at(3.6), at(3.95)) == 0.0, "it falls quite silent between");
  for (int block : {1, 2048}) {
    const Stereo other = play({{kRoom, 0.1f}, {kSympathy, 0.1f}}, twice, 5.6, kRate, block);
    const double off_by = std::max(difference(whole.left, other.left), difference(whole.right, other.right));
    EXPECT(off_by < 1.0e-5, SAY("blocks of %d give the same sound: %g", block, off_by));
  }
}

void keys_come_and_go() {
  // Nothing of what was played before an init is left after it: not the haste of a
  // bow that was leaving one string for another either.
  const std::vector<Event> slow = {on(0.0, 1, 50.0f), off(0.6, 1)};
  const Knobs lasting = {{kRelease, 4.0f}};
  const Stereo first = play(lasting, slow, 1.6);
  play({}, {on(0.0, 1, 50.0f), on(0.4, 2, 57.0f), on(0.42, 3, 50.0f), on(0.44, 4, 57.0f)}, 0.45);
  EXPECT(play(lasting, slow, 1.6).left == first.left, "an init leaves nothing behind");
  // Back on a string it was just leaving, the bow leaves it as slowly as it is asked to.
  const Stereo returns = play(with(kStill, lasting), {knob(0.0, kString, 3.0f), on(0.0, 1, 50.0f), knob(0.5, kString, 4.0f), on(0.5, 2, 64.0f), knob(0.53, kString, 3.0f), on(0.53, 3, 52.0f), off(0.7, 1), off(0.7, 2), off(1.2, 3)}, 1.8);
  EXPECT(level(returns.left, 1.4, 1.6) > level(returns.left, 0.9, 1.15) - 9.0, "a bow that comes back is in no haste to go");
  // There is one bow: gone over to the next string it leaves the last to ring.
  const Stereo over = play(kStill, {on(0.0, 1, 50.0f), on(1.0, 2, 64.0f), off(1.05, 1)}, 1.6);
  const double gone = db(tone_level(over.left, midi(50.0f), kRate, at(0.6), at(0.95))) - db(tone_level(over.left, midi(50.0f), kRate, at(1.25), at(1.6)));
  EXPECT(gone > 12.0, SAY("the string the bow has left is %.1f dB down a quarter of a second later", gone));
  // One id for three notes, and one release.
  const Stereo s = play({{kRoom, 0.0f}, {kSympathy, 0.1f}}, {on(0.0, 5, 50.0f), on(0.3, 5, 57.0f), on(0.6, 5, 50.0f), off(1.0, 5)}, 6.0);
  EXPECT(level(s.left, 0.7, 1.0) > -45.0 && peak(s.left, at(5.5), at(6.0)) == 0.0, "one id used three times ends with one release");
  // Two keys held: when the later goes the hand returns to the first.
  const Stereo back = play(kStill, {on(0.0, 1, 50.0f), on(0.5, 2, 52.0f), off(1.0, 2)}, 2.2);
  EXPECT(std::fabs(cents(pitch(back.left, midi(50.0f), 1.5, 2.1), midi(50.0f))) < 3.0, "the hand goes back to a key that is still held");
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
  // A key's strength is the bow's, and changes more than the level.
  const Stereo soft = play(kStill, {on(0.0, 1, 50.0f, 0.3f)}, 1.5), hard = play(kStill, {on(0.0, 1, 50.0f, 1.0f)}, 1.5);
  const double louder = level(hard.left, 0.5, 1.4) - level(soft.left, 0.5, 1.4);
  const double colour = apart(partials(soft.left, midi(50.0f), 0.5, 1.4, 20), partials(hard.left, midi(50.0f), 0.5, 1.4, 20));
  EXPECT(louder > 6.0 && colour > 1.5, SAY("a hard key is %.1f dB louder and another colour by %.1f", louder, colour));
}

}  // namespace

int main() {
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
  keys_come_and_go();
  levels_are_kept();

  cello.init(kRate);
  for (int i = 0; i < 8; ++i) cello.note_on(1 + i, midi(38.0f + 5.0f * i), 0.8f);
  report_cost("solo-cello, eight keys held", 4.0f, kRate, [] { render(cello, 4.0f, kRate); });
  return finish("solo-cello");
}
