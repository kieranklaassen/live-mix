// Native harness for Three Waves (cpp/devices/three-waves). The conformance pass
// covers silence, many keys, parameter abuse and other sample rates. The rest
// measures what the instrument is made of (the beating, the pushed mixer, the
// filter that gives up its bass, the third oscillator taken away from the
// sound, the contours, the glide, the keys, the hand), what a finger does to a
// note, and the faults instruments have had before.

#include "../devices/three-waves/three_waves.h"

#include <functional>
#include <initializer_list>
#include <string>

#include "support/test_kit.h"

using namespace testkit;
using livemix::ThreeWaves;
namespace p = livemix::three_waves;
static ThreeWaves device;
static const float kRate = 48000.0f;
static char label[240];

struct Setting { int id; float value; };
using Settings = std::initializer_list<Setting>;
static void set(Settings settings) {
  for (const Setting& s : settings) device.set_param(s.id, s.value);
}
template <typename... Values>
static void check(bool good, const char* format, Values... values) {
  std::snprintf(label, sizeof label, format, values...);
  EXPECT(good, label);
}
static double cents(double hz, double reference) { return 1200.0 * std::log2(hz / reference); }
static size_t at(double seconds, double rate = kRate) { return static_cast<size_t>(seconds * rate); }
static float key_hz(float midi) { return 440.0f * std::exp2((midi - 69.0f) / 12.0f); }
static std::vector<float> go(double seconds, float rate = kRate, int block = kBlock) { return render(device, static_cast<float>(seconds), rate, block).left; }
static double line(const std::vector<float>& x, double hz, double from, double to, double rate = kRate) {
  return db(tone_level(x, hz, rate, at(from, rate), at(to, rate)));
}
// One oscillator, an open filter that does not move, a level that holds, and
// nobody at the instrument: what is measured then is the part under test.
static void bare(Settings more = {}, float rate = kRate) {
  device.init(rate);
  set({{p::kLevel2, 0.0f}, {p::kLevel3, 0.0f}, {p::kLife, 0.0f}, {p::kPush, 0.0f}, {p::kCutoff, 14000.0f}, {p::kResonance, 0.0f},
       {p::kContour, 0.0f}, {p::kSustain, 1.0f}, {p::kModDepth, 0.0f}});
  set(more);
}
// The pitch of the strongest line within half a semitone, in cents from `hz`.
static double off_by(const std::vector<float>& x, double hz, double from, double to, double rate = kRate) {
  double best = 0.0, most = -1.0, span = 48.0;
  for (int pass = 0; pass < 4; ++pass) {
    const double middle = best;
    for (int k = -12; k <= 12; ++k) {
      const double c = middle + span * k / 12.0, level = tone_level(x, hz * std::exp2(c / 1200.0), rate, at(from, rate), at(to, rate));
      if (level > most) most = level, best = c;
    }
    span /= 8.0;
  }
  return best;
}
static double centre(const std::vector<float>& x, double from, double to) {
  double slope = 0.0, power = 0.0;
  for (size_t i = at(from) + 1; i < at(to) && i < x.size(); ++i) {
    const double d = x[i] - x[i - 1];
    slope += d * d, power += static_cast<double>(x[i]) * x[i];
  }
  return power > 0.0 ? std::sqrt(slope / power) * kRate / (2.0 * kPi) : 0.0;
}
// Where the pitch stands, every 16 samples, in cents from `hz`.
static std::vector<double> path(double seconds, double hz) {
  std::vector<double> out;
  for (size_t i = 0; i < at(seconds); i += 16) {
    device.process(16);
    out.push_back(cents(std::max(device.meter(3), 1.0f), hz));
  }
  return out;
}
static double moment(double index) { return index * 16.0 / kRate; }

static void test_beating() {
  // Two waves of one kind swell against each other as often as the knob says, at
  // the middle A; an octave lower by the root of two less often.
  for (float beat : {0.3f, 1.0f, 3.0f, 9.0f}) {
    for (float midi : {57.0f, 45.0f}) {
      bare({{p::kLevel2, 1.0f}, {p::kBeat, beat}, {p::kWave1, 0.0f}, {p::kWave2, 0.0f}});
      device.note_on(1, key_hz(midi), 0.7f);
      const double wanted = beat * std::exp2((midi - 57.0) / 24.0);
      const double seconds = std::min(30.0, 6.0 / wanted + 1.0);
      const std::vector<float> x = go(seconds);
      double best = 0.0, most = 0.0;
      for (double d = 0.6 * wanted; d < 1.4 * wanted; d += 0.01 * wanted) {
        const double level = tone_level(x, key_hz(midi) + d, kRate, at(0.3));
        if (level > most) most = level, best = d;
      }
      check(std::fabs(best / wanted - 1.0) < 0.05, "beat %.2f at key %.0f: %.3f Hz, wanted %.3f", beat, midi, best, wanted);
    }
  }
  // The third stands on the other side, six tenths as far.
  bare({{p::kLevel3, 1.0f}, {p::kTune3, 0.0f}, {p::kBeat, 5.0f}, {p::kWave1, 0.0f}, {p::kWave3, 0.0f}});
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<float> x = go(4.0);
  EXPECT(line(x, 220.0 - 3.1, 0.3, 4.0) > line(x, 220.0 + 3.1, 0.3, 4.0) + 20.0, "the third is under the first");
  // Intervals: each where its knob says.
  for (int n : {1, 2}) {
    for (float tune : {-24.0f, -5.0f, 7.0f, 24.0f}) {
      bare({{n == 1 ? p::kLevel2 : p::kLevel3, 1.0f}, {n == 1 ? p::kTune2 : p::kTune3, tune}, {p::kBeat, 0.05f}});
      device.note_on(1, 220.0f, 0.7f);
      EXPECT_NEAR(off_by(go(2.0), 220.0 * std::exp2(tune / 12.0), 0.3, 2.0), 0.0, 1.0, "an oscillator at its interval");
    }
  }
}

static void test_waves() {
  // Six shapes: what each has of its second and third harmonic, dB under the first.
  const double second[6] = {-43.8, -12.1, -6.1, -24.3, -2.7, -0.3}, third[6] = {-17.5, -15.0, -9.8, -9.7, -8.4, -0.7};
  for (int w = 0; w < 6; ++w) {
    bare({{p::kWave1, static_cast<float>(w)}});
    device.note_on(1, 220.0f, 0.4f);
    const std::vector<float> x = go(1.0);
    const double h1 = line(x, 220.0, 0.2, 1.0), h2 = line(x, 440.0, 0.2, 1.0) - h1, h3 = line(x, 660.0, 0.2, 1.0) - h1;
    check(std::fabs(h2 - second[w]) < 2.5 && std::fabs(h3 - third[w]) < 2.5,
          "wave %d: second %.1f, third %.1f dB", w, h2, h3);
  }
  // Every oscillator has its own faults: the same wave is not the same in all three.
  double small[2];
  for (int n = 0; n < 2; ++n) {
    bare({{p::kLevel3, n ? 1.0f : 0.0f}, {p::kWave1, n ? 0.0f : 3.0f}, {p::kWave3, 3.0f}, {p::kTune3, 19.0f}, {p::kBeat, 0.05f}});
    device.note_on(1, 110.0f, 0.4f);
    const std::vector<float> x = go(2.0);
    const double f = n ? 110.0 * std::exp2(19.0 / 12.0) : 110.0;
    small[n] = line(x, 2.0 * f, 0.3, 2.0) - line(x, f, 0.3, 2.0);
  }
  check(std::fabs(small[0] - small[1]) > 6.0, "two squares lean each their own way: second at %.1f and %.1f dB", small[0], small[1]);
  // What folds back, at the top of the keys, wide open and pushed.
  for (float push : {0.0f, 0.4f}) {
    bare({{p::kPush, push}});
    device.note_on(1, 1046.5f, 0.7f);
    const std::vector<float> x = go(1.2);
    double folded = -200.0;
    for (double hz = 400.0; hz < 15000.0; hz += 61.0) {
      if (std::fabs(hz / 1046.5 - std::round(hz / 1046.5)) * 1046.5 > 60.0) folded = std::max(folded, line(x, hz, 0.3, 1.2));
    }
    check(folded < line(x, 1046.5, 0.3, 1.2) - 60.0, "a high saw at push %.1f folds back at %.1f dB", push, folded - line(x, 1046.5, 0.3, 1.2));
  }
}

static void test_smooth_stages() {
  // The mixer by itself, on sines at the level of three oscillators up full: it
  // gives way first and bends last, the orders fall away, and none turns up at once.
  const float rate = 2.0f * kRate;
  double third_before = -200.0, level_before = -200.0;
  for (float in_db = -24.0f; in_db <= 12.1f; in_db += 6.0f) {
    double h[8];
    p::Mixer mixer;
    mixer.init(rate);
    std::vector<float> x = sine(400.0f, 1.0f, rate, livemix::kit::db_to_gain(in_db));
    for (float& v : x) v = mixer.process(v);
    const float held = mixer.held();
    for (int k = 1; k < 8; ++k) h[k] = line(x, 400.0 * k, 0.5, 1.0, rate) - (k > 1 ? h[1] : 0.0);
    if (in_db == -18.0f) check(h[2] < -43.0 && h[3] < -65.0 && h[5] < -85.0, "soft: second %.0f, third %.0f, fifth %.0f dB", h[2], h[3], h[5]);
    if (in_db == -6.0f) check(h[2] < -30.0 && h[3] < -42.0 && h[5] < h[3] - 25.0, "loud: second %.0f, third %.0f, fifth %.0f dB", h[2], h[3], h[5]);
    if (in_db == 0.0f) check(h[2] < -24.0 && h[3] < h[2] - 7.0 && h[3] < -34.0 && h[5] < h[3] - 25.0 && h[7] < std::max(h[5] - 12.0, -90.0) && held > 0.5, "full: second %.0f, third %.0f, fifth %.0f, seventh %.0f dB, held %.2f", h[2], h[3], h[5], h[7], held);
    if (in_db == 12.0f) check(h[3] < -20.0 && h[5] < h[3] - 20.0 && h[7] < h[5] - 10.0, "pushed far: third %.0f, fifth %.0f, seventh %.0f dB", h[3], h[5], h[7]);
    // At most two dB for each dB, so nowhere a corner, and it never gets softer.
    check((third_before < -199.0 || h[3] - third_before < 12.5) && h[1] > level_before + 0.8, "in at %.0f: out %.1f, third %.1f dB", in_db, h[1], h[3]);
    third_before = h[3], level_before = h[1];
  }
  // Of what a push of 18 dB adds, two thirds and more are held by giving way: the
  // same sound that comes too short for it is let through and bent.
  double let_in[2];
  for (int loud = 0; loud < 2; ++loud) {
    p::Mixer m;
    m.init(rate);
    std::vector<float> y = sine(1000.0f, 1.0f, rate, livemix::kit::db_to_gain(loud ? 0.0f : -18.0f));
    for (float& v : y) v = m.process(v);
    let_in[loud] = db(rms(y, static_cast<size_t>(0.5f * rate)));
  }
  const double lost = 18.0 - (let_in[1] - let_in[0]);
  check(lost > 4.0, "18 dB more in: %.1f dB held back, the wave hardly bent", lost);
  // The lows come up as it gives way: that is the thickness.
  double lean[2];
  for (int loud = 0; loud < 2; ++loud) {
    double tone[2];
    for (int high = 0; high < 2; ++high) {
      p::Mixer m;
      m.init(rate);
      std::vector<float> y = sine(high ? 1000.0f : 80.0f, 1.0f, rate, livemix::kit::db_to_gain(loud ? 6.0f : -24.0f));
      for (float& v : y) v = m.process(v);
      tone[high] = line(y, high ? 1000.0 : 80.0, 0.5, 1.0, rate);
    }
    lean[loud] = tone[0] - tone[1];
  }
  check(lean[1] > lean[0] + 4.0, "the bass stands at %.1f dB, driven at %.1f", lean[0], lean[1]);
  // Two tones up where an ear hears dirt, and one there that must not fold.
  p::Mixer mixer;
  mixer.init(rate);
  std::vector<float> two(static_cast<size_t>(rate)), one;
  for (size_t i = 0; i < two.size(); ++i) {
    const double t = 2.0 * kPi * static_cast<double>(i) / rate;
    two[i] = mixer.process(static_cast<float>(0.5 * std::sin(5000.0 * t) + 0.5 * std::sin(6000.0 * t)));
  }
  mixer.init(rate);
  one = sine(13000.0f, 1.0f, rate);
  for (float& v : one) v = mixer.process(v);
  const double of = line(two, 5000.0, 0.5, 1.0, rate);
  double under = -200.0;
  for (double hz = 300.0; hz < 12000.0; hz += 137.0) under = std::max(under, line(one, hz, 0.5, 1.0, rate));
  check(line(two, 4000.0, 0.5, 1.0, rate) - of < -44.0 && line(two, 1000.0, 0.5, 1.0, rate) - of < -38.0 && under < -80.0,
        "5 and 6 kHz: third order %.0f, difference %.0f dB; 13 kHz leaves %.0f under it", line(two, 4000.0, 0.5, 1.0, rate) - of, line(two, 1000.0, 0.5, 1.0, rate) - of, under);
}

// The energy in the overtones over `hz`, dB of the whole.
static double top(const std::vector<float>& x, double hz) { return 10.0 * std::log10(energy_above(x, hz, kRate, at(0.5)) + 1.0e-12); }

static void test_push() {
  // Fatter first, at the same loudness: the note itself comes up under its
  // overtones. Then the growl, step by step with no jump, on low notes and high
  // ones, and nothing in it that is not of the note.
  for (float midi : {36.0f, 57.0f, 69.0f}) {
    double level[11], bright[11], note[11], other[11];
    for (int i = 0; i <= 10; ++i) {
      device.init(kRate);
      set({{p::kPush, 0.1f * static_cast<float>(i)}, {p::kLife, 0.0f}, {p::kBeat, 0.05f}});
      device.note_on(1, key_hz(midi), 0.8f);
      const std::vector<float> x = go(2.0);
      level[i] = db(rms(x, at(0.5))), bright[i] = top(x, std::max(1000.0, 4.0 * key_hz(midi))), note[i] = line(x, key_hz(midi), 0.5, 2.0) - level[i];
      other[i] = std::max(line(x, 1.23 * key_hz(midi), 0.5, 2.0), line(x, 2.37 * key_hz(midi), 0.5, 2.0)) - level[i];
      if (i > 0) check(std::fabs(level[i] - level[i - 1]) < 2.0 && std::fabs(bright[i] - bright[i - 1]) < 4.5, "key %.0f, push %.1f: %.1f dB after %.1f, highs %.1f after %.1f", midi, 0.1 * i, level[i], level[i - 1], bright[i], bright[i - 1]);
      EXPECT(other[i] < -45.0, "nothing beside the note");
    }
    check(std::fabs(level[5] - level[0]) < 3.0 && note[5] > note[0] + (midi < 40.0f ? 0.6 : -0.2) && bright[5] < bright[0] - 0.7, "key %.0f, half way: %.1f dB louder, the note %.1f dB further in front, highs %.1f", midi, level[5] - level[0], note[5] - note[0], bright[5] - bright[0]);
    check(bright[10] > bright[5] + 2.5, "key %.0f growls: highs up by %.1f dB", midi, bright[10] - bright[5]);
  }
  // The oscillators have held the mixer down all along, so a note from silence
  // starts no louder than it goes on.
  bare({{p::kWave1, 0.0f}, {p::kPush, 0.5f}, {p::kAttack, 0.001f}});
  device.note_on(1, 440.0f, 0.7f);
  const std::vector<float> start = go(0.8);
  check(std::fabs(db(rms(start, at(0.004), at(0.014)) / rms(start, at(0.6)))) < 0.7, "a start from silence is %.1f dB over what follows", db(rms(start, at(0.004), at(0.014)) / rms(start, at(0.6))));
  // A level knob: as loud as the first at 0.63, 6 dB over it right up.
  double heard[2];
  for (int up = 0; up < 2; ++up) {
    bare({{p::kLevel2, up ? 1.0f : 0.63f}, {p::kTune2, 7.0f}, {p::kPush, 0.0f}, {p::kWave1, 0.0f}, {p::kWave2, 0.0f}});
    device.note_on(1, 440.0f, 0.4f);
    const std::vector<float> x = go(1.0);
    heard[up] = line(x, 440.0 * std::exp2(7.0 / 12.0) + 1.0, 0.3, 1.0) - line(x, 440.0, 0.3, 1.0);
  }
  check(std::fabs(heard[0] - 0.7) < 1.3 && std::fabs(heard[1] - heard[0] - 6.0) < 0.7, "the second oscillator at %.1f and %.1f dB of the first", heard[0], heard[1]);
}

static void test_filter() {
  // The bass goes as the filter comes near singing, and the singing is in tune with the keys.
  double low[5];
  for (int i = 0; i < 5; ++i) {
    bare({{p::kWave1, 0.0f}, {p::kResonance, 0.22f * static_cast<float>(i)}, {p::kCutoff, 1500.0f}});
    device.note_on(1, 110.0f, 0.5f);
    low[i] = line(go(1.0), 110.0, 0.3, 1.0);
    if (i > 0) check(low[i] < low[i - 1] - 1.0, "resonance %.2f: bass at %.1f dB after %.1f", 0.22 * i, low[i], low[i - 1]);
  }
  check(low[0] - low[4] > 10.0, "the bass gives up %.1f dB", low[0] - low[4]);
  for (float midi : {48.0f, 60.0f, 72.0f, 84.0f}) {
    bare({{p::kWave1, 0.0f}, {p::kResonance, 1.0f}, {p::kCutoff, 740.0f}});  // between two overtones of the key
    device.note_on(1, key_hz(midi), 0.7f);
    const std::vector<float> x = go(1.6);
    const double sung = key_hz(midi) * 740.0 / 261.6256;
    check(line(x, sung, 0.5, 1.6) > line(x, key_hz(midi), 0.5, 1.6) + 6.0 && std::fabs(off_by(x, sung, 0.5, 1.6)) < 6.0, "it sings over key %.0f, %.1f ct off, %.1f dB over the note", midi, off_by(x, sung, 0.5, 1.6),
          line(x, sung, 0.5, 1.6) - line(x, key_hz(midi), 0.5, 1.6));
  }
}

static void test_third() {
  // On the keys, away from the sound: sums and differences with its frequency,
  // and the note where it was.
  for (int to = 0; to < 2; ++to) {
    double side[2];
    for (int bent = 0; bent < 2; ++bent) {
      bare({{p::kWave1, 0.0f}, {p::kWave3, 0.0f}, {p::kTune3, 7.0f}, {p::kBeat, 0.05f}, {p::kModTo, static_cast<float>(to)}, {p::kModDepth, bent ? 0.7f : 0.0f}, {p::kCutoff, to ? 700.0f : 14000.0f}});
      device.note_on(1, 220.0f, 0.7f);
      const std::vector<float> x = go(2.0);
      const double third = 220.0 * std::exp2(7.0 / 12.0) - 0.031;
      side[bent] = std::min(line(x, third + 220.0, 0.4, 2.0), line(x, third - 220.0, 0.4, 2.0)) - line(x, 220.0, 0.4, 2.0);
      EXPECT_NEAR(off_by(x, 220.0, 0.4, 2.0), 0.0, 1.0, "a bent note keeps its pitch");
      EXPECT(line(x, third, 0.4, 2.0) < line(x, 220.0, 0.4, 2.0) - (to ? 30.0 : 24.0), "the third itself is not heard");
    }
    check(side[0] < -60.0 && side[1] > -24.0, "third to %s: sidebands from %.0f to %.0f dB", to ? "filter" : "pitch", side[0], side[1]);
  }
  // As a slow wave it is not heard; its speed is its knob's, and to the pitch it comes late.
  bare({{p::kThird, 1.0f}, {p::kLevel3, 1.0f}, {p::kWave3, 0.0f}, {p::kTune3, 0.0f}, {p::kModTo, 0.0f}, {p::kModDepth, 0.3f}});
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<double> y = path(0.05, 220.0);
  EXPECT(std::fabs(y.back()) < 0.5, "the path is of the key, not of the wave");
  std::vector<float> x = go(4.0);
  std::vector<float> pitch;
  size_t last = 0;
  for (size_t i = 1; i < x.size(); ++i) {
    if (x[i - 1] >= 0.0f || x[i] < 0.0f) continue;
    if (last && i - last > 100) pitch.push_back(static_cast<float>(cents(kRate / static_cast<double>(i - last), 220.0)));
    last = i;
  }
  double early = 0.0, late = 0.0;
  for (size_t i = 0; i < pitch.size(); ++i) (i < 20 ? early : late) = std::max(i < 20 ? early : late, std::fabs(static_cast<double>(pitch[i])));
  const double speed = dominant_frequency(pitch, 220.0, 2.0, 12.0, 200);
  check(early < 0.35 * late && late > 80.0 && late < 135.0 && std::fabs(speed - 5.2) < 0.25, "slow wave: %.0f ct at first, %.0f later, %.2f a second", early, late, speed);
}

static void test_contours() {
  // The attack takes its time, the fall is 40 dB in the time of the decay, and so is the release.
  for (float attack : {0.02f, 0.4f}) {
    bare({{p::kAttack, attack}, {p::kWave1, 0.0f}, {p::kCutoff, 3000.0f}});
    device.note_on(1, 880.0f, 0.7f);
    const std::vector<float> x = go(attack * 2.0 + 0.1);
    size_t came = 0;
    const double full = rms(x, x.size() - at(0.05));
    while (came + 110 < x.size() && rms(x, came, came + 110) < 0.97 * full) came += 55;
    check(static_cast<double>(came) / kRate > 0.8 * attack && static_cast<double>(came) / kRate < 1.25 * attack + 0.003, "attack %.2f s: up after %.3f", attack, static_cast<double>(came) / kRate);
  }
  for (float fall : {0.2f, 1.5f}) {
    for (int released = 0; released < 2; ++released) {
      bare({{p::kDecay, fall}, {p::kSustain, released ? 1.0f : 0.0f}, {p::kAttack, 0.001f}, {p::kFilterDecay, 15.0f}});
      device.note_on(1, 440.0f, 0.7f);
      if (released) go(0.5), device.note_off(1);
      const std::vector<float> x = go(fall * 1.1);
      const double down = db(rms(x, at(0.95 * fall), at(1.05 * fall))) - db(rms(x, at(0.02 * fall), at(0.06 * fall)));
      check(down < -34.0 && down > -43.0, "%s %.1f s: %.1f dB down at its end", released ? "release" : "decay", fall, down);
    }
  }
  // A short opening of the filter is a thump: low and gone within a tenth of a second.
  double thump[2];
  for (int with = 0; with < 2; ++with) {
    bare({{p::kWave1, 0.0f}, {p::kCutoff, 90.0f}, {p::kContour, with ? 0.7f : 0.0f}, {p::kFilterDecay, 0.08f}, {p::kFilterSustain, 0.0f}, {p::kResonance, 0.4f}});
    device.note_on(1, 65.4f, 0.8f);
    const std::vector<float> x = go(0.6);
    thump[with] = db(rms(x, at(0.005), at(0.045))) - db(rms(x, at(0.3), at(0.6)));
  }
  check(thump[1] > thump[0] + 3.0, "a short contour thumps: %.1f dB over the note, %.1f without", thump[1], thump[0]);
}

static void test_glide_and_keys() {
  // The same share of the way in the same time, whatever the way; down a little later than up.
  double half[5], tuned[5];
  const float ways[5] = {2.0f, 7.0f, 24.0f, -7.0f, -24.0f};
  for (int i = 0; i < 5; ++i) {
    bare({{p::kGlide, 0.4f}});
    device.note_on(1, key_hz(60.0f), 0.7f);
    path(0.3, 1.0);
    device.note_on(2, key_hz(60.0f + ways[i]), 0.7f);
    const std::vector<double> y = path(1.2, key_hz(60.0f));
    half[i] = tuned[i] = 0.0;
    double back = 0.0, step = 0.0;
    for (size_t k = 1; k < y.size(); ++k) {
      const double gone = y[k] / (100.0 * ways[i]);
      if (half[i] == 0.0 && gone > 0.5) half[i] = moment(static_cast<double>(k));
      if (std::fabs(y[k] - 100.0 * ways[i]) > 10.0) tuned[i] = moment(static_cast<double>(k));
      back = std::max(back, (y[k - 1] - y[k]) * (ways[i] > 0.0f ? 1.0 : -1.0));
      step = std::max(step, std::fabs(y[k] - y[k - 1]) / std::fabs(100.0 * ways[i]));
    }
    check(back < 0.01 && step < 0.01 && std::fabs(y.back() - 100.0 * ways[i]) < 0.5, "a glide of %.0f keys goes one way, %.4f of it a step", ways[i], step);
  }
  check(std::fabs(half[0] - half[1]) < 0.002 && std::fabs(half[1] - half[2]) < 0.002 && half[3] > 1.15 * half[1] && tuned[2] > 1.4 * tuned[0],
        "half way after %.3f %.3f %.3f up, %.3f %.3f down; in tune after %.3f and %.3f", half[0], half[1], half[2], half[3], half[4], tuned[0], tuned[2]);
  // With life no two are alike.
  double times[6], least = 1.0, most = 0.0;
  device.init(kRate);
  set({{p::kGlide, 0.2f}, {p::kLife, 0.5f}});
  device.note_on(1, key_hz(60.0f), 0.7f);
  for (int i = 0; i < 6; ++i) {
    path(0.6, 1.0);
    device.note_on(2 + i, key_hz(i % 2 ? 60.0f : 67.0f), 0.7f);
    const std::vector<double> y = path(0.4, key_hz(i % 2 ? 60.0f : 67.0f));
    size_t k = 0;
    while (k + 1 < y.size() && std::fabs(y[k]) > 350.0) ++k;
    times[i] = moment(static_cast<double>(k));
    if (i % 2 == 0) least = std::min(least, times[i]), most = std::max(most, times[i]);
  }
  check(most > 1.1 * least && most < 2.6 * least, "three ways up take %.4f to %.4f s", least, most);
  // The newest key plays; the one under it comes back; a slur strikes nothing.
  auto plays = [&](double hz, const char* what) { EXPECT_NEAR(path(0.8, hz).back(), 0.0, 0.5, what); };
  bare({{p::kGlide, 0.03f}, {p::kDecay, 1.0f}, {p::kSustain, 0.5f}, {p::kContour, 0.5f}, {p::kCutoff, 400.0f}});
  device.note_on(1, 220.0f, 0.7f), plays(220.0, "the first key");
  const float open = device.meter(1), loud = device.meter(0);
  device.note_on(2, 330.0f, 0.7f);
  device.process(16);
  EXPECT(device.meter(0) <= loud && device.meter(1) <= open, "a slurred key strikes no contour again");
  plays(330.0, "the newest key");
  device.note_on(3, 275.0f, 0.7f), plays(275.0, "the third key");
  device.note_off(2), plays(275.0, "a key let go under it changes nothing");
  device.note_off(3), plays(220.0, "back to the key that is still down");
  EXPECT(device.meter(0) > 0.4f, "and it sounds on");
  device.note_off(1), go(0.1);
  const float left = device.meter(0);
  device.note_on(4, 440.0f, 0.7f), device.process(48);
  check(device.meter(0) > left, "a key after all were up strikes: %.2f over %.2f", device.meter(0), left);
  // One id at one pitch, at another and at the first again: one note off ends it.
  device.init(kRate);
  for (float hz : {220.0f, 330.0f, 220.0f}) device.note_on(7, hz, 0.7f), go(0.05);
  device.note_off(7), go(6.0);
  EXPECT(peak(go(0.2)) == 0.0, "one id thrice and let go once is silent");
  EXPECT(device.meter(2) == 0.0f, "and then it is asleep");
}

static void test_life() {
  // At none it is a machine: every period is the last one. With life the three
  // wander, by a little, and about the note.
  bare();
  device.note_on(1, 220.0f, 0.8f);
  std::vector<double> y = path(4.0, 220.0);
  EXPECT(std::fabs(*std::max_element(y.begin(), y.end())) < 0.01 && std::fabs(*std::min_element(y.begin(), y.end())) < 0.01, "no life, no movement");
  for (float midi : {31.0f, 48.0f, 60.0f, 72.0f, 86.0f}) {
    device.init(kRate);
    set({{p::kLevel2, 0.0f}, {p::kLevel3, 0.0f}});
    device.note_on(1, key_hz(midi), 0.7f);
    check(std::fabs(off_by(go(5.0), key_hz(midi), 0.2, 5.0)) < 3.0, "key %.0f is in tune as delivered", midi);
  }
  // The vibrato comes late, is about its own middle, and no turn is the next one.
  device.init(kRate);
  device.set_param(p::kLife, 1.0f);
  device.note_on(1, 220.0f, 0.3f);
  y = path(8.0, 220.0);
  auto widest = [&](double from, double to) {
    return std::fabs(*std::max_element(y.begin() + static_cast<long>(from * 3000.0), y.begin() + static_cast<long>(to * 3000.0), [](double a, double b) { return std::fabs(a) < std::fabs(b); }));
  };
  double middle = 0.0;
  for (size_t k = 6000; k < y.size(); ++k) middle += y[k] / static_cast<double>(y.size() - 6000);
  std::vector<double> lengths, tops;
  double high = 0.0;
  size_t crossed = 0;
  for (size_t k = 4500; k < y.size(); ++k) {
    high = std::max(high, y[k]);
    if (y[k - 1] >= middle || y[k] < middle) continue;
    if (crossed) lengths.push_back(static_cast<double>(k - crossed) / 3000.0), tops.push_back(high);
    crossed = k, high = 0.0;
  }
  auto spread = [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()) / *std::min_element(v.begin(), v.end()); };
  check(widest(0.05, 0.34) < 0.5 && widest(1.2, 2.5) > 9.0 && std::fabs(middle) < 2.0 && lengths.size() > 20 && spread(lengths) > 1.1 && spread(tops) > 1.2,
        "vibrato: %.1f ct at first, %.1f later, middle %.2f, lengths by %.2f, depths by %.2f", widest(0.05, 0.34), widest(1.2, 2.5), middle, spread(lengths), spread(tops));
  // A loud start sags, a soft one hardly.
  double sag[2];
  for (int hard = 0; hard < 2; ++hard) {
    device.init(kRate);
    device.set_param(p::kLife, 1.0f);
    device.note_on(1, 220.0f, hard ? 1.0f : 0.2f);
    sag[hard] = path(0.02, 220.0)[4];
  }
  check(sag[1] < -6.0 && sag[1] > -18.0 && sag[0] > -2.0, "a loud start sags by %.1f ct, a soft one by %.1f", sag[1], sag[0]);
  // A held note has a shape, and a touch has a tone.
  device.init(kRate);
  set({{p::kLevel2, 0.0f}, {p::kLevel3, 0.0f}});
  device.note_on(1, 220.0f, 0.7f);
  const std::vector<float> x = go(4.0);
  double quiet = 0.0, full = -200.0;
  for (double t = 0.05; t < 3.9; t += 0.1) quiet = std::min(quiet, db(rms(x, at(t), at(t + 0.1)))), full = std::max(full, db(rms(x, at(t), at(t + 0.1))));
  check(full - quiet > 2.5 && full - quiet < 9.0, "a slow note moves by %.1f dB", full - quiet);
  double before = -200.0, colour = 0.0;
  for (float gain : {0.1f, 0.4f, 0.7f, 1.0f}) {
    device.init(kRate);
    device.note_on(1, 220.0f, gain);
    const std::vector<float> z = go(1.0);
    const double level = db(rms(z)), bright = centre(z, 0.05, 1.0);
    check(level > before + 2.0 && bright > 1.08 * colour, "touch %.1f: %.1f dB, %.0f Hz", gain, level, bright);
    before = level, colour = bright;
  }
}

static void test_fingers() {
  // Bend: in tune an octave down and up, on a held note and on one that rings.
  for (float bend : {-12.0f, 12.0f, 0.5f}) {
    for (int ringing = 0; ringing < 2; ++ringing) {
      bare({{p::kDecay, 6.0f}});
      device.note_on(1, 220.0f, 0.7f);
      go(0.3);
      if (ringing) device.note_off(1);
      device.note_finger(1, 0, bend);
      go(0.1);
      EXPECT_NEAR(off_by(go(1.0), 220.0 * std::exp2(bend / 12.0), 0.0, 1.0), 0.0, 3.0, "a bent note is in tune");
    }
  }
  // Press takes the touch over with no jump, then moves level and tone; slide moves the tone.
  double level[3], tone[3], slid[3];
  for (int i = 0; i < 3; ++i) {
    device.init(kRate);
    set({{p::kLife, 0.0f}, {p::kBeat, 0.05f}});
    device.note_on(1, 220.0f, 0.5f);
    go(1.0);
    const double before = rms(go(0.02));
    device.note_finger(1, 1, 0.5f * static_cast<float>(i));
    const double after = rms(go(0.02));
    if (i == 1) check(std::fabs(db(after / before)) < 0.5, "a press at the touch moves nothing: %.2f dB", db(after / before));
    go(0.5);
    const std::vector<float> x = go(0.5);
    level[i] = db(rms(x)), tone[i] = centre(x, 0.0, 0.5);
    device.init(kRate);
    device.set_param(p::kLife, 0.0f);
    device.note_on(1, 220.0f, 0.7f);
    device.note_finger(1, 2, 0.5f * static_cast<float>(i));
    slid[i] = centre(go(2.0), 1.0, 2.0);
  }
  check(level[2] > level[1] + 4.0 && level[1] > level[0] + 3.0 && tone[2] > 1.25 * tone[0], "press: %.1f %.1f %.1f dB, %.0f to %.0f Hz", level[0], level[1], level[2], tone[0], tone[2]);
  check(slid[1] > 1.3 * slid[0] && slid[2] > 1.3 * slid[1], "slide: %.0f %.0f %.0f Hz", slid[0], slid[1], slid[2]);
  // What a finger says at once is not done at once: an octave takes some
  // milliseconds, and the first press comes in slower than those after it.
  bare();
  device.note_on(1, 220.0f, 0.6f);
  go(0.3);
  device.note_finger(1, 0, 12.0f);
  const std::vector<double> way = path(0.05, 220.0);
  double step = way[0];
  for (size_t k = 1; k < way.size(); ++k) step = std::max(step, way[k] - way[k - 1]);
  check(step < 150.0 && way.back() > 1195.0, "an octave at once: %.0f ct a step, %.0f after 50 ms", step, way.back());
  bare({{p::kWave1, 0.0f}});
  device.note_on(1, 880.0f, 0.3f);
  const double at_rest = db(rms(go(0.3), at(0.2)));
  device.note_finger(1, 1, 1.0f);
  const std::vector<float> first = go(0.4);
  check(db(rms(first, at(0.004), at(0.008))) < at_rest + 2.0 && db(rms(first, at(0.3))) > at_rest + 5.0, "a first press at once: %.1f dB up after 6 ms, %.1f later",
        db(rms(first, at(0.004), at(0.008))) - at_rest, db(rms(first, at(0.3))) - at_rest);
  // A finger on a key that is held under the one that sounds, on none, or that
  // says nothing sensible changes no sample. What the held key was told, it keeps.
  std::vector<float> plain;
  for (int with = 0; with < 2; ++with) {
    device.init(kRate);
    device.note_on(1, 220.0f, 0.7f), device.note_on(2, 330.0f, 0.7f);
    if (with) device.note_finger(1, 0, 12.0f), device.note_finger(9, 0, 3.0f), device.note_finger(2, 0, NAN), device.note_finger(2, 7, 1.0f), device.note_finger(2, -1, 1.0f);
    const std::vector<float> x = go(0.6);
    if (with) EXPECT(x == plain, "the note that sounds is the same bit for bit");
    plain = x;
  }
  device.note_off(2);
  EXPECT_NEAR(path(0.8, 440.0).back(), 0.0, 8.0, "and the key under it comes back with its bend");
  // A thousand things at once.
  device.init(kRate);
  for (int id = 1; id < 4; ++id) device.note_on(id, 110.0f * static_cast<float>(id), 0.7f);
  bool sane = true;
  for (int i = 0; i < 1000; ++i) {
    device.note_finger(1 + i % 4, i % 3, i % 3 ? 0.5f + 0.5f * white() : 60.0f * white());
    if (i == 700) device.note_off(3);
    device.process(16);
    for (int k = 0; k < 16; ++k) sane = sane && std::fabs(device.out_left()[k]) < 1.0f;
  }
  EXPECT(sane, "a thousand fingers");
}

// How much there is over the sound, where only a click would be: the fourth difference.
static double edge(const std::vector<float>& x, double from, double to) {
  double most = 0.0;
  for (size_t i = std::max<size_t>(at(from), 4); i < at(to) && i < x.size(); ++i) {
    most = std::max(most, std::fabs(x[i] - 4.0 * x[i - 1] + 6.0 * x[i - 2] - 4.0 * x[i - 3] + static_cast<double>(x[i - 4])));
  }
  return most;
}

static void test_clicks() {
  // Each event on a dark sound, against the same sound without it, a level to a level.
  struct Event { const char* name; std::function<void()> act; };
  const Event events[] = {{"nothing", [] {}},
                          {"a slur", [] { device.note_on(2, 330.0f, 0.9f); }},
                          {"a key let go", [] { device.note_off(1); }},
                          {"the same key again", [] { device.note_on(1, 220.0f, 0.9f); }},
                          {"a key on a ringing one", [] { device.note_off(1), device.note_on(2, 147.0f, 1.0f); }},
                          {"a finger", [] { device.note_finger(1, 0, 7.0f), device.note_finger(1, 1, 1.0f), device.note_finger(1, 2, 0.9f); }}};
  double quiet = 0.0;
  for (const Event& e : events) {
    bare({{p::kWave1, 0.0f}, {p::kCutoff, 300.0f}, {p::kAttack, 0.005f}, {p::kSustain, 0.6f}});
    device.note_on(1, 220.0f, 0.7f);
    go(1.0);
    e.act();
    const double heard = edge(go(0.3), 0.0, 0.3);
    if (quiet == 0.0) quiet = heard;
    check(db(heard) < std::max(db(quiet) + 14.0, -84.0), "%s: edge at %.1f dB, %.1f without", e.name, db(heard), db(quiet));
  }
  // Every knob thrown from end to end and back while a note is held.
  for (int id = 0; id < p::kNumParams; ++id) {
    if (id == p::kVolume) continue;
    double steady = 0.0, thrown = 0.0;
    device.init(kRate);
    set({{p::kModDepth, id == p::kModTo || id == p::kThird ? 0.3f : 0.0f}, {p::kSustain, 0.6f}, {p::kPush, 0.2f}});
    device.note_on(1, 220.0f, 0.7f);
    device.set_param(id, p::kParamMin[id]);
    go(1.0);
    for (int turn = 0; turn < 4; ++turn) {
      device.set_param(id, turn % 2 ? p::kParamMin[id] : p::kParamMax[id]);
      const std::vector<float> x = go(0.5);
      thrown = std::max(thrown, edge(x, 0.0, 0.03)), steady = std::max(steady, edge(x, 0.05, 0.5));
    }
    check(db(thrown) < db(steady) + 5.0, "knob %d thrown: edge %.1f dB, %.1f standing", id, db(thrown), db(steady));
  }
}

static void test_blocks_and_rates() {
  // Blocks of any size give the same samples, over a silence in which it sleeps.
  std::vector<float> first;
  for (int block : {128, 1, 2048}) {
    std::vector<float> x;
    auto more = [&](double s) { const std::vector<float> y = go(s, kRate, block); x.insert(x.end(), y.begin(), y.end()); };
    device.init(kRate);
    set({{p::kDecay, 0.3f}, {p::kModDepth, 0.2f}, {p::kNoise, 0.2f}});
    device.note_on(1, 110.0f, 0.8f), more(0.512);
    device.note_on(2, 165.0f, 0.6f), more(0.256);
    device.note_off(1), device.note_off(2), more(2.048);
    EXPECT(x.back() == 0.0f, "it is silent between");
    device.note_on(3, 98.0f, 0.8f), more(0.512);
    if (first.empty()) first = x;
    else check(x == first, "blocks of %d are the same", block);
  }
  double level[3], tone[3];
  const float rates[3] = {44100.0f, 48000.0f, 96000.0f};
  for (int i = 0; i < 3; ++i) {
    device.init(rates[i]);
    set({{p::kLife, 0.0f}, {p::kLevel2, 0.0f}, {p::kLevel3, 0.0f}});
    device.note_on(1, 220.0f, 0.7f);
    const std::vector<float> x = go(2.0, rates[i]);
    level[i] = db(rms(x)), tone[i] = line(x, 880.0, 0.3, 2.0, rates[i]);
    EXPECT_NEAR(off_by(x, 220.0, 0.3, 2.0, rates[i]), 0.0, 1.0, "in tune at every rate");
  }
  check(std::fabs(level[0] - level[2]) < 0.4 && std::fabs(tone[0] - tone[2]) < 0.6 && std::fabs(level[1] - level[2]) < 0.4, "rates: %.2f %.2f %.2f dB, fourth %.1f %.1f %.1f", level[0], level[1], level[2], tone[0], tone[1], tone[2]);
}

static void test_levels() {
  for (int octave = 0; octave < 5; ++octave) {
    const float midi = 36.0f + 12.0f * static_cast<float>(octave);
    device.init(kRate);
    device.note_on(1, key_hz(midi), 0.7f);
    const std::vector<float> x = go(1.5);
    double over = 0.0;
    for (double hz = key_hz(midi); hz < 20000.0; hz += key_hz(midi)) over += hz > 6000.0 ? std::pow(tone_level(x, hz, kRate, at(0.2)), 2.0) : 0.0;
    const double most = db(peak(x)), hiss = db(std::sqrt(over) / (rms(x, at(0.2)) * std::sqrt(2.0)));
    check(most > -24.0 && most < -10.0 && hiss < -30.0, "key %.0f peaks at %.1f dB, over 6 kHz %.1f", midi, most, hiss);
    EXPECT(std::fabs(mean(x, at(0.5))) < 1.0e-3, "no offset");
  }
  // A touch of none is none, and one that is hardly there is hardly heard.
  double soft[3];
  for (int i = 0; i < 3; ++i) {
    device.init(kRate);
    device.note_on(1, 220.0f, 0.02f * static_cast<float>(i));
    soft[i] = peak(go(0.5));
  }
  EXPECT(soft[0] < 1.0e-6 && soft[1] > 1.0e-4 && soft[1] < soft[2], "a touch of none is silent");
  device.init(kRate);
  double most = 0.0;
  for (int i = 0; i < 10; ++i) device.note_on(i, key_hz(36.0f + 5.0f * static_cast<float>(i)), 1.0f), most = std::max(most, peak(go(0.2)));
  check(most < 0.5, "ten keys peak at %.1f dB", db(most));
  // Nonsense in, a number out; and the next note is as it always was.
  device.init(kRate);
  device.note_on(1, NAN, 0.5f), device.note_on(2, INFINITY, 2.0e9f), device.note_on(3, -5.0f, NAN), device.note_on(4, 220.0f, -1.0f);
  for (int id = 0; id < p::kNumParams; ++id) device.set_param(id, NAN), device.set_param(id, id % 2 ? INFINITY : -INFINITY);
  const std::vector<float> x = go(1.0);
  EXPECT(finite(x) && peak(x) <= 1.0, "nonsense stays bounded");
}

int main(int argc, char** argv) {
  struct Group { const char* name; void (*run)(); };
  const Group groups[] = {{"beating", test_beating}, {"waves", test_waves}, {"stages", test_smooth_stages}, {"push", test_push}, {"filter", test_filter}, {"third", test_third},
                          {"contours", test_contours}, {"keys", test_glide_and_keys}, {"life", test_life}, {"fingers", test_fingers}, {"clicks", test_clicks},
                          {"blocks", test_blocks_and_rates}, {"levels", test_levels}};
  // With a name it runs that group alone.
  for (const Group& g : groups) {
    if (argc < 2 || std::string(argv[1]) == g.name) g.run();
  }
  if (argc < 2) {
    Conformance spec;
    spec.name = "three-waves";
    spec.num_params = p::kNumParams, spec.mins = p::kParamMin, spec.maxs = p::kParamMax, spec.defaults = p::kParamDefault;
    spec.tail_seconds = 3.0f, spec.max_peak = 1.01f;
    check_instrument(device, spec, kRate);
    device.init(kRate);
    set({{p::kPush, 0.8f}, {p::kModDepth, 0.4f}, {p::kModTo, 2.0f}, {p::kNoise, 0.3f}});
    device.note_on(1, 220.0f, 0.8f);
    report_cost("three-waves (everything on)", 10.0f, kRate, [] { render(device, 10.0f, kRate); });
  }
  return finish("three-waves");
}
