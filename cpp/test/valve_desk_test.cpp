// Valve Desk: that it is warm by the law it says, takes peaks down softly and
// lets them come back slowly, that its equaliser does what a passive one
// does, and that nothing in it clicks, drifts or runs away.

#include "../devices/valve-desk/valve_desk.h"
#include "support/test_kit.h"
#include "valve_desk_test_sound.h"

using namespace livemix;
using namespace livemix::valve_desk;
using namespace testkit;
using namespace valve_desk_test;

namespace {

// --- at rest -----------------------------------------------------------------------------------

void test_flat() {
  for (float place : {0.0f, 1.0f, 2.0f}) {
    double lowest = 100.0, highest = -100.0;
    for (float hz : {40.0f, 60.0f, 120.0f, 400.0f, 1000.0f, 3000.0f, 8000.0f, 12000.0f, 15000.0f}) {
      const double level = db(tone_level(tone({{kPlace, place}}, hz, -18.0f, 0.9f).left, hz, kRate, kSettled)) + 18.0;
      lowest = std::min(lowest, level);
      highest = std::max(highest, level);
    }
    say("place %g at home level from 40 Hz to 15 kHz: %+.2f to %+.2f dB", place, lowest, highest);
    EXPECT(lowest > -0.5 && highest < 0.5, label);
    EXPECT(highest - lowest < 0.33, "three desks in a row stay within 1 dB of flat");
  }
  // A side that is silent gets only what the adding stage leaks, and a
  // channel has none.
  start({{kPlace, 0.0f}, {kGain, 12.0f}});
  const Stereo one = run(desk, sine(1000.0f, 0.5f, kRate, 0.5f), silence(0.5f, kRate));
  EXPECT(peak(one.right) == 0.0, "a channel leaks nothing across");
  start({{kPlace, 2.0f}});
  const Stereo sum = run(desk, sine(1000.0f, 1.0f, kRate, 0.2f), silence(1.0f, kRate));
  const double leak = db(tone_level(sum.right, 1000.0, kRate, kSettled) / tone_level(sum.left, 1000.0, kRate, kSettled));
  say("the sum leaks %.1f dB at 1 kHz", leak);
  EXPECT(leak < -55.0 && leak > -70.0, label);
}

void test_none() {
  // Amount at none: the input 31 samples late, bit for bit, wherever and
  // however hot, but for the equaliser.
  const std::vector<float> x = noise(0.5f, kRate, 0.7f);
  for (float place : {0.0f, 1.0f, 2.0f}) {
    start({{kPlace, place}, {kAmount, 0.0f}, {kGain, 18.0f}, {kSoften, 1.0f}, {kSag, 1.0f}, {kGlow, 1.0f}, {kHiss, 1.0f}, {kStrip, 9.0f}});
    const Stereo y = run(desk, x);
    double worst = 0.0;
    for (size_t i = ValveDesk::kLatency; i < x.size(); ++i)
      worst = std::max(worst, std::fabs(static_cast<double>(y.left[i]) - x[i - ValveDesk::kLatency]));
    say("amount at none, place %g: off by %g", place, worst);
    EXPECT(worst == 0.0, label);
  }
  const Setting eq = {{kAmount, 0.0f}, {kLowBoost, 9.0f}, {kAir, 8.0f}};
  EXPECT(response(eq, 30.0f) > 6.0 && response(eq, 12000.0f) > 7.0, "with no desk the equaliser still works");
}

// --- the valves --------------------------------------------------------------------------------

// Smooth: the orders fall away, the top is not bent, and on many notes at
// once next to nothing is added, at every place as the desk stands at first.
void test_smooth() {
  struct Most {
    float level;
    double second, third, fifth, seventh;
  };
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const Setting here = {{kPlace, place}};
    for (const Most& most : {Most{-18.0f, -46, -70, -95, -110}, Most{-6.0f, -38, -50, -72, -88}, Most{0.0f, -32, -36, -55, -70}}) {
      const std::vector<float> y = tone(here, 1000.0f, most.level).left;
      const double h[4] = {harmonic(y, 1000.0, 2), harmonic(y, 1000.0, 3), harmonic(y, 1000.0, 5), harmonic(y, 1000.0, 7)};
      say("place %g, 1 kHz at %g dBFS: harmonics 2, 3, 5, 7 at %.0f, %.0f, %.0f, %.0f dB", place, most.level, h[0], h[1], h[2], h[3]);
      EXPECT(h[0] < most.second && h[1] < most.third && h[2] < most.fifth && h[3] < most.seventh, label);
    }
    start(here);
    std::vector<float> two = sine(5000.0f, 1.2f, kRate, 0.5f);
    const std::vector<float> other = sine(6000.0f, 1.2f, kRate, 0.5f);
    for (size_t i = 0; i < two.size(); ++i) two[i] += other[i];
    const std::vector<float> y = run(desk, two).left;
    const double by = tone_level(y, 5000.0, kRate, kSettled);
    const double difference = db(tone_level(y, 1000.0, kRate, kSettled) / by);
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
    const Stereo top = tone({}, hz, 0.0f);
    for (int n = 2; n < 40; ++n) {
      double f = std::fmod(n * static_cast<double>(hz), kRate);
      if (f > 0.5 * kRate) f = kRate - f;
      if (n * hz > 0.5 * kRate && f > 30.0 && f < 20000.0) folded = std::max(folded, tone_level(top.left, f, kRate, kSettled));
    }
    say("%g Hz at 0 dBFS folds back %.0f dB", hz, db(folded));
    EXPECT(db(folded) < -80.0, label);
  }
}

void test_warmth() {
  // The second harmonic rises with the level, evenly, and leads the third.
  const Setting still = {{kSoften, 0.0f}, {kSag, 0.0f}, {kGlow, 0.6f}};
  for (float place : {0.0f, 1.0f, 2.0f}) {
    double last = 0.0, least = 100.0, most = 0.0, lead = 100.0;
    for (float level : {-30.0f, -24.0f, -18.0f, -12.0f, -6.0f}) {
      const Stereo y = tone(with(still, {{kPlace, place}}), 220.0f, level);
      const double second = harmonic(y.left, 220.0, 2), third = harmonic(y.left, 220.0, 3);
      if (last != 0.0) least = std::min(least, second - last), most = std::max(most, second - last);
      lead = std::min(lead, second - third);
      last = second;
    }
    say("place %g: each 6 dB of level adds %.1f to %.1f dB of second harmonic, %.0f dB over the third at the least", place, least, most, lead);
    EXPECT(least > 3.5 && most < 7.5 && lead > 9.0, label);
  }
  // Glow is how much of it there is.
  double last = -200.0;
  for (float glow : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const double second = harmonic(tone({{kGlow, glow}}, 220.0f, -12.0f).left, 220.0, 2);
    say("glow %g: second harmonic %.1f dB at -12 dBFS", glow, second);
    EXPECT(second > last + 2.0, label);
    last = second;
  }
  EXPECT(last > -40.0, "glow at full is over 1 % of the octave 6 dB over home");
  // The octave is a thing of the lows and the low middle.
  const double low = harmonic(tone({{kGlow, 1.0f}}, 150.0f, -12.0f).left, 150.0, 2);
  const double high = harmonic(tone({{kGlow, 1.0f}}, 6000.0f, -12.0f).left, 6000.0, 2);
  say("the octave over 150 Hz is at %.0f dB, over 6 kHz at %.0f", low, high);
  EXPECT(high < low - 12.0, label);
  // The iron adds to the lows, only where there is iron and when it is worked.
  const Setting pushed = {{kPlace, 2.0f}, {kGain, 14.0f}, {kSoften, 0.0f}, {kSag, 0.0f}};
  const double deep = harmonic(tone(pushed, 40.0f, -8.0f, 2.0f).left, 40.0, 3);
  const double mid = harmonic(tone(pushed, 400.0f, -8.0f).left, 400.0, 3);
  const double channel = harmonic(tone(with(pushed, {{kPlace, 0.0f}}), 40.0f, -8.0f, 2.0f).left, 40.0, 3);
  say("third harmonic of a pushed sum: %.1f dB at 40 Hz, %.1f at 400 (a channel at 40 Hz: %.1f)", deep, mid, channel);
  EXPECT(deep > mid + 4.0, label);
}

// --- leaning back ------------------------------------------------------------------------------

void test_softening() {
  // All of it up to a little over home, and from there about half of what goes
  // in, never nothing.
  double before = -100.0;
  for (float level = -24.0f; level <= 13.0f; level += 6.0f) {
    const double out = db(rms(tone({{kSoften, 0.6f}}, 220.0f, level).left, kSettled)) + 3.01;
    if (before > -99.0) {
      const double now = (out - before) / 6.0;
      say("from %g to %g dBFS the output rises by %.2f of it", level - 6.0f, level, now);
      EXPECT(now > 0.15 && now < (level < -11.0f ? 1.01 : 0.6), label);
    }
    before = out;
  }
  double last = -1.0;
  for (float soften : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    tone({{kSoften, soften}}, 220.0f, 0.0f);
    say("soften %g holds a full tone %.1f dB down", soften, desk.meter(0));
    EXPECT(desk.meter(0) > last + 0.5f, label);
    last = desk.meter(0);
  }
  EXPECT(last > 7.0 && last < 14.0, "soften at full is 7 to 14 dB");

  // The figure this desk is known by: after a loud burst what follows is
  // held down and comes back over tenths of a second.
  for (float place : {0.0f, 2.0f}) {
    const Return back = after_burst({{kPlace, place}}, 0.3f);
    say("place %g, after 0.3 s at 0 dBFS a tone at -20 is %.1f dB down at 20 ms, %.1f at 120, %.1f at 400, %.1f at 1500", place,
        back.at20, back.at120, back.at400, back.at1500);
    EXPECT(back.at20 < -2.0 && back.at120 < -1.5 && back.at120 > back.at20 + 0.3, label);
    EXPECT(back.at400 > 0.6 * back.at20 && back.at1500 > -0.5, "and it comes back whole");
  }
}

// One stroke, struck at full level out of nothing, and its body.
void test_stroke() {
  std::vector<float> x = silence(1.0f, kRate);
  for (size_t i = 4800; i < x.size(); ++i) {
    const double t = static_cast<double>(i - 4800) / kRate;
    x[i] = static_cast<float>(1.4 * std::exp(-t / 0.12) * std::sin(2.0 * kPi * 180.0 * t));
  }
  const auto part = [&](const std::vector<float>& y, double from, double to) {
    const size_t late = &y == &x ? 0 : ValveDesk::kLatency;
    return db(rms(y, 4800 + late + static_cast<size_t>(from * kRate), 4800 + late + static_cast<size_t>(to * kRate)));
  };
  for (float place : {0.0f, 2.0f}) {
    start({{kPlace, place}, {kGain, 6.0f}});
    const Stereo y = run(desk, x);
    const double front = part(y.left, 0.0, 0.005) - part(x, 0.0, 0.005), body = part(y.left, 0.03, 0.1) - part(x, 0.03, 0.1);
    const double top = db(peak(y.left)) - db(peak(x));
    say("place %g: a stroke's peak %.1f dB, its first 5 ms %.1f dB, its body %.1f dB", place, top, front, body);
    EXPECT(top < -1.0 && front < -0.4 && body < front && body > -8.0, label);
  }
}

void test_supply() {
  // One supply for both sides: a loud left pulls a quiet right down with it,
  // by the same amount, at the sum by twice what it is in a channel.
  double give[3] = {};
  for (int place : {0, 2}) {
    start({{kPlace, static_cast<float>(place)}, {kSoften, 0.0f}, {kSag, 0.5f}});
    std::vector<float> loud = sine(300.0f, 2.5f, kRate, 0.02f), quiet = sine(700.0f, 2.5f, kRate, 0.02f);
    for (size_t i = 48000; i < 72000; ++i) loud[i] *= 100.0f;
    const Stereo y = run(desk, loud, quiet);
    const auto right = [&](size_t from) { return db(tone_level(y.right, 700.0, kRate, from, from + 4800)); };
    const double before = right(40000);
    give[place] = before - right(66000);
    say("place %d: a full left side pulls the right down by %.2f dB, 0.1 s later by %.2f, 1 s later by %.2f", place, give[place],
        before - right(76800), before - right(112000));
    EXPECT(before - right(76800) < 0.95 * give[place] && before - right(76800) > 0.3 * give[place] && before - right(112000) < 0.12, label);
  }
  EXPECT(give[2] > 1.2 && give[2] < 1.7, "the whole mix leans by up to 1.5 dB with Sag in the middle");
  EXPECT_NEAR(give[0] / give[2], 0.5, 0.12, "a channel leans half as far");
}

// --- the equaliser -----------------------------------------------------------------------------

void test_lows() {
  const float at[3] = {30.0f, 60.0f, 100.0f};
  for (int choice = 0; choice < 3; ++choice) {
    const Setting here = {{kLowAt, static_cast<float>(choice)}, {kAmount, 0.0f}};
    const float hz = at[choice];
    const Setting up = with(here, {{kLowBoost, 14.0f}}), down = with(here, {{kLowCut, 14.0f}});
    const double boost = response(up, hz), cut = response(down, hz);
    say("at %g Hz the full boost is %+.1f dB and the full cut %+.1f", hz, boost, cut);
    EXPECT(boost > 9.5 && boost < 13.0 && cut < -12.0 && cut > -14.1, label);
    EXPECT(response(up, 20.0f * hz) < 1.0, "the boost is over well before the middle");
    // Both at once: weight underneath, a dip over it, and level again.
    const Setting both = with(here, {{kLowBoost, 12.0f}, {kLowCut, 8.0f}});
    const double under = response(both, 0.7f * hz), over = response(both, 6.0f * hz), far = response(both, 60.0f * hz);
    say("boost 12 and cut 8 at %g Hz: %+.1f dB under it, %+.1f at six times it, %+.1f far over", hz, under, over, far);
    EXPECT(under > 3.0 && over < -2.0 && std::fabs(far) < 0.5, label);
    // What is wanted cannot be had from one of them: the two in decibels add
    // up to something else.
    const double apart = response(with(here, {{kLowBoost, 12.0f}}), 0.7f * hz) + response(with(here, {{kLowCut, 8.0f}}), 0.7f * hz);
    EXPECT(under > apart + 1.0, "the two hang in one divider: the boost holds its own against the cut");
  }
}

void test_air() {
  const float at[3] = {8000.0f, 12000.0f, 16000.0f};
  for (int choice = 0; choice < 3; ++choice) {
    const Setting here = {{kAirAt, static_cast<float>(choice)}, {kAmount, 0.0f}};
    const double lift = response(with(here, {{kAir, 10.0f}}), at[choice]);
    const double narrow = response(with(here, {{kAir, 10.0f}, {kAirWidth, 0.0f}}), at[choice] * 0.4f);
    const double broad = response(with(here, {{kAir, 10.0f}, {kAirWidth, 1.0f}}), at[choice] * 0.4f);
    const double closed = response(with(here, {{kAir, -10.0f}}), at[choice]), shut = response(with(here, {{kAir, -10.0f}}), 20000.0f);
    say("air at %g Hz: %+.1f dB there, at 0.4 of it %+.1f narrow and %+.1f broad; closed %+.1f and %+.1f at 20 kHz", at[choice], lift, narrow,
        broad, closed, shut);
    EXPECT_NEAR(lift, 10.0, 0.4, "air reads in dB");
    EXPECT(narrow < 2.0 && broad > narrow + 3.0 && closed < -3.0 && shut < closed, label);
  }
  // Open without edge: what the air lifts is rounded once it is loud, and a
  // loud moment takes the highs down further than the middle.
  const Setting open = {{kAir, 10.0f}, {kAirAt, 1.0f}, {kSoften, 0.6f}};
  const double soft = db(tone_level(tone(open, 12000.0f, -30.0f).left, 12000.0, kRate, kSettled)) + 30.0;
  const double loud = db(tone_level(tone(open, 12000.0f, -6.0f).left, 12000.0, kRate, kSettled)) + 6.0;
  say("12 kHz under 10 dB of air: %+.1f dB when quiet, %+.1f when loud", soft, loud);
  EXPECT(soft - loud > 3.0, label);
  const double middle = after_burst({{kSoften, 0.6f}, {kSag, 0.0f}}, 0.3f, 1000.0f).at20;
  const double high = after_burst({{kSoften, 0.6f}, {kSag, 0.0f}}, 0.3f, 12000.0f).at20;
  say("just after a loud burst 1 kHz is %.1f dB down and 12 kHz %.1f", middle, high);
  EXPECT(high < middle - 0.5, label);
}

// --- one desk of many --------------------------------------------------------------------------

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
  EXPECT(highest - lowest > 0.15 && highest - lowest < 0.31, label);
  const auto strip_of = [&](float strip) {
    start({{kStrip, strip}, {kGain, 12.0f}});
    return run(desk, x);
  };
  const Stereo seven = strip_of(7.0f), again = strip_of(7.0f), eight = strip_of(8.0f);
  EXPECT(seven.left == again.left && seven.right == again.right, "a number is the same strip every time");
  double off = 0.0;
  for (size_t i = 4800; i < x.size(); ++i) off += std::pow(static_cast<double>(seven.left[i]) - eight.left[i], 2);
  off = db(std::sqrt(off / (x.size() - 4800)) / rms(seven.left, 4800));
  say("strips 7 and 8 differ by %.0f dB on the same sound", off);
  EXPECT(off > -60.0 && off < -20.0, label);
  EXPECT(seven.left != seven.right, "the two sides of a strip are not one");

  // Eight strips and their sum against a plain sum of the same eight: the
  // same level at home, held together when it is pushed.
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
    EXPECT(level < -20.0f ? std::fabs(kept) < 0.9 : (kept < -1.5 && kept > -8.0 && top < kept + 0.5), label);
  }
}

void test_hiss() {
  start({{kHiss, 0.0f}});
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
    EXPECT(peak(after.left, 145000) < 1.0e-7, "3 s after the sound the hiss is gone");
    EXPECT(peak(after.left, 250000) == 0.0 && peak(after.right, 250000) == 0.0, "and then the desk is silent");
    EXPECT(std::fabs(correlation(after.left, after.right, 24000, 60000)) < 0.05, "each side hisses by itself");
    last = level;
  }
}

// --- nothing wrong -----------------------------------------------------------------------------

// Every knob thrown from end to end and back while a low tone sounds, against
// the same tone with the knob standing at either end.
void test_clicks() {
  const std::vector<float> x = sine(110.0f, 1.0f, kRate, 0.35f);
  const Setting busy = {{kLowBoost, 5.0f}, {kLowCut, 4.0f}, {kAir, 5.0f}, {kGain, 4.0f}};
  double worst = -200.0;
  for (int id = 0; id < kNumParams; ++id) {
    const float ends[2] = {kParamMin[id], kParamMax[id]};
    double still = 0.0;
    for (float value : ends) {
      start(with(busy, {{id, value}}));
      still = std::max(still, edge(run(desk, x).left, 24000, 48000));
    }
    start(with(busy, {{id, ends[0]}}));
    Stereo y = run(desk, std::vector<float>(x.begin(), x.begin() + 24000));
    for (int part = 0; part < 4; ++part) {
      desk.set_param(id, ends[1 - part % 2]);
      const auto from = x.begin() + 24000 + part * 6000;
      y = concat(y, run(desk, std::vector<float>(from, from + 6000)));
    }
    const double moved = edge(y.left, 24000, 48000);
    const double over = db(std::max(moved - still, 1.0e-9));
    worst = std::max(worst, over);
    std::snprintf(label, sizeof label, "control %d thrown end to end: %.0f dBFS over 5 kHz, %.0f standing still", id, db(moved), db(still));
    EXPECT(over < -58.0, label);
  }
  say("of %d controls thrown end to end the loudest adds %.0f dBFS over 5 kHz", static_cast<int>(kNumParams), worst);
}

void test_blocks_and_sleep() {
  // Sound, a silence long enough to sleep in with knobs turned in it, sound.
  const auto play = [&](int block) {
    start({{kPlace, 1.0f}, {kSoften, 1.0f}, {kRecovery, 1.5f}, {kSag, 1.0f}, {kHiss, 0.5f}, {kAir, 6.0f}, {kLowBoost, 6.0f}, {kGain, 12.0f}});
    rng_state() = 0x55AA77u;
    Stereo out = run(desk, noise(0.5f, kRate, 0.5f), block);
    out = concat(out, run(desk, silence(5.76f, kRate), block));
    desk.set_param(kAir, -6.0f);
    desk.set_param(kPlace, 2.0f);
    return concat(out, run(desk, noise(0.5f, kRate, 0.5f), block));
  };
  const Stereo usual = play(128);
  for (int block : {1, 2048}) {
    const Stereo other = play(block);
    double worst = 0.0;
    for (size_t i = 0; i < usual.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(other.left[i]) - usual.left[i]));
    say("blocks of %d against 128, across a sleep: %g apart", block, worst);
    EXPECT(worst < 2.0e-5, label);
  }
  start({{kGain, 18.0f}, {kSoften, 1.0f}, {kSag, 1.0f}, {kPlace, 2.0f}});
  run(desk, noise(0.5f, kRate, 1.0f));
  render(desk, 2.5f, kRate);
  const Stereo asleep = render(desk, 0.5f, kRate);
  EXPECT(peak(asleep.left) == 0.0 && peak(asleep.right) == 0.0, "2.5 s after the sound the output is exactly zero");
  EXPECT(desk.meter(0) == 0.0f && desk.meter(1) == 0.0f, "asleep the meters rest");
}

void test_rates() {
  for (float rate : {44100.0f, 96000.0f}) {
    for (float place : {0.0f, 2.0f}) {
      const Setting hot = {{kPlace, place}, {kAir, 6.0f}, {kLowBoost, 6.0f}, {kLowCut, 3.0f}};
      double apart = 0.0;
      for (float hz : {60.0f, 220.0f, 5000.0f, 12000.0f}) {
        const Stereo here = tone(hot, hz, -8.0f, 1.2f, rate), usual = tone(hot, hz, -8.0f);
        const double a = db(tone_level(here.left, hz, rate, kSettled)), b = db(tone_level(usual.left, hz, kRate, kSettled));
        apart = std::max(apart, std::fabs(a - b));
        if (hz == 220.0f) apart = std::max(apart, 0.2 * std::fabs(harmonic(here.left, hz, 2, rate) - harmonic(usual.left, hz, 2)));
      }
      const Return here = after_burst({{kPlace, place}}, 0.3f, 1000.0f, rate), usual = after_burst({{kPlace, place}}, 0.3f);
      apart = std::max({apart, std::fabs(here.at20 - usual.at20), std::fabs(here.at400 - usual.at400)});
      say("at %g Hz, place %g, nothing is more than %.2f dB from 48 kHz", rate, place, apart);
      EXPECT(apart < 0.3, label);
    }
  }
}

void test_bad_input() {
  const Setting hot = {{kPlace, 1.0f}, {kGain, 18.0f}, {kAir, 12.0f}, {kLowBoost, 14.0f}};
  start(hot);
  std::vector<float> x = sine(200.0f, 0.5f, kRate, 0.3f);
  x[5000] = std::nanf(""), x[6000] = INFINITY, x[6001] = -INFINITY, x[7000] = 1.0e30f, x[7001] = -1.0e30f;
  for (size_t i = 8000; i < 8200; ++i) x[i] = i % 2 ? 1.0e9f : -1.0e9f;
  const Stereo y = run(desk, x);
  say("after numbers that are none the peak is %.1f", peak(y.left));
  EXPECT(finite(y.left) && finite(y.right) && peak(y.left) < 40.0, label);
  run(desk, silence(3.0f, kRate));
  const Stereo again = run(desk, sine(200.0f, 1.0f, kRate, 0.1f)), fresh = tone(hot, 200.0f, -20.0f, 1.0f);
  EXPECT_NEAR(db(rms(again.left, 24000) / rms(fresh.left, 24000)), 0.0, 0.05, "and nothing of them is left");
}

void test_cost() {
  const std::vector<float> left = noise(2.0f, kRate, 0.4f), right = noise(2.0f, kRate, 0.4f);
  const Setting full = {{kLowBoost, 5.0f}, {kLowCut, 4.0f}, {kAir, 5.0f}, {kHiss, 0.5f}};
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const double rest = cpu_seconds({{kPlace, place}}, left, right) / 2.0;
    const double all = cpu_seconds(with(full, {{kPlace, place}}), left, right) / 2.0;
    say("place %g costs %.2f %% of real time, %.2f %% with everything on (native)", place, 100.0 * rest, 100.0 * all);
    EXPECT(all < 0.05, label);
  }
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "valve-desk", spec.num_params = kNumParams;
  spec.mins = kParamMin, spec.maxs = kParamMax, spec.defaults = kParamDefault;
  spec.tail_seconds = 3.0f;
  spec.max_peak = 16.0f;  // the output knob alone goes up to 24 dB
  check_effect(desk, spec, 48000.0f);
  for (const auto test : {test_flat, test_none, test_smooth, test_warmth, test_softening, test_stroke, test_supply, test_lows, test_air,
                          test_strips, test_hiss, test_clicks, test_blocks_and_sleep, test_rates, test_bad_input, test_cost})
    test();
  report_cost("valve-desk", 2.0f, kRate, [&] {
    start({});
    run(desk, sine(220.0f, 2.0f, kRate, 0.4f));
  });
  return finish("valve-desk");
}
