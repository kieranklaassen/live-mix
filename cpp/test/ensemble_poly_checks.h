#pragma once

// For ensemble_poly_test.cpp: a player of the device, its measures, and the
// checks of what hands do: contours, lines, edges, keys and fingers.

#include <cstdarg>

namespace {

using namespace testkit;
using namespace livemix::ensemble_poly;

livemix::EnsemblePoly device;

const char* label(const char* form, ...) {
  static char text[8][200];
  static int at = 0;
  at = (at + 1) % 8;
  va_list args;
  va_start(args, form);
  std::vsnprintf(text[at], sizeof text[at], form, args);
  va_end(args);
  return text[at];
}

struct Setting {
  int id;
  float value;
};

struct Player {
  float rate;
  explicit Player(std::initializer_list<Setting> with = {}, float r = 48000.0f) : rate(r) {
    device.init(r);
    set(with);
  }
  void set(std::initializer_list<Setting> with) {
    for (const Setting& s : with) device.set_param(s.id, s.value);
  }
  void on(int id, float hz, float gain = 0.7f) { device.note_on(id, hz, gain); }
  void off(int id) { device.note_off(id); }
  void finger(int id, int axis, float value) { device.note_finger(id, axis, value); }
  Stereo play(float seconds, int block = kBlock) { return render(device, seconds, rate, block); }
  Stereo note(float hz, float seconds, float gain = 0.7f) {
    on(1, hz, gain);
    return play(seconds);
  }
};

// One voice as its circuit gives it: no drift, no effect, no vibrato, level.
Player plain(std::initializer_list<Setting> with = {}, float rate = 48000.0f) {
  Player p({{kDrift, 0.0f}, {kEffect, 0.0f}, {kLfoAmount, 0.0f}, {kSustain, 1.0f}, {kAttack, 0.002f},
            {kEnvAmount, 0.0f}, {kWave, 0.0f}, {kSubOctave, 0.0f}, {kSub, 0.4f}, {kCutoff, 1150.0f},
            {kResonance, 0.12f}, {kKeyFollow, 0.45f}, {kRelease, 1.4f}, {kEffectAmount, 0.65f}, {kVolume, -9.0f}},
           rate);
  p.set(with);
  return p;
}

// A dark patch, so that any edge stands out.
Player dark(std::initializer_list<Setting> with = {}) {
  Player p({{kCutoff, 160.0f}, {kEnvAmount, 0.1f}, {kKeyFollow, 0.0f}, {kAttack, 0.05f}, {kWave, 0.0f},
            {kSubOctave, 0.0f}, {kSub, 0.4f}, {kResonance, 0.12f}, {kDecay, 7.0f}, {kSustain, 0.66f},
            {kEffect, 3.0f}, {kEffectAmount, 0.65f}, {kVolume, -9.0f}});
  p.set(with);
  return p;
}

float note_hz(int note) { return 440.0f * std::exp2(static_cast<float>(note - 69) / 12.0f); }

std::vector<float> mixed(const std::vector<float>& a, float ga, const std::vector<float>& b, float gb) {
  std::vector<float> out(a.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = ga * a[i] + gb * b[i];
  return out;
}
std::vector<float> mono(const Stereo& x) { return mixed(x.left, 0.5f, x.right, 0.5f); }

// How far a steady tone is from `hz`, by how its phase moves over the span.
double cents_off(const std::vector<float>& x, double hz, float from, float to, double rate = 48000.0,
                 double window = 0.1) {
  const size_t a = static_cast<size_t>(from * rate), b = static_cast<size_t>(to * rate);
  const size_t whole = static_cast<size_t>(std::round(std::floor(window * hz) * rate / hz));
  const size_t hop = static_cast<size_t>(0.004 * rate);
  double moved = 0.0, last = 0.0;
  int hops = 0;
  for (size_t at = a; at + whole <= b; at += hop, ++hops) {
    const double now = tone_phase(x, hz, rate, at, at + whole);
    const double step = now - last;
    if (hops > 0) moved += step - 2.0 * testkit::kPi * std::round(step / (2.0 * testkit::kPi));
    last = now;
  }
  const double seconds = static_cast<double>((hops - 1) * static_cast<double>(hop)) / rate;
  return 1200.0 * std::log2(1.0 + moved / (2.0 * testkit::kPi * seconds * hz));
}

// How far the level goes up and down from the first second on, in windows of a
// tenth: of one partial, or of the whole sound where `hz` is none.
double moves_db(const std::vector<float>& x, double hz = 0.0) {
  double lo = 1.0e9, hi = 0.0;
  for (size_t at = 48000; at + 4800 <= x.size(); at += 2400) {
    const double level = hz > 0.0 ? tone_level(x, hz, 48000, at, at + 4800) : rms(x, at, at + 4800);
    lo = std::min(lo, level);
    hi = std::max(hi, level);
  }
  return db(hi) - db(lo);
}

// The share of a partial's level that goes up and down at `rate` a second.
double trembling(const std::vector<float>& x, double hz, double rate) {
  std::vector<float> level;
  for (size_t at = 48000; at + 1920 <= x.size(); at += 480) {
    level.push_back(static_cast<float>(tone_level(x, hz, 48000, at, at + 1920)));
  }
  const double middle = mean(level);
  for (float& v : level) v -= static_cast<float>(middle);
  return tone_level(level, rate, 100.0) / middle;
}

// The largest edge: what is left of the sound when it has been differenced
// four times, which takes a dark tone away and leaves a click. What is under
// -80 dBFS then, where the top is lifted by up to 24 dB, is none.
constexpr double kNoEdge = 1.0e-4;
double edge(const std::vector<float>& x) {
  double worst = 0.0;
  for (size_t i = 4; i < x.size(); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 4.0 * x[i - 1] + 6.0 * x[i - 2] - 4.0 * x[i - 3] + x[i - 4]));
  }
  return worst;
}

double level_at(const std::vector<float>& x, float from, float to) {
  return db(rms(x, static_cast<size_t>(from * 48000.0f), static_cast<size_t>(to * 48000.0f)));
}
double partial_db(const std::vector<float>& x, double over, double under, size_t from = 0) {
  return db(tone_level(x, over, 48000, from) / tone_level(x, under, 48000, from));
}

void check_contour() {
  for (float attack : {0.2f, 0.5f, 3.0f}) {
    const Stereo out = plain({{kAttack, attack}, {kSub, 0.0f}}).note(220.0f, attack * 2.0f + 0.2f);
    // A capacitor filled from above: 57 % full at 39 % of the time.
    EXPECT_NEAR(level_at(out.left, attack * 0.36f, attack * 0.42f) - level_at(out.left, attack * 1.5f, attack * 2.0f + 0.2f),
                -4.9, 1.5, "a note is half way up where its contour is");
  }
  Player p = plain({{kSustain, 0.25f}, {kDecay, 0.4f}, {kRelease, 2.0f}});
  const Stereo held = p.note(220.0f, 1.5f);
  EXPECT_NEAR(level_at(held.left, 1.0f, 1.4f) - level_at(held.left, 0.004f, 0.012f), -12.0, 3.0, "it falls to Sustain");
  p.off(1);
  EXPECT_NEAR(rt60(p.play(2.0f).left, 48000, 0.05), 2.0, 0.15, "and rings for Release");
  livemix::ensemble_poly_detail::Contour empties;  // held with Sustain at none: to nothing, and no slow crumbs
  empties.set(0.1f, 0.01f, 0.0f, 0.01f, 0.01f);
  empties.strike();
  for (int i = 0; i < 20000; ++i) empties.next();
  EXPECT(empties.level() == 0.0f, "a held note with no Sustain comes to exact rest");
  // The gate: open and level while the key is down, shut at once after it.
  p = plain({{kAmpShape, 1.0f}, {kAttack, 1.0f}, {kRelease, 5.0f}});
  const Stereo gate = p.note(220.0f, 1.0f);
  EXPECT(std::fabs(level_at(gate.left, 0.02f, 0.1f) - level_at(gate.left, 0.8f, 1.0f)) < 0.7, "a gate is open at once");
  p.off(1);
  p.play(0.1f);
  EXPECT(db(peak(p.play(0.3f).left)) < -90.0, "and shut within a tenth of a second");
  // Touch changes the tone as well as the level.
  const Stereo soft = Player({{kEffect, 0.0f}}).note(220.0f, 1.5f, 0.2f), hard = Player({{kEffect, 0.0f}}).note(220.0f, 1.5f, 1.0f);
  const double louder = db(rms(hard.left) / rms(soft.left));
  const double brighter = partial_db(hard.left, 2200.0, 220.0, 24000) - partial_db(soft.left, 2200.0, 220.0, 24000);
  EXPECT(louder > 5.0 && brighter > 6.0, label("from a soft key to a hard one: %.1f dB louder, tenth partial %.1f dB up", louder, brighter));
}

// A slow note has a shape, vibrato comes late, a unison line is joined.
void check_line() {
  const Stereo shaped = Player({{kEffect, 0.0f}}).note(220.0f, 4.0f);
  double lo = 0.0, hi = -200.0;
  for (int i = 2; i < 40; ++i) {
    lo = std::min(lo, level_at(shaped.left, 0.1f * i, 0.1f * i + 0.1f));
    hi = std::max(hi, level_at(shaped.left, 0.1f * i, 0.1f * i + 0.1f));
  }
  EXPECT(hi - lo > 3.0 && hi - lo < 9.0, label("a held note moves by %.1f dB", hi - lo));

  const Stereo sung = plain({{kLfoAmount, 0.5f}}).note(440.0f, 4.0f);
  double early = 0.0, late = 0.0, sum = 0.0;
  int count = 0;
  for (float t = 0.05f; t < 3.8f; t += 0.01f) {
    const double off = cents_off(sung.left, 440.0, t, t + 0.11f);
    if (t < 0.25f) early = std::max(early, std::fabs(off));
    if (t <= 1.5f) continue;
    late = std::max(late, std::fabs(off));
    sum += off;
    ++count;
  }
  EXPECT(early < 0.25 * late && late > 5.0, label("vibrato is %.1f cents at first and %.1f later", early, late));
  EXPECT(std::fabs(sum / count) < 2.0, label("and its middle is the note: %.2f cents", sum / count));

  // Unison from key to key: the time to come within 25 cents of the new note.
  // Each is the mean of six moves, and no two of them are alike.
  double times[3] = {}, shortest = 1.0, longest = 0.0;
  const float to[3] = {246.94f, 440.0f, 110.0f};
  for (int i = 0; i < 3; ++i) {
    Player p = plain({{kPlay, 1.0f}, {kSub, 0.0f}});
    p.on(1, 220.0f);
    for (int again = 0; again < 6; ++again) {
      p.play(0.3f);
      p.on(2, to[i]);
      const Stereo moved = p.play(0.35f);
      double last = 0.0;
      for (float t = 0.0f; t < 0.28f; t += 0.002f) {
        if (std::fabs(cents_off(moved.left, to[i], t, t + 0.032f, 48000.0, 0.028)) > 25.0) last = t + 0.016;
      }
      times[i] += last / 6.0;
      shortest = i == 2 ? std::min(shortest, last) : shortest;
      longest = i == 2 ? std::max(longest, last) : longest;
      p.off(2);
    }
  }
  EXPECT(longest > 1.4 * shortest, label("the same octave takes from %.0f to %.0f ms", 1000 * shortest, 1000 * longest));
  EXPECT(times[0] > 0.015 && times[1] > times[0] && times[2] > times[1] && times[2] < 0.25,
         label("a second takes %.0f ms, an octave up %.0f, an octave down %.0f", 1000 * times[0], 1000 * times[1], 1000 * times[2]));
}

void check_clicks() {
  Player p = dark();
  for (int i = 0; i < 6; ++i) p.on(i + 1, note_hz(48 + 5 * i), 0.8f);
  p.play(1.0f);
  const double quiet = std::max(edge(p.play(3.0f).left), 2.0e-6);
  // Seventh to twelfth keys, each of which takes a voice that sounds, and the
  // same keys struck again.
  double worst = 0.0;
  for (int i = 0; i < 12; ++i) {
    p.on(10 + i % 6, note_hz(50 + 5 * (i % 6)), 0.8f);
    worst = std::max(worst, edge(p.play(0.11f).left));
  }
  EXPECT(worst < std::max(4.0 * quiet, kNoEdge), label("a voice that is taken or struck again has no edge: %.1f dBFS", db(worst)));
  // Every knob from end to end and back in 60 steps while a chord sounds, and
  // every choice.
  for (int id = 0; id < kNumParams; ++id) {
    p = dark({{kPlay, id == kGlide ? 1.0f : id == kTempo ? 2.0f : 0.0f}});
    for (int i = 0; i < 4; ++i) p.on(i + 1, note_hz(48 + 5 * i), 0.8f);
    p.play(0.8f);
    const bool opens = id == kCutoff || id == kEnvAmount || id == kResonance || id == kVolume || id == kAttack || id == kKeyFollow || id == kTempo;
    worst = 0.0;
    for (int s = 0; s <= 60; ++s) {
      const float at = 1.0f - std::fabs(static_cast<float>(s) / 30.0f - 1.0f);
      // Those that open the sound are moved a tenth of the way.
      p.set({{id, kParamMin[id] + (kParamMax[id] - kParamMin[id]) * (opens ? 0.012f * at : at)}});
      const double now = edge(p.play(0.02f).left);
      if (s > 0) worst = std::max(worst, now);
    }
    EXPECT(worst < std::max(8.0 * quiet, kNoEdge), label("knob %d swept: edges of %.1f dBFS", id, db(worst)));
  }
}

void check_keys() {
  // One id at one pitch, another and the first again, then a single off.
  for (int play : {0, 1, 2, 3, 4}) {
    Player p({{kPlay, static_cast<float>(play)}, {kRelease, 0.2f}});
    for (float hz : {220.0f, 330.0f, 220.0f}) {
      p.on(7, hz, 0.8f);
      p.play(0.1f);
    }
    p.off(7);
    p.play(1.5f);
    EXPECT(peak(p.play(0.5f).left) == 0.0, "an id that came back leaves no voice behind");
  }
  // A key that is let go in unison gives the voices back to the one beneath.
  Player p = plain({{kPlay, 1.0f}, {kSub, 0.0f}});  // the sub's third partial is the other key
  p.note(220.0f, 0.3f);
  p.on(2, 330.0f);
  p.play(0.3f);
  p.off(2);
  p.play(0.2f);
  EXPECT(partial_db(p.play(0.5f).left, 220.0, 330.0) > 14.0, "the key beneath is found again");
  // Ways of playing changed under a held chord: the keys go on.
  p = plain();
  for (int i = 0; i < 3; ++i) p.on(i + 1, note_hz(57 + 4 * i));
  for (int play : {2, 1, 5, 0}) {
    p.set({{kPlay, static_cast<float>(play)}});
    EXPECT(rms(p.play(0.6f).left) > 0.005, "keys that are down sound on in another way of playing");
  }
  for (int i = 0; i < 3; ++i) p.off(i + 1);
  p.play(3.0f);
  EXPECT(peak(p.play(0.5f).left) == 0.0, "and end when they are let go");
}

void check_fingers() {
  // None sent: not a bit is changed by fingers of keys that are not there.
  const Stereo alone = Player().note(220.0f, 1.0f);
  Player p;
  p.on(1, 220.0f);
  for (int axis = -1; axis < 5; ++axis) {
    p.finger(99, axis, 0.3f);
    p.finger(1, axis, std::nanf(""));
  }
  const Stereo untouched = p.play(1.0f);
  EXPECT(alone.left == untouched.left && alone.right == untouched.right, "a note with no finger sent sounds as it did, bit for bit");

  // Bend: an octave down and up again, and to both ends, where it holds.
  p = plain();
  p.note(440.0f, 0.3f);
  float from = 0.0f;
  for (float to : {-12.0f, 0.0f, 7.5f, 48.0f, -48.0f, 0.0f}) {
    for (int i = 1; i <= 40; ++i) {
      p.finger(1, 0, from + (to - from) * static_cast<float>(i) / 40.0f);
      p.play(0.005f);
    }
    from = to;
    p.play(0.08f);
    const Stereo there = p.play(1.0f);
    const double off = to < 48.0f ? cents_off(there.left, 440.0 * std::exp2(to / 12.0), 0.05f, 0.95f) : 0.0;
    EXPECT(finite(there.left) && std::fabs(off) < 1.0, label("bent by %.1f it is %.2f cents out", to, off));
  }

  // Press: level and tone go up together, from where the touch was, with no
  // jump. Slide: the filter, about its knob.
  double loud[3], bright[3], front[3];
  for (int i = 0; i < 3; ++i) {
    for (int axis : {1, 2}) {
      p = plain();
      p.on(1, 220.0f, 0.6f);
      p.finger(1, axis, axis == 1 ? 0.1f + 0.4f * static_cast<float>(i) : 0.5f * static_cast<float>(i));
      p.play(0.5f);
      const Stereo out = p.play(0.5f);
      if (axis == 1) loud[i] = db(rms(out.left));
      (axis == 1 ? bright : front)[i] = partial_db(out.left, 2200.0, 220.0);
    }
  }
  EXPECT(loud[2] - loud[0] > 6.0 && loud[1] > loud[0] && bright[2] - bright[0] > 6.0 && bright[1] > bright[0],
         label("press: %.1f dB louder, tenth partial %.1f dB up", loud[2] - loud[0], bright[2] - bright[0]));
  EXPECT(front[1] - front[0] > 8.0 && front[2] - front[1] > 4.0, label("slide: %.1f dB to the middle, %.1f to the back", front[1] - front[0], front[2] - front[1]));

  // The first press takes over in some 30 ms, not at once.
  p = plain({{kCutoff, 4000.0f}});
  p.note(440.0f, 0.5f, 0.2f);
  p.finger(1, 1, 1.0f);
  const Stereo over = p.play(0.3f);
  const double at_once = level_at(over.left, 0.0f, 0.005f) - level_at(over.left, 0.2f, 0.3f);
  EXPECT(at_once < -4.0 && level_at(over.left, 0.09f, 0.1f) - level_at(over.left, 0.2f, 0.3f) > -1.0,
         label("press takes over from the touch: %.1f dB under it at first", at_once));
  // An id that is struck again elsewhere: its finger lies on the new note, and
  // the one that still rings is left alone.
  p = plain({{kRelease, 4.0f}, {kSub, 0.0f}});
  p.note(220.0f, 0.2f);
  p.off(1);
  p.note(330.0f, 0.1f);
  p.finger(1, 0, 2.0f);
  p.play(0.1f);
  EXPECT(std::fabs(cents_off(p.play(0.6f).left, 220.0, 0.0f, 0.6f)) < 1.0, "a note let go is not bent by the finger of the next");

  // One note of a chord moves and the other stays; a note bends as it rings.
  for (int axis = 0; axis < 3; ++axis) {
    double still[2];
    for (int moved = 0; moved < 2; ++moved) {
      p = plain({{kRelease, 4.0f}, {kSub, 0.0f}});
      p.on(1, 220.0f);
      p.on(2, 330.0f);
      p.play(0.2f);
      p.off(2);
      if (moved) p.finger(2, axis, axis == 0 ? 2.0f : 0.9f);
      p.play(0.1f);
      const Stereo both = p.play(0.6f);
      still[moved] = db(tone_level(both.left, 220.0, 48000));
      if (moved && axis == 0) {
        EXPECT(std::fabs(cents_off(both.left, 220.0, 0.0f, 0.6f)) < 1.0, "the other note stays");
        EXPECT(partial_db(both.left, 330.0 * std::exp2(1.0 / 6.0), 330.0) > 20.0, "a note bends while it rings on");
      }
    }
    EXPECT(std::fabs(still[1] - still[0]) < 0.15, label("axis %d moves its own note alone: %.2f dB on the other", axis, still[1] - still[0]));
  }

  // Two hundred steps a second on a dark note have no edge.
  p = dark();
  p.note(110.0f, 1.0f);
  const double quiet = edge(p.play(1.0f).left);
  double worst = 0.0;
  for (int i = 0; i < 200; ++i) {
    const float turn = std::sin(static_cast<float>(i) * 0.1f);
    p.finger(1, 0, 2.0f * turn);
    p.finger(1, 1, 0.7f + 0.2f * turn);
    p.finger(1, 2, 0.45f + 0.05f * turn);
    worst = std::max(worst, edge(p.play(0.005f).left));
  }
  EXPECT(worst < std::max(4.0 * quiet, kNoEdge), label("a moving finger makes no edge: %.1f dBFS", db(worst)));

  // A thousand values of any kind.
  p = Player();
  bool well = true;
  for (int i = 0; i < 1000; ++i) {
    if (i % 90 == 0) p.on(i % 7, 110.0f * static_cast<float>(1 + i % 5), 0.8f);
    if (i % 130 == 60) p.off(i % 7);
    p.finger(i % 7, i % 3, white() * (i % 11 == 0 ? 1.0e20f : 50.0f));
    const Stereo out = p.play(0.004f);
    well = well && finite(out.left) && peak(out.left) < 1.01;
  }
  EXPECT(well, "a thousand random fingers stay in bounds");
}

}  // namespace
