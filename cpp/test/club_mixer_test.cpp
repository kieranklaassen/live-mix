// Club Mixer: that its three big knobs take a part away and give it back
// whole, that a hand can throw every one of them, that it holds loud parts
// one by one and bends late, and that nothing in it clicks or runs away.

#include "../devices/club-mixer/club_mixer.h"
#include "club_mixer_test_play.h"
#include "club_mixer_test_sound.h"
#include "desk_test_whole.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace livemix::club_mixer;
using namespace testkit;
using namespace club_mixer_test;

namespace {

const Setting kBare = {{kAmount, 0.0f}};

// --- at rest -----------------------------------------------------------------------------------

void test_flat() {
  for (float place : {0.0f, 1.0f, 2.0f}) {
    // Nothing leaned on: even all over, but for the air of the sum's iron.
    double lowest = 100.0, highest = -100.0;
    const auto at = [&](float hz, float level) { return db(tone_level(tone({{kPlace, place}}, hz, level, 0.9f).left, hz, kRate, kSettled)) - level; };
    for (float hz : {40.0f, 60.0f, 120.0f, 300.0f, 1000.0f, 3000.0f, 5000.0f}) {
      const double level = at(hz, -34.0f);
      lowest = std::min(lowest, level);
      highest = std::max(highest, level);
    }
    const double air = at(12000.0f, -34.0f);
    say("place %g, a quiet tone from 40 Hz to 5 kHz: %+.2f to %+.2f dB, and at 12 kHz %+.2f", place, lowest, highest, air);
    EXPECT(lowest > -0.25 && highest < 0.25 && (place == 2.0f ? air > 0.5 && air < 1.5 : std::fabs(air) < 0.4), label);
    // At home the lows have begun to swell and the rest has not moved.
    const double low = at(60.0f, -18.0f), middle = at(1000.0f, -18.0f);
    say("place %g at home level: 60 Hz %+.2f dB, 1 kHz %+.2f", place, low, middle);
    EXPECT(low > 0.2 && low < 1.4 && std::fabs(middle) < 0.2, label);
    const std::vector<float> music = band_plays(3.0f, -18.0f);
    start({{kPlace, place}});
    const double kept = db(rms(run(desk, music).left) / rms(music));
    say("place %g keeps a mix at home level within %+.2f dB", place, kept);
    EXPECT(std::fabs(kept) < 1.6, label);
  }
  start({{kPlace, 0.0f}, {kGain, 12.0f}});
  EXPECT(peak(run(desk, sine(1000.0f, 0.5f, kRate, 0.5f), silence(0.5f, kRate)).right) == 0.0, "a channel leaks nothing across");
}

void test_none() {
  // Amount at none and the knobs in the middle: the input 31 samples late, bit
  // for bit, wherever and however hot.
  const std::vector<float> x = noise(0.5f, kRate, 0.7f);
  for (float place : {0.0f, 1.0f, 2.0f}) {
    start({{kPlace, place}, {kAmount, 0.0f}, {kGain, 18.0f}, {kHold, 1.0f}, {kSweepPeak, 1.0f}, {kHiss, 1.0f}, {kStrip, 9.0f}});
    const Stereo y = run(desk, x);
    double worst = 0.0;
    for (size_t i = ClubMixer::kLatency; i < x.size(); ++i)
      worst = std::max(worst, std::fabs(static_cast<double>(y.left[i]) - x[i - ClubMixer::kLatency]));
    say("amount at none, place %g: off by %g", place, worst);
    EXPECT(worst == 0.0, label);
  }
  // Out of the way and back in while a tone sounds: the same as if the
  // circuit had been there all along, and whole again afterwards.
  const std::vector<float> low = sine(110.0f, 1.0f, kRate, 0.3f);
  start({{kPlace, 2.0f}});
  const Stereo y = by_hand(low, kAmount, [](double t) { return t > 0.4 && t < 0.6 ? 0.0f : 1.0f; });
  say("the circuit taken away and put back: %.0f dBFS over 5 kHz", db(edge(y.left, 12000, 40000)));
  EXPECT(edge(y.left, 12000, 40000) < gain(-80.0f), label);
}

// --- the isolator ------------------------------------------------------------------------------

void test_isolator() {
  // With the circuit there and nothing loud, the middle is a wire too.
  double worst = 0.0;
  for (float hz : {30.0f, 150.0f, 300.0f, 1100.0f, 4000.0f, 16000.0f}) worst = std::max(worst, std::fabs(response({}, hz)));
  say("with the three knobs in the middle nothing is off by more than %.3f dB", worst);
  EXPECT(worst < 0.05, label);

  const float middles[3] = {60.0f, 1100.0f, 14000.0f};
  const int knobs[3] = {kLows, kMiddle, kHighs};
  const char* names[3] = {"lows", "middle", "highs"};
  for (int i = 0; i < 3; ++i) {
    const double gone = response(with(kBare, {{knobs[i], -1.0f}}), middles[i]);
    const double half = response(with(kBare, {{knobs[i], -0.5f}}), middles[i]);
    const double up = response(with(kBare, {{knobs[i], 1.0f}}), middles[i]);
    double others = 0.0;
    for (int other = 0; other < 3; ++other)
      if (other != i) others = std::max(others, std::fabs(response(with(kBare, {{knobs[i], -1.0f}}), middles[other])));
    say("%s at %g Hz: %.1f dB when gone, %.1f half way down, %+.1f up; the others move by %.2f", names[i], middles[i], gone, half, up, others);
    EXPECT(gone < -38.0 && std::fabs(half + 12.0) < 1.3 && std::fabs(up - 9.0) < 0.3 && others < 0.15, label);
  }
  // It has the levels of three parts added, whatever the knobs say.
  const float hands[7][3] = {{-1, 0, 0}, {0, -1, 0}, {0, 0, -1}, {1, -1, 1}, {-0.4f, 0.8f, -0.7f}, {-1, 1, -1}, {1, -0.9f, 0.2f}};
  worst = 0.0;
  for (const auto& hand : hands) {
    for (float hz : {50.0f, 200.0f, 310.0f, 700.0f, 1500.0f, 4000.0f, 9000.0f}) {
      const Setting here = with(kBare, {{kLows, hand[0]}, {kMiddle, hand[1]}, {kHighs, hand[2]}});
      start(here);
      const auto own = kit::strip_tolerance(1).side[0];
      const double wanted = three_parts(hz, knob(hand[0]), knob(hand[1]), knob(hand[2]), 300.0 * own.low_corner, 4000.0 * own.high_corner);
      if (wanted > -60.0) worst = std::max(worst, std::fabs(response(here, hz) - wanted));
    }
  }
  say("over seven places of the hands it is within %.2f dB of three parts added", worst);
  EXPECT(worst < 0.1, label);
  // 24 dB an octave, 6 dB down at the corner, wherever the corner stands.
  for (float corner : {80.0f, 300.0f, 800.0f}) {
    const Setting here = with(kBare, {{kLows, -1.0f}, {kLowCorner, corner}});
    const double at = response(here, corner), octave = response(here, 0.5f * corner), next = response(here, 0.25f * corner);
    say("lows gone at %g Hz: %.1f dB there, %.1f an octave under it, %.1f two under", corner, at, octave, next);
    EXPECT(std::fabs(at + 6.0) < 0.4 && std::fabs(next - octave + 23.7) < 0.6, label);
  }
  for (float corner : {1500.0f, 4000.0f, 10000.0f}) {
    const Setting here = with(kBare, {{kHighs, -1.0f}, {kHighCorner, corner}});
    say("highs gone at %g Hz: %.1f dB there, %.1f at twice that", corner, response(here, corner), response(here, 2.0f * corner));
    EXPECT(std::fabs(response(here, corner) + 6.0) < 0.4 && response(here, 2.0f * corner) < -24.0, label);
  }
  // All three down is silence; a stroke through the middle is the stroke.
  start({{kLows, -1.0f}, {kMiddle, -1.0f}, {kHighs, -1.0f}});
  EXPECT(peak(run(desk, noise(0.5f, kRate, 0.5f)).left) < 1.0e-6, "with all three gone nothing is left");
  // Gone stays gone while the rest is loud: what the circuit adds is no bass.
  const std::vector<float> music = band_plays(3.0f, -8.0f);
  start({{kPlace, 2.0f}, {kLows, -1.0f}});
  const std::vector<float> dropped = run(desk, music).left;
  const auto floor = [](const std::vector<float>& y) { return tone_level(y, 55.0, kRate, kSettled); };
  say("the bass of a loud mix with the lows gone: %.0f dB", db(floor(dropped) / floor(music)));
  EXPECT(db(floor(dropped) / floor(music)) < -50.0, label);
}

void test_sweep() {
  double before = 30000.0;
  for (float place : {-0.25f, -0.5f, -0.75f, -1.0f}) {
    const double hz = club_mixer_dsp::Sweep::low_pass_hz(-place);
    const Setting here = with(kBare, {{kSweep, place}, {kSweepPeak, 0.0f}});
    const double at = response(here, static_cast<float>(hz)), over = hz < 9000.0 ? response(here, static_cast<float>(2.0 * hz)) : -12.0;
    say("sweep %g closes at %.0f Hz: %.1f dB there, %.1f an octave over", place, hz, at, over);
    EXPECT(std::fabs(at + 3.0) < 0.6 && over < -11.0 && hz < before, label);
    before = hz;
  }
  for (float place : {0.25f, 0.5f, 0.75f, 1.0f}) {
    const double hz = club_mixer_dsp::Sweep::high_pass_hz(place);
    const Setting here = with(kBare, {{kSweep, place}, {kSweepPeak, 0.0f}});
    say("sweep %g empties up to %.0f Hz: %.1f dB there, %.1f an octave under", place, hz, response(here, static_cast<float>(hz)),
        response(here, static_cast<float>(0.5 * hz)));
    EXPECT(std::fabs(response(here, static_cast<float>(hz)) + 3.0) < 0.5 && response(here, static_cast<float>(0.5 * hz)) < -11.5, label);
  }
  EXPECT(club_mixer_dsp::Sweep::low_pass_hz(1.0f) < 125.0f && club_mixer_dsp::Sweep::high_pass_hz(1.0f) > 4900.0f, "it goes the whole way");
  double last = -6.0;
  for (float peak_at : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const float hz = club_mixer_dsp::Sweep::low_pass_hz(0.5f);
    const Setting here = {{kSweep, -0.5f}, {kSweepPeak, peak_at}, {kHold, 0.0f}};
    const double sings = response(here, hz);
    const double loud = db(tone_level(tone(here, hz, -6.0f).left, hz, kRate, kSettled)) + 6.0;
    say("sweep peak %g: %+.1f dB where it stands, %+.1f when the note is loud", peak_at, sings, loud);
    EXPECT(sings > last + 2.0 && loud < sings - (peak_at > 0.4f ? 1.2 : 0.0) && loud < 9.0, label);
    last = sings;
  }
  EXPECT(last > 11.0 && last < 14.5, "the peak goes up to 13 dB and no further");
}

// --- smooth ------------------------------------------------------------------------------------

void test_smooth() {
  struct Most {
    float level;
    double second, third, fifth, seventh;
  };
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const Setting here = {{kPlace, place}};
    for (const Most& most : {Most{-18.0f, -46, -70, -95, -110}, Most{-6.0f, -38, -50, -72, -88}, Most{0.0f, -32, -36, -55, -70}}) {
      for (float hz : {60.0f, 200.0f, 1000.0f}) {
        const std::vector<float> y = tone(here, hz, most.level).left;
        const double h[4] = {harmonic(y, hz, 2), harmonic(y, hz, 3), harmonic(y, hz, 5), harmonic(y, hz, 7)};
        say("place %g, %g Hz at %g dBFS: harmonics 2, 3, 5, 7 at %.0f, %.0f, %.0f, %.0f dB", place, hz, most.level, h[0], h[1], h[2], h[3]);
        EXPECT(h[0] < most.second && h[1] < most.third && h[2] < most.fifth && h[3] < most.seventh, label);
        EXPECT(most.level < -10.0f || (h[2] < h[1] - (most.level < -1.0f ? 25.0 : 15.0) && h[3] < h[1] - 28.0), "the orders fall away");
      }
    }
    start(here);
    std::vector<float> two = sine(5000.0f, 1.2f, kRate, 0.5f);
    const std::vector<float> other = sine(6000.0f, 1.2f, kRate, 0.5f);
    for (size_t i = 0; i < two.size(); ++i) two[i] += other[i];
    const std::vector<float> y = run(desk, two).left;
    const double by = tone_level(y, 5000.0, kRate, kSettled), difference = db(tone_level(y, 1000.0, kRate, kSettled) / by);
    const double third = db(std::max(tone_level(y, 4000.0, kRate, kSettled), tone_level(y, 7000.0, kRate, kSettled)) / by);
    say("place %g, 5 and 6 kHz at full level: 1 kHz at %.0f dB, 4 and 7 at %.0f", place, difference, third);
    EXPECT(difference < -44.0 && third < -42.0, label);
    double high[3];
    const double low[3] = {dirt(here, -18.0f, &high[0]), dirt(here, -12.0f, &high[1]), dirt(here, -8.0f, &high[2])};
    say("place %g, a chord at -18, -12, -8 dBFS: dirt %.1f, %.1f, %.1f dB, over 3 kHz %.0f, %.0f, %.0f", place, low[0], low[1], low[2],
        high[0], high[1], high[2]);
    EXPECT(low[0] < -46.0 && low[1] < -38.0 && low[2] < -30.0 && high[0] < -66.0 && high[1] < -58.0 && high[2] < -50.0, label);
  }
  for (float hz : {5003.0f, 9001.0f, 13007.0f}) {
    double folded = 0.0;
    const Stereo top = tone({{kPlace, 2.0f}}, hz, 0.0f);
    for (int n = 2; n < 40; ++n) {
      double f = std::fmod(n * static_cast<double>(hz), kRate);
      if (f > 0.5 * kRate) f = kRate - f;
      if (n * hz > 0.5 * kRate && f > 30.0 && f < 20000.0 && std::fabs(f - hz) > 100.0) folded = std::max(folded, tone_level(top.left, f, kRate, kSettled));
    }
    say("%g Hz at 0 dBFS folds back %.0f dB", hz, db(folded));
    EXPECT(db(folded) < -80.0, label);
  }
  // Run hot it bends more, step by step.
  double last = -200.0;
  for (float drive : {-12.0f, -4.0f, 4.0f, 11.0f, 18.0f}) {
    const double third = harmonic(tone({{kPlace, 1.0f}, {kGain, drive}, {kHold, 0.2f}}, 150.0f, -10.0f).left, 150.0, 3);
    say("gain %g: third harmonic %.1f dB at -10 dBFS", drive, third);
    EXPECT(third > last + 2.0 && third < -20.0, label);
    last = third;
  }
}

// --- one mixer of many ------------------------------------------------------------------------

void test_places() {
  const std::vector<float> music = band_plays(3.0f, -8.0f);
  double swell[3], kept[3];
  for (int place = 0; place < 3; ++place) {
    const Setting here = {{kPlace, static_cast<float>(place)}};
    swell[place] = db(tone_level(tone(here, 72.0f, -12.0f).left, 72.0, kRate, kSettled)) + 12.0;
    start(here);
    kept[place] = db(rms(run(desk, music).left) / rms(music));
  }
  say("10 dB over home a channel, a group and the sum bring a mix down %.1f, %.1f and %.1f dB", kept[0], kept[1], kept[2]);
  EXPECT(std::fabs(kept[0]) < 3.0 && kept[2] < kept[1] - 0.5 && kept[2] > -4.0, label);
  say("a bass note 6 dB over home swells by %.1f, %.1f and %.1f dB", swell[0], swell[1], swell[2]);
  EXPECT(swell[0] > 0.6 && swell[1] > swell[0] + 0.5 && swell[2] < 3.5, label);
  start({{kPlace, 2.0f}});
  const Stereo sum = run(desk, sine(1000.0f, 1.0f, kRate, 0.1f), silence(1.0f, kRate));
  const double leak = db(tone_level(sum.right, 1000.0, kRate, kSettled) / tone_level(sum.left, 1000.0, kRate, kSettled));
  say("the sum leaks %.1f dB at 1 kHz", leak);
  EXPECT(leak < -55.0 && leak > -75.0, label);
  // A deep bass puts nothing on a voice where the lows have their own pair.
  double worst[2];
  for (int place : {0, 2}) {
    std::vector<float> x = sine(50.0f, 1.6f, kRate, 0.5f);
    const std::vector<float> voice = sine(900.0f, 1.6f, kRate, 0.2f);
    for (size_t i = 0; i < x.size(); ++i) x[i] += voice[i];
    start({{kPlace, static_cast<float>(place)}, {kHold, 0.0f}});
    const std::vector<float> y = run(desk, x).left;
    worst[place / 2] = db(std::max(tone_level(y, 800.0, kRate, kSettled), tone_level(y, 1000.0, kRate, kSettled)) / tone_level(y, 900.0, kRate, kSettled));
  }
  say("a bass at -6 dBFS puts %.0f dB beside a voice in a channel, %.0f in the sum", worst[0], worst[1]);
  EXPECT(worst[1] < worst[0] - 6.0 && worst[0] < -44.0, label);
}

void test_strips() {
  const std::vector<float> x = noise(1.0f, kRate, 0.1f);
  double lowest = 100.0, highest = -100.0;
  for (int strip = 1; strip <= 32; ++strip) {
    start({{kStrip, static_cast<float>(strip)}});
    const double level = db(rms(run(desk, x).left, 4800) / rms(x, 4800));
    lowest = std::min(lowest, level);
    highest = std::max(highest, level);
  }
  say("the 32 strips lie %.2f dB apart at home", highest - lowest);
  EXPECT(highest - lowest > 0.15 && highest - lowest < 0.32, label);
  const auto strip_of = [&](float strip) {
    start({{kStrip, strip}, {kGain, 12.0f}, {kLows, -0.6f}});
    return run(desk, x);
  };
  const Stereo seven = strip_of(7.0f), again = strip_of(7.0f), eight = strip_of(8.0f);
  EXPECT(seven.left == again.left && seven.right == again.right, "a number is the same strip every time");
  double off = 0.0;
  for (size_t i = 4800; i < x.size(); ++i) off += std::pow(static_cast<double>(seven.left[i]) - eight.left[i], 2);
  off = db(std::sqrt(off / (x.size() - 4800)) / rms(seven.left, 4800));
  say("strips 7 and 8 differ by %.0f dB on the same sound", off);
  EXPECT(off > -60.0 && off < -20.0 && seven.left != seven.right, label);

  // Eight strips and their sum against a plain sum of the same eight.
  for (float level : {-32.0f, -12.0f}) {
    std::vector<float> plain(48000, 0.0f), desked(48000, 0.0f);
    for (int voice = 0; voice < 8; ++voice) {
      std::vector<float> part = sine(110.0f * (1.0f + 0.5f * voice), 1.0f, kRate, gain(level));
      for (size_t i = 0; i < part.size(); ++i) part[i] *= 0.6f + 0.4f * static_cast<float>(std::sin(i * 0.0005 * (1.0 + voice)));
      start({{kStrip, voice + 1.0f}});
      const Stereo out = run(desk, part);
      for (size_t i = 0; i < part.size(); ++i) plain[i] += part[i], desked[i] += out.left[i];
    }
    start({{kPlace, 2.0f}});
    const Stereo sum = run(desk, desked);
    const double kept = db(rms(sum.left, 9600) / rms(plain, 9600)), top = db(peak(sum.left, 9600) / peak(plain, 9600));
    say("eight strips at %g dBFS and their sum: %+.2f dB, peaks %+.2f dB", level, kept, top);
    EXPECT(level < -20.0f ? std::fabs(kept) < 0.5 : (kept < -1.0 && kept > -7.0 && top < kept + 1.0), label);
  }
}

void test_hiss() {
  start({});
  run(desk, sine(200.0f, 0.5f, kRate, 0.1f));
  EXPECT(edge(render(desk, 1.0f, kRate).left, 24000, 48000) < 1.0e-7, "at none there is no hiss");
  double last = -200.0;
  for (float hiss : {0.25f, 0.5f, 1.0f}) {
    start({{kHiss, hiss}, {kStrip, 3.0f}});
    run(desk, sine(200.0f, 0.5f, kRate, 0.1f));
    const Stereo after = render(desk, 5.6f, kRate);
    const double level = db(rms(after.left, 24000, 60000));
    say("hiss %g: %.0f dBFS behind the sound", hiss, level);
    EXPECT(level > last + 6.0 && level < -55.0, label);
    EXPECT(peak(after.left, 250000) == 0.0 && peak(after.right, 250000) == 0.0, "and then the mixer is silent");
    EXPECT(std::fabs(correlation(after.left, after.right, 24000, 60000)) < 0.05, "each side hisses by itself");
    last = level;
  }
}

// --- nothing wrong -----------------------------------------------------------------------------

void test_blocks_and_sleep() {
  // Sound, a silence with knobs turned in it, sound: at gaps round the time it
  // falls asleep and long after.
  const auto play = [&](int block, float gap) {
    start({{kPlace, 2.0f}, {kHold, 1.0f}, {kHiss, 0.5f}, {kLows, 0.5f}, {kSweep, 0.3f}, {kGain, 12.0f}, {kPush, 6.0f}});
    rng_state() = 0x55AA77u;
    const auto whole = [](float seconds) { return static_cast<float>(std::ceil(seconds * kRate / 2048.0f) * 2048.0f / kRate) + 1.0e-6f; };
    Stereo out = run(desk, noise(whole(0.5f), kRate, 0.5f), block);
    out = concat(out, run(desk, silence(whole(gap), kRate), block));
    desk.set_param(kLows, -0.5f);
    desk.set_param(kSweep, -0.4f);
    desk.set_param(kPlace, 1.0f);
    return concat(out, run(desk, noise(whole(0.5f), kRate, 0.5f), block));
  };
  for (float gap : {1.9f, 5.1f, 9.0f}) {
    const Stereo usual = play(128, gap);
    for (int block : {1, 2048}) {
      const Stereo other = play(block, gap);
      double worst = 0.0;
      for (size_t i = 0; i < usual.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(other.left[i]) - usual.left[i]));
      say("blocks of %d against 128, across %g s of silence: %g apart", block, gap, worst);
      EXPECT(worst < 2.0e-5, label);
    }
  }
  start({{kGain, 18.0f}, {kPush, 12.0f}, {kPlace, 2.0f}, {kSweep, 0.5f}, {kSweepPeak, 1.0f}});
  run(desk, noise(0.5f, kRate, 1.0f));
  render(desk, 2.6f, kRate);
  const Stereo asleep = render(desk, 0.5f, kRate);
  EXPECT(peak(asleep.left) == 0.0 && peak(asleep.right) == 0.0, "2.6 s after the sound the output is exactly zero");
  for (int i = -1; i < 8; ++i) EXPECT(desk.meter(i) == 0.0f, "asleep the meters rest");
  // The balance stands where the next sound will find it.
  const auto& rest = club_mixer_dsp::Crowd::kPlaces[2];
  const float at_rest[4] = {rest.lows, rest.low_middle, rest.middle, rest.highs};
  for (int i = 0; i < 4; ++i) EXPECT(std::fabs(desk.meter(8 + i) - (circuit_alone ? 0.0f : at_rest[i])) < 0.02f, "and so does the balance of the sum");
}

void test_rates() {
  for (float rate : {44100.0f, 96000.0f}) {
    for (float place : {0.0f, 2.0f}) {
      const Setting hot = {{kPlace, place}, {kLows, 0.6f}, {kMiddle, -0.4f}, {kHighs, 0.4f}, {kSweep, 0.2f}};
      double apart = 0.0;
      for (float hz : {60.0f, 220.0f, 1500.0f, 5000.0f, 10000.0f}) {
        const double a = db(tone_level(tone(hot, hz, -8.0f, 1.2f, rate).left, hz, rate, static_cast<size_t>(0.6f * rate)));
        const double b = db(tone_level(tone(hot, hz, -8.0f).left, hz, kRate, 28800));
        apart = std::max(apart, std::fabs(a - b));
      }
      say("at %g Hz, place %g, nothing is more than %.2f dB from 48 kHz", rate, place, apart);
      EXPECT(apart < 0.5, label);
    }
  }
}

void test_bad_input() {
  const Setting hot = {{kPlace, 1.0f}, {kGain, 18.0f}, {kPush, 12.0f}, {kLows, 1.0f}, {kSweep, 0.5f}, {kSweepPeak, 1.0f}};
  start(hot);
  std::vector<float> x = sine(200.0f, 0.5f, kRate, 0.3f);
  x[5000] = std::nanf(""), x[6000] = INFINITY, x[6001] = -INFINITY, x[7000] = 1.0e30f, x[7001] = -1.0e30f;
  for (size_t i = 8000; i < 8200; ++i) x[i] = i % 2 ? 1.0e9f : -1.0e9f;
  const Stereo y = run(desk, x);
  say("after numbers that are none the peak is %.1f", peak(y.left));
  EXPECT(finite(y.left) && finite(y.right) && peak(y.left) < 40.0, label);
  run(desk, silence(12.0f, kRate));
  const Stereo again = run(desk, sine(200.0f, 1.0f, kRate, 0.1f)), fresh = tone(hot, 200.0f, -20.0f, 1.0f);
  EXPECT(std::fabs(rms(again.left, 24000) / rms(fresh.left, 24000) - 1.0) < 0.01, "and nothing of it stays behind");
}

void test_cost() {
  const std::vector<float> left = band_plays(4.0f, -10.0f);
  std::vector<float> right = left;
  std::rotate(right.begin(), right.begin() + 77, right.end());
  const Setting all = {{kLows, 0.4f}, {kMiddle, -0.3f}, {kHighs, 0.4f}, {kSweep, 0.3f}, {kHiss, 0.5f}};
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const double plain = 100.0 * cpu_seconds({{kPlace, place}}, left, right) / 4.0;
    const double full = 100.0 * cpu_seconds(with(all, {{kPlace, place}}), left, right) / 4.0;
    say("place %g costs %.2f %% of real time, with every part switched on %.2f %% (native)", place, plain, full);
    EXPECT(full < 6.0, label);
  }
}

// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<ClubMixer, club_mixer_dsp::Crowd> whole(desk, "club-mixer", kPlace, kGain, 8);
  whole.keeps_its_promises();
  whole.hisses_by_itself(kStrip, kHiss, 1.0f);
  // A crowd: lows and top stand up and the middle steps back between them.
  const double low = whole.turned(2, 40.0f, -18.0f), middle = whole.turned(2, 1200.0f, -18.0f), top = whole.turned(2, 12000.0f, -18.0f);
  say("the sum has %+.2f dB at 40 Hz, %+.2f at 1.2 kHz and %+.2f at 12 kHz", low, middle, top);
  EXPECT(low - middle > 1.2 && top - middle > 1.2, label);
  const double mono = whole.wider(2, 40.0f);
  say("its lows are nearly the same on both sides: %+.2f dB of what tells them apart", mono);
  EXPECT(mono < -2.5, label);
  // And it packs: a group presses what is loud and lets go before the next kick.
  const double soft = whole.turned(1, 700.0f, -30.0f), loud = whole.turned(1, 700.0f, 0.0f);
  say("a group has a soft tone at %+.2f dB and a loud one at %+.2f", soft, loud);
  EXPECT(soft - loud > 3.0 && soft - loud < 8.0, label);
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "club-mixer";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 4.0f;
  spec.max_peak = 40.0f;  // its rail, under 5 dB given back and 12 dB of Output
  check_effect(desk, spec, kRate);
  test_flat();
  test_none();
  test_isolator();
  test_sweep();
  test_smooth();
  test_lean();
  test_character();
  test_parts_hold();
  test_hold_in_time();
  test_booth();
  test_push();
  test_stroke();
  test_clicks();
  test_hands();
  test_places();
  test_strips();
  test_hiss();
  test_blocks_and_sleep();
  test_rates();
  test_bad_input();

  circuit_alone = false;
  test_none();
  test_clicks();
  test_hands();
  test_hiss();
  test_blocks_and_sleep();
  test_rates();
  test_bad_input();
  test_the_whole_desk();
  test_cost();
  return finish("club-mixer");
}
