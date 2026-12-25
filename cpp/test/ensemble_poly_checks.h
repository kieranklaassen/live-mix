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

struct Player {
  float rate;
  explicit Player(float r = 48000.0f) : rate(r) { device.init(r); }
  void set(int id, float value) { device.set_param(id, value); }
  void on(int id, float hz, float gain) { device.note_on(id, hz, gain); }
  void off(int id) { device.note_off(id); }
  Stereo play(float seconds, int block = kBlock) { return render(device, seconds, rate, block); }
};

// One voice as its circuit gives it: no drift, no effect, no vibrato, level.
Player plain(float rate = 48000.0f) {
  Player p(rate);
  p.set(kDrift, 0.0f);
  p.set(kEffect, 0.0f);
  p.set(kLfoAmount, 0.0f);
  p.set(kSustain, 1.0f);
  p.set(kAttack, 0.002f);
  p.set(kEnvAmount, 0.0f);
  p.set(kWave, 0.0f);
  p.set(kSubOctave, 0.0f);
  p.set(kSub, 0.4f);
  p.set(kCutoff, 1150.0f);
  p.set(kResonance, 0.12f);
  p.set(kKeyFollow, 0.45f);
  p.set(kRelease, 1.4f);
  p.set(kEffectAmount, 0.65f);
  p.set(kVolume, -9.0f);
  return p;
}

float note_hz(int note) { return 440.0f * std::exp2(static_cast<float>(note - 69) / 12.0f); }

std::vector<float> difference(std::vector<float> a, const std::vector<float>& b) {
  for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
  return a;
}
std::vector<float> sum(const Stereo& x) {
  std::vector<float> out(x.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = 0.5f * (x.left[i] + x.right[i]);
  return out;
}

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
    if (hops > 0) {
      double step = now - last;
      step -= 2.0 * testkit::kPi * std::round(step / (2.0 * testkit::kPi));
      moved += step;
    }
    last = now;
  }
  const double seconds = static_cast<double>((hops - 1) * static_cast<double>(hop)) / rate;
  return 1200.0 * std::log2(1.0 + moved / (2.0 * testkit::kPi * seconds * hz));
}

// How far the level of a partial goes up and down, in windows of a tenth.
double sweep_db(const std::vector<float>& x, double hz) {
  double lo = 1.0e9, hi = 0.0;
  for (size_t at = 48000; at + 4800 <= x.size(); at += 2400) {
    const double level = tone_level(x, hz, 48000, at, at + 4800);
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

// The largest edge in a stretch: what is left of the sound when it has been
// differenced four times, which takes a dark tone away and leaves a click.
double edge(const std::vector<float>& x, size_t from, size_t to) {
  double worst = 0.0;
  for (size_t i = from + 4; i < to && i < x.size(); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 4.0 * x[i - 1] + 6.0 * x[i - 2] - 4.0 * x[i - 3] + x[i - 4]));
  }
  return worst;
}

double level_at(const std::vector<float>& x, float from, float to) {
  return db(rms(x, static_cast<size_t>(from * 48000.0f), static_cast<size_t>(to * 48000.0f)));
}

void check_contour() {
  for (float attack : {0.2f, 0.5f, 3.0f}) {
    Player p = plain();
    p.set(kAttack, attack);
    p.set(kSub, 0.0f);
    p.on(1, 220.0f, 0.7f);
    const Stereo out = p.play(attack * 2.0f + 0.2f);
    const double full = level_at(out.left, attack * 1.5f, attack * 2.0f + 0.2f);
    const double half = level_at(out.left, attack * 0.36f, attack * 0.42f);
    // A capacitor filled from above: 57 % full at 39 % of the time.
    EXPECT_NEAR(half - full, -4.9, 1.5, "a note is half way up where its contour is");
  }
  Player p = plain();
  p.set(kSustain, 0.25f);
  p.set(kDecay, 0.4f);
  p.set(kRelease, 2.0f);
  p.set(kEnvAmount, 0.0f);
  p.on(1, 220.0f, 0.7f);
  const Stereo held = p.play(1.5f);
  EXPECT_NEAR(level_at(held.left, 1.0f, 1.4f) - level_at(held.left, 0.004f, 0.012f), -12.0, 3.0, "it falls to Sustain");
  p.off(1);
  const Stereo rings = p.play(2.0f);
  EXPECT_NEAR(rt60(rings.left, 48000, 0.05), 2.0, 0.15, "and rings for Release");
  // The gate: open and level while the key is down, shut at once after it.
  p = plain();
  p.set(kAmpShape, 1.0f);
  p.set(kAttack, 1.0f);
  p.set(kRelease, 5.0f);
  p.set(kEnvAmount, 0.0f);
  p.on(1, 220.0f, 0.7f);
  const Stereo gate = p.play(1.0f);
  EXPECT(std::fabs(level_at(gate.left, 0.02f, 0.1f) - level_at(gate.left, 0.8f, 1.0f)) < 0.7, "a gate is open at once");
  p.off(1);
  p.play(0.1f);
  const double left_over = db(peak(p.play(0.3f).left));
  EXPECT(left_over < -90.0, label("and shut within a tenth of a second: %.1f dBFS", left_over));
  // Touch changes the tone as well as the level.
  double bright[2], loud[2];
  for (int i = 0; i < 2; ++i) {
    p = Player();
    p.on(1, 220.0f, i == 0 ? 0.2f : 1.0f);
    const Stereo out = p.play(1.5f);
    loud[i] = db(rms(out.left));
    bright[i] = db(tone_level(out.left, 2200.0, 48000, 24000) / tone_level(out.left, 220.0, 48000, 24000));
  }
  EXPECT(loud[1] - loud[0] > 5.0 && bright[1] - bright[0] > 6.0,
         label("from a soft key to a hard one: %.1f dB louder, tenth partial %.1f dB up", loud[1] - loud[0], bright[1] - bright[0]));
}

// A slow note has a shape, vibrato comes late, a unison line is joined.
void check_line() {
  Player p;
  p.set(kEffect, 0.0f);
  p.on(1, 220.0f, 0.7f);
  const Stereo out = p.play(4.0f);
  double lo = 1.0e9, hi = -1.0e9;
  for (int i = 2; i < 40; ++i) {
    const double level = level_at(out.left, 0.1f * i, 0.1f * i + 0.1f);
    lo = std::min(lo, level);
    hi = std::max(hi, level);
  }
  EXPECT(hi - lo > 3.0 && hi - lo < 9.0, label("a held note moves by %.1f dB", hi - lo));

  p = plain();
  p.set(kLfoAmount, 0.5f);
  p.on(1, 440.0f, 0.7f);
  const Stereo sung = p.play(4.0f);
  double early = 0.0, late = 0.0, sum = 0.0;
  int count = 0;
  for (float t = 0.05f; t < 3.8f; t += 0.01f) {
    const double off = cents_off(sung.left, 440.0, t, t + 0.11f);
    if (t < 0.25f) early = std::max(early, std::fabs(off));
    if (t > 1.5f) {
      late = std::max(late, std::fabs(off));
      sum += off;
      ++count;
    }
  }
  EXPECT(early < 0.25 * late && late > 5.0, label("vibrato is %.1f cents at first and %.1f later", early, late));
  EXPECT(std::fabs(sum / count) < 2.0, label("and its middle is the note: %.2f cents", sum / count));

  // Unison from key to key: the time to come within 20 cents of the new note.
  // Each is the mean of six moves, and no two of them are alike.
  double times[3], shortest = 1.0, longest = 0.0;
  const float to[3] = {246.94f, 440.0f, 110.0f};
  for (int i = 0; i < 3; ++i) {
    p = plain();
    p.set(kPlay, 1.0f);
    p.set(kSub, 0.0f);
    times[i] = 0.0;
    p.on(1, 220.0f, 0.7f);
    for (int again = 0; again < 6; ++again) {
      p.play(0.3f);
      p.on(2, to[i], 0.7f);
      const Stereo moved = p.play(0.35f);
      double last = 0.0;
      for (float t = 0.0f; t < 0.28f; t += 0.002f) {
        if (std::fabs(cents_off(moved.left, to[i], t, t + 0.032f, 48000.0, 0.028)) > 25.0) last = t + 0.016;
      }
      times[i] += last / 6.0;
      if (i == 2) shortest = std::min(shortest, last);
      if (i == 2) longest = std::max(longest, last);
      p.off(2);
    }
  }
  EXPECT(longest > 1.4 * shortest, label("the same octave takes from %.0f to %.0f ms", 1000 * shortest, 1000 * longest));
  EXPECT(times[0] > 0.015 && times[1] > times[0] && times[2] > times[1] && times[2] < 0.25,
         label("a second takes %.0f ms, an octave up %.0f, an octave down %.0f", 1000 * times[0], 1000 * times[1], 1000 * times[2]));
}

// A dark patch, so that any edge stands out: every event against the same
// stretch without one. What is under -80 dBFS after four differences, which
// lift the top by up to 24 dB, is none.
constexpr double kNoEdge = 1.0e-4;
Player dark() {
  Player p;
  p.set(kCutoff, 160.0f);
  p.set(kEnvAmount, 0.1f);
  p.set(kKeyFollow, 0.0f);
  p.set(kAttack, 0.05f);
  p.set(kWave, 0.0f);
  p.set(kSubOctave, 0.0f);
  p.set(kSub, 0.4f);
  p.set(kResonance, 0.12f);
  p.set(kDecay, 7.0f);
  p.set(kSustain, 0.66f);
  p.set(kEffectAmount, 0.65f);
  p.set(kVolume, -9.0f);
  return p;
}

void check_clicks() {
  Player p = dark();
  for (int i = 0; i < 6; ++i) p.on(i + 1, note_hz(48 + 5 * i), 0.8f);
  p.play(1.0f);
  const Stereo still = p.play(3.0f);
  const double quiet = std::max(edge(still.left, 0, still.size()), 2.0e-6);
  // Seventh to twelfth keys, each of which takes a voice that sounds, and the
  // same keys struck again.
  double worst = 0.0;
  for (int i = 0; i < 12; ++i) {
    p.on(10 + i % 6, note_hz(50 + 5 * (i % 6)), 0.8f);
    const Stereo out = p.play(0.11f);
    worst = std::max(worst, edge(out.left, 0, out.size()));
  }
  EXPECT(worst < std::max(4.0 * quiet, kNoEdge), label("a voice that is taken or struck again has no edge: %.1f dBFS, %.1f over none", db(worst), db(worst / quiet)));
  // Every knob from end to end and back in 60 steps while a chord sounds, and
  // every choice.
  for (int id = 0; id < kNumParams; ++id) {
    p = dark();
    if (id == kGlide || id == kTempo) p.set(kPlay, id == kGlide ? 1.0f : 2.0f);
    for (int i = 0; i < 4; ++i) p.on(i + 1, note_hz(48 + 5 * i), 0.8f);
    p.play(0.8f);
    const bool opens = id == kCutoff || id == kEnvAmount || id == kResonance || id == kVolume || id == kAttack || id == kKeyFollow || id == kTempo;
    double jump = 0.0;
    for (int s = 0; s <= 60; ++s) {
      const float at = 1.0f - std::fabs(static_cast<float>(s) / 30.0f - 1.0f);
      // Those that open the sound are moved a tenth of the way.
      p.set(id, kParamMin[id] + (kParamMax[id] - kParamMin[id]) * (opens ? 0.012f * at : at));
      const Stereo out = p.play(0.02f);
      if (s > 0) jump = std::max(jump, edge(out.left, 0, out.size()));
    }
    EXPECT(jump < std::max(8.0 * quiet, kNoEdge), label("knob %.0f swept: edges of %.1f dBFS, %.1f over none", static_cast<double>(id), db(jump), db(jump / quiet)));
  }
}

void check_keys() {
  // One id at one pitch, another and the first again, then a single off.
  for (int play : {0, 1, 2}) {
    Player p;
    p.set(kPlay, static_cast<float>(play));
    p.set(kRelease, 0.2f);
    for (float hz : {220.0f, 330.0f, 220.0f}) {
      p.on(7, hz, 0.8f);
      p.play(0.1f);
    }
    p.off(7);
    p.play(1.5f);
    EXPECT(peak(p.play(0.5f).left) == 0.0, "an id that came back leaves no voice behind");
  }
  // A key that is let go in unison gives the voices back to the one beneath.
  Player p = plain();
  p.set(kPlay, 1.0f);
  p.set(kSub, 0.0f);  // whose third partial is the other key
  p.on(1, 220.0f, 0.7f);
  p.play(0.3f);
  p.on(2, 330.0f, 0.7f);
  p.play(0.3f);
  p.off(2);
  p.play(0.2f);
  const Stereo back = p.play(0.5f);
  EXPECT(tone_level(back.left, 220.0, 48000) > 5.0 * tone_level(back.left, 330.0, 48000), "the key beneath is found again");
  // Ways of playing changed under a held chord: the keys go on.
  p = plain();
  for (int i = 0; i < 3; ++i) p.on(i + 1, note_hz(57 + 4 * i), 0.7f);
  for (int play : {2, 1, 5, 0}) {
    p.set(kPlay, static_cast<float>(play));
    EXPECT(rms(p.play(0.6f).left) > 0.005, "keys that are down sound on in another way of playing");
  }
  for (int i = 0; i < 3; ++i) p.off(i + 1);
  p.play(3.0f);
  EXPECT(peak(p.play(0.5f).left) == 0.0, "and end when they are let go");
}

}  // namespace
