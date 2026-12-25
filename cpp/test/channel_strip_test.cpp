// Native harness for Channel Strip: what each part is meant to do, measured.

#include "../devices/channel-strip/channel_strip.h"

#include "support/test_kit.h"

using namespace testkit;
using namespace livemix;
using namespace livemix::channel_strip;

namespace {

ChannelStrip strip;
constexpr float kRate = 48000.0f;
constexpr int kLate = ChannelStrip::kLatency;

struct Knob {
  int id;
  float value;
};

float gain_of(float decibels) { return static_cast<float>(std::pow(10.0, decibels / 20.0)); }

// Every part out: no compressor, no drive.
void at_rest(float rate = kRate) {
  strip.init(rate);
  strip.set_param(kThreshold, 0.0f);
  strip.set_param(kDrive, 0.0f);
}

Stereo through(const std::vector<float>& in, std::initializer_list<Knob> knobs, float rate = kRate) {
  at_rest(rate);
  for (const Knob& knob : knobs) strip.set_param(knob.id, knob.value);
  return run(strip, in);
}

// The gain in dB for a steady sine, read over the second half.
double gain_at(float hz, float level_db, std::initializer_list<Knob> knobs, float seconds = 1.0f,
               float rate = kRate) {
  const Stereo out = through(sine(hz, seconds, rate, gain_of(level_db)), knobs, rate);
  return db(tone_level(out.left, hz, rate, out.size() / 2)) - level_db;
}

// The furthest that `a`, so many samples late, is from `scale` times `b`.
double worst_apart(const std::vector<float>& a, const std::vector<float>& b, size_t late = 0, double scale = 1.0) {
  double worst = 0.0;
  for (size_t i = late; i < a.size() && i < b.size() + late; ++i)
    worst = std::max(worst, std::fabs(static_cast<double>(a[i]) - scale * b[i - late]));
  return worst;
}

// A loop of hits over a held tone: what a channel gets to do.
std::vector<float> beat(float seconds, float rate, float level = 0.4f) {
  std::vector<float> out(static_cast<size_t>(seconds * rate));
  rng_state() = 0xBEA7u;
  double low = 0.0;
  for (size_t i = 0; i < out.size(); ++i) {
    const double t = static_cast<double>(i) / rate;
    const double kick_t = std::fmod(t, 0.5), snare_t = std::fmod(t + 0.25, 0.5);
    low += 2.0 * kPi * (48.0 + 90.0 * std::exp(-kick_t * 40.0)) / rate;
    const double kick = std::exp(-kick_t * 9.0) * std::sin(low);
    const double snare = 0.5 * std::exp(-snare_t * 22.0) * (white() + 0.6 * std::sin(2.0 * kPi * 190.0 * t));
    const double held = 0.12 * (std::sin(2.0 * kPi * 293.66 * t) + std::sin(2.0 * kPi * 440.0 * t));
    out[i] = level * static_cast<float>(kick + snare + held);
  }
  return out;
}

// --- at rest ---------------------------------------------------------------------------------

void test_rest() {
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    const std::vector<float> in = noise(0.5f, rate, 0.3f);
    EXPECT(worst_apart(through(in, {}, rate).left, in, kLate) == 0.0,
           "a strip at rest is its input, bit for bit, as late as it says");
  }
  // Each feed by itself is then the same samples, and none is silence.
  const std::vector<float> in = noise(0.3f, kRate, 0.2f);
  const Stereo driven = through(in, {});
  const Stereo squashed = through(in, {{kDrivenFeed, 0.0f}, {kSquashedFeed, 1.0f}});
  const Stereo dry = through(in, {{kDrivenFeed, 0.0f}, {kDryFeed, 1.0f}});
  const Stereo came = through(in, {{kDrivenFeed, 0.0f}, {kDryFeed, 1.0f}, {kDryFrom, 1.0f}});
  EXPECT(squashed.left == driven.left && dry.left == driven.left && came.left == driven.left,
         "the three feeds are in step: at rest they are the same samples");
  EXPECT(peak(through(in, {{kDrivenFeed, 0.0f}}).left) == 0.0, "with all three faders down nothing comes out");
}

// The lows of a mix are whole, and in phase, at the defaults and with some of
// everything a master would be given.
void test_gentle() {
  for (float hz : {30.0f, 45.0f, 80.0f, 1000.0f, 15000.0f}) {
    strip.init(kRate);
    const std::vector<float> in = sine(hz, 2.0f, kRate, gain_of(-30.0f));
    const Stereo out = run(strip, in);
    strip.init(kRate);
    const Stereo middle = run(strip, sine(1000.0f, 2.0f, kRate, gain_of(-30.0f)));
    const double level = db(tone_level(out.left, hz, kRate, 48000) / tone_level(middle.left, 1000.0, kRate, 48000));
    EXPECT_NEAR(level, 0.0, 0.1, "at the defaults the strip is flat from 30 Hz to 15 kHz");
    double turn = tone_phase(out.left, hz, kRate, 48000, 96000) - tone_phase(in, hz, kRate, 48000, 96000) +
                  2.0 * kPi * hz * kLate / kRate;
    turn = std::remainder(turn, 2.0 * kPi) * 180.0 / kPi;
    EXPECT_NEAR(turn, 0.0, hz < 40.0f ? 6.0 : 4.0, "at the defaults the phase is the input's");
  }
}

// --- filters ---------------------------------------------------------------------------------

void test_filters() {
  EXPECT_NEAR(gain_at(400.0f, -20.0f, {{kHighPass, 400.0f}}), -3.0, 0.2, "the high-pass is 3 dB down at its corner");
  EXPECT_NEAR(gain_at(100.0f, -20.0f, {{kHighPass, 400.0f}}), -24.1, 0.4, "and falls 12 dB an octave");
  EXPECT_NEAR(gain_at(1200.0f, -20.0f, {{kLowPass, 1200.0f}}), -3.0, 0.2, "the low-pass is 3 dB down at its corner");
  EXPECT_NEAR(gain_at(4800.0f, -20.0f, {{kLowPass, 1200.0f}}), -24.6, 0.9, "and falls 12 dB an octave");
  EXPECT_NEAR(gain_at(100.0f, -20.0f, {{kLowPass, 1200.0f}}), 0.0, 0.05, "and leaves what is under it");
  // The peak grows all the way, for a quiet sound more than for a loud one.
  double before = -4.0;
  for (float peak_at : {0.0f, 0.25f, 0.5f, 0.7f, 0.85f}) {
    const double high = gain_at(400.0f, -40.0f, {{kHighPass, 400.0f}, {kHighPeak, peak_at}}, 2.0f);
    const double low = gain_at(400.0f, -40.0f, {{kLowPass, 400.0f}, {kLowPeak, peak_at}}, 2.0f);
    EXPECT(high > before + (peak_at > 0.0f ? 3.0 : 0.0), "each step of Peak lifts the corner by 3 dB and more");
    EXPECT_NEAR(high, low, 0.3, "both filters peak alike");
    before = high;
  }
  EXPECT(before > 20.0, "most of the way up the corner stands 20 dB over the sound");
  const double loud = gain_at(400.0f, -6.0f, {{kLowPass, 400.0f}, {kLowPeak, 0.85f}});
  EXPECT(loud > 2.0 && loud < 9.0, "a loud sound damps the peak it makes");
}

void test_singing() {
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    for (int which = 0; which < 2; ++which) {
      for (float hz : {110.0f, 880.0f, 4200.0f}) {
        if (which == 1 && hz < 220.0f) continue;
        at_rest(rate);
        strip.set_param(which == 0 ? kHighPass : kLowPass, hz);
        strip.set_param(which == 0 ? kHighPeak : kLowPeak, 1.0f);
        rng_state() = 5u;
        const Stereo sung = run(strip, noise(2.5f, rate, 0.001f));
        const size_t from = static_cast<size_t>(1.5f * rate);
        const double found = dominant_frequency(sung.left, rate, hz * 0.9, hz * 1.1, from);
        const double level = db(tone_level(sung.left, found, rate, from));
        EXPECT(level > -17.0 && level < -10.0, "at the top of Peak the corner sings, and no louder than it should");
        EXPECT_NEAR(1200.0 * std::log2(found / hz), 0.0, 12.0, "the note it sings is the corner");
        EXPECT(db(tone_level(sung.left, 3.0 * found, rate, from)) < level - 36.0, "it sings cleanly");
        const Stereo after = render(strip, 4.0f, rate);
        EXPECT(rms(after.left, 0, static_cast<size_t>(rate)) > 0.05, "it goes on through a short pause");
        EXPECT(peak(after.left, static_cast<size_t>(3.6f * rate)) == 0.0, "and lets go when nothing comes");
      }
    }
  }
}

// --- equaliser -------------------------------------------------------------------------------

void test_equaliser() {
  const float bass_at[3] = {50.0f, 150.0f, 300.0f}, treble_at[3] = {5000.0f, 10000.0f, 15000.0f};
  for (int at = 0; at < 3; ++at) {
    const float choice = static_cast<float>(at);
    for (float gain : {18.0f, -18.0f}) {
      EXPECT_NEAR(gain_at(bass_at[at], -40.0f, {{kBass, gain}, {kBassAt, choice}}), 0.5f * gain, 0.3,
                  "the bass shelf has half its gain at its corner");
      EXPECT_NEAR(gain_at(2500.0f, -40.0f, {{kBass, gain}, {kBassAt, choice}}), 0.0, 0.4, "and none well over it");
    }
    EXPECT_NEAR(gain_at(treble_at[at], -40.0f, {{kTreble, 15.0f}, {kTrebleAt, choice}}), 7.5, 0.3,
                "the treble shelf has half its gain at its corner");
    EXPECT_NEAR(gain_at(400.0f, -40.0f, {{kTreble, 15.0f}, {kTrebleAt, choice}}), 0.0, 0.3, "and none well under it");
  }
  EXPECT_NEAR(gain_at(20.0f, -40.0f, {{kBass, 18.0f}, {kBassAt, 2.0f}}, 2.0f), 18.0, 0.4, "the whole of it far down");
  EXPECT_NEAR(gain_at(2000.0f, -40.0f, {{kPresence, 12.0f}, {kPresenceAt, 2000.0f}}), 12.0, 0.1, "the bell's top");
  EXPECT_NEAR(gain_at(2000.0f, -40.0f, {{kPresence, -12.0f}, {kPresenceAt, 2000.0f}}), -12.0, 0.1, "the bell's cut");
  // An octave away a small bell has kept more of its height than a large one.
  const double small = gain_at(1000.0f, -40.0f, {{kPresence, 3.0f}, {kPresenceAt, 2000.0f}}) / 3.0;
  const double large = gain_at(1000.0f, -40.0f, {{kPresence, 12.0f}, {kPresenceAt, 2000.0f}}) / 12.0;
  EXPECT(small > 1.8 * large, "the bell narrows as it grows");
}

// --- compressor ------------------------------------------------------------------------------

void test_behaviours() {
  // The slope over the knee of a threshold of -30, for five places on the knob.
  const float places[5] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
  const double slopes[5] = {0.72, 0.42, 0.12, -0.31, -1.0};
  double quiet_before = -13.0;
  for (int i = 0; i < 5; ++i) {
    const auto out_at = [&](float level) {
      return level + gain_at(1000.0f, level,
                             {{kThreshold, -30.0f}, {kBehaviour, places[i]}, {kDrivenFeed, 0.0f},
                              {kSquashedFeed, 1.0f}, {kAttack, 5.0f}, {kRelease, 50.0f}, {kOutput, -12.0f}});
    };
    const float bent = -30.0f + 0.5f * Squeeze::knee_of(places[i]) + 1.0f;  // where the knee ends
    const double low = out_at(bent), high = out_at(bent + 4.0f);
    EXPECT_NEAR((high - low) / 4.0, slopes[i], 0.08, "each behaviour has its slope over the threshold");
    const double quiet = out_at(-55.0f) + 55.0;
EXPECT(quiet > quiet_before + (i < 4 ? 0.5 : -0.1), "the harder it is, the more it brings up what is quiet");
    quiet_before = quiet;
    if (i == 4) EXPECT(out_at(-15.0f) < out_at(-30.0f) - 10.0, "upside down, loud goes well under what is quieter");
    if (i == 0) EXPECT(high > low + 2.0, "and easy it still follows the hand");
  }
}

// Milliseconds until the gain has gone 63 % of the way after a step in level.
double way(float from_db, float to_db, float seconds_before, std::initializer_list<Knob> knobs) {
  at_rest();
  for (const Knob& knob : {Knob{kDrivenFeed, 0.0f}, Knob{kSquashedFeed, 1.0f}, Knob{kThreshold, -30.0f},
                           Knob{kBehaviour, 0.5f}})
    strip.set_param(knob.id, knob.value);
  for (const Knob& knob : knobs) strip.set_param(knob.id, knob.value);
  const size_t turn = static_cast<size_t>(seconds_before * kRate), total = turn + static_cast<size_t>(2.0f * kRate);
  const float a = gain_of(from_db), b = gain_of(to_db);
  std::vector<double> reduction;
  for (size_t i = 0; i < total; ++i) {
    const float x = (i < turn ? a : b) * static_cast<float>(std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / kRate));
    strip.in_left()[0] = strip.in_right()[0] = x;
    strip.process(1);
    if (i >= turn) reduction.push_back(strip.meter(0));
  }
  const double first = reduction.front(), last = to_db > from_db ? reduction.back() : 0.0;
  const double aim = first + 0.632 * (last - first);
  for (size_t i = 0; i < reduction.size(); ++i) {
    if (last < first ? reduction[i] <= aim : reduction[i] >= aim) return 1000.0 * static_cast<double>(i) / kRate;
  }
  return 1.0e9;
}

void test_times() {
  for (float ms : {0.1f, 1.0f, 8.0f, 30.0f, 100.0f}) {
    const double took = way(-60.0f, -10.0f, 0.2f, {{kAttack, ms}});
    EXPECT(took < 0.45 + 1.35 * ms && took > 0.55 * ms, "the attack takes the time it says");
  }
  for (float ms : {20.0f, 150.0f, 800.0f}) {
    // After one short hit; the slow store has had no time to fill.
    const double took = way(-10.0f, -60.0f, 0.04f, {{kAttack, 0.5f}, {kRelease, ms}});
    EXPECT_NEAR(took / ms, 1.05, 0.22, "the release takes the time it says after a hit");
    const double held = way(-10.0f, -60.0f, 3.0f, {{kAttack, 0.5f}, {kRelease, ms}});
    EXPECT(held > 1.7 * took, "and longer after a long loud passage");
  }
  // A quick attack flattens a hit's tip, a slow one leaves it.
  const std::vector<float> hits = beat(1.0f, kRate);
  const auto front = [&](float ms) {
    const Stereo out = through(hits, {{kDrivenFeed, 0.0f}, {kSquashedFeed, 1.0f}, {kThreshold, -36.0f},
                                      {kBehaviour, 0.5f}, {kAttack, ms}, {kRelease, 60.0f}, {kOutput, -14.0f}});
    const size_t hit = 24000 + static_cast<size_t>(kLate);
    return db(peak(out.left, hit, hit + 480) / peak(out.left, hit + 1920, hit + 3840));
  };
  EXPECT(front(0.1f) < 5.0, "a quick attack takes a hit down to what follows it");
  EXPECT(front(30.0f) > front(0.1f) + 8.0, "a slow one lets its front through");
}

void test_listening() {
  // A loud low tone and a quiet high one: how far is the high one pushed down?
  std::vector<float> both = sine(60.0f, 1.0f, kRate, 0.4f);
  const std::vector<float> high = sine(2000.0f, 1.0f, kRate, 0.02f);
  for (size_t i = 0; i < both.size(); ++i) both[i] += high[i];
  const auto pushed = [&](float listen, float high_pass) {
    const Stereo out = through(both, {{kThreshold, -30.0f}, {kBehaviour, 0.5f}, {kListen, listen},
                                      {kHighPass, high_pass}, {kDrivenFeed, 0.0f}, {kSquashedFeed, 1.0f}});
    return db(tone_level(out.left, 2000.0, kRate, 24000) / 0.02);
  };
  EXPECT(pushed(1.0f, 20.0f) > pushed(0.0f, 20.0f) + 10.0, "without lows a bass no longer pushes the rest down");
  EXPECT(pushed(0.0f, 600.0f) > pushed(2.0f, 600.0f) + 10.0, "the sound as it came still has what the filter took");
  EXPECT(pushed(3.0f, 600.0f) > pushed(2.0f, 600.0f) + 10.0, "and can be heard without its lows as well");
}

void test_image() {
  const std::vector<float> left = beat(1.0f, kRate, 0.5f);
  std::vector<float> right = left;
  for (float& value : right) value *= 0.25f;
  through({}, {{kThreshold, -34.0f}, {kBehaviour, 0.8f}, {kAttack, 0.5f}, {kOutput, -18.0f}});
  const Stereo out = run(strip, left, right);
  EXPECT(worst_apart(out.right, out.left, 0, 0.25) < 1.0e-6, "one gain for both sides: the image stays");
  strip.init(kRate);
  strip.set_param(kDrive, 1.0f);
  const Stereo mono = run(strip, left);
  EXPECT(mono.left == mono.right, "what is mono stays mono");
}

// --- drive -----------------------------------------------------------------------------------

struct Harmonics {
  double second, third, all;  // dB under the note
  double level;               // dB over what went in
};

Harmonics bent(float drive, float harmonics, float level_db, float rate = kRate) {
  const Stereo out = through(sine(500.0f, 0.6f, rate, gain_of(level_db)), {{kDrive, drive}, {kHarmonics, harmonics}}, rate);
  const size_t from = out.size() / 2;
  const double note = tone_level(out.left, 500.0, rate, from);
  double sum = 0.0, of[12] = {};
  for (int n = 2; n < 12; ++n) {
    of[n] = tone_level(out.left, 500.0 * n, rate, from) / note;
    sum += of[n] * of[n];
  }
  return {db(of[2]), db(of[3]), 10.0 * std::log10(sum + 1e-20), db(rms(out.left, from)) + 3.01 - level_db};
}

void test_drive() {
  const Harmonics even = bent(0.25f, 0.0f, -12.0f), odd = bent(0.25f, 1.0f, -12.0f);
  EXPECT(even.second > even.third + 20.0, "low on Harmonics it makes the second harmonic");
  EXPECT(odd.third > odd.second + 40.0, "high on Harmonics it makes the third and no second");
  // Warmth, then grit, then fuzz, and no stair on the way.
  for (float kind : {0.0f, 0.5f, 1.0f}) {
    const double warm = bent(0.25f, kind, -12.0f).all, grit = bent(0.6f, kind, -12.0f).all, fuzz = bent(1.0f, kind, -12.0f).all;
    EXPECT(warm > -64.0 && warm < -36.0, "a quarter up it is warm: under 1.6 percent");
    EXPECT(grit > warm + 4.0 && grit < -25.0, "past the middle it has grit: under 6 percent");
    EXPECT(fuzz > grit + 14.0 && fuzz > -17.0, "at the top it is fuzz: over 14 percent");
    double before = bent(0.3f, kind, -12.0f).all;
    for (float drive : {0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f}) {
      const Harmonics here = bent(drive, kind, -12.0f);
EXPECT(here.all > before - 0.5 && here.all < before + 9.0, "each tenth of Drive bends more, by 9 dB at most");
      EXPECT_NEAR(bent(drive, kind, -18.0f).level, 0.0, 3.0, "and keeps it about as loud");
      before = here.all;
    }
  }
  // The lows a sound has, it keeps.
  for (float drive : {0.25f, 0.6f, 1.0f}) {
    const double low = gain_at(50.0f, -60.0f, {{kDrive, drive}}), mid = gain_at(500.0f, -60.0f, {{kDrive, drive}});
    EXPECT_NEAR(low - mid, 0.0, drive < 0.5f ? 0.1 : 1.2, "the lows come back as they went in");
  }
  // The fuzz's top closes: no buzz over 10 kHz.
  const Stereo buzz = through(sine(220.0f, 1.0f, kRate, 0.25f), {{kDrive, 1.0f}});
  double top = 0.0;
  for (int n = 46; n < 90; ++n) top += std::pow(tone_level(buzz.left, 220.0 * n, kRate, 24000), 2.0);
  EXPECT(db(std::sqrt(top) / rms(buzz.left, 24000)) < -30.0, "over 10 kHz the fuzz is 30 dB down");
}

// At the defaults, by the peak at the input: the second, third, fifth and
// seventh harmonic lie far down and fall away in their order.
void test_smooth() {
  const float levels[3] = {-18.0f, -6.0f, 0.0f};
  const double most[3][4] = {{-46.0, -70.0, -95.0, -110.0}, {-38.0, -50.0, -72.0, -88.0}, {-32.0, -36.0, -55.0, -70.0}};
  for (float hz : {60.0f, 200.0f, 1000.0f}) {
    for (int i = 0; i < 3; ++i) {
      strip.init(kRate);
      const Stereo out = run(strip, sine(hz, 2.0f, kRate, gain_of(levels[i])));
      const double note = tone_level(out.left, hz, kRate, 48000);
      const float orders[4] = {2.0f, 3.0f, 5.0f, 7.0f};
      for (int n = 0; n < 4; ++n)
        EXPECT(db(tone_level(out.left, hz * orders[n], kRate, 48000) / note) < most[i][n], "the default bends smoothly");
    }
  }
  // Two high tones at full level make next to nothing between them or beside.
  std::vector<float> two = sine(5000.0f, 1.0f, kRate, 0.5f);
  const std::vector<float> other = sine(6000.0f, 1.0f, kRate, 0.5f);
  for (size_t i = 0; i < two.size(); ++i) two[i] += other[i];
  strip.init(kRate);
  const Stereo out = run(strip, two);
  const double tone = tone_level(out.left, 5000.0, kRate, 24000);
  EXPECT(db(tone_level(out.left, 1000.0, kRate, 24000) / tone) < -44.0, "two high tones leave no low one");
  EXPECT(db(tone_level(out.left, 4000.0, kRate, 24000) / tone) < -42.0, "nor one beside them");
  // It gives way before it bends: a loud note comes in high and settles down,
  // and what it loses so is more than the wave loses.
  const Stereo loud = through(sine(200.0f, 1.0f, kRate, 0.5f), {{kDrive, 0.6f}});
  const double front = tone_level(loud.left, 200.0, kRate, kLate, kLate + 240), held = tone_level(loud.left, 200.0, kRate, 24000);
  const double lost = db(0.5 / held) + bent(0.6f, 0.25f, -40.0f).level;
  EXPECT(lost > 2.0 && db(front / held) > 0.6 * lost, "driven hard, it sinks under a loud note more than it flattens it");
}

void test_folding() {
  // What is no harmonic of 5 kHz came back over the top of the band.
  const auto folded = [](float drive, float level_db) {
    const Stereo out = through(sine(5000.0f, 0.5f, kRate, gain_of(level_db)), {{kDrive, drive}});
    double worst = 0.0;
    for (int hz = 1000; hz < 20000; hz += 1000) {
      if (hz % 5000 != 0) worst = std::max(worst, tone_level(out.left, hz, kRate, 12000));
    }
    return db(worst / tone_level(out.left, 5000.0, kRate, 12000));
  };
  EXPECT(folded(0.25f, 0.0f) < -80.0, "warmth folds back nothing");
  EXPECT(folded(0.5f, -12.0f) < -80.0, "grit folds back nothing at an ordinary level");
  EXPECT(folded(0.75f, -12.0f) < -50.0, "the start of the fuzz hardly");
  EXPECT(folded(1.0f, -12.0f) < -40.0, "and the most of it stays under a hundredth");
}

void test_in_step() {
  // The driven feed is in phase with the two others: added, they grow.
  const std::vector<float> in = beat(2.0f, kRate, 0.35f);
  for (float drive : {0.25f, 0.5f, 0.75f, 1.0f}) {
    const Stereo dry = through(in, {{kDrive, drive}, {kDrivenFeed, 0.0f}, {kDryFeed, 1.0f}});
    const Stereo driven = through(in, {{kDrive, drive}, {kHarmonics, 0.3f}});
    const double alike = correlation(dry.left, driven.left, 4800);
    EXPECT(alike > (drive < 0.6f ? 0.97 : 0.8), "the driven sound is in step with the dry one");
  }
  // From before the filters, the dry feed has what they took.
  const std::vector<float> low = sine(100.0f, 0.5f, kRate, 0.1f);
  const auto level = [&](float from) {
    const Stereo out = through(low, {{kHighPass, 1000.0f}, {kDrivenFeed, 0.0f}, {kDryFeed, 1.0f}, {kDryFrom, from}});
    return db(rms(out.left, 12000) / rms(low, 12000));
  };
  EXPECT_NEAR(level(1.0f), 0.0, 0.05, "as it came, the dry feed is whole");
  EXPECT(level(0.0f) < -35.0, "and shaped, it is filtered");
}

// --- ceiling ---------------------------------------------------------------------------------

void test_ceiling() {
  for (float ceiling : {-1.0f, -12.0f, -24.0f}) {
    const Stereo out = through(beat(1.5f, kRate, 2.0f), {{kCeiling, ceiling}, {kOutput, 12.0f}});
    EXPECT(peak(out.left) <= gain_of(ceiling) * 1.00001, "nothing goes over the ceiling, not by a sample");
    EXPECT(peak(out.left) > gain_of(ceiling) * 0.97, "and it is reached");
  }
  const std::vector<float> in = beat(1.0f, kRate, 0.3f);
  EXPECT(through(in, {{kCeiling, -3.0f}}).left == through(in, {}).left, "under it the sound passes untouched");
  const Stereo tone = through(sine(1000.0f, 1.0f, kRate, 1.0f), {{kCeiling, -12.0f}});
  EXPECT(db(tone_level(tone.left, 3000.0, kRate, 24000) / tone_level(tone.left, 1000.0, kRate, 24000)) < -50.0,
         "a steady tone is turned down and not cut off");
}

// --- hands on the knobs ----------------------------------------------------------------------

// What makes a knob be heard, beside a beat.
void set_scene(int id) {
  strip.init(kRate);
  strip.set_param(kThreshold, -32.0f);
  strip.set_param(kBehaviour, 0.5f);
  strip.set_param(kDrive, 0.3f);
  strip.set_param(kOutput, -14.0f);
  if (id == kHighPeak) strip.set_param(kHighPass, 200.0f);
  if (id == kLowPeak) strip.set_param(kLowPass, 900.0f);
  if (id == kBassAt) strip.set_param(kBass, 9.0f);
  if (id == kPresenceAt) strip.set_param(kPresence, 9.0f);
  if (id == kTrebleAt) strip.set_param(kTreble, 9.0f);
  if (id == kListen || id == kDryFrom) strip.set_param(kHighPass, 500.0f);
  if (id == kDryFrom) strip.set_param(kDryFeed, 1.0f);
  if (id == kHarmonics) strip.set_param(kDrive, 0.75f);
  if (id == kCeiling) strip.set_param(kOutput, 6.0f);
}

void test_every_knob_is_heard() {
  const std::vector<float> in = beat(1.0f, kRate, 0.35f);
  for (int id = 0; id < kNumParams; ++id) {
    const bool choice = id == kBassAt || id == kTrebleAt || id == kListen || id == kDryFrom;
    const bool ratio = id == kHighPass || id == kLowPass || id == kPresenceAt || id == kAttack || id == kRelease;
    const int steps = choice ? static_cast<int>(kParamMax[id]) : 4;
    Stereo before;
    for (int i = 0; i <= steps; ++i) {
      const float at = static_cast<float>(i) / static_cast<float>(steps);
      set_scene(id);
      strip.set_param(id, ratio ? kParamMin[id] * std::pow(kParamMax[id] / kParamMin[id], at)
                                : kParamMin[id] + at * (kParamMax[id] - kParamMin[id]));
      const Stereo out = run(strip, in);
      if (i > 0) {
        double apart = 0.0;
        for (size_t n = 0; n < out.size(); ++n) apart += std::pow(static_cast<double>(out.left[n]) - before.left[n], 2.0);
        apart = std::sqrt(apart / static_cast<double>(out.size())) / std::max(rms(out.left), rms(before.left));
        char label[120];
        std::snprintf(label, sizeof label, "knob %d is heard from step %d to %d (%.1f dB)", id, i - 1, i, db(apart));
        EXPECT(db(apart) > -34.0, label);
      }
      before = out;
    }
  }
}

// The most the wave turns within three samples: a click shows here long before it does in the wave.
double roughest(const std::vector<float>& x, size_t from) {
  double worst = 0.0;
  for (size_t i = from + 3; i < x.size(); ++i)
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
  return worst;
}

void test_no_clicks() {
  // Every knob thrown from end to end and swept 200 times a second under a
  // tone, against the roughest it is where it stands still.
  const std::vector<float> in = sine(220.0f, 1.2f, kRate, 0.2f);
  for (int id = 0; id < kNumParams; ++id) {
    double still = 0.0;
    for (float at : {0.0f, 0.5f, 0.8f, 1.0f}) {
      set_scene(id);
      strip.set_param(id, kParamMin[id] + at * (kParamMax[id] - kParamMin[id]));
      still = std::max(still, roughest(run(strip, in).left, 24000));
    }
    set_scene(id);
    std::vector<float> out;
    for (size_t done = 0; done + 240 <= in.size(); done += 240) {
      const int step = static_cast<int>(done / 240);
      const float at = step < 40 ? 0.0f : step < 160 ? static_cast<float>(step - 40) / 119.0f : (step / 16) % 2 == 0 ? 0.0f : 1.0f;
      strip.set_param(id, kParamMin[id] + at * (kParamMax[id] - kParamMin[id]));
      const Stereo part = run(strip, std::vector<float>(in.begin() + static_cast<long>(done), in.begin() + static_cast<long>(done) + 240), 120);
      out.insert(out.end(), part.left.begin(), part.left.end());
    }
    char label[120];
    const double moved = roughest(out, 4800);
    std::snprintf(label, sizeof label, "knob %d moves without a click (%.5f against %.5f)", id, moved, still);
    EXPECT(finite(out) && moved < 2.0 * still + 0.0008, label);
  }
}

// --- the house's rules -----------------------------------------------------------------------

void test_blocks_and_sleep() {
  // A sound, a silence long enough to rest in, a knob moved in it, a sound.
  const std::vector<float> first = beat(0.6f, kRate), second = beat(0.5f, kRate, 0.3f);
  Stereo by_128;
  for (int block : {128, 1, 2048}) {
    strip.init(kRate);
    strip.set_param(kLowPass, 1500.0f);
    strip.set_param(kLowPeak, 0.8f);
    Stereo all = run(strip, first, block);
    all = concat(all, run(strip, silence(7.0f, kRate), block));
    EXPECT(peak(all.left, all.size() - 4800) == 0.0 && strip.meter(0) == 0.0f, "a silence is silent, and the meter home");
    strip.set_param(kLowPass, 6000.0f);
    strip.set_param(kDrive, 0.7f);
    all = concat(all, run(strip, second, block));
    if (block == 128) {
      by_128 = all;
      strip.init(kRate);
      for (const Knob& knob : {Knob{kLowPass, 6000.0f}, Knob{kLowPeak, 0.8f}, Knob{kDrive, 0.7f}}) strip.set_param(knob.id, knob.value);
      const Stereo fresh = run(strip, second);
      const std::vector<float> after(all.left.end() - static_cast<long>(second.size()), all.left.end());
      EXPECT(worst_apart(after, fresh.left) == 0.0, "knobs moved in a silence are there with the next sound");
    } else {
      EXPECT(worst_apart(all.left, by_128.left) == 0.0, "the same samples at any block size, across a silence");
    }
  }
}

void test_rates() {
  for (float rate : {44100.0f, 96000.0f}) {
    for (float drive : {0.25f, 0.7f}) {
      const Harmonics here = bent(drive, 0.3f, -12.0f, rate), there = bent(drive, 0.3f, -12.0f);
      EXPECT_NEAR(here.all, there.all, 0.4, "the drive bends alike at every rate");
      EXPECT_NEAR(here.level, there.level, 0.1, "and is as loud");
    }
    const auto level = [](float r) {
      strip.init(r);
      for (const Knob& knob : {Knob{kThreshold, -34.0f}, Knob{kBehaviour, 0.7f}, Knob{kLowPass, 5000.0f}, Knob{kLowPeak, 0.5f}})
        strip.set_param(knob.id, knob.value);
      return db(rms(run(strip, beat(2.0f, r)).left));
    };
    EXPECT_NEAR(level(rate), level(kRate), 0.6, "a beat through all of it is as loud at every rate");
  }
}

void test_bad_input() {
  strip.init(kRate);
  std::vector<float> in = beat(0.5f, kRate);
  in[5000] = std::nanf("");
  in[6000] = INFINITY;
  in[7000] = -INFINITY;
  in[8000] = 1.0e30f;
  const Stereo out = run(strip, in);
  EXPECT(finite(out.left) && finite(out.right) && peak(out.left) <= 1.0001, "bad samples are survived");
  EXPECT(rms(out.left, 20000) > 0.01, "and the sound goes on after them");
  // Everything as far as it goes, then a thousand settings by chance.
  rng_state() = 99u;
  strip.init(kRate);
  double most = 0.0;
  for (int i = 0; i < 1000; ++i) {
    for (int k = 0; k < 3; ++k) {
      const int id = static_cast<int>((white() * 0.5f + 0.5f) * kNumParams);
      if (id < kNumParams) strip.set_param(id, kParamMin[id] + (white() * 0.5f + 0.5f) * (kParamMax[id] - kParamMin[id]));
    }
    const Stereo part = run(strip, noise(0.004f, kRate, 1.0f));
    if (!finite(part.left)) most = 1.0e9;
    most = std::max(most, peak(part.left));
  }
  EXPECT(most < 1.3, "a thousand settings by chance stay under the ceiling and are numbers");
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "channel-strip";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 8.0f;
  spec.max_peak = 1.01f;  // it ends in a ceiling
  check_effect(strip, spec, kRate);

  test_rest();
  test_gentle();
  test_filters();
  test_singing();
  test_equaliser();
  test_behaviours();
  test_times();
  test_listening();
  test_image();
  test_drive();
  test_smooth();
  test_folding();
  test_in_step();
  test_ceiling();
  test_every_knob_is_heard();
  test_no_clicks();
  test_blocks_and_sleep();
  test_rates();
  test_bad_input();

  const std::vector<float> load = beat(10.0f, kRate);
  strip.init(kRate);
  report_cost("channel-strip", 10.0f, kRate, [&] { run(strip, load); });
  for (const Knob& knob : {Knob{kDrive, 1.0f}, Knob{kHighPass, 60.0f}, Knob{kLowPass, 9000.0f}, Knob{kDryFeed, 0.5f}})
    strip.set_param(knob.id, knob.value);
  report_cost("channel-strip with all of it", 10.0f, kRate, [&] { run(strip, load); });
  return finish("channel-strip");
}
