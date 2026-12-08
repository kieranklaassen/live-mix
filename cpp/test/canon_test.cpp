// Native harness for Canon (cpp/devices/canon). The conformance pass covers
// stability, silence when idle, block-size independence and parameter abuse;
// the rest asserts what makes it a canon: followers that enter a gap apart,
// on the sample, at their own intervals, forwards or backwards, and a round
// that comes back.

#include <functional>

#include "../devices/canon/canon.h"
#include "support/test_kit.h"

using namespace testkit;
using livemix::Canon;
namespace p = livemix::canon;

static Canon device;
static Canon other;

static const float kRate = 48000.0f;

// One follower at unison, nothing else in the way: all wet, Tone open, no
// fade, no spread, no round.
static void plain(Canon& d, float rate = kRate) {
  d.init(rate);
  d.set_param(p::kFollowers, 1.0f);
  d.set_param(p::kGap, 0.5f);
  for (int k = 0; k < 4; ++k) d.set_param(p::kInterval1 + k, 0.0f);
  d.set_param(p::kCrab, 0.0f);
  d.set_param(p::kFade, 0.0f);
  d.set_param(p::kSpread, 0.0f);
  d.set_param(p::kTone, 18000.0f);
  d.set_param(p::kRound, 0.0f);
  d.set_param(p::kMix, 1.0f);
}

// Sample index of the largest magnitude in [from, to).
static size_t peak_index(const std::vector<float>& x, size_t from, size_t to) {
  size_t best = from;
  for (size_t i = from; i < to && i < x.size(); ++i) {
    if (std::fabs(x[i]) > std::fabs(x[best])) best = i;
  }
  return best;
}

// The share of the power of [from, to) that lies in the tones nearest `hz`
// (each looked for within 1.5 % of where it should be).
static double purity(const std::vector<float>& x, const std::vector<double>& hz, size_t from,
                     size_t to) {
  double in_tones = 0.0;
  for (double f : hz) {
    const double found = dominant_frequency(x, kRate, f * 0.985, f * 1.015, from, to);
    const double level = tone_level(x, found, kRate, from, to);
    in_tones += 0.5 * level * level;
  }
  const double total = rms(x, from, to);
  return total > 0.0 ? in_tones / (total * total) : 0.0;
}

// A tone under a Hann bell: `seconds` long, starting at `at` seconds.
static void add_note(std::vector<float>& x, float hz, float at, float seconds, float gain) {
  const size_t from = static_cast<size_t>(at * kRate);
  const size_t length = static_cast<size_t>(seconds * kRate);
  for (size_t i = 0; i < length && from + i < x.size(); ++i) {
    const double bell = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / length);
    x[from + i] += gain * static_cast<float>(bell * std::sin(2.0 * kPi * hz * i / kRate));
  }
}

// A chord held at full scale: seven notes in equal temperament (C3 G3 C4 E4
// G4 B4 D5), six partials each, 50 ms in and out. Its two Gs (196.00 and
// 392.00 Hz) are in step with any gap of a whole or half number of seconds.
static std::vector<float> held_chord(float seconds) {
  std::vector<float> x(static_cast<size_t>(seconds * kRate), 0.0f);
  const double notes[7] = {48, 55, 60, 64, 67, 71, 74};
  const double two_pi = 6.283185307179586;
  for (int n = 0; n < 7; ++n) {
    const double hz = 440.0 * std::pow(2.0, (notes[n] - 69.0) / 12.0);
    for (int partial = 1; partial <= 6; ++partial) {
      const double turn = two_pi * hz * partial / kRate;
      const double start = 1.3 * partial + 0.9 * n;
      for (size_t i = 0; i < x.size(); ++i) {
        x[i] += static_cast<float>(std::sin(turn * static_cast<double>(i) + start) / partial);
      }
    }
  }
  const size_t edge = static_cast<size_t>(0.05f * kRate);
  for (size_t i = 0; i < edge; ++i) {
    const float in = static_cast<float>(i) / static_cast<float>(edge);
    x[i] *= in;
    x[x.size() - 1 - i] *= in;
  }
  const float top = static_cast<float>(peak(x));
  for (float& v : x) v /= top;
  return x;
}

// The level of both sides of [from, to) together.
static double level(const Stereo& x, size_t from, size_t to) {
  const double left = rms(x.left, from, to), right = rms(x.right, from, to);
  return std::sqrt(0.5 * (left * left + right * right));
}

// How an event arrives, against the same passage without it: `sudden` is the
// share of the change that is already there after 8 samples (a smoothed
// change has barely begun, a jump is all there), `step` the largest
// sample-to-sample jump with the event over the largest without it or with
// the new setting there from the start (a follower moved up a fifth has
// steps half as large again of its own, which is no click), and `change`
// how much the event changed the sound at all. Taken at eight moments a
// little apart, the worst kept, so a jump cannot hide in a zero crossing.
struct Arrival {
  double sudden = 0.0;
  double step = 0.0;
  double change = 0.0;
};

static Arrival arrival(const std::function<void(Canon&)>& setup, const std::vector<float>& input,
                       const std::function<void(Canon&)>& event, float listen_seconds = 0.02f) {
  Arrival worst;
  const size_t listen = static_cast<size_t>(listen_seconds * kRate);
  for (int moment = 0; moment < 8; ++moment) {
    const size_t at = input.size() - listen - 4096 + static_cast<size_t>(moment) * 131;
    const std::vector<float> before(input.begin(), input.begin() + at);
    const std::vector<float> after(input.begin() + at, input.begin() + at + listen);
    Stereo quiet, moved, settled;
    for (int pass = 0; pass < 3; ++pass) {
      setup(device);
      if (pass == 2) event(device);
      run(device, before);
      if (pass == 1) event(device);
      (pass == 0 ? quiet : pass == 1 ? moved : settled) = run(device, after);
    }
    double first = 0.0, whole = 0.0;
    for (size_t i = 0; i < listen; ++i) {
      const double d = std::max(std::fabs(static_cast<double>(moved.left[i]) - quiet.left[i]),
                                std::fabs(static_cast<double>(moved.right[i]) - quiet.right[i]));
      if (i < 8) first = std::max(first, d);
      whole = std::max(whole, d);
    }
    if (whole > 0.0) worst.sudden = std::max(worst.sudden, first / whole);
    worst.change = std::max(worst.change, whole);
    const double steady = std::max(std::max(max_step(quiet.left), max_step(quiet.right)),
                                   std::max(max_step(settled.left), max_step(settled.right)));
    const double stepped = std::max(max_step(moved.left), max_step(moved.right));
    if (steady > 0.0) worst.step = std::max(worst.step, stepped / steady);
  }
  return worst;
}

int main() {
  Conformance spec;
  spec.name = "canon";
  spec.num_params = p::kNumParams;
  spec.mins = p::kParamMin;
  spec.maxs = p::kParamMax;
  spec.defaults = p::kParamDefault;
  // Three followers 1.5 s apart: the last sound comes 4.5 s after the input
  // stops, and the device rests once the line has been blank that long.
  spec.tail_seconds = 6.0f;
  spec.max_peak = 4.0f;
  check_effect(device, spec, kRate);

  // An impulse returns at k x Gap for each follower, on the sample, and the
  // four together carry the power of one (half the height each).
  {
    plain(device);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kGap, 0.25f);
    Stereo out = run(device, impulse(1.5f, kRate, 0.8f));
    bool on_the_gap = true, right_height = true;
    for (int k = 1; k <= 4; ++k) {
      const size_t at = peak_index(out.left, static_cast<size_t>(k) * 12000 - 6000,
                                   static_cast<size_t>(k) * 12000 + 6000);
      if (at != static_cast<size_t>(k) * 12000) on_the_gap = false;
      if (std::fabs(out.left[at] - 0.4f) > 1.0e-6f) right_height = false;
    }
    EXPECT(on_the_gap, "an impulse returns at k x Gap for each of four followers");
    EXPECT(right_height, "four followers each play at half the height: together the power of one");
    double between = 0.0;
    for (int k = 0; k < 5; ++k) {
      between = std::max(between, peak(out.left, static_cast<size_t>(k) * 12000 + 1,
                                       static_cast<size_t>(k + 1) * 12000));
    }
    EXPECT(between == 0.0 && peak(out.left, 48001) == 0.0, "nothing sounds between the entries");
  }

  // Unison is exact: one follower all wet is the input one gap later, bit for
  // bit, each side its own.
  {
    plain(device);
    rng_state() = 0x5EEDu;
    const std::vector<float> left = noise(2.0f, kRate, 0.9f);
    const std::vector<float> right = noise(2.0f, kRate, 0.9f);
    Stereo out = run(device, left, right);
    size_t wrong = 0;
    for (size_t i = 0; i + 24000 < left.size(); ++i) {
      if (out.left[i + 24000] != left[i] || out.right[i + 24000] != right[i]) ++wrong;
    }
    EXPECT(wrong == 0, "a follower at unison is the line one gap ago, bit for bit");
    EXPECT(peak(out.left, 0, 24000) == 0.0, "all wet, nothing sounds before the first entry");
  }

  // Mix 0 is the input, sample for sample, while the followers run unheard.
  {
    device.init(kRate);
    device.set_param(p::kMix, 0.0f);
    device.set_param(p::kRound, 0.6f);
    device.set_param(p::kGap, 0.2f);
    rng_state() = 0xD0D0u;
    const std::vector<float> in = noise(2.0f, kRate, 0.7f);
    Stereo out = run(device, in);
    EXPECT(out.left == in && out.right == in, "Mix 0 passes the input sample for sample");
  }

  // Each follower plays the line at its own interval: a note of 440 Hz comes
  // back a fifth up, a fourth down, an octave up and an octave down.
  {
    plain(device);
    device.set_param(p::kFollowers, 4.0f);
    const int intervals[4] = {7, -5, 12, -12};
    for (int k = 0; k < 4; ++k) device.set_param(p::kInterval1 + k, static_cast<float>(intervals[k]));
    std::vector<float> in = silence(2.6f, kRate);
    add_note(in, 440.0f, 0.02f, 0.4f, 0.6f);
    Stereo out = run(device, in);
    double worst_cents = 0.0, quietest = 1.0;
    for (int k = 0; k < 4; ++k) {
      const size_t from = static_cast<size_t>((0.5f * (k + 1) + 0.07f) * kRate);
      const size_t to = from + static_cast<size_t>(0.3f * kRate);
      const double want = 440.0 * std::pow(2.0, intervals[k] / 12.0);
      const double found = dominant_frequency(out.left, kRate, want * 0.7, want * 1.4, from, to);
      worst_cents = std::max(worst_cents, std::fabs(1200.0 * std::log2(found / want)));
      quietest = std::min(quietest, rms(out.left, from, to));
    }
    std::printf("canon intervals: worst error %.2f cents\n", worst_cents);
    EXPECT(worst_cents < 4.0, "each follower returns the note at its own interval");
    EXPECT(quietest > 0.05, "each of the four transposed followers sounds");
  }

  // A transposed follower holds a note steady: a splice puts the new head
  // where the wave lines up with the old one, so nearly all the power is at
  // the new pitch (a blind crossfade leaves a fifth of it in sidebands). A
  // chord keeps its notes, each within a sixth of a semitone.
  {
    double worst = 1.0;
    for (int semis : {12, 7, -5, -12}) {
      for (float hz : {82.41f, 220.0f, 440.0f, 1318.5f}) {
        plain(device);
        device.set_param(p::kInterval1, static_cast<float>(semis));
        Stereo out = run(device, sine(hz, 2.5f, kRate, 0.5f));
        worst = std::min(worst, purity(out.left, {hz * std::pow(2.0, semis / 12.0)}, 48000, 120000));
      }
    }
    std::printf("canon transposed tone: least share of the power at the new pitch %.4f\n", worst);
    EXPECT(worst > 0.99, "a transposed follower holds a single note steady");

    // The lowest notes there are: a splice looks 30 ms back, which holds one
    // cycle down to 33 Hz. (With 20 ms a low E of a bass came back with a
    // third of its power beside the note.)
    double lowest = 1.0;
    for (int semis : {2, 7, -5}) {
      for (float hz : {41.2f, 55.0f}) {
        plain(device);
        device.set_param(p::kInterval1, static_cast<float>(semis));
        Stereo out = run(device, sine(hz, 3.0f, kRate, 0.5f));
        lowest = std::min(lowest, purity(out.left, {hz * std::pow(2.0, semis / 12.0)}, 48000, 144000));
      }
    }
    std::printf("canon transposed low note (41 and 55 Hz): least share of the power at the new pitch %.4f\n",
                lowest);
    EXPECT(lowest > 0.99, "a transposed follower holds the lowest notes steady too");

    plain(device);
    device.set_param(p::kInterval1, 7.0f);
    std::vector<float> chord = sine(220.0f, 2.5f, kRate, 0.2f);
    const std::vector<float> third = sine(277.18f, 2.5f, kRate, 0.2f);
    const std::vector<float> fifth = sine(329.63f, 2.5f, kRate, 0.2f);
    for (size_t i = 0; i < chord.size(); ++i) chord[i] += third[i] + fifth[i];
    Stereo out = run(device, chord);
    const double up = std::pow(2.0, 7.0 / 12.0);
    const double kept = purity(out.left, {220.0 * up, 277.18 * up, 329.63 * up}, 48000, 120000);
    std::printf("canon transposed chord: share of the power in its three notes %.3f, level %.2f dB\n",
                kept, db(rms(out.left, 48000, 120000) / rms(chord)));
    EXPECT(kept > 0.95, "a transposed chord keeps its three notes");
    EXPECT(std::fabs(db(rms(out.left, 48000, 120000) / rms(chord))) < 1.0,
           "a transposed chord comes back at the level it went in");
  }

  // A transposed follower still enters on the gap, and plays an attack once.
  // The shifter puts its head a fixed way behind every attack, and that way
  // is taken off the reader's delay. A struck note, placed twelve ways
  // against where the head stands; its entry is where it first reaches half
  // its height. (Two heads that are always crossing play an attack two or
  // three times, the loudest of them up to 60 ms after the first.)
  {
    const auto entry = [](const std::vector<float>& x) {
      const double top = peak(x);
      for (size_t i = 0; i < x.size(); ++i) {
        if (std::fabs(x[i]) >= 0.5 * top) return static_cast<double>(i);
      }
      return 0.0;
    };
    double worst_mean = 0.0, worst_one = 0.0, worst_top = 0.0, worst_before = 0.0, worst_height = 0.0;
    for (int semis : {12, 7, 2, -5, -12}) {
      double sum = 0.0;
      for (int placing = 0; placing < 12; ++placing) {
        plain(device);
        device.set_param(p::kInterval1, static_cast<float>(semis));
        std::vector<float> in = silence(1.2f, kRate);
        in[0] = 1.0e-6f;  // wakes the device, so the head has been moving since here
        const size_t from = 4800 + static_cast<size_t>(placing) * 107;
        for (size_t i = 0; i < 14400; ++i) {
          in[from + i] = static_cast<float>(0.8 * std::sin(2.0 * kPi * 440.0 * i / kRate) *
                                            std::min(1.0, i / 48.0) * std::exp(-static_cast<double>(i) / 4800.0));
        }
        Stereo out = run(device, in);
        const double came = entry(out.left);
        const double late = (came - entry(in) - 24000.0) / 48.0;
        sum += late;
        worst_one = std::max(worst_one, std::fabs(late));
        // Played once: its highest sample comes with the entry, as it went
        // in (there 1 ms after), nothing comes before it, and it is as high.
        const size_t top = peak_index(out.left, 0, out.left.size());
        worst_top = std::max(worst_top, (static_cast<double>(top) - came) / 48.0);
        worst_before = std::max(worst_before, peak(out.left, 0, static_cast<size_t>(came) - 96) / peak(out.left));
        worst_height = std::max(worst_height, std::fabs(db(peak(out.left) / peak(in))));
      }
      worst_mean = std::max(worst_mean, std::fabs(sum / 12.0));
    }
    std::printf("canon transposed entry: on average %.2f ms off the gap at the most, one note %.2f ms\n",
                worst_mean, worst_one);
    std::printf("canon transposed attack: highest %.2f ms after the entry, %.3f of it before, height off by %.2f dB\n",
                worst_top, worst_before, worst_height);
    EXPECT(worst_mean < 1.5, "a transposed follower's attack falls on the gap on average");
    EXPECT(worst_one < 2.0, "a transposed follower's attack falls on the gap wherever the head stands");
    EXPECT(worst_top < 6.0, "a transposed follower plays an attack once: its height comes with its entry");
    EXPECT(worst_before < 0.1, "nothing of a note sounds before its entry");
    EXPECT(worst_height < 2.0, "a transposed attack is as high as it was played");
  }

  // A crab plays each gap's worth backwards: a rising sweep returns falling,
  // and an impulse at place a of a gap returns at its mirror, Gap - 1 - a.
  {
    std::vector<float> sweep(static_cast<size_t>(kRate), 0.0f);
    double phase = 0.0;
    for (size_t i = 0; i < sweep.size(); ++i) {
      const double hz = 300.0 * std::pow(8.0, static_cast<double>(i) / sweep.size());
      phase += 2.0 * kPi * hz / kRate;
      sweep[i] = 0.5f * static_cast<float>(std::sin(phase));
    }
    sweep.resize(static_cast<size_t>(2.2f * kRate), 0.0f);
    double early[2], late[2];
    for (int crab = 0; crab < 2; ++crab) {
      plain(device);
      device.set_param(p::kGap, 1.0f);
      device.set_param(p::kCrab, crab == 1 ? 3.0f : 0.0f);
      Stereo out = run(device, sweep);
      early[crab] = dominant_frequency(out.left, kRate, 200.0, 4000.0, 52800, 62400);
      late[crab] = dominant_frequency(out.left, kRate, 200.0, 4000.0, 81600, 91200);
    }
    std::printf("canon sweep: forwards %.0f then %.0f Hz, crab %.0f then %.0f Hz\n", early[0],
                late[0], early[1], late[1]);
    EXPECT(late[0] > 2.5 * early[0], "a forward follower returns a rising sweep rising");
    EXPECT(early[1] > 2.5 * late[1], "a crab returns a rising sweep falling");
    EXPECT(std::fabs(early[1] / late[0] - 1.0) < 0.03 && std::fabs(late[1] / early[0] - 1.0) < 0.03,
           "the crab's sweep is the forward one mirrored in time");

    bool mirrored = true;
    for (int follower = 1; follower <= 4; follower += 3) {
      plain(device);
      device.set_param(p::kFollowers, 4.0f);
      device.set_param(p::kGap, 0.25f);
      device.set_param(p::kCrab, 3.0f);
      std::vector<float> in = silence(2.0f, kRate);
      in[0] = 0.5f;      // wakes the device: the gaps count from here
      in[15000] = 0.8f;  // place 3000 of the second gap
      Stereo out = run(device, in);
      // Follower k plays the second gap's worth during gap k + 1, mirrored.
      const size_t want = static_cast<size_t>(follower + 1) * 12000 + (12000 - 1 - 3000);
      const size_t at = peak_index(out.left, want - 4000, want + 4000);
      if (at != want || std::fabs(out.left[at] - 0.4f) > 1.0e-6f) mirrored = false;
    }
    EXPECT(mirrored, "a crab returns an impulse at the mirror of its place in the gap");
  }

  // Where a crab's gap runs out the next one takes over without a hole or a
  // click. On unrelated sound the two cross with equal power: noise keeps
  // its level across the join. A held tone meets itself there, in step or
  // out of it as chance has it (230.83 Hz exactly half a wave out, which
  // under a plain crossing is a dip of 4.5 dB, and others bump by 3): the
  // new reader starts where it is in step, and the tone keeps its level.
  {
    // From the third gap on: what the second join crosses out of is the
    // silence before the line began.
    const size_t kFrom = 31200;
    plain(device);
    device.set_param(p::kGap, 0.3f);
    device.set_param(p::kCrab, 3.0f);
    rng_state() = 0xC4ABu;
    const std::vector<float> hiss = noise(2.0f, kRate, 0.3f);
    Stereo out = run(device, hiss);
    double low = 1.0e9, high = 0.0;
    for (size_t at = kFrom; at + 1440 <= out.left.size(); at += 240) {
      const double level = rms(out.left, at, at + 1440);
      low = std::min(low, level);
      high = std::max(high, level);
    }
    std::printf("canon crab joins on noise: level between %.2f and %.2f dB of the line\n",
                db(low / rms(hiss)), db(high / rms(hiss)));
    EXPECT(db(low / rms(hiss)) > -1.5 && db(high / rms(hiss)) < 1.5,
           "a crab's joins keep the level of unrelated sound");

    low = 1.0e9;
    high = 0.0;
    double step = 0.0;
    for (float hz : {110.0f, 164.81f, 230.8333f, 311.13f, 440.0f, 587.33f, 830.61f}) {
      plain(device);
      device.set_param(p::kGap, 0.3f);
      device.set_param(p::kCrab, 3.0f);
      out = run(device, sine(hz, 2.0f, kRate, 0.5f));
      // 10 ms at a time (whole cycles at none of these, so 1 dB of slack).
      for (size_t at = kFrom; at + 480 <= out.left.size(); at += 120) {
        const double level = rms(out.left, at, at + 480);
        low = std::min(low, level);
        high = std::max(high, level);
      }
      step = std::max(step, max_step(out.left, kFrom) / max_step(sine(hz, 0.1f, kRate, 0.5f)));
    }
    std::printf("canon crab joins on held tones: level between %.2f and %.2f dB of the tone, step x%.2f\n",
                db(low / 0.3536), db(high / 0.3536), step);
    EXPECT(db(low / 0.3536) > -2.0, "a crab's joins leave no dip in a held tone");
    EXPECT(db(high / 0.3536) < 2.0, "a crab's joins leave no bump in a held tone");
    // Two copies of the tone in step add to 1.41 of it at the most: a click would be more.
    EXPECT(step < 1.5, "a crab's joins do not click");
  }

  // The crabs count their gaps from the first note after a rest, not from the
  // first sample that is not exact silence: with a hiss at -100 dBFS under
  // the playing (any microphone, any converter) a note still comes back
  // whole, mirrored about its own gap, and so does a note after a rest that
  // does not fall on the first one's count.
  {
    const size_t gap = 28800, length = 24000;
    plain(device);
    device.set_param(p::kGap, 0.6f);
    device.set_param(p::kCrab, 3.0f);
    rng_state() = 0x4155u;
    const size_t starts[2] = {39840, 39840 + length + 96000 + 13579};
    std::vector<float> in(starts[1] + length + 3 * gap);
    for (float& sample : in) sample = 1.0e-5f * white();
    add_note(in, 330.0f, static_cast<float>(starts[0]) / kRate, 0.5f, 0.5f);
    add_note(in, 247.0f, static_cast<float>(starts[1]) / kRate, 0.5f, 0.5f);
    Stereo out = run(device, in);
    double least_alike = 1.0, least_share = 1.0;
    for (int note = 0; note < 2; ++note) {
      // The count starts on the note's first sample over -60 dBFS.
      size_t first = starts[note];
      while (first < starts[note] + length && std::fabs(in[first]) <= 0.001f) ++first;
      double both = 0.0, played = 0.0, came = 0.0, inside = 0.0, all = 0.0;
      for (size_t j = 0; first + j < starts[note] + length; ++j) {
        const double a = in[first + j], b = out.left[first + 2 * gap - 1 - j];
        both += a * b;
        played += a * a;
        came += b * b;
      }
      for (size_t t = first + gap; t < first + 3 * gap; ++t) {
        const double b = static_cast<double>(out.left[t]) * out.left[t];
        all += b;
        if (t >= first + 2 * gap - length && t < first + 2 * gap) inside += b;
      }
      least_alike = std::min(least_alike, both / std::sqrt(played * came + 1.0e-30));
      least_share = std::min(least_share, inside / (all + 1.0e-30));
    }
    std::printf("canon crab over a hiss: a note comes back mirrored about its own gap %.4f alike, %.4f of it there\n",
                least_alike, least_share);
    EXPECT(least_alike > 0.999 && least_share > 0.99,
           "a crab's gaps are counted from the first note after a rest, whatever hiss lies under it");
  }

  // Round: the last follower feeds the line, so the canon comes round again,
  // each lap as much quieter as Round says.
  {
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kRound, 0.8f);
    std::vector<float> in = silence(2.2f, kRate);
    add_note(in, 440.0f, 0.02f, 0.1f, 0.8f);
    Stereo out = run(device, in);
    // Lap n of follower 1 sounds at (2 n + 1) gaps, of follower 2 at (2 n + 2).
    double laps[4];
    for (int lap = 0; lap < 4; ++lap) {
      const size_t from = static_cast<size_t>(2 * lap + 1) * 12000;
      laps[lap] = rms(out.left, from, from + 12000);
    }
    std::printf("canon round 0.8: laps fall by %.3f, %.3f, %.3f\n", laps[1] / laps[0],
                laps[2] / laps[1], laps[3] / laps[2]);
    EXPECT(std::fabs(laps[1] / laps[0] - 0.8) < 0.02 && std::fabs(laps[2] / laps[1] - 0.8) < 0.02 &&
               std::fabs(laps[3] / laps[2] - 0.8) < 0.02,
           "each lap of the round is quieter by Round");
    const double second = rms(out.left, 24000, 36000) / laps[0];
    EXPECT(std::fabs(second - 1.0) < 0.01, "inside a lap the two followers are as loud as each other");
  }

  // The round applies the last follower's interval once more on every lap:
  // a fifth up, then a ninth, then an octave and a sixth.
  {
    plain(device);
    device.set_param(p::kGap, 0.5f);
    device.set_param(p::kInterval1, 7.0f);
    device.set_param(p::kRound, 0.9f);
    std::vector<float> in = silence(2.2f, kRate);
    add_note(in, 220.0f, 0.02f, 0.4f, 0.6f);
    Stereo out = run(device, in);
    double worst_cents = 0.0;
    for (int lap = 1; lap <= 3; ++lap) {
      const size_t from = static_cast<size_t>((0.5f * lap + 0.09f) * kRate);
      const double want = 220.0 * std::pow(2.0, 7.0 * lap / 12.0);
      const double found = dominant_frequency(out.left, kRate, want * 0.8, want * 1.25, from, from + 12000);
      worst_cents = std::max(worst_cents, std::fabs(1200.0 * std::log2(found / want)));
    }
    std::printf("canon round climbs: worst error %.2f cents over three laps\n", worst_cents);
    EXPECT(worst_cents < 8.0, "the round climbs by the last follower's interval on every lap");
  }

  // A round at its highest with a full-scale line, transposed and crabbed:
  // bounded. At unison it goes on: four seconds after the line stops, ten
  // laps on, it is 0.95 to the tenth of what it was.
  {
    device.init(kRate);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kGap, 0.1f);
    device.set_param(p::kRound, 0.95f);
    device.set_param(p::kInterval2, 7.0f);
    device.set_param(p::kInterval3, -12.0f);
    device.set_param(p::kInterval4, 12.0f);
    device.set_param(p::kCrab, 2.0f);
    device.set_param(p::kMix, 1.0f);
    rng_state() = 0xFACEu;
    Stereo loud = run(device, noise(20.0f, kRate, 1.0f));
    std::printf("canon round 0.95 on full-scale noise: peak %.2f, rms %.2f\n",
                std::max(peak(loud.left), peak(loud.right)), rms(loud.left, 480000));
    EXPECT(finite(loud.left) && finite(loud.right) && peak(loud.left) < 1.74 && peak(loud.right) < 1.74,
           "the highest round on a full-scale line stays bounded: the followers together never pass 1.73");
    // The output is limited whatever the line holds, so the line is asked too:
    // what returns to it is never past twice full scale, and is held in level.
    std::printf("canon round 0.95 on full-scale noise: the line holds %.2f at the most\n", device.meter(1));
    EXPECT(device.meter(1) < 2.2f, "the line itself stays bounded under the highest round");

    // The hardest case for the loop: a full-scale tone that fits the gap, so
    // every lap adds in step. Left alone it would settle at twenty times full
    // scale (and, limited, sat at 2.8); the level hold keeps the line within
    // a couple of dB of the tone itself.
    plain(device);
    device.set_param(p::kGap, 0.1f);
    device.set_param(p::kRound, 0.95f);
    Stereo ringing = run(device, sine(100.0f, 20.0f, kRate, 1.0f));
    std::printf("canon round 0.95 on a full-scale tone in step with the gap: the line holds %.2f, out %.2f\n",
                device.meter(1), peak(ringing.left));
    EXPECT(finite(ringing.left) && device.meter(1) < 1.27f && peak(ringing.left) < 1.74,
           "a tone in step with the round is held to a couple of dB over itself in the line");
    EXPECT(device.meter(1) > 1.05f, "and the round is still there under it");

    plain(device);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kGap, 0.1f);
    device.set_param(p::kRound, 0.95f);
    rng_state() = 0xFACEu;
    Stereo held = run(device, noise(8.0f, kRate, 0.2f));
    Stereo after = render(device, 4.8f, kRate);
    // The second lap after the noise stops (the hold has let go by then: it
    // was holding a steady noise that the round had piled up) against the
    // one ten laps (4 s) later.
    const double kept = rms(after.left, 211200, 230400) / rms(after.left, 19200, 38400);
    std::printf("canon round 0.95 at unison: ten laps on, %.3f of the level (0.95^10 = %.3f)\n", kept,
                std::pow(0.95, 10.0));
    EXPECT(std::fabs(kept / std::pow(0.95, 10.0) - 1.0) < 0.05, "the round dies away at the rate Round sets");
    EXPECT(finite(held.left) && peak(held.left) < 2.01, "a round that builds up stays bounded");
  }

  // The round held in level. A sound held while it comes round piles up lap
  // on lap (before the hold, the full-scale chord through two followers at
  // unison a second apart and Round 0.85 sat 9.4 dB over the input, flat
  // against the limit, and a tone in step came out at 2.24). So: a full-scale
  // chord held for a minute through every setting that uses the round, and
  // the round at its highest, peaks no more than 6 dB over the input, does
  // not grow, and keeps its level near the dry.
  {
    const std::vector<float> chord = held_chord(60.0f);
    const size_t second = static_cast<size_t>(kRate);
    const double played = rms(chord, 10 * second, 58 * second);
    struct Setting {
      const char* name;
      float followers, gap, intervals[4], crab, fade, spread, tone, round, mix;
      double most;  // dB over the input, at the most
    };
    const Setting settings[] = {
        {"Endless round", 2, 1.0f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 3500, 0.85f, 0.4f, 3.3},
        {"Long memory", 2, 3.0f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 5000, 0.7f, 0.5f, 3.3},
        {"Rising stair", 1, 0.4f, {2, 0, 0, 0}, 0, 0.25f, 0.5f, 6000, 0.8f, 0.45f, 3.3},
        {"Sinking stair", 1, 0.55f, {-2, 0, 0, 0}, 0, 0.25f, 0.5f, 4000, 0.85f, 0.45f, 3.3},
        {"Dark canon", 3, 1.0f, {0, -5, -12, 0}, 0, 0.1f, 0.5f, 900, 0.5f, 0.6f, 3.3},
        {"Backwards choir", 4, 0.8f, {-12, 0, 7, 12}, 2, 0.25f, 1.0f, 8000, 0.4f, 0.55f, 3.3},
        {"two at unison a second apart, Round 0.85, Mix 0.5", 2, 1.0f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 3500, 0.85f, 0.5f, 3.3},
        {"the same with Round at its highest", 2, 1.0f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 3500, 0.95f, 0.5f, 3.3},
        {"one follower 0.1 s behind, Round at its highest", 1, 0.1f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 8000, 0.95f, 0.5f, 3.3},
        {"one follower 7.5 s behind, Round at its highest", 1, 7.5f, {0, 0, 0, 0}, 0, 0.25f, 0.5f, 8000, 0.95f, 0.5f, 3.3},
    };
    for (const Setting& set : settings) {
      device.init(kRate);
      device.set_param(p::kFollowers, set.followers);
      device.set_param(p::kGap, set.gap);
      for (int k = 0; k < 4; ++k) device.set_param(p::kInterval1 + k, set.intervals[k]);
      device.set_param(p::kCrab, set.crab);
      device.set_param(p::kFade, set.fade);
      device.set_param(p::kSpread, set.spread);
      device.set_param(p::kTone, set.tone);
      device.set_param(p::kRound, set.round);
      device.set_param(p::kMix, set.mix);
      Stereo out = run(device, chord);
      const double top = std::max(peak(out.left), peak(out.right));
      const double early = db(level(out, 20 * second, 30 * second) / played);
      const double late = db(level(out, 48 * second, 58 * second) / played);
      std::printf("canon held full-scale chord, %s: peak %.2f, %+.2f dB at 20 to 30 s, %+.2f dB at 48 to 58 s\n",
                  set.name, top, early, late);
      EXPECT(finite(out.left) && finite(out.right) && top <= 2.0,
             "a full-scale chord held through the round peaks no more than 6 dB over the input");
      EXPECT(late - early < 0.5, "a chord held through the round does not grow");
      EXPECT(late < set.most, "a chord held through the round keeps within about 3 dB of the input");
    }

    // The default is three followers at unison 1.5 s apart, and this chord's
    // Gs are in step with that gap: the three and the dry add up on them
    // with no round at all. The round at its highest adds little to that.
    double with[2] = {0.0, 0.0};
    for (int high = 0; high < 2; ++high) {
      device.init(kRate);
      if (high) device.set_param(p::kRound, 0.95f);
      Stereo out = run(device, chord);
      with[high] = db(level(out, 48 * second, 58 * second) / played);
      EXPECT(std::max(peak(out.left), peak(out.right)) <= 2.0, "the default with any Round peaks under 6 dB over");
      EXPECT(with[high] - db(level(out, 20 * second, 30 * second) / played) < 0.5, "and does not grow");
    }
    std::printf("canon held full-scale chord, the default: %+.2f dB; with Round at its highest %+.2f dB\n",
                with[0], with[1]);
    EXPECT(with[0] < 3.0, "the default keeps a held chord within 3 dB of the input");
    EXPECT(with[1] - with[0] < 1.7 && with[1] < 4.2,
           "Round at its highest adds under 1.7 dB to a held chord through the default");

    // The worst there is for adding up: a full-scale tone with a whole number
    // of cycles in the gap, four followers as loud as each other, the round
    // at its highest. At the Mix where dry and wet add to the most (two
    // thirds) it comes out at twice full scale and no more.
    for (float mix : {0.5f, 2.0f / 3.0f, 1.0f}) {
      plain(device);
      device.set_param(p::kFollowers, 4.0f);
      device.set_param(p::kGap, 0.3f);
      device.set_param(p::kRound, 0.95f);
      device.set_param(p::kMix, mix);
      Stereo out = run(device, sine(200.0f, 30.0f, kRate, 1.0f));
      std::printf("canon full-scale tone in step, four followers, Round 0.95, Mix %.2f: peak %.3f, the line holds %.2f\n",
                  mix, peak(out.left), device.meter(1));
      EXPECT(peak(out.left) <= 2.0 && device.meter(1) < 1.27f,
             "a full-scale tone in step with the gap comes out no more than 6 dB over itself at any Mix");
    }
  }

  // The hold itself. It does not pump: over the second half of a held chord
  // it stays where it is (within 1 dB), and the level of the output moves no
  // more from one tenth of a second to the next than it does with no round.
  // It leaves alone what it should: a round that is dying away, and a steady
  // one no louder than the playing, pass it exactly. And once a held chord
  // stops, the round dies away at Round's own rate from the second lap on.
  {
    const std::vector<float> chord = held_chord(40.0f);
    const size_t second = static_cast<size_t>(kRate);
    double spread[2] = {0.0, 0.0};
    float lowest = 1.0f, highest = 0.0f;
    for (int round = 0; round < 2; ++round) {
      plain(device);
      device.set_param(p::kFollowers, 2.0f);
      device.set_param(p::kGap, 1.0f);
      device.set_param(p::kRound, round ? 0.85f : 0.0f);
      device.set_param(p::kMix, 0.5f);
      Stereo out;
      for (size_t at = 0; at < chord.size(); at += second / 10) {
        const std::vector<float> piece(chord.begin() + at, chord.begin() + at + second / 10);
        const Stereo more = run(device, piece);
        out.left.insert(out.left.end(), more.left.begin(), more.left.end());
        out.right.insert(out.right.end(), more.right.begin(), more.right.end());
        if (round && at >= 20 * second) {
          lowest = std::min(lowest, device.hold());
          highest = std::max(highest, device.hold());
        }
      }
      double least = 1.0e9, most = 0.0;
      for (size_t at = 20 * second; at + second / 10 <= 38 * second; at += second / 20) {
        const double here = level(out, at, at + second / 10);
        least = std::min(least, here);
        most = std::max(most, here);
      }
      spread[round] = db(most / least);
    }
    std::printf("canon held chord, Round 0.85: the hold stays within %.3f to %.3f (%.2f dB); the level moves %.2f dB "
                "between tenths of a second, %.2f dB with no round\n",
                lowest, highest, db(highest / lowest), spread[1], spread[0]);
    EXPECT(lowest < 0.8f, "the hold is at work on a chord held through Round 0.85");
    EXPECT(db(highest / lowest) < 1.0, "the hold stays put over a held chord");
    EXPECT(spread[1] < spread[0] + 0.5, "a held chord's level moves no more with the round than without");

    // The chord stops: the lap that was sounding, then each lap by Round.
    Stereo after = render(device, 12.5f, kRate);
    double worst_lap = 0.0;
    for (int lap = 2; lap <= 5; ++lap) {
      const size_t from = static_cast<size_t>(lap) * 2 * second;
      const double fell = level(after, from, from + 2 * second) / level(after, from - 2 * second, from);
      worst_lap = std::max(worst_lap, std::fabs(fell / 0.85 - 1.0));
    }
    const double first_lap = level(after, 2 * second, 4 * second) / level(after, 0, 2 * second);
    std::printf("canon after the held chord stops: the first lap falls by %.3f, later laps within %.3f of 0.85\n",
                first_lap, worst_lap);
    EXPECT(worst_lap < 0.02, "once the playing stops the round dies away by Round every lap");
    EXPECT(first_lap > 0.7 && first_lap < 0.86, "and the hold has let go inside the first lap");
    EXPECT(device.hold() == 1.0f, "the hold is fully off by then");

    // A struck note going round (Round 0.9), and a steady noise through
    // Round 0.5 (which puts 1.2 dB on the line): the hold never moves.
    bool touched = false;
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kRound, 0.9f);
    std::vector<float> struck = silence(6.0f, kRate);
    add_note(struck, 440.0f, 0.02f, 0.1f, 0.8f);
    for (size_t at = 0; at < struck.size(); at += 480) {
      run(device, std::vector<float>(struck.begin() + at, struck.begin() + at + 480));
      if (device.hold() != 1.0f) touched = true;
    }
    EXPECT(!touched, "a round that is dying away passes the hold exactly");
    touched = false;
    plain(device);
    device.set_param(p::kGap, 0.3f);
    device.set_param(p::kRound, 0.5f);
    rng_state() = 0x51DEu;
    const std::vector<float> steady = noise(12.0f, kRate, 0.5f);
    for (size_t at = 0; at < steady.size(); at += 480) {
      run(device, std::vector<float>(steady.begin() + at, steady.begin() + at + 480));
      if (device.hold() != 1.0f) touched = true;
    }
    EXPECT(!touched, "a steady round no louder than the playing passes the hold exactly");

    // The playing comes back. A note struck in step with the lap with
    // silence between (one follower half a second behind, Round at its
    // highest), every lap and every second lap: the hold lets go in each
    // rest and is back with each strike, which meets its own return already
    // held. Without it the line holds all the limit lets through.
    for (int every = 1; every <= 2; ++every) {
      plain(device);
      device.set_param(p::kFollowers, 1.0f);
      device.set_param(p::kGap, 0.5f);
      device.set_param(p::kRound, 0.95f);
      std::vector<float> strikes = silence(24.0f, kRate);
      for (size_t from = 0; from < strikes.size(); from += static_cast<size_t>(every) * second / 2) {
        for (size_t i = 0; i < second / 5; ++i) {
          const double t = static_cast<double>(i) / kRate;
          strikes[from + i] = static_cast<float>(0.5 * std::exp(-50.0 * t) * std::cos(2.0 * kPi * 1000.0 * t));
        }
      }
      float line = 0.0f, least = 1.0f, between = 0.0f;
      for (size_t at = 0; at < strikes.size(); at += 480) {
        run(device, std::vector<float>(strikes.begin() + at, strikes.begin() + at + 480));
        if (at < 12 * second) continue;
        line = std::max(line, device.meter(1));
        least = std::min(least, device.hold());
        if ((at + 480) % (static_cast<size_t>(every) * second / 2) == 0) between = std::max(between, device.hold());
      }
      std::printf("canon a note struck every %s, silence between: the line holds %.2f for 0.50 struck (the hold "
                  "%.2f on a strike, %.2f before the next)\n",
                  every == 1 ? "lap" : "second lap", line, least, between);
      EXPECT(line < 0.8f, "a beat in step with the lap does not pile up in the line");
      EXPECT(least < 0.5f && between > 0.99f, "the hold lets go in each rest and is back with each strike");
    }

    // And where a held sound is coming round as the playing comes back, the
    // hold is back in a few thousandths of a second without a step: a low
    // tone held, a rest, then a note that begins at full height.
    {
      plain(device);
      device.set_param(p::kFollowers, 1.0f);
      device.set_param(p::kGap, 1.0f);
      device.set_param(p::kRound, 0.9f);
      device.set_param(p::kMix, 1.0f);
      std::vector<float> in = sine(100.0f, 12.0f, kRate, 1.0f);
      const size_t back = in.size() + 6 * second / 10;
      in.resize(back, 0.0f);
      const std::vector<float> note = sine(440.0f, 2.0f, kRate, 0.3f);
      in.insert(in.end(), note.begin(), note.end());
      Stereo out;
      float before = 0.0f, rested = 0.0f, after = 1.0f;
      size_t took = 0;
      for (size_t at = 0; at < in.size(); at += 16) {
        const Stereo more = run(device, std::vector<float>(in.begin() + at, in.begin() + at + 16));
        out.left.insert(out.left.end(), more.left.begin(), more.left.end());
        if (at + 16 == 12 * second) before = device.hold();
        if (at + 16 == back) rested = device.hold();
        if (at + 16 == back + second / 10) after = device.hold();
        if (at >= back && took == 0 && device.hold() < before * 1.05f) took = at + 16 - back;
      }
      // The follower plays the line a second later.
      const double held = max_step(out.left, 11 * second, 12 * second);
      const double moved = max_step(out.left, back + second - 480, back + second + 4800);
      std::printf("canon the hold back over a held tone: %.3f held, %.3f after the rest, %.3f a tenth of a second "
                  "into the new note, there in %.1f ms; largest step x%.2f the held tone's own\n",
                  before, rested, after, 1000.0 * static_cast<double>(took) / kRate, moved / held);
      EXPECT(before < 0.5f && rested > 0.99f && after < before * 1.05f, "the hold is let go in a rest and comes back");
      EXPECT(took > 0 && took < 480, "it is back within a hundredth of a second");
      EXPECT(moved < 2.5 * held, "and leaves no step in a held sound that is coming round");
    }

    // The hold is counted in samples: at work, it is the same at every block size.
    const std::vector<float> short_chord(chord.begin(), chord.begin() + 6 * second);
    Stereo by_size[3];
    const int sizes[3] = {1, 96, 2048};
    for (int which = 0; which < 3; ++which) {
      plain(device);
      device.set_param(p::kGap, 0.25f);
      device.set_param(p::kRound, 0.95f);
      device.set_param(p::kMix, 0.5f);
      by_size[which] = run(device, short_chord, sizes[which]);
    }
    double differ = 0.0;
    for (size_t i = 0; i < short_chord.size(); ++i) {
      differ = std::max(differ, std::fabs(static_cast<double>(by_size[0].left[i]) - by_size[1].left[i]));
      differ = std::max(differ, std::fabs(static_cast<double>(by_size[0].left[i]) - by_size[2].left[i]));
    }
    std::printf("canon block sizes 1, 96 and 2048 with the hold at work: differ by %g (the hold ends at %.3f)\n",
                differ, device.hold());
    EXPECT(differ < 1.0e-6 && device.hold() < 0.9f, "the level hold is the same at every block size");
  }

  // Fade: each follower is 12 dB x Fade quieter than the one before.
  {
    plain(device);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kFade, 0.5f);
    Stereo out = run(device, impulse(1.5f, kRate, 0.8f));
    bool steps = true;
    for (int k = 1; k < 4; ++k) {
      const double drop = db(std::fabs(out.left[static_cast<size_t>(k + 1) * 12000]) /
                             std::fabs(out.left[static_cast<size_t>(k) * 12000]));
      if (std::fabs(drop + 6.0) > 0.01) steps = false;
    }
    EXPECT(steps, "at Fade 0.5 each follower is 6 dB under the one before");
    double power = 0.0;
    for (int k = 1; k <= 4; ++k) {
      const double height = out.left[static_cast<size_t>(k) * 12000] / 0.8;
      power += height * height;
    }
    EXPECT(std::fabs(power - 1.0) < 1.0e-4, "faded followers still carry the power of one together");
  }

  // The count does not change the level: noise through four followers is as
  // loud as through one.
  {
    double levels[2];
    for (int many = 0; many < 2; ++many) {
      plain(device);
      device.set_param(p::kFollowers, many ? 4.0f : 1.0f);
      device.set_param(p::kGap, 0.2f);
      rng_state() = 0xABCDu;
      Stereo out = run(device, noise(4.0f, kRate, 0.3f));
      levels[many] = rms(out.left, 96000);
    }
    EXPECT(std::fabs(db(levels[1] / levels[0])) < 0.5, "four followers are as loud as one");
  }

  // Spread: the followers sit left and right in turn; without it each sits
  // where the line was played.
  {
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kSpread, 1.0f);
    Stereo out = run(device, impulse(1.0f, kRate, 0.8f));
    EXPECT(std::fabs(out.left[12000]) > 0.5 && std::fabs(out.right[12000]) < 1.0e-6,
           "at full Spread the first follower is on the left");
    EXPECT(std::fabs(out.right[24000]) > 0.5 && std::fabs(out.left[24000]) < 1.0e-6,
           "at full Spread the second follower is on the right");
    plain(device);
    device.set_param(p::kFollowers, 3.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kSpread, 0.5f);
    out = run(device, impulse(1.0f, kRate, 0.8f));
    const double first = db(std::fabs(out.left[12000]) / std::fabs(out.right[12000]));
    const double second = db(std::fabs(out.left[24000]) / std::fabs(out.right[24000]));
    const double third = db(std::fabs(out.left[36000]) / std::fabs(out.right[36000]));
    EXPECT(first > 6.0 && second < -6.0 && std::fabs(first + second) < 0.01 && std::fabs(third) < 0.01,
           "half Spread: one left, one as far right, the third in the middle");
    // A line played on one side keeps both its sides when its follower moves aside.
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kSpread, 1.0f);
    std::vector<float> one_side = impulse(1.5f, kRate, 0.8f);
    out = run(device, silence(1.5f, kRate), one_side);
    EXPECT(std::fabs(out.left[24000]) > 0.25, "a follower moved aside still plays a line from the other side");
  }

  // Tone: each follower passes one more pole than the one before, so each is
  // darker; the round is darker again.
  {
    plain(device);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kTone, 2000.0f);
    rng_state() = 0x70E5u;
    std::vector<float> burst = noise(0.1f, kRate, 0.5f);
    burst.resize(static_cast<size_t>(1.5f * kRate), 0.0f);
    Stereo out = run(device, burst);
    double bright[4];
    for (int k = 0; k < 4; ++k) {
      const size_t from = static_cast<size_t>(k + 1) * 12000;
      bright[k] = energy_above(out.left, 4000.0, kRate, from, from + 4800);
    }
    std::printf("canon tone 2 kHz: share above 4 kHz %.3f, %.3f, %.3f, %.3f\n", bright[0], bright[1],
                bright[2], bright[3]);
    EXPECT(bright[1] < 0.7 * bright[0] && bright[2] < 0.7 * bright[1] && bright[3] < 0.7 * bright[2],
           "each follower is darker than the one before");
    // One pole at 2 kHz is 7 dB down at 4 kHz... measured on a tone to be sure of the slope.
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.25f);
    device.set_param(p::kTone, 2000.0f);
    Stereo tone = run(device, sine(2000.0f, 1.0f, kRate, 0.5f));
    plain(other);
    other.set_param(p::kFollowers, 2.0f);
    other.set_param(p::kGap, 0.25f);
    Stereo open = run(other, sine(2000.0f, 1.0f, kRate, 0.5f));
    // First follower alone between 0.25 and 0.5 s: one pole, 3 dB down at its corner.
    const double one = db(rms(tone.left, 14400, 21600) / rms(open.left, 14400, 21600));
    EXPECT(std::fabs(one + 3.0) < 0.25, "the first follower is 3 dB down at Tone's corner: one pole");
  }

  // Gap moved while sounding: the followers cross over to their new places,
  // without a click, and then sit on the new gap.
  {
    const auto setup = [](Canon& d) {
      plain(d);
      d.set_param(p::kFollowers, 2.0f);
      d.set_param(p::kGap, 0.3f);
    };
    const std::vector<float> tone = sine(220.0f, 2.5f, kRate, 0.5f);
    const Arrival moved = arrival(setup, tone, [](Canon& d) { d.set_param(p::kGap, 0.45f); }, 0.04f);
    std::printf("canon gap moved: %.3f of the change in 8 samples, step x%.2f\n", moved.sudden, moved.step);
    EXPECT(moved.change > 0.1, "moving Gap changes the sound");
    EXPECT(moved.sudden < 0.1 && moved.step < 1.5, "moving Gap crosses over without a click");

    setup(device);
    run(device, silence(0.01f, kRate));
    run(device, impulse(0.5f, kRate, 0.5f));
    device.set_param(p::kGap, 0.45f);
    run(device, silence(0.5f, kRate));
    Stereo out = run(device, impulse(1.2f, kRate, 0.8f));
    const size_t at = peak_index(out.left, 12000, 30000);
    EXPECT(at == 21600, "after the move the first follower sits on the new gap");
  }

  // Crab, Followers and the intervals changed while sounding come in
  // gradually: every stepped control crosses over.
  {
    const auto setup = [](Canon& d) {
      plain(d);
      d.set_param(p::kFollowers, 3.0f);
      d.set_param(p::kGap, 0.2f);
      d.set_param(p::kInterval2, 7.0f);
      d.set_param(p::kSpread, 0.6f);
      d.set_param(p::kMix, 0.6f);
    };
    std::vector<float> line = sine(196.0f, 2.5f, kRate, 0.35f);
    const std::vector<float> second = sine(293.66f, 2.5f, kRate, 0.2f);
    for (size_t i = 0; i < line.size(); ++i) line[i] += second[i];
    struct Move {
      const char* name;
      int param;
      float value;
      double least;  // how much the move must change the sound to count
    };
    const Move moves[] = {
        {"Crab to All", p::kCrab, 3.0f, 0.05},
        {"Crab to Last", p::kCrab, 1.0f, 0.05},
        {"Followers down to one", p::kFollowers, 1.0f, 0.05},
        {"Followers up to four", p::kFollowers, 4.0f, 0.05},
        {"Interval 1 from unison to a fifth", p::kInterval1, 7.0f, 0.05},
        {"Interval 2 from a fifth to unison", p::kInterval2, 0.0f, 0.05},
        {"Interval 2 from a fifth to an octave down", p::kInterval2, -12.0f, 0.05},
        {"Mix to all wet", p::kMix, 1.0f, 0.05},
        {"Mix to dry", p::kMix, 0.0f, 0.05},
        {"Fade to full", p::kFade, 1.0f, 0.02},
        {"Spread to none", p::kSpread, 0.0f, 0.02},
        {"Round to its highest", p::kRound, 0.95f, 0.0},
        {"Tone to its lowest", p::kTone, 500.0f, 0.0},
    };
    for (const Move& move : moves) {
      const Arrival came = arrival(
          setup, line, [&](Canon& d) { d.set_param(move.param, move.value); }, 0.04f);
      std::printf("canon %s: %.3f of the change in 8 samples, step x%.2f, change %.3f\n", move.name,
                  came.sudden, came.step, came.change);
      char label[160];
      std::snprintf(label, sizeof label, "%s changes the sound", move.name);
      EXPECT(came.change >= move.least, label);
      std::snprintf(label, sizeof label, "%s comes in gradually, without a click", move.name);
      EXPECT(came.sudden < 0.15 && came.step < 1.5, label);
    }
  }

  // Bad input (not a number, infinite, absurdly large) leaves through the
  // line like anything else: the output is finite throughout, and once the
  // line has turned over an impulse returns as it should.
  {
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.2f);
    device.set_param(p::kInterval2, 7.0f);
    device.set_param(p::kRound, 0.9f);
    device.set_param(p::kTone, 4000.0f);
    std::vector<float> bad = sine(330.0f, 0.5f, kRate, 0.5f);
    for (size_t i = 2000; i < 2400; ++i) bad[i] = std::nanf("");
    for (size_t i = 4000; i < 4400; ++i) bad[i] = (i & 1) ? INFINITY : -INFINITY;
    for (size_t i = 6000; i < 6400; ++i) bad[i] = (i & 1) ? 1.0e30f : -1.0e30f;
    Stereo during = run(device, bad);
    Stereo after = run(device, sine(330.0f, 3.0f, kRate, 0.5f));
    EXPECT(finite(during.left) && finite(during.right) && finite(after.left) && finite(after.right),
           "bad input never reaches the output as something that is not a number");
    EXPECT(peak(during.left) <= 8.0 + 2.0, "bad input is held to +18 dBFS");
    // The same passage on a device that never saw the bad samples: after the
    // round has died down the two agree.
    device.set_param(p::kRound, 0.0f);
    plain(other);
    other.set_param(p::kFollowers, 2.0f);
    other.set_param(p::kGap, 0.2f);
    other.set_param(p::kInterval2, 7.0f);
    other.set_param(p::kTone, 4000.0f);
    run(device, silence(1.0f, kRate));
    std::vector<float> phrase = silence(1.0f, kRate);
    add_note(phrase, 440.0f, 0.05f, 0.1f, 0.6f);
    Stereo recovered = run(device, phrase);
    Stereo clean = run(other, phrase);
    const double level = rms(recovered.left, 9600, 24000) / rms(clean.left, 9600, 24000);
    std::printf("canon after bad input: the first follower plays at %.3f of a clean device's level\n", level);
    EXPECT(std::fabs(level - 1.0) < 0.02 && rms(clean.left, 9600, 24000) > 0.01,
           "after bad input the followers play as on a device that never saw it");
  }

  // The device sleeps once the last follower has played, returns exact zero,
  // and wakes on new input with the gaps counted from its first sample.
  {
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.5f);
    run(device, noise(0.2f, kRate, 0.5f));
    render(device, 1.6f, kRate);
    EXPECT(device.asleep(), "asleep once the last follower has played and the line is blank");
    Stereo rest = render(device, 0.5f, kRate);
    EXPECT(peak(rest.left) == 0.0 && peak(rest.right) == 0.0, "exact silence asleep");
    EXPECT(device.meter(0) == -1.0f && device.meter(1) == 0.0f, "asleep its clock reads -1");
    Stereo woken = run(device, impulse(1.2f, kRate, 0.8f));
    EXPECT(peak_index(woken.left, 100, 48000) == 24000, "wakes on new input and plays it a gap later");
    EXPECT(peak(woken.left, 1, 24000) == 0.0, "what was played before a sleep does not come back");
  }

  // A knob moved while the device sleeps snaps on the next note: the output
  // is that of a device that had the setting from the start.
  {
    const auto prepare = [](Canon& d) {
      plain(d);
      d.set_param(p::kFollowers, 3.0f);
      d.set_param(p::kGap, 0.2f);
      d.set_param(p::kMix, 0.5f);
    };
    const auto move = [](Canon& d) {
      d.set_param(p::kMix, 0.9f);
      d.set_param(p::kInterval1, 7.0f);
      d.set_param(p::kInterval2, 0.0f);
      d.set_param(p::kFollowers, 2.0f);
      d.set_param(p::kSpread, 1.0f);
      d.set_param(p::kFade, 0.8f);
      d.set_param(p::kTone, 1500.0f);
      d.set_param(p::kRound, 0.5f);
      d.set_param(p::kCrab, 3.0f);
      d.set_param(p::kGap, 0.3f);
    };
    prepare(device);
    run(device, noise(0.1f, kRate, 0.5f));
    render(device, 1.5f, kRate);
    EXPECT(device.asleep(), "asleep before the knobs are moved");
    move(device);
    prepare(other);
    move(other);
    rng_state() = 0x1DEAu;
    const std::vector<float> note = noise(1.0f, kRate, 0.4f);
    Stereo slept = run(device, note);
    Stereo fresh = run(other, note);
    double worst = 0.0;
    for (size_t i = 0; i < note.size(); ++i) {
      worst = std::max(worst, std::fabs(static_cast<double>(slept.left[i]) - fresh.left[i]));
      worst = std::max(worst, std::fabs(static_cast<double>(slept.right[i]) - fresh.right[i]));
    }
    std::printf("canon knobs moved asleep: differs from a fresh device by %g\n", worst);
    EXPECT(worst < 1.0e-6, "knobs moved while asleep snap on wake");
  }

  // The same sound at block sizes 1, 128 and 2048, across a sleep, with
  // crabs counting their gaps and the shifters splicing as they go.
  {
    rng_state() = 0xB10Cu;
    std::vector<float> passage = noise(0.4f, kRate, 0.4f);
    // Long enough to fall asleep: each lap of the round is 20 dB under the last.
    passage.resize(static_cast<size_t>(10.0f * kRate), 0.0f);
    std::vector<float> again = sine(330.0f, 0.5f, kRate, 0.4f);
    again.resize(static_cast<size_t>(1.2f * kRate), 0.0f);
    passage.insert(passage.end(), again.begin(), again.end());
    Stereo by_size[3];
    const int sizes[3] = {128, 1, 2048};
    for (int s = 0; s < 3; ++s) {
      device.init(kRate);
      device.set_param(p::kGap, 0.25f);
      device.set_param(p::kFollowers, 4.0f);
      device.set_param(p::kCrab, 2.0f);
      device.set_param(p::kRound, 0.1f);
      by_size[s] = run(device, passage, sizes[s]);
    }
    double worst = 0.0;
    for (int s = 1; s < 3; ++s) {
      for (size_t i = 0; i < passage.size(); ++i) {
        worst = std::max(worst, std::fabs(static_cast<double>(by_size[s].left[i]) - by_size[0].left[i]));
        worst = std::max(worst, std::fabs(static_cast<double>(by_size[s].right[i]) - by_size[0].right[i]));
      }
    }
    std::printf("canon block sizes 1, 128, 2048 across a sleep: differ by %g\n", worst);
    EXPECT(worst < 1.0e-6, "the same sound at block sizes 1, 128 and 2048, across a sleep");
    EXPECT(peak(by_size[0].left, 456000, 480000) == 0.0 && peak(by_size[0].left, 480000) > 0.05,
           "the passage did sleep in between, and woke");
  }

  // Where the host's blocks fall changes nothing at the edge of sleep either:
  // a note that begins within a block or two of the sample the device falls
  // asleep on. (Asleep by the block, the device restarted its count of gaps
  // for one block size and not for the other, and the two parted by 0.4.)
  {
    const auto setup = [](Canon& d) {
      d.init(kRate);
      d.set_param(p::kFollowers, 1.0f);
      d.set_param(p::kGap, 0.25f);
      d.set_param(p::kCrab, 3.0f);
      d.set_param(p::kMix, 1.0f);
    };
    rng_state() = 0x51EEu;
    const std::vector<float> burst = noise(0.1f, kRate, 0.4f);
    // The sample it falls asleep on, found a sample at a time.
    setup(device);
    run(device, burst);
    long falls = 0;
    const std::vector<float> one(1, 0.0f);
    while (!device.asleep() && falls < 4 * 48000) {
      run(device, one, 1);
      ++falls;
    }
    EXPECT(falls > 24000 && falls < 4 * 48000, "the device falls asleep after its burst");
    double worst = 0.0;
    for (long offset = -2304; offset <= 2304; offset += 384) {
      std::vector<float> in = burst;
      in.resize(burst.size() + static_cast<size_t>(falls + offset), 0.0f);
      const size_t at = in.size();
      const std::vector<float> note = sine(330.0f, 0.5f, kRate, 0.4f);
      in.insert(in.end(), note.begin(), note.end());
      in.resize(in.size() + 24000, 0.0f);
      Stereo by_size[2];
      for (int s = 0; s < 2; ++s) {
        setup(device);
        by_size[s] = run(device, in, s == 0 ? 1 : 2048);
      }
      for (size_t i = at; i < in.size(); ++i) {
        worst = std::max(worst, std::fabs(static_cast<double>(by_size[0].left[i]) - by_size[1].left[i]));
      }
    }
    std::printf("canon block sizes 1 and 2048, a note at the edge of sleep: differ by %g\n", worst);
    EXPECT(worst < 1.0e-6, "the same sound at block sizes 1 and 2048 when a note begins as the device falls asleep");
  }

  // Level: at its defaults a steady sound comes out about as loud as it went
  // in, and the dry path is unity.
  {
    device.init(kRate);
    rng_state() = 0x1E7Eu;
    const std::vector<float> in = noise(12.0f, kRate, 0.25f);
    Stereo out = run(device, in);
    const double gain = db(rms(out.left, 288000) / rms(in, 288000));
    std::printf("canon defaults on steady noise: %.2f dB against the input\n", gain);
    EXPECT(gain > -1.5 && gain < 1.5, "at its defaults a steady sound keeps its level");
  }

  // 96 kHz: the gap is the same time, the interval the same pitch.
  {
    plain(device, 96000.0f);
    device.set_param(p::kGap, 7.5f);
    device.set_param(p::kFollowers, 4.0f);
    Stereo out = run(device, impulse(30.5f, 96000.0f, 0.8f));
    bool held = true;
    for (int k = 1; k <= 4; ++k) {
      if (std::fabs(out.left[static_cast<size_t>(k) * 720000] - 0.4f) > 1.0e-6f) held = false;
    }
    EXPECT(held, "at 96 kHz four followers 7.5 s apart: the last returns after thirty seconds");

    plain(device, 96000.0f);
    device.set_param(p::kGap, 7.5f);
    device.set_param(p::kFollowers, 4.0f);
    device.set_param(p::kCrab, 3.0f);
    std::vector<float> in = silence(38.0f, 96000.0f);
    in[0] = 0.8f;
    out = run(device, in);
    // The first frame is place 0 of the first gap: the fourth crab plays it
    // last in its fifth gap, 37.5 s on.
    EXPECT(std::fabs(out.left[5 * 720000 - 1] - 0.4f) < 1.0e-6f,
           "at 96 kHz the fourth crab reaches back five gaps of 7.5 s");

    plain(device, 96000.0f);
    device.set_param(p::kInterval1, -12.0f);
    out = run(device, sine(440.0f, 2.0f, 96000.0f, 0.5f));
    const double found = dominant_frequency(out.left, 96000.0, 150.0, 330.0, 96000, 192000);
    EXPECT(std::fabs(1200.0 * std::log2(found / 220.0)) < 3.0, "at 96 kHz an octave down is an octave down");
  }

  // The readings a display draws from: the clock runs with the device, the
  // line's level is what was written, each follower's level is what it plays.
  {
    plain(device);
    device.set_param(p::kFollowers, 2.0f);
    device.set_param(p::kGap, 0.5f);
    device.set_param(p::kFade, 0.5f);
    EXPECT(device.meter(0) == -1.0f, "before anything is played the clock reads -1");
    run(device, sine(440.0f, 0.3f, kRate, 0.5f));
    EXPECT(std::fabs(device.meter(0) - 0.3f) < 0.001f, "the clock counts the seconds since it woke");
    EXPECT(std::fabs(device.meter(1) - 0.5f) < 0.01f, "the line's level is the peak just written");
    EXPECT(device.meter(3) == 0.0f, "no follower has entered yet");
    EXPECT(std::fabs(device.meter(2) - 0.3f) < 0.001f, "0.3 s into the first gap");
    run(device, silence(0.4f, kRate));
    // 0.7 s: the first follower is playing the tone; together the two carry the power of one.
    const float first = 0.5f / std::sqrt(1.0f + 0.25f);
    EXPECT(std::fabs(device.meter(3) - first) < 0.01f, "the first follower's level is what it plays");
    EXPECT(device.meter(4) == 0.0f && device.meter(1) == 0.0f, "the second has not entered; the line is quiet");
    EXPECT(std::fabs(device.meter(2) - 0.2f) < 0.001f, "0.2 s into the second gap");
    run(device, silence(0.5f, kRate));
    EXPECT(std::fabs(device.meter(4) - 0.5f * first) < 0.01f, "the second follower plays 6 dB under the first");
  }

  // Cost: at the defaults, and at the worst there is: four followers, all
  // transposed, all crabs, with the round on, on noise.
  device.init(kRate);
  rng_state() = 0xBEEFu;
  std::vector<float> input = noise(10.0f, kRate, 0.25f);
  run(device, input);
  report_cost("canon", 10.0f, kRate, [&] { run(device, input); });
  device.init(kRate);
  device.set_param(p::kFollowers, 4.0f);
  device.set_param(p::kGap, 0.3f);
  device.set_param(p::kInterval1, 12.0f);
  device.set_param(p::kInterval2, -12.0f);
  device.set_param(p::kInterval3, 7.0f);
  device.set_param(p::kInterval4, -5.0f);
  device.set_param(p::kCrab, 3.0f);
  device.set_param(p::kRound, 0.9f);
  run(device, input);
  report_cost("canon, four transposed crabs and the round", 10.0f, kRate, [&] { run(device, input); });

  return finish("canon");
}
