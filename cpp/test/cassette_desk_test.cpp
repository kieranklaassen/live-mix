// Cassette Desk: that its band is narrow and warm, its pitch never still and
// its noise reduction off by as much as it says, that it crunches only when it
// is asked to, and that nothing in it clicks, drifts or runs away.

#include "../devices/cassette-desk/cassette_desk.h"
#include "cassette_desk_test_input.h"
#include "cassette_desk_test_sound.h"
#include "desk_test_whole.h"
#include "support/test_kit.h"

using namespace livemix;
using namespace livemix::cassette_desk;
using namespace testkit;
using namespace cassette_desk_test;

namespace {

// --- at rest -----------------------------------------------------------------------------------

void test_band() {
  // The sum has no tape and is flat. A channel and a group are not, and that
  // is what they are for: a hill in the lows, and the top going from 12 kHz on.
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const Setting here = still({{kPlace, place}});
    const double middle = response(here, 1000.0f);
    double lowest = 100.0, highest = -100.0;
    for (float hz : {40.0f, 60.0f, 90.0f, 120.0f, 400.0f, 1000.0f, 3000.0f, 8000.0f, 12000.0f, 15000.0f}) {
      const double level = response(here, hz);
      if (hz < 11000.0f || place > 1.5f) lowest = std::min(lowest, level), highest = std::max(highest, level);
    }
    say("place %g at home level: %+.2f dB at 1 kHz, %+.2f to %+.2f from 40 Hz", place, middle, lowest, highest);
    EXPECT(std::fabs(middle) < 0.5, label);
    EXPECT(place > 1.5f ? highest - lowest < 0.33 : lowest > middle - 1.0 && highest < middle + 2.5, label);
  }
  for (float speed : {0.0f, 1.0f}) {
    const Setting here = still({{kSpeed, speed}});
    const float hill = speed < 0.5f ? 45.0f : 90.0f, top = speed < 0.5f ? 8100.0f : 15000.0f;
    const double middle = response(here, 700.0f), bump = response(here, hill) - middle, under = response(here, 20.0f) - middle;
    const double at_top = response(here, top) - middle;
    say("speed %g: %+.1f dB at %g Hz, %+.1f at 20 Hz, %+.1f at %g Hz", speed, bump, hill, under, at_top, top);
    EXPECT(bump > 1.2 && bump < 3.2 && under < -3.0, label);
    EXPECT_NEAR(at_top, -3.0, 0.8, label);
  }
  // A whole mix of many sounds keeps its level at home.
  const std::vector<float> many = many_sounds(-18.0f);
  for (float place : {0.0f, 1.0f, 2.0f}) {
    start({{kPlace, place}});
    const double kept = db(rms(run(desk, many).left, 4800) / rms(many, 4800));
    say("place %g: many sounds at home level leave %+.2f dB louder", place, kept);
    EXPECT(std::fabs(kept) < 0.5, label);
  }
}

void test_none() {
  // Amount at none: the input kLatency samples late, bit for bit, wherever,
  // however hot and however worn, but for the equaliser.
  const std::vector<float> x = noise(0.5f, kRate, 0.7f);
  for (float place : {0.0f, 1.0f, 2.0f}) {
    start({{kPlace, place}, {kAmount, 0.0f}, {kGain, 30.0f}, {kTape, kOn}, {kBreathing, 1.0f}, {kWow, 1.0f}, {kWear, 1.0f}, {kBounces, 4.0f},
           {kLeak, 1.0f}, {kHiss, 1.0f}, {kStrip, 9.0f}});
    const Stereo y = run(desk, x);
    double worst = 0.0;
    for (size_t i = CassetteDesk::kLatency; i < x.size(); ++i)
      worst = std::max(worst, std::fabs(static_cast<double>(y.left[i]) - x[i - CassetteDesk::kLatency]));
    say("amount at none, place %g: off by %g", place, worst);
    EXPECT(worst == 0.0, label);
  }
  const Setting eq = {{kAmount, 0.0f}, {kLow, 9.0f}, {kHigh, 8.0f}};
  EXPECT(response(eq, 40.0f) > 6.0 && response(eq, 16000.0f) > 5.0, "with no desk the equaliser still works");
}

// --- what bends --------------------------------------------------------------------------------

// Smooth: the orders fall away, the top is not bent, and on many notes at
// once next to nothing is added, at every place as the desk stands at first.
void test_smooth() {
  struct Most {
    float level;
    double second, third, fifth, seventh;
  };
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const Setting here = still({{kPlace, place}});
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
    const Stereo top = tone(still(), hz, 0.0f);
    for (int n = 2; n < 40; ++n) {
      double f = std::fmod(n * static_cast<double>(hz), kRate);
      if (f > 0.5 * kRate) f = kRate - f;
      if (n * hz > 0.5 * kRate && f > 30.0 && f < 20000.0) folded = std::max(folded, tone_level(top.left, f, kRate, kSettled));
    }
    say("%g Hz at 0 dBFS folds back %.0f dB", hz, db(folded));
    EXPECT(db(folded) < -80.0, label);
  }
}

// The crunch: none at first, and then in even steps to a rail that is nearer
// on one side.
void test_crunch() {
  double before = -200.0, steepest = 0.0, last = 0.0;
  for (float drive = 0.0f; drive <= 30.0f; drive += 3.0f) {
    const std::vector<float> y = tone(still({{kGain, drive}}), 300.0f, -12.0f).left;
    last = harmonic(y, 300.0, 3);
    const double second = harmonic(y, 300.0, 2), fifth = harmonic(y, 300.0, 5);
    say("gain %g on a tone at -12 dBFS: harmonics 2, 3, 5 at %.0f, %.0f, %.0f dB, level %+.1f dB", drive, second, last, fifth,
        db(rms(y, kSettled)) + 15.01);
    if (before > -199.0) steepest = std::max(steepest, last - before);
    EXPECT(fifth < last - 5.0, "the orders fall away at every gain");
    before = last;
  }
  say("each 3 dB of gain adds %.1f dB of third harmonic at the most, and at the top it stands at %.0f dB", steepest, last);
  EXPECT(steepest < 11.0 && last > -20.0 && last < -8.0, label);
  EXPECT(harmonic(tone(still({{kGain, 21.0f}}), 300.0f, -12.0f).left, 300.0, 2) > -26.0, "driven, it stops sooner to one side");
  // Highs ride over the crunch.
  const double low = harmonic(tone(still({{kGain, 18.0f}}), 300.0f, -12.0f).left, 300.0, 3);
  const double high = harmonic(tone(still({{kGain, 18.0f}}), 5000.0f, -12.0f).left, 5000.0, 3);
  say("at gain 18 the third harmonic of 300 Hz is at %.0f dB, that of 5 kHz at %.0f", low, high);
  EXPECT(high < low - 15.0, label);
  // Gain changes the sound and not how loud a piece of music is.
  const std::vector<float> many = many_sounds(-18.0f);
  double lowest = 100.0, highest = -100.0;
  for (float drive : {0.0f, 6.0f, 12.0f, 18.0f, 24.0f, 30.0f}) {
    start({{kGain, drive}});
    const double level = db(rms(run(desk, many).left, 4800) / rms(many, 4800));
    lowest = std::min(lowest, level), highest = std::max(highest, level);
  }
  say("gain 0 to 30 leaves many sounds %+.1f to %+.1f dB louder", lowest, highest);
  EXPECT(lowest > -1.5 && highest < 1.5, label);
}

// Loud is held down as a whole, and comes back.
void test_hold() {
  double before = -100.0;
  for (float level = -24.0f; level <= 7.0f; level += 6.0f) {
    const double out = db(rms(tone(still(), 220.0f, level).left, kSettled)) + 3.01;
    if (before > -99.0) {
      const double now = (out - before) / 6.0;
      say("from %g to %g dBFS the output rises by %.2f of it", level - 6.0f, level, now);
      EXPECT(now > 0.3 && now < 1.06, label);
    }
    before = out;
  }
  const std::vector<float> x = stroke(-26.0f, 0.0f);
  start(still({{kBreathing, 0.0f}}));
  const std::vector<float> y = run(desk, x).left;
  const double rest = at(y, x, -30.0);
  say("a stroke at full level: %+.1f dB at once, %+.1f after 100 ms; after it %+.1f, and %+.1f at 0.9 s", at(y, x, 1.0) - rest, at(y, x, 100.0) - rest,
      at(y, x, 430.0) - rest, at(y, x, 1300.0) - rest);
  EXPECT(at(y, x, 100.0) - rest < -1.5 && at(y, x, 1.0) > at(y, x, 100.0) + 0.8 && at(y, x, 430.0) - rest < -0.8, label);
  EXPECT(std::fabs(at(y, x, 1300.0) - rest) < 0.2, "and it is back whole");
}

// The figure this desk is known by: loud highs are gone and quiet ones not,
// while the middle stays.
void test_highs() {
  for (float speed : {1.0f, 0.0f}) {
    const Setting here = still({{kSpeed, speed}});
    const float hz = speed > 0.5f ? 10000.0f : 6000.0f;
    const double quiet = response(here, hz, -30.0f), loud = response(here, hz, -4.0f), middle = response(here, 800.0f, -4.0f);
    say("speed %g: %g Hz at %+.1f dB when quiet and %+.1f at -4 dBFS, where 800 Hz is at %+.1f", speed, hz, quiet, loud, middle);
    EXPECT(quiet - loud > 1.7 && loud < middle - 1.5, label);
  }
}

// --- the deck ----------------------------------------------------------------------------------

void test_pitch() {
  const std::vector<float> x = sine(3000.0f, 12.0f, kRate, 0.1f);
  const auto wander = [&](const Setting& setting) {
    start(setting);
    return pitch(run(desk, x).left, 3000.0);
  };
  double last = -1.0;
  for (float wow : {0.0f, 0.3f, 0.6f, 1.0f}) {
    const std::vector<double> cents = wander({{kWow, wow}, {kWear, 0.0f}});
    double middle = 0.0;
    for (size_t i = 20; i < cents.size(); ++i) middle += cents[i] / (cents.size() - 20);
    say("wow %g: the pitch goes %.2f cents to either side, about %+.3f", wow, most(cents), middle);
    EXPECT(most(cents) > last * 1.5 && std::fabs(middle) < 0.35, label);
    if (wow == 0.0f) EXPECT(most(cents) < 0.02, "with none it stands still");
    if (wow == 0.3f) EXPECT(most(cents) > 0.8 && most(cents) < 4.0, "as it stands at first it is never still and never sour");
    last = most(cents);
  }
  EXPECT(last > 6.0 && last < 20.0, "at full it is seasick");
  const double slow = most(wander({{kWow, 0.7f}, {kSpeed, 0.0f}, {kWear, 0.0f}})), fast = most(wander({{kWow, 0.7f}, {kWear, 0.0f}}));
  say("wow 0.7: %.1f cents at the slow speed, %.1f at the fast", slow, fast);
  EXPECT(slow > 1.4 * fast, label);
  // It never comes round again: no second of it is like another.
  const std::vector<double> long_one = wander({{kWow, 0.6f}, {kWear, 0.0f}});
  double nearest = 1.0e9;
  for (size_t shift = 100; shift + 320 < long_one.size(); ++shift) {
    double off = 0.0;
    for (size_t i = 0; i < 300; ++i) off += std::pow(long_one[20 + i] - long_one[20 + i + shift], 2) / 300.0;
    nearest = std::min(nearest, std::sqrt(off));
  }
  say("any 3 s of it are at least %.2f cents from any other", nearest);
  EXPECT(nearest > 0.4, label);
  // Four strips on one cassette move as one, and the fifth is on another.
  const auto strip = [&](float number) { return wander({{kStrip, number}, {kWow, 0.6f}, {kWear, 0.0f}}); };
  const std::vector<double> one = strip(1.0f), four = strip(4.0f), five = strip(5.0f);
  say("strips 1 and 4 are %.3f cents apart at the most, 1 and 5 %.2f", apart(one, four), apart(one, five));
  EXPECT(apart(one, four) < 0.02 && apart(one, five) > 2.0, label);
}

void test_wear() {
  // Moments in which the tape comes off the head, in half a minute.
  double last = -1.0;
  const std::vector<float> x = sine(6000.0f, 30.0f, kRate, 0.05f);
  for (float wear : {0.0f, 0.2f, 0.6f, 1.0f}) {
    start({{kWear, wear}, {kWow, 0.0f}});
    const std::vector<float> y = run(desk, x).left;
    std::vector<double> levels;
    for (size_t from = 9600; from + 240 <= y.size(); from += 240) levels.push_back(db(rms(y, from, from + 240)));
    std::vector<double> sorted = levels;
    std::sort(sorted.begin(), sorted.end());
    const double usual = sorted[sorted.size() * 4 / 5];
    int dips = 0;
    double deepest = 0.0;
    bool down = false;
    for (double level : levels) {
      if (!down && level < usual - 1.0) ++dips, down = true;
      if (level > usual - 0.5) down = false;
      deepest = std::min(deepest, level - usual);
    }
    say("wear %g: %d dips in 30 s, the deepest %.1f dB at 6 kHz, which stands at %.1f dB", wear, dips, deepest, usual - db(0.05 * 0.70711));
    EXPECT(wear == 0.0f ? dips == 0 : dips > last && deepest < -1.0, label);
    last = dips;
  }
  EXPECT(last > 15 && last < 120, "a worn out tape has a flaw every second or so and not a rattle of them");
  EXPECT(response({{kWear, 1.0f}, {kWow, 0.0f}}, 8000.0f) < response(still(), 8000.0f) - 4.0, "it lies off the head and is dull");
  // Left and right lean against each other.
  start({{kWear, 1.0f}, {kWow, 0.0f}, {kSpeed, 0.0f}});
  const Stereo y = run(desk, sine(3000.0f, 8.0f, kRate, 0.1f));
  double least = 10.0, furthest = -10.0;
  for (size_t from = 24000; from + 4800 < y.left.size(); from += 4800) {
    const double turn = std::remainder(tone_phase(y.left, 3000.0, kRate, from, from + 4800) - tone_phase(y.right, 3000.0, kRate, from, from + 4800), 2.0 * kPi);
    least = std::min(least, turn), furthest = std::max(furthest, turn);
  }
  const double drift = (furthest - least) / (2.0 * kPi * 3000.0) * 1.0e6;
  say("a worn slow tape: left and right drift over %.0f microseconds", drift);
  EXPECT(drift > 25.0 && drift < 150.0, label);
}

void test_bounces() {
  double top = 100.0, low = -100.0, swing = 0.0, noise_level = -200.0;
  for (float bounces : {0.0f, 1.0f, 2.0f, 3.0f, 4.0f}) {
    const Setting here = still({{kBounces, bounces}});
    const double middle = response(here, 700.0f), high = response(here, 12000.0f) - middle, bump = response(here, 90.0f) - middle;
    start({{kBounces, bounces}, {kWow, 0.5f}, {kWear, 0.0f}});
    const double wide = most(pitch(run(desk, sine(3000.0f, 8.0f, kRate, 0.1f)).left, 3000.0));
    start({{kBounces, bounces}, {kHiss, 1.0f}, {kWear, 0.0f}});
    run(desk, sine(100.0f, 0.5f, kRate, 0.12f));
    const std::vector<float> y = run(desk, sine(100.0f, 1.0f, kRate, 0.12f)).left;
    const double hiss = db(rms([&] {
      std::vector<float> rest(y);
      double was = 0.0, held = 0.0;
      for (float& v : rest) {
        const double now = v;
        held = 0.8 * (held + now - was), was = now;
        v = static_cast<float>(held);
      }
      return rest;
    }(), 4800));
    say("%g bounces: 12 kHz %+.1f dB, 90 Hz %+.1f dB, pitch %.1f cents, hiss %.1f dB", bounces, high, bump, wide, hiss);
    EXPECT(high < top - 1.0 && bump > low + 0.1 && wide > swing * 1.05 && hiss > noise_level + 0.2, label);
    top = high, low = bump, swing = wide, noise_level = hiss;
  }
  EXPECT(top < -11.0 && low < 5.5, "after four the top is gone and the lows are not a boom");
}

// --- the noise reduction -----------------------------------------------------------------------

void test_breathing() {
  const std::vector<float> x = stroke(-44.0f, -9.0f);
  double lifted = -1.0, front = -100.0, quiet = 100.0;
  for (float amount : {0.0f, 0.25f, 0.6f, 1.0f}) {
    start(still({{kBreathing, amount}}));
    const std::vector<float> y = run(desk, x).left;
    const double before = at(y, x, -50.0), first = at(y, x, 3.0) - at(y, x, 150.0), after = at(y, x, 500.0) - before;
    say("breathing %g: what is quiet %+.1f dB, a stroke's front %+.1f over its body, and 0.1 s behind it %+.1f", amount, before, first, after);
    EXPECT(after > lifted + 0.2 && first > front - 0.05 && before < quiet, label);
    lifted = after, front = first, quiet = before;
  }
  EXPECT(lifted > 6.0 && lifted < 18.0, "at full what follows a stroke is lifted plainly and sinks back");
  EXPECT(front > 1.5 && front < 6.0, "the front of a stroke comes through and stands out a little");
  // Dull when it is wrong: the highs of what is quiet go first.
  const auto tilt = [&](float amount) {
    return response(still({{kBreathing, amount}}), 8000.0f, -46.0f) - response(still({{kBreathing, amount}}), 500.0f, -46.0f);
  };
  say("quiet highs against the quiet middle: %+.1f dB with no breathing, %+.1f at full", tilt(0.0f), tilt(1.0f));
  EXPECT(tilt(1.0f) < tilt(0.0f) - 3.0, label);
  // The highs' own opening shuts between two strokes of a cymbal, whatever
  // the bass does: a faint 9 kHz under a loud 80 Hz, against the same after a
  // loud 9 kHz.
  const auto faint = [&](float amount) {
    std::vector<float> both = sine(80.0f, 1.2f, kRate, 0.3f);
    const std::vector<float> high = sine(9000.0f, 1.2f, kRate, 0.003f);
    for (size_t i = 0; i < both.size(); ++i) both[i] += high[i];
    start(still({{kBreathing, amount}}));
    return db(tone_level(run(desk, both).left, 9000.0, kRate, kSettled) / 0.003);
  };
  say("a faint 9 kHz over a loud bass: %+.1f dB with no breathing, %+.1f as it stands at first, %+.1f at full", faint(0.0f), faint(0.2f), faint(1.0f));
  EXPECT(faint(1.0f) < faint(0.0f) - 5.0 && faint(0.2f) < faint(0.0f) - 0.3, label);
  // The hiss stands up behind a stroke and lies down again.
  for (float amount : {0.0f, 1.0f}) {
    start(still({{kBreathing, amount}, {kHiss, 1.0f}}));
    const Stereo y = run(desk, stroke(-60.0f, -9.0f, 100.0f, 3.0f));
    std::vector<float> high(y.left);
    double low[3] = {};
    for (float& v : high) {
      double now = v;
      for (double& state : low) state += 0.23 * (now - state), now -= state;
      v = static_cast<float>(now);
    }
    const auto level = [&](double from) { return db(rms(high, static_cast<size_t>(from * kRate), static_cast<size_t>((from + 0.05) * kRate))); };
    say("breathing %g: the hiss at %.0f dB before a stroke, %.0f in it, %.0f 0.15 s behind it and %.0f after 1.7 s", amount, level(0.7),
        level(1.1), level(1.35), level(2.9));
    EXPECT(level(1.1) > level(0.7) + 9.0 && level(2.9) < level(1.1) - 9.0, label);
    EXPECT(amount == 0.0f ? level(1.35) < level(1.1) - 7.0 : level(1.35) > level(1.1) - 6.0, "it breathes when the reduction is off");
  }
}

void test_leak() {
  double last = -200.0;
  for (float leak : {0.0f, 0.15f, 0.5f, 1.0f}) {
    start(still({{kLeak, leak}, {kBreathing, 0.0f}}));
    const Stereo y = run(desk, sine(1000.0f, 1.0f, kRate, 0.1f), silence(1.0f, kRate));
    const double across = db(tone_level(y.right, 1000.0, kRate, kSettled) / tone_level(y.left, 1000.0, kRate, kSettled));
    start(still({{kLeak, leak}, {kBreathing, 0.0f}}));
    const Stereo z = run(desk, sine(8000.0f, 1.0f, kRate, 0.1f), silence(1.0f, kRate));
    const double high = db(tone_level(z.right, 8000.0, kRate, kSettled) / tone_level(z.left, 8000.0, kRate, kSettled));
    say("leak %g: the empty side hears %.0f dB at 1 kHz and %.0f at 8", leak, across, high);
    EXPECT(leak == 0.0f ? across < -110.0 : across > last + 8.0 && high > across + 1.0, label);
    if (leak == 0.15f) EXPECT(across < -35.0, "as it stands at first nothing is lost of the picture");
    last = across;
  }
}

// --- where it stands ---------------------------------------------------------------------------

void test_sum() {
  // In the sum the tape stands still: nothing of it is there, bit for bit.
  const std::vector<float> x = noise(1.0f, kRate, 0.3f);
  const auto play = [&](const Setting& setting) {
    start(with({{kPlace, 2.0f}}, setting));
    return run(desk, x);
  };
  const Setting tape = {{kSpeed, 0.0f}, {kBreathing, 1.0f}, {kWow, 1.0f}, {kWear, 1.0f}, {kBounces, 4.0f}};
  EXPECT(play({}).left == play(tape).left, "in the sum the tape is off");
  EXPECT(play({}).left == play({{kTape, kOff}}).left, "and that is what By place says");
  EXPECT(play({{kTape, kOn}}).left != play({}).left, "until Tape puts it on");
  const double through = response(still({{kPlace, 2.0f}, {kTape, kOn}, {kBounces, 4.0f}}), 12000.0f);
  const double without = response(still({{kPlace, 0.0f}, {kTape, kOff}, {kBounces, 4.0f}}), 12000.0f);
  say("12 kHz: a sum on tape %+.1f dB, a channel off it %+.1f", through, without);
  EXPECT(through < -8.0 && without > -0.3, label);
  // One supply for both sides: a loud left takes the right down with it.
  start({{kPlace, 2.0f}});
  std::vector<float> loud = sine(300.0f, 2.5f, kRate, 0.02f), soft = sine(700.0f, 2.5f, kRate, 0.02f);
  for (size_t i = 48000; i < 72000; ++i) loud[i] *= 50.0f;
  const Stereo y = run(desk, loud, soft);
  const auto right = [&](size_t from) { return db(tone_level(y.right, 700.0, kRate, from, from + 4800)); };
  const double before = right(40000);
  say("a full left side takes the right down by %.2f dB, 0.1 s later by %.2f, 1 s later by %.2f", before - right(66000), before - right(76800),
      before - right(112000));
  EXPECT(before - right(66000) > 0.3 && before - right(76800) > 0.15 && before - right(112000) < 0.08, label);
}

void test_equaliser() {
  for (float up : {10.0f, -10.0f}) {
    const Setting low = {{kAmount, 0.0f}, {kLow, up}}, high = {{kAmount, 0.0f}, {kHigh, up}};
    say("%+g dB: low %+.1f at 30 Hz, %+.1f at 100 and %+.1f at 1 kHz; high %+.1f at 18 kHz, %+.1f at 10 and %+.1f at 1", up,
        response(low, 30.0f), response(low, 100.0f), response(low, 1000.0f), response(high, 18000.0f), response(high, 10000.0f),
        response(high, 1000.0f));
    const float sign = up > 0.0f ? 1.0f : -1.0f;
    EXPECT(sign * response(low, 30.0f) > 7.5 && std::fabs(response(low, 1000.0f)) < 0.5, label);
    EXPECT_NEAR(sign * response(low, 100.0f), 5.0, 0.6, label);
    EXPECT(sign * response(high, 18000.0f) > 6.0 && std::fabs(response(high, 1000.0f)) < 0.5, label);
    EXPECT_NEAR(sign * response(high, 10000.0f), 5.0, 0.6, label);
  }
}

void test_strips() {
  const std::vector<float> x = noise(1.0f, kRate, 0.1f);
  double lowest = 100.0, highest = -100.0;
  for (int strip = 1; strip <= 32; ++strip) {
    const double level = response(still({{kStrip, static_cast<float>(strip)}}), 500.0f, -24.0f);
    lowest = std::min(lowest, level);
    highest = std::max(highest, level);
  }
  say("the 32 strips lie %.2f dB apart", highest - lowest);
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
  EXPECT(off > -60.0 && off < -15.0, label);
  EXPECT(seven.left != seven.right, "the two sides of a strip are not one");
  const double edge_of = response(still({{kStrip, 5.0f}, {kSpeed, 0.0f}}), 8000.0f), inside = response(still({{kStrip, 6.0f}, {kSpeed, 0.0f}}), 8000.0f);
  say("8 kHz at the edge of a slow tape %+.2f dB, inside it %+.2f", edge_of, inside);
  EXPECT(edge_of < inside, label);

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
    EXPECT(level < -20.0f ? std::fabs(kept) < 1.2 : (kept < -0.8 && kept > -8.0 && top < kept + 0.5), label);
  }
}

void test_hiss() {
  start({{kHiss, 0.0f}});
  run(desk, sine(200.0f, 0.5f, kRate, 0.1f));
  EXPECT(edge(render(desk, 1.0f, kRate).left, 24000, 48000) < 1.0e-7, "at none there is no hiss");
  double last = -200.0;
  for (float hiss : {0.25f, 0.5f, 1.0f}) {
    start({{kHiss, hiss}, {kTape, kOff}, {kStrip, 3.0f}});
    run(desk, sine(200.0f, 0.5f, kRate, 0.1f));
    const Stereo after = render(desk, 5.8f, kRate);
    const double level = db(rms(after.left, 24000, 60000));
    say("hiss %g: %.0f dBFS behind the sound", hiss, level);
    EXPECT(level > last + 6.0 && level < -45.0, label);
    EXPECT(peak(after.left, 146000) < 1.0e-7, "3 s after the sound the hiss is gone");
    EXPECT(peak(after.left, 260000) == 0.0 && peak(after.right, 260000) == 0.0, "and then the desk is silent");
    EXPECT(std::fabs(correlation(after.left, after.right, 24000, 60000)) < 0.05, "each side hisses by itself");
    last = level;
  }
  // Two strips do not hiss alike, or a desk of forty would hiss as one.
  const auto alone = [&](float strip) {
    start({{kHiss, 1.0f}, {kTape, kOff}, {kStrip, strip}});
    run(desk, sine(200.0f, 0.2f, kRate, 0.1f));
    return render(desk, 1.0f, kRate).left;
  };
  EXPECT(std::fabs(correlation(alone(3.0f), alone(4.0f), 12000, 48000)) < 0.05, "each strip hisses by itself");
}

// --- nothing wrong -----------------------------------------------------------------------------

void test_blocks_and_sleep() {
  // Sound, a silence long enough to sleep in with knobs turned in it, sound.
  const auto play = [&](int block) {
    start({{kPlace, 1.0f}, {kBreathing, 1.0f}, {kWow, 1.0f}, {kWear, 1.0f}, {kHiss, 0.5f}, {kHigh, 6.0f}, {kLow, 6.0f}, {kGain, 12.0f}});
    rng_state() = 0x55AA77u;
    Stereo out = run(desk, noise(0.5f, kRate, 0.5f), block);
    out = concat(out, run(desk, silence(5.76f, kRate), block));
    desk.set_param(kHigh, -6.0f);
    desk.set_param(kPlace, 0.0f);
    desk.set_param(kStrip, 6.0f);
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
  start({{kGain, 30.0f}, {kBreathing, 1.0f}, {kWow, 1.0f}, {kWear, 1.0f}, {kBounces, 4.0f}});
  run(desk, noise(0.5f, kRate, 1.0f));
  render(desk, 2.5f, kRate);
  const Stereo asleep = render(desk, 0.5f, kRate);
  EXPECT(peak(asleep.left) == 0.0 && peak(asleep.right) == 0.0, "2.5 s after the sound the output is exactly zero");
  for (int index = 0; index < 6; ++index) EXPECT(desk.meter(index) == 0.0f, "asleep the meters rest");
}

void test_rates() {
  for (float rate : {44100.0f, 96000.0f}) {
    for (float place : {0.0f, 2.0f}) {
      const Setting hot = still({{kPlace, place}, {kHigh, 4.0f}, {kLow, 4.0f}});
      double off = 0.0;
      for (float hz : {60.0f, 220.0f, 5000.0f, 10000.0f}) {
        const double here = response(hot, hz, -8.0f, rate), usual = response(hot, hz, -8.0f);
        off = std::max(off, std::fabs(here - usual));
      }
      const double third = harmonic(tone(still({{kPlace, place}, {kGain, 15.0f}}), 220.0f, -8.0f, 1.2f, rate).left, 220.0, 3, rate);
      const double usual_third = harmonic(tone(still({{kPlace, place}, {kGain, 15.0f}}), 220.0f, -8.0f).left, 220.0, 3);
      const std::vector<float> x = stroke(-30.0f, -3.0f, 500.0f, 2.4f, rate), x48 = stroke(-30.0f, -3.0f);
      start(still({{kPlace, place}, {kBreathing, 0.6f}}), rate);
      const std::vector<float> y = run(desk, x).left;
      start(still({{kPlace, place}, {kBreathing, 0.6f}}));
      const std::vector<float> y48 = run(desk, x48).left;
      double back = 0.0;
      for (double ms : {60.0, 200.0, 450.0, 600.0}) back = std::max(back, std::fabs(at(y, x, ms, rate) - at(y48, x48, ms)));
      say("at %g Hz, place %g: tones within %.2f dB of 48 kHz, a third harmonic within %.2f, strokes within %.2f", rate, place, off,
          std::fabs(third - usual_third), back);
      EXPECT(off < 0.35 && std::fabs(third - usual_third) < 0.5 && back < 0.4, label);
    }
    start({{kWow, 0.6f}, {kWear, 0.0f}}, rate);
    const double here = most(pitch(run(desk, sine(3000.0f, 8.0f, rate, 0.1f)).left, 3000.0, rate));
    start({{kWow, 0.6f}, {kWear, 0.0f}});
    const double usual = most(pitch(run(desk, sine(3000.0f, 8.0f, kRate, 0.1f)).left, 3000.0));
    say("at %g Hz the pitch goes %.2f cents, at 48 kHz %.2f", rate, here, usual);
    EXPECT(std::fabs(here / usual - 1.0) < 0.12, label);
  }
}

void test_bad_input() {
  const Setting hot = {{kPlace, 1.0f}, {kGain, 30.0f}, {kHigh, 10.0f}, {kLow, 10.0f}, {kWow, 0.0f}, {kWear, 0.0f}};
  start(hot);
  std::vector<float> x = sine(200.0f, 0.5f, kRate, 0.3f);
  x[5000] = std::nanf(""), x[6000] = INFINITY, x[6001] = -INFINITY, x[7000] = 1.0e30f, x[7001] = -1.0e30f;
  for (size_t i = 8000; i < 8200; ++i) x[i] = i % 2 ? 1.0e9f : -1.0e9f;
  const Stereo y = run(desk, x);
  say("after numbers that are none the peak is %.1f", peak(y.left));
  EXPECT(finite(y.left) && finite(y.right) && peak(y.left) < 60.0, label);
  run(desk, silence(3.0f, kRate));
  const Stereo again = run(desk, sine(200.0f, 1.0f, kRate, 0.1f)), fresh = tone(hot, 200.0f, -20.0f, 1.0f);
  EXPECT_NEAR(db(rms(again.left, 24000) / rms(fresh.left, 24000)), 0.0, 0.05, "and nothing of them is left");
}

void test_cost() {
  const std::vector<float> left = noise(2.0f, kRate, 0.4f), right = noise(2.0f, kRate, 0.4f);
  const Setting full = {{kLow, 5.0f}, {kHigh, 4.0f}, {kHiss, 0.5f}, {kBounces, 2.0f}, {kTape, kOn}};
  for (float place : {0.0f, 1.0f, 2.0f}) {
    const double rest = cpu_seconds({{kPlace, place}}, left, right) / 2.0;
    const double all = cpu_seconds(with(full, {{kPlace, place}}), left, right) / 2.0;
    say("place %g costs %.2f %% of real time, %.2f %% with everything on (native)", place, 100.0 * rest, 100.0 * all);
    EXPECT(all < 0.05, label);
  }
}

// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<CassetteDesk, cassette_desk_dsp::SmallBox> whole(desk, "cassette-desk", kPlace, kGain, 6, {{kWow, 0.0f}, {kWear, 0.0f}, {kBreathing, 0.0f}});
  whole.keeps_its_promises();
  whole.hisses_by_itself(kStrip, kHiss, 1.0f);
  // A small box: the middle in front, the sides near each other, a slow needle.
  const double low = whole.turned(2, 45.0f, -18.0f), middle = whole.turned(2, 1500.0f, -18.0f);
  say("the sum has its middle at %+.2f dB and its lows at %+.2f", middle, low);
  EXPECT(middle - low > 2.0, label);
  for (int place = 0; place < 3; ++place) {
    const double apart = whole.wider(place, 1500.0f);
    say("place %d has the sides %.2f dB nearer", place, -apart);
    EXPECT(apart < (place == 2 ? -2.0 : place == 1 ? -0.8 : -0.2) && apart > -4.0, label);
  }
  const auto [front, later] = whole.step(1, 700.0f, -4.0f, 1.0f);
  const auto [same, sooner] = whole.step(1, 700.0f, -4.0f, 0.06f);
  say("a loud passage in a group is leaned on slowly: %+.2f dB after 60 ms, %+.2f after a second", sooner, later);
  EXPECT(sooner > later + 0.8 && front == same, label);
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "cassette-desk", spec.num_params = kNumParams;
  spec.mins = kParamMin, spec.maxs = kParamMax, spec.defaults = kParamDefault;
  spec.tail_seconds = 3.0f;
  // Output is 12 dB up, Low and High 10 each, over rails at 1.7: 21 at most.
  spec.max_peak = 21.0f;
  check_effect(desk, spec, 48000.0f);
  for (const auto test : {test_band, test_none, test_smooth, test_crunch, test_corners, test_letting_go, test_hold, test_highs, test_pitch, test_wear, test_bounces,
                          test_breathing, test_leak, test_sum, test_equaliser, test_strips, test_hiss, test_clicks, test_blocks_and_sleep,
                          test_rates, test_bad_input})
    test();
  circuit_alone = false;
  for (const auto test : {test_none, test_hiss, test_clicks, test_blocks_and_sleep, test_rates, test_bad_input, test_the_whole_desk, test_cost})
    test();
  report_cost("cassette-desk", 2.0f, kRate, [&] {
    start({});
    run(desk, sine(220.0f, 2.0f, kRate, 0.4f));
  });
  return finish("cassette-desk");
}
