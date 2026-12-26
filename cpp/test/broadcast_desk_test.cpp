// Broadcast Desk: what its iron, its equaliser, its shared supply, its leak and
// its limiter do, each as a measurement, and that it is a wire at none.

#include <ctime>
#include <initializer_list>
#include <utility>

#include "../devices/broadcast-desk/broadcast_desk.h"
#include "desk_test_whole.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace testkit;
namespace p = broadcast_desk;

namespace {

BroadcastDesk device;
constexpr float kRate = 48000.0f;
constexpr int kLate = BroadcastDesk::kLatency;
char label[240];

using Knobs = std::initializer_list<std::pair<int, float>>;

// Most tests measure the circuit by itself; what the desk does to the balance on
// top of that is measured in desk_test_whole.h, and what has to hold for all of
// it is run a second time with this off.
bool circuit_alone = true;

void start(const Knobs& knobs, float rate = kRate) {
  device.init(rate);
  if (circuit_alone) device.circuit_alone();
  for (const auto& knob : knobs) device.set_param(knob.first, knob.second);
}
Stereo through(const Knobs& knobs, const std::vector<float>& left, const std::vector<float>& right,
               float rate = kRate) {
  start(knobs, rate);
  return run(device, left, right);
}
std::vector<float> through(const Knobs& knobs, const std::vector<float>& x, float rate = kRate) {
  return through(knobs, x, x, rate).left;
}
float amp(float dbfs) { return kit::db_to_gain(dbfs); }

// The gain at `hz` for a sine at `level` dBFS, and a harmonic's share in per cent.
double gain_at(const Knobs& knobs, float hz, float level = -18.0f, float rate = kRate) {
  const std::vector<float> y = through(knobs, sine(hz, 0.8f, rate, amp(level)), rate);
  return db(tone_level(y, hz, rate, y.size() / 2)) - level;
}
double harmonic(const std::vector<float>& y, double hz, int n) {
  const size_t half = y.size() / 2;
  return 100.0 * tone_level(y, hz * n, kRate, half) / tone_level(y, hz, kRate, half);
}
double third(const Knobs& knobs, float hz, float level) {
  return harmonic(through(knobs, sine(hz, 1.0f, kRate, amp(level))), hz, 3);
}

double level_of(const Stereo& s, size_t from = 0, size_t to = SIZE_MAX) {
  return db(std::sqrt(0.5 * (std::pow(rms(s.left, from, to), 2) + std::pow(rms(s.right, from, to), 2))));
}

// Drums, a bass, four wide voices: `level` is its RMS in dBFS.
Stereo mix(float seconds, float level) {
  rng_state() = 99u;
  const size_t n = static_cast<size_t>(seconds * kRate);
  Stereo s{std::vector<float>(n), std::vector<float>(n)};
  double kick = 0.0, last = 0.0;
  for (size_t i = 0; i < n; ++i) {
    const double t = static_cast<double>(i) / kRate, beat = std::fmod(t * 2.0, 1.0) * 0.5;
    const bool down = static_cast<int>(t * 2.0) % 2 == 0;
    if (beat < 1.0 / kRate) kick = 0.0;
    kick += (50.0 + 90.0 * std::exp(-beat / 0.03)) / kRate;
    const double w = white(), hat = w - last;
    last = w;
    double both = down ? 0.9 * std::sin(2.0 * kPi * kick) * std::exp(-beat / 0.18)
                       : (0.35 * w + 0.3 * std::sin(2.0 * kPi * 190.0 * beat)) * std::exp(-beat / 0.09);
    for (int k = 1; k < 7; ++k) both += 0.4 * std::sin(2.0 * kPi * 73.4 * k * t) / (k * k) * std::exp(-1.2 * beat);
    double l = both, r = both;
    const double voices[4] = {293.7, 440.0, 523.3, 698.5};
    for (int v = 0; v < 4; ++v) {
      double tone = 0.0;
      for (int k = 1; k < 9; ++k) tone += std::sin(2.0 * kPi * voices[v] * k * t + v * k) / k;
      l += 0.09 * tone * (0.9 - 0.25 * v), r += 0.09 * tone * (0.15 + 0.25 * v);
    }
    const double tick = 0.12 * hat * std::exp(-std::fmod(t * 4.0, 1.0) * 8.0);
    s.left[i] = static_cast<float>(l + 0.5 * tick), s.right[i] = static_cast<float>(r + tick);
  }
  const float g = amp(level - static_cast<float>(level_of(s)));
  for (size_t i = 0; i < n; ++i) s.left[i] *= g, s.right[i] *= g;
  return s;
}

// --- none ------------------------------------------------------------------------------

void test_none_is_a_wire() {
  const std::vector<float> l = noise(0.5f, kRate, 1.5f), r = noise(0.5f, kRate, 1.5f);
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through({{p::kAmount, 0.0f}, {p::kPlace, static_cast<float>(place)}, {p::kStrip, 17.0f},
                              {p::kGain, 18.0f}, {p::kIron, 1.0f}, {p::kLean, 1.0f}, {p::kBleed, 1.0f},
                              {p::kLimit, 30.0f}, {p::kHiss, -40.0f}}, l, r);
    bool same = true;
    for (size_t i = kLate; i < l.size(); ++i) same = same && y.left[i] == l[i - kLate] && y.right[i] == r[i - kLate];
    EXPECT(same, "with no amount the desk is its input 31 samples late, bit for bit, whatever else is set");
  }
  const Stereo y = through({{p::kMix, 0.0f}, {p::kGain, 12.0f}, {p::kBass, 9.0f}}, l, r);
  bool same = true;
  for (size_t i = kLate; i < l.size(); ++i) same = same && y.left[i] == l[i - kLate];
  EXPECT(same, "with no mix it is the input, in step");
  // Mixed half and half nothing combs.
  for (float hz : {100.0f, 1000.0f, 9000.0f, 15000.0f})
    EXPECT_NEAR(gain_at({{p::kMix, 0.5f}}, hz), 0.0, circuit_alone ? 0.4 : 0.8, "half a mix is in step with the sound as it came");
}

// --- iron ----------------------------------------------------------------------------------------

void test_iron() {
  // As it is built the iron is of the best: a note near the top of its range
  // is hardly bent, however low it is.
  const Knobs built = {{p::kLimit, 0.0f}, {p::kLean, 0.0f}};
  EXPECT(third(built, 31.5f, -6.0f) < 0.1 && third(built, 63.0f, -6.0f) < 0.1, "half way the iron leaves a low note whole");
  // A smaller one follows the law of a core: while it has room, the third
  // harmonic doubles with each octave down, and the middle stays clean.
  const Knobs iron = {{p::kIron, 0.75f}, {p::kLimit, 0.0f}, {p::kLean, 0.0f}};
  const double low = third(iron, 55.0f, -20.0f), octave = third(iron, 110.0f, -20.0f), two = third(iron, 220.0f, -20.0f);
  const double middle = third(iron, 1000.0f, -20.0f);
  std::printf("  iron: at 0.75, third harmonic at -20 dBFS %.2f %% at 55 Hz, %.2f at 110, %.2f at 220, %.3f at 1 kHz; at 110 Hz %.3f at -32\n", low,
              octave, two, middle, third(iron, 110.0f, -32.0f));
  EXPECT_NEAR(low / octave, 1.9, 0.45, "an octave down makes about twice the third harmonic");
  EXPECT_NEAR(octave / two, 1.9, 0.45, "and another octave the same");
  EXPECT(low > 8.0 * middle, "low notes bend and the middle stays clean");
  EXPECT_NEAR(octave / third(iron, 110.0f, -32.0f), 4.0, 1.3, "12 dB down it is a quarter: the law of the core");
  // The knob: weight first and then a bend, up to a thick one, and the note
  // keeps its weight on the way.
  double last = 0.0, lifted = -1.0;
  for (float at : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const std::vector<float> note = through({{p::kIron, at}, {p::kLimit, 0.0f}}, sine(60.0f, 1.0f, kRate, amp(-10.0f)));
    const double now = std::hypot(harmonic(note, 60.0, 3), harmonic(note, 60.0, 5), harmonic(note, 60.0, 7));
    const double lift = gain_at({{p::kIron, at}}, 45.0f, -24.0f);
    std::printf("  iron %.2f: 45 Hz lifted by %.2f dB, %.2f %% odd harmonics of 60 Hz at -10 dBFS\n", at, lift, now);
    EXPECT(lift > lifted + 0.08, "each quarter of Iron lifts the lows more");
    EXPECT(at > 0.5f ? now > 5.0 * last : now < 0.05, "and from half way on bends a bass note more");
    last = now, lifted = lift;
  }
  EXPECT(third({{p::kIron, 0.0f}}, 60.0f, -10.0f) < 0.03, "without iron there is none");
  EXPECT(last > 8.0, "at the end it is a thick one");
  EXPECT(gain_at({{p::kIron, 1.0f}}, 45.0f, -24.0f) > 2.0, "whose corner stands up under the lows");
  EXPECT(gain_at({{p::kIron, 1.0f}, {p::kLimit, 0.0f}}, 60.0f, -12.0f) > -0.5, "and the note's own weight stays");
  // Highs that ride on a bent low note pass unharmed.
  std::vector<float> x = sine(50.0f, 1.0f, kRate, 0.5f), high = sine(6000.0f, 1.0f, kRate, 0.05f);
  for (size_t i = 0; i < x.size(); ++i) x[i] += high[i];
  const std::vector<float> y = through({{p::kIron, 1.0f}, {p::kLimit, 0.0f}, {p::kLean, 0.0f}}, x);
  EXPECT_NEAR(db(tone_level(y, 6000.0, kRate, 24000) / 0.05), 0.0, 1.0, "highs pass a full core");
}

// --- the equaliser -------------------------------------------------------------------------------

void test_equaliser() {
  const std::pair<int, float> off{p::kAmount, 0.0f};
  struct Case { Knobs knobs; float hz; double db, tolerance; const char* what; };
  const Case cases[] = {
      {{off, {p::kBass, 15.0f}}, 25.0f, 14.2, 0.5, "bass lifts 15 dB"},
      {{off, {p::kBass, 15.0f}}, 110.0f, 7.5, 0.3, "half of it at 110 Hz"},
      {{off, {p::kBass, 15.0f}}, 1000.0f, 0.0, 0.4, "and leaves the middle"},
      {{off, {p::kTreble, 15.0f}}, 7000.0f, 7.5, 0.3, "treble is half up at 7 kHz"},
      {{off, {p::kTreble, 15.0f}}, 19000.0f, 13.5, 1.0, "and all but whole at the top"},
      {{off, {p::kTreble, 15.0f}}, 1000.0f, 0.3, 0.4, "and leaves the middle"},
      {{off, {p::kPresence, 11.0f}}, 2800.0f, 11.0, 0.2, "presence lifts 11 dB where it stands"},
      {{off, {p::kPresence, 11.0f}, {p::kPresenceAt, 150.0f}}, 150.0f, 11.0, 0.2, "at the low end too"},
      {{off, {p::kPresence, 11.0f}, {p::kPresenceAt, 7000.0f}}, 7000.0f, 11.0, 0.2, "and at the top"},
      {{off, {p::kPresence, 11.0f}, {p::kNarrow, 0.0f}}, 1400.0f, 7.0, 1.2, "broad: much of it an octave away"},
      {{off, {p::kPresence, 11.0f}, {p::kNarrow, 1.0f}}, 1400.0f, 0.8, 0.8, "narrow: hardly any"},
      {{off, {p::kLowCut, 1.0f}}, 75.0f, -3.0, 0.2, "the low cut stands at 75 Hz"},
      {{off, {p::kLowCut, 1.0f}}, 25.0f, -19.1, 0.7, "and falls by 12 dB an octave"},
      {{off, {p::kLowCut, 1.0f}}, 300.0f, 0.0, 0.1, "and leaves the rest"},
  };
  for (const Case& c : cases) EXPECT_NEAR(gain_at(c.knobs, c.hz), c.db, c.tolerance, c.what);
  // A boost and the same cut in a row are nothing.
  const std::vector<float> x = noise(0.6f, kRate, 0.2f);
  const std::vector<float> up = through({off, {p::kBass, 9.0f}, {p::kPresence, 8.0f}, {p::kTreble, 7.0f}}, x);
  const std::vector<float> back = through({off, {p::kBass, -9.0f}, {p::kPresence, -8.0f}, {p::kTreble, -7.0f}}, up);
  // What stands over the way to twice the rate (20 kHz) is not brought back.
  double low = 0.0, whole = 0.0, a = 0.0;
  for (size_t i = 2 * kLate; i < x.size(); ++i) {
    a += 0.3 * (static_cast<double>(back[i]) - x[i - 2 * kLate] - a);
    low += a * a, whole += static_cast<double>(x[i]) * x[i];
  }
  std::printf("  equaliser: a boost and its cut leave %.1f dB\n", 10.0 * std::log10(low / whole));
  EXPECT(low < 1.0e-4 * whole, "boost and cut mirror each other");
  // Never harsh: all three all the way up stay under the highest of them, and
  // what they lift the desk eases back.
  for (float hz : {1000.0f, 2800.0f, 5000.0f, 9000.0f, 15000.0f})
    EXPECT(gain_at({off, {p::kBass, 15.0f}, {p::kPresence, 11.0f}, {p::kTreble, 15.0f}}, hz) < 15.0,
           "the bands never pile up past the most that one gives");
  const Knobs bright = {{p::kTreble, 15.0f}};
  EXPECT(gain_at(bright, 9000.0f, -6.0f) < gain_at(bright, 9000.0f, -30.0f) - 4.0, "loud highs are eased back");
}

// --- what the sides share ------------------------------------------------------------------------

void test_leak() {
  const auto leak = [](float bleed, float hz, float place) {
    const Stereo y = through({{p::kBleed, bleed}, {p::kPlace, place}, {p::kLean, 0.0f}, {p::kIron, 0.0f}},
                             sine(hz, 0.5f, kRate, amp(-18.0f)), silence(0.5f, kRate));
    return db(tone_level(y.right, hz, kRate, 12000) / tone_level(y.left, hz, kRate, 12000));
  };
  EXPECT(leak(0.0f, 8000.0f, 2.0f) < -140.0, "without bleed nothing comes over");
  const double low = leak(0.2f, 80.0f, 2.0f), one = leak(0.2f, 400.0f, 2.0f), two = leak(0.2f, 800.0f, 2.0f);
  std::printf("  bleed at rest: %.1f dB at 80 Hz, %.1f at 400 Hz, %.1f at 800 Hz, %.1f at 8 kHz\n", low, one, two,
              leak(0.2f, 8000.0f, 2.0f));
  EXPECT_NEAR(two - one, 5.5, 0.8, "the leak rises by about 6 dB an octave");
  EXPECT(one - low > 9.0, "and is least in the lows");
  double last = -200.0;
  for (float bleed : {0.1f, 0.3f, 0.6f, 1.0f}) {
    const double now = leak(bleed, 5000.0f, 0.0f);
    EXPECT(now > last + 3.0, "more bleed is more leak, at a channel too");
    last = now;
  }
  // What is alike on both sides stays so, bit for bit, with everything on.
  Stereo m = mix(1.0f, -8.0f);
  for (int strip : {1, 9, 32}) {
    const Stereo y = through({{p::kPlace, static_cast<float>(strip % 3)}, {p::kStrip, static_cast<float>(strip)},
                              {p::kBleed, 1.0f}, {p::kIron, 1.0f}, {p::kGain, 9.0f}, {p::kLimit, 20.0f},
                              {p::kLean, 1.0f}, {p::kBass, 6.0f}, {p::kPresence, -7.0f}, {p::kTreble, 8.0f},
                              {p::kWidth, 1.7f}}, m.left, m.left);
    EXPECT(y.left == y.right, "a sound in the middle comes out in the middle, bit for bit");
  }
}

void test_lean() {
  // Static: a sum that softens with level, and one tone at home as it was.
  const auto held = [](float lean, float level) {
    return gain_at({{p::kPlace, 2.0f}, {p::kLean, lean}, {p::kLimit, 0.0f}, {p::kIron, 0.0f}}, 500.0f, level);
  };
  std::printf("  lean: at rest %.2f dB at home, %.2f at -8, %.2f at 0 dBFS\n", held(0.3f, -18.0f), held(0.3f, -8.0f),
              held(0.3f, 0.0f));
  EXPECT_NEAR(held(0.0f, -6.0f), 0.0, 0.2, "without lean the level stands");
  double last = 0.1;
  for (float level : {-12.0f, -6.0f, 0.0f}) {
    const double now = held(0.3f, level);
    EXPECT(now < last - 0.3, "the louder, the further it sinks");
    last = now;
  }
  EXPECT(held(1.0f, -6.0f) < held(0.5f, -6.0f) - 2.0, "Lean is how far");
  // Both sides sink together: a loud left takes a soft right with it, and the
  // picture comes back in its own time.
  std::vector<float> l = sine(220.0f, 3.5f, kRate, amp(-40.0f)), r = sine(700.0f, 3.5f, kRate, amp(-20.0f));
  for (size_t i = 48000; i < 96000; ++i) l[i] *= amp(38.0f);
  for (bool swapped : {false, true}) {
    const Stereo y = through({{p::kPlace, 2.0f}, {p::kLean, 0.8f}, {p::kLimit, 0.0f}, {p::kBleed, 0.0f}},
                             swapped ? r : l, swapped ? l : r);
    const auto soft = [&](double from, double to) {
      return db(tone_level(swapped ? y.left : y.right, 700.0, kRate, static_cast<size_t>(from * kRate),
                           static_cast<size_t>(to * kRate)));
    };
    const double before = soft(0.5, 1.0), during = soft(1.5, 2.0), soon = soft(2.02, 2.12), later = soft(3.2, 3.5);
    std::printf("  lean: a loud side pulls the soft one by %.1f dB; %.1f a tenth later, %.1f after a second\n",
                during - before, soon - before, later - before);
    EXPECT(during < before - 1.5, "the soft side sinks with the loud one");
    EXPECT(soon < before - 0.7, "it does not spring back");
    EXPECT_NEAR(later, before, 0.3, "and rights itself within a second or so");
  }
}

// --- the limiter ---------------------------------------------------------------------------------

void test_limiter() {
  // The static curve: the slope over the threshold is one over the ratio.
  const auto out = [](float ratio, float level) {
    return level + gain_at({{p::kLimit, 20.0f}, {p::kRatio, ratio}, {p::kLean, 0.0f}, {p::kIron, 0.0f},
                            {p::kRelease, 1.0f}}, 1000.0f, level);
  };
  for (float ratio : {2.0f, 4.0f, 20.0f}) {
    const double slope = (out(ratio, -4.0f) - out(ratio, -12.0f)) / 8.0;
    std::snprintf(label, sizeof label, "a ratio of %.0f holds: slope", ratio);
    EXPECT_NEAR(slope, 1.0 / ratio, 0.06, label);
  }
  EXPECT(gain_at({{p::kLimit, 0.0f}, {p::kLean, 0.0f}}, 1000.0f, -3.0f) > -0.4, "off is off");
  // In time: a tone that steps up by 20 dB for half a second or for four.
  const auto stepped = [](float attack, float release, float hold) {
    std::vector<float> x = sine(1000.0f, 1.0f + hold + 4.0f, kRate, amp(-28.0f));
    for (size_t i = 48000; i < static_cast<size_t>((1.0f + hold) * kRate); ++i) x[i] *= 10.0f;
    start({{p::kLimit, 24.0f}, {p::kRatio, 10.0f}, {p::kAttack, attack}, {p::kRelease, release}, {p::kLean, 0.0f},
           {p::kIron, 0.0f}});
    return run(device, x).left;
  };
  // The level in a window of one or more turns of the tone, dB.
  const auto at = [](const std::vector<float>& y, double t, double wide) {
    const size_t from = static_cast<size_t>(t * kRate) + kLate;
    return db(rms(y, from, from + static_cast<size_t>(wide * kRate)) * std::sqrt(2.0));
  };
  const std::vector<float> quick = stepped(0.5f, 0.3f, 0.5f), slow = stepped(20.0f, 0.3f, 0.5f);
  std::printf("  limiter: over its held level in the 1st ms %.1f dB quick, %.1f slow; in the 10th %.1f and %.1f\n",
              at(quick, 1.0, 0.001) - at(quick, 1.4, 0.05), at(slow, 1.0, 0.001) - at(slow, 1.4, 0.05),
              at(quick, 1.009, 0.001) - at(quick, 1.4, 0.05), at(slow, 1.009, 0.001) - at(slow, 1.4, 0.05));
  EXPECT(at(slow, 1.002, 0.001) > at(quick, 1.002, 0.001) + 4.0, "a slow attack lets the front through");
  EXPECT_NEAR(at(quick, 1.009, 0.001), at(quick, 1.4, 0.05), 1.0, "a quick one has it by the tenth millisecond");
  EXPECT_NEAR(at(slow, 1.3, 0.05), at(quick, 1.3, 0.05), 1.5, "both hold about the same in the end");
  // It breathes: the release is the one that is set, and slower after a long passage.
  const std::vector<float> brief = stepped(2.0f, 0.3f, 0.1f), lasting = stepped(2.0f, 0.3f, 4.0f);
  const auto missing = [&](const std::vector<float>& y, double end, double after) {
    return at(y, end + after, 0.05) - at(y, 0.8, 0.1);
  };
  std::printf("  limiter: 0.05, 0.6 and 3.5 s after 0.1 s of loud %.1f %.1f %.1f dB, after 4 s %.1f %.1f %.1f\n",
              missing(brief, 1.1, 0.05), missing(brief, 1.1, 0.6), missing(brief, 1.1, 3.5),
              missing(lasting, 5.0, 0.05), missing(lasting, 5.0, 0.6), missing(lasting, 5.0, 3.5));
  EXPECT(missing(brief, 1.1, 0.05) < -7.0, "right after a peak the level is still down");
  EXPECT(missing(brief, 1.1, 0.6) > -3.5, "and soon back");
  EXPECT(missing(lasting, 5.0, 0.6) < missing(brief, 1.1, 0.6) - 2.0, "after a long passage it comes back slowly");
  EXPECT(missing(lasting, 5.0, 3.5) > -1.0, "and comes back whole");
  // The meter: nothing at rest, what it does while it does it, nothing again.
  start({{p::kLimit, 20.0f}});
  EXPECT(device.meter(0) == 0.0f, "the meter rests at nought");
  run(device, sine(300.0f, 0.5f, kRate, 0.7f));
  EXPECT(device.meter(0) < -8.0f, "it shows what is taken");
  render(device, 6.0f, kRate);
  EXPECT(device.meter(0) == 0.0f, "and rests again");
}

// --- places, strips, hiss, width -----------------------------------------------------------------

void test_places_and_strips() {
  // The octave over a low note is a channel's; over a whole mix there is less of it.
  double second[3], low[3];
  for (int place = 0; place < 3; ++place) {
    const Knobs at = {{p::kPlace, static_cast<float>(place)}, {p::kLimit, 0.0f}};
    second[place] = harmonic(through(at, sine(80.0f, 0.6f, kRate, amp(-6.0f))), 80.0, 2);
    low[place] = gain_at(at, 500.0f, -4.0f);
  }
  std::printf("  places: octave over 80 Hz at -6 dBFS %.2f %.2f %.2f %%; a tone at -4 dBFS sinks %.2f %.2f %.2f dB\n",
              second[0], second[1], second[2], low[0], low[1], low[2]);
  EXPECT(second[0] > 1.2 * second[1] && second[1] > 1.2 * second[2], "channel, group and sum bloom less and less");
  EXPECT(low[2] < low[1] - 0.2 && low[1] < low[0] - 0.2, "the sum leans the most and a channel the least");
  // Strips: each its own, the same every time, within what a desk is built to.
  double least = 10.0, most = -10.0, corner_low = 100.0, corner_high = -100.0;
  for (int strip = 1; strip <= 32; ++strip) {
    const float s = static_cast<float>(strip);
    const double gain = gain_at({{p::kStrip, s}, {p::kIron, 0.0f}}, 1000.0f);
    least = std::min(least, gain), most = std::max(most, gain);
    start({{p::kStrip, s}, {p::kPresence, 11.0f}, {p::kPresenceAt, 5000.0f}, {p::kNarrow, 1.0f}});
    run(device, sine(1000.0f, 0.02f, kRate, 0.1f));
    const double slope = device.equaliser_db(7000.0f) - device.equaliser_db(3500.0f);
    corner_low = std::min(corner_low, slope), corner_high = std::max(corner_high, slope);
  }
  EXPECT(most - least > 0.12 && most - least < 0.32, "strips differ in level by up to 0.3 dB");
  EXPECT(corner_high - corner_low > 0.1, "and in their corners");
  const std::vector<float> x = noise(0.3f, kRate, 0.3f);
  EXPECT(through({{p::kStrip, 7.0f}}, x) == through({{p::kStrip, 7.0f}}, x), "one number is one strip");
  EXPECT(through({{p::kStrip, 7.0f}}, x) != through({{p::kStrip, 8.0f}}, x), "and another is another");
  // Eight parts on eight strips add up to what eight plain ones do, but not to the same.
  std::vector<float> plain(48000, 0.0f), desk(48000, 0.0f);
  for (int part = 0; part < 8; ++part) {
    const std::vector<float> one = sine(110.0f * std::exp2(part * 0.4f), 1.0f, kRate, amp(-18.0f));
    const std::vector<float> y = through({{p::kStrip, static_cast<float>(part + 1)}}, one);
    for (size_t i = kLate; i < plain.size(); ++i) plain[i] += one[i - kLate], desk[i] += y[i];
  }
  std::vector<float> rest = desk;
  for (size_t i = 0; i < rest.size(); ++i) rest[i] -= plain[i];
  const double off = db(rms(rest, 24000)) - db(rms(plain, 24000));
  std::printf("  strips: %.2f dB apart; eight of them are %.1f dB from eight wires\n", most - least, off);
  EXPECT_NEAR(db(rms(desk, 24000)), db(rms(plain, 24000)), 0.4, "eight strips keep the level of eight wires");
  EXPECT(off > -50.0 && off < -12.0, "and are not eight wires");
}

void test_hiss_and_width() {
  const std::vector<float> x = sine(200.0f, 2.0f, kRate, 1.0e-4f);
  const auto noise_of = [&](float hiss, float gain) {
    std::vector<float> rest = through({{p::kHiss, hiss}, {p::kGain, gain}}, x);
    const std::vector<float> clean = through({{p::kGain, gain}}, x);
    for (size_t i = 0; i < rest.size(); ++i) rest[i] -= clean[i];
    return db(rms(rest, 48000));
  };
  EXPECT(noise_of(-100.0f, 0.0f) < -200.0, "at the bottom there is no hiss");
  EXPECT_NEAR(noise_of(-80.0f, 0.0f), -80.0, 1.5, "Hiss is its level in dBFS");
  EXPECT(noise_of(-80.0f, -12.0f) > noise_of(-80.0f, 12.0f) + 6.0, "sent in low, a line is a noisy one");
  start({{p::kHiss, -60.0f}});
  run(device, x);
  render(device, 4.0f, kRate);
  EXPECT(peak(render(device, 0.5f, kRate).left) == 0.0, "the hiss goes when the sound has gone");
  // Width: middle only at none, sides up and lows left alone past the centre.
  const auto side = [](float width, float hz) {
    std::vector<float> l = sine(hz, 0.5f, kRate, 0.1f), r = l;
    for (float& v : r) v = -v;
    return db(tone_level(through({{p::kWidth, width}, {p::kAmount, 0.0f}}, l, r).left, hz, kRate, 12000) / 0.1);
  };
  EXPECT(side(0.0f, 1000.0f) < -120.0, "no width is the middle alone");
  EXPECT_NEAR(side(0.5f, 1000.0f), -6.02, 0.05, "half is half the sides");
  EXPECT_NEAR(side(2.0f, 3000.0f), 6.0, 0.3, "two lifts them by 6 dB");
  EXPECT(side(2.0f, 40.0f) < 1.0, "and not their lows");
}

// --- on a mix, and what tells it apart -----------------------------------------------------------

void test_signature() {
  // It turns down before it bends. Ten dB over home a mix comes up by clearly
  // less than ten, its loudest moments the least, and its middle is still
  // clean: a tone at 1 kHz and full scale has under 1 % of odd harmonics
  // while one at 40 Hz has many times that share.
  const Stereo home = mix(4.0f, -18.0f), hot = mix(4.0f, -8.0f);
  const Knobs sum = {{p::kPlace, 2.0f}};
  const Stereo a = through(sum, home.left, home.right), b = through(sum, hot.left, hot.right);
  const double rise = level_of(b) - level_of(a), peaks = db(peak(b.left)) - db(peak(a.left));
  const double low = third(sum, 40.0f, 0.0f), middle = third(sum, 1000.0f, 0.0f);
  std::printf("  told apart: 10 dB more comes out as %.1f (peaks %.1f); third harmonic at 0 dBFS %.2f %% at 40 Hz, "
              "%.2f at 1 kHz\n", rise, peaks, low, middle);
  EXPECT(rise > 5.0 && rise < 8.0, "a mix that is pushed leans back by 2 to 5 dB");
  EXPECT(middle < 0.5, "and the middle stays clean");
  EXPECT(low > 4.0 * middle, "while the lows bend");
  // A stroke: its first 5 ms and its peak.
  std::vector<float> stroke = silence(0.5f, kRate);
  for (size_t i = 4800; i < stroke.size(); ++i) {
    const double t = (i - 4800) / static_cast<double>(kRate);
    stroke[i] = static_cast<float>(0.8 * std::sin(2.0 * kPi * 180.0 * t) * std::exp(-t / 0.06));
  }
  for (int place = 0; place < 3; ++place) {
    const std::vector<float> y = through({{p::kPlace, static_cast<float>(place)}}, stroke);
    const double front = db(rms(y, 4800 + kLate, 5040 + kLate) / rms(stroke, 4800, 5040));
    EXPECT(std::fabs(front) < 1.5, "a stroke keeps its first 5 ms within 1.5 dB");
    EXPECT_NEAR(db(peak(y) / peak(stroke)), 0.0, 1.2, "and its peak");
  }
  // What folds back: the partials of a high sine that are no harmonics of it.
  for (float gain : {0.0f, 12.0f}) {
    const std::vector<float> y = through({{p::kGain, gain}}, sine(5000.0f, 0.6f, kRate, amp(-6.0f)));
    double worst = 0.0;
    for (int n = 5; n < 40; ++n) {
      double f = std::fmod(n * 5000.0, 48000.0);
      if (f > 24000.0) f = 48000.0 - f;
      if (std::fmod(f, 5000.0) > 1.0 && f < 20000.0) worst = std::max(worst, tone_level(y, f, kRate, 14400));
    }
    std::printf("  folded back at gain %.0f: %.1f dBFS\n", gain, db(worst));
    EXPECT(worst < amp(gain > 0.0f ? -60.0f : -85.0f), "nothing to speak of folds back");
  }
}

// --- moves, faults, sleep ------------------------------------------------------------------------

// The sharpest corner in a stretch: the third difference. A click has it.
double corner(const std::vector<float>& x, size_t from) {
  double worst = 0.0;
  for (size_t i = from + 3; i < x.size(); ++i) {
    worst = std::max(worst, std::fabs(static_cast<double>(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
  }
  return worst;
}

void test_moves() {
  // Every knob thrown from end to end while a chord sounds, held to the corners
  // of the chord with the knob standing. A level smoothed over 5 ms adds some.
  for (int id = 0; id < p::kNumParams; ++id) {
    if (id == p::kHiss) continue;
    // Amount is thrown while the stages are full, when they hold the most.
    const float loud = id == p::kAmount ? 0.7f : 0.2f;
    const std::vector<float> l = sine(110.0f, 2.2f, kRate, loud), r = sine(163.0f, 2.2f, kRate, loud);
    const auto ready = [&](float value) {
      start({{p::kPresence, id == p::kPresenceAt || id == p::kNarrow ? 11.0f : 0.0f},
             {p::kLimit, id == p::kRatio || id == p::kAttack || id == p::kRelease ? 20.0f : 2.0f}});
      device.set_param(id, value);
    };
    double still = 0.0;
    for (float value : {p::kParamMin[id], p::kParamMax[id]}) {
      ready(value);
      const Stereo y = run(device, l, r);
      still = std::max({still, corner(y.left, 9600), corner(y.right, 9600)});
    }
    ready(p::kParamMin[id]);
    std::vector<float> yl, yr;
    int block = 0;
    const int every = id == p::kAmount ? 200 : 80;  // it takes 0.4 s to leave
    for (size_t at = 0; at + kBlock <= l.size(); at += kBlock, ++block) {
      if (block % every == every / 2) device.set_param(id, (block / every) % 2 ? p::kParamMin[id] : p::kParamMax[id]);
      const Stereo y = run(device, std::vector<float>(l.begin() + at, l.begin() + at + kBlock),
                           std::vector<float>(r.begin() + at, r.begin() + at + kBlock));
      yl.insert(yl.end(), y.left.begin(), y.left.end());
      yr.insert(yr.end(), y.right.begin(), y.right.end());
    }
    const double moved = std::max(corner(yl, 4800), corner(yr, 4800));
    // A limiter that is sent 36 dB more has its own front; the rest are glides.
    const double allowed = id == p::kGain || id == p::kRatio || id == p::kLimit ? 6.0e-3 : 1.5e-3;
    std::snprintf(label, sizeof label, "knob %d moves without a click (corner %.5f, standing %.5f)", id, moved, still);
    EXPECT(moved < still + allowed, label);
  }
}

// A core that is full of a low note, and what drives it turned away at once:
// it lets go within the wave and throws nothing out.
void test_full_core() {
  const std::vector<float> x = sine(70.0f, 1.0f, kRate, 0.4f), half(x.begin(), x.begin() + 24000);
  for (int place = 0; place < 3; ++place) {
    const float at = static_cast<float>(place), other = place == 0 ? 2.0f : 0.0f;
    for (const auto& move : {std::pair<int, float>{p::kIron, 0.0f}, {p::kIron, 0.3f}, {p::kAmount, 0.0f},
                             {p::kAmount, 0.2f}, {p::kPlace, other}, {p::kGain, -12.0f}}) {
      start({{p::kPlace, at}, {p::kIron, 1.0f}, {p::kGain, 6.0f}, {p::kLimit, 0.0f}});
      run(device, half);
      device.set_param(move.first, move.second);
      const std::vector<float> y = run(device, x).left;
      std::snprintf(label, sizeof label, "place %d: knob %d to %.1f on a full core peaks at %.2f", place, move.first,
                    move.second, peak(y));
      EXPECT(peak(y) < 0.75, label);
    }
  }
  // The lowest and loudest: each knob that lowers a drive to its floor, in one
  // step and over 5 ms, comes out at most 5 dB over what went in.
  const std::vector<float> low = sine(40.0f, 1.0f, kRate, 2.0f);
  for (int id : {p::kGain, p::kAmount, p::kIron, p::kPlace, p::kLean}) {
    for (int steps : {1, 5}) {
      start({{p::kPlace, 2.0f}, {p::kIron, 1.0f}, {p::kLean, 1.0f}, {p::kLimit, 0.0f}});
      const size_t begin = 24150, step = 48;
      run(device, std::vector<float>(low.begin(), low.begin() + begin));
      double most = 0.0;
      for (int n = 1; n <= steps + 200; ++n) {
        const float way = static_cast<float>(std::min(n, steps)) / static_cast<float>(steps);
        if (n <= steps) device.set_param(id, kit::lerp(id == p::kGain ? 0.0f : id == p::kPlace ? 2.0f : 1.0f, p::kParamMin[id], way));
        const auto from = low.begin() + begin + (n - 1) * step;
        most = std::max(most, static_cast<double>(peak(run(device, std::vector<float>(from, from + step)).left)));
      }
      std::snprintf(label, sizeof label, "knob %d to its floor in %d ms under 40 Hz at +6 dBFS peaks at %.1f dB over it", id, steps, db(most / 2.0));
      EXPECT(db(most / 2.0) < 5.0, label);
    }
  }
}

// The readings say what is done: the turn of the level is what a low level and
// a high one come out with, and what stands at the limiter is what was sent.
void test_readings() {
  for (float level : {-30.0f, -4.0f}) {
    start({{p::kIron, 0.0f}, {p::kGain, 6.0f}, {p::kLimit, 14.0f}, {p::kLean, 0.6f}});
    const std::vector<float> y = run(device, sine(1000.0f, 1.5f, kRate, amp(level))).left;
    const double turned = db(tone_level(y, 1000.0f, kRate, y.size() - 9600)) - level;
    std::snprintf(label, sizeof label, "a tone at %.0f dBFS is turned by %.2f dB, read as %.2f", level, turned, device.meter(3));
    EXPECT(std::fabs(turned - device.meter(3)) < 0.4, label);
    std::snprintf(label, sizeof label, "and stands at the limiter at %.2f dBFS", db(device.meter(4)));
    EXPECT(db(device.meter(4)) < level + 6.6 && db(device.meter(4)) > level - 1.0, label);
  }
  render(device, 6.0f, kRate);
  EXPECT(device.meter(3) == 0.0f && device.meter(4) == 0.0f, "asleep it reads nothing");
}

void test_faults() {
  // Not a number, infinite and absurd samples; then it is as if nothing had been.
  start({});
  std::vector<float> bad = sine(200.0f, 0.2f, kRate, 0.3f);
  bad[100] = NAN, bad[2000] = INFINITY, bad[3000] = -INFINITY, bad[4000] = 1.0e30f;
  const Stereo y = run(device, bad);
  EXPECT(finite(y.left) && finite(y.right) && peak(y.left) < 2.0, "faults in the input are taken as silence");
  for (int id = -1; id <= p::kNumParams; ++id) {
    for (float value : {static_cast<float>(NAN), INFINITY, -1.0e9f}) device.set_param(id, value);
  }
  EXPECT(finite(run(device, sine(200.0f, 0.2f, kRate, 1.0f)).left), "and so are values that are none");
  // Every knob at random while it is sent far too much.
  rng_state() = 5u;
  start({});
  double most = 0.0;
  bool fine = true;
  for (int i = 0; i < 1000; ++i) {
    const int id = static_cast<int>((white() * 0.5f + 0.5f) * p::kNumParams);
    device.set_param(id, kit::lerp(p::kParamMin[id], p::kParamMax[id], white() * 0.5f + 0.5f));
    const Stereo z = run(device, noise(0.01f, kRate, i % 50 == 0 ? 40.0f : 1.0f));
    fine = fine && finite(z.left) && finite(z.right);
    if (i % 50 > 4) most = std::max(most, peak(z.left));
  }
  EXPECT(fine && most < 40.0, "a thousand random settings stay within bounds");
  for (float rate : {22050.0f, 44100.0f, 88200.0f, 96000.0f, 192000.0f}) {
    EXPECT_NEAR(gain_at({}, 1000.0f, -18.0f, rate), gain_at({}, 1000.0f), 0.05, "the level is the same at every rate");
    EXPECT_NEAR(gain_at({{p::kBass, 10.0f}}, 60.0f, -30.0f, rate), gain_at({{p::kBass, 10.0f}}, 60.0f, -30.0f), 0.2,
                "and so is the equaliser");
    const auto held = [](float r) {
      const std::vector<float> x = sine(1000.0f, 0.15f, r, 0.8f);
      const std::vector<float> z = through({{p::kLimit, 24.0f}, {p::kLean, 0.7f}}, x, r);
      return db(rms(z, z.size() / 3));
    };
    EXPECT_NEAR(held(rate), held(kRate), 0.5, "and so are the times");
  }
}

void test_sleep() {
  // Sound, a silence long enough to fall asleep in, sound: the same at any block size.
  std::vector<float> x = noise(0.3f, kRate, 0.5f);
  const std::vector<float> gap = silence(4.3f, kRate), again = sine(90.0f, 0.4f, kRate, 0.6f);
  x.insert(x.end(), gap.begin(), gap.end());
  x.insert(x.end(), again.begin(), again.end());
  const Knobs busy = {{p::kPlace, 1.0f}, {p::kHiss, -70.0f}, {p::kLimit, 20.0f}, {p::kBass, 6.0f}, {p::kWidth, 1.5f},
                      {p::kLowCut, 1.0f}, {p::kIron, 0.8f}, {p::kRelease, 2.0f}, {p::kStrip, 7.0f}};
  Stereo first;
  for (int block : {128, 1, 7, 2048}) {
    start(busy);
    const Stereo y = run(device, x, x, block);
    if (block == 128) {
      first = y;
      EXPECT(peak(y.left, 200000, 220000) == 0.0, "it sleeps in exact silence");
    }
    EXPECT(y.left == first.left && y.right == first.right, "block sizes give the same audio across a silence");
  }
  // Woken, it is as it was when it was made.
  start(busy);
  const Stereo made = run(device, again, again);
  render(device, 8.0f, kRate);
  EXPECT(device.asleep() && run(device, again, again).left == made.left, "a sound after a rest is the first one again");
  // Moved while it sleeps, a knob is where it is at the first sample.
  start({});
  run(device, noise(0.2f, kRate, 0.5f));
  render(device, 3.0f, kRate);
  EXPECT(device.asleep(), "it is asleep");
  device.set_param(p::kIron, 1.0f), device.set_param(p::kOutput, -12.0f), device.set_param(p::kTreble, 9.0f);
  device.set_param(p::kStrip, 5.0f), device.set_param(p::kPlace, 2.0f);
  const Stereo woken = run(device, again, again);
  start({{p::kIron, 1.0f}, {p::kOutput, -12.0f}, {p::kTreble, 9.0f}, {p::kStrip, 5.0f}, {p::kPlace, 2.0f}});
  EXPECT(woken.left == run(device, again, again).left, "knobs moved in its sleep are there when it wakes");
}

void test_cost() {
  const Stereo x = mix(4.0f, -12.0f);
  for (float place : {0.0f, 1.0f, 2.0f}) {
    start({{p::kPlace, place}});
    report_cost(place == 0.0f ? "channel" : place == 1.0f ? "group" : "sum", 4.0f, kRate,
                [&] { run(device, x.left, x.right); });
  }
}

// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<BroadcastDesk, broadcast::Even> whole(device, "broadcast-desk", p::kPlace, p::kGain, 5);
  whole.keeps_its_promises();
  whole.hisses_by_itself(p::kStrip, p::kHiss, -40.0f);
  // Even: a region that comes forward leans back, and the others do not move.
  std::vector<float> both = sine(3000.0f, 3.0f, kRate, 0.15f);
  const std::vector<float> note = sine(55.0f, 3.0f, kRate, 1.0f);
  for (size_t i = 0; i < both.size(); ++i) both[i] += (i < 2 * static_cast<size_t>(kRate) ? 0.04f : 0.4f) * note[i];
  const Stereo with = whole.through({both, both}, 1, true), without = whole.through({both, both}, 1, false);
  const auto turned = [&](float hz, float from) {
    const size_t i = static_cast<size_t>(from * kRate), to = i + 9600;
    return db(tone_level(with.left, hz, kRate, i, to) / tone_level(without.left, hz, kRate, i, to));
  };
  const double low = turned(55.0f, 2.1f) - turned(55.0f, 1.7f), high = turned(3000.0f, 2.1f) - turned(3000.0f, 1.7f);
  std::snprintf(label, sizeof label, "a low that stands out in a group leans back by %.2f dB and what lies over it by %.2f", -low, -high);
  EXPECT(low < high - 0.4 && low > -3.5 && std::fabs(high) < 0.5, label);
  // At rest it is the straightest of the desks.
  for (int place = 0; place < 3; ++place) {
    for (const float hz : {45.0f, 260.0f, 1500.0f, 9000.0f}) {
      const double is = whole.turned(place, hz, -18.0f, false, 5.0f);
      std::snprintf(label, sizeof label, "place %d at rest: %+.2f dB at %g Hz", place, is, hz);
      EXPECT(std::fabs(is) < 2.4, label);
    }
  }
  // It opens the sum over firm lows.
  const double lows = whole.wider(2, 45.0f), highs = whole.wider(2, 6000.0f);
  std::snprintf(label, sizeof label, "the sum has what tells the sides apart %+.2f dB over what they share, in the lows %+.2f", highs, lows);
  EXPECT(highs > 0.8 && highs < 2.0 && std::fabs(lows) < 0.3, label);
}

}  // namespace

#include "broadcast_desk_test_home.h"
#include "broadcast_desk_test_smooth.h"

int main() {
  Conformance spec;
  spec.name = "broadcast-desk", spec.num_params = p::kNumParams, spec.tail_seconds = 5.0f;
  spec.mins = p::kParamMin, spec.maxs = p::kParamMax, spec.defaults = p::kParamDefault;
  spec.max_peak = 24.0f;  // three bands all the way up and 12 dB of Output, with no stage in the way
  for (float rate : {48000.0f, 44100.0f, 96000.0f}) check_effect(device, spec, rate);

  for (auto* test : {test_none_is_a_wire, test_home, test_iron, test_equaliser, test_leak, test_lean, test_limiter,
                     test_places_and_strips, test_hiss_and_width, test_signature, test_moves, test_full_core, test_readings, test_faults,
                     test_sleep, test_smooth}) {
    test();
  }
  circuit_alone = false;
  for (auto* test : {test_none_is_a_wire, test_moves, test_full_core, test_faults, test_sleep, test_the_whole_desk, test_cost}) test();
  return finish("broadcast-desk");
}
