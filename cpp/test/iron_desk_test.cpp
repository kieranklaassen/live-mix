// Iron Desk: a strip, a group or the sum of a desk of class A transistors
// between two pieces of iron. What it promises, measured: lows bloom and hold
// their note as the level rises, the middle comes forward when it is pushed,
// strokes are rounded and never hard, and its equaliser can be turned far.

#include "desk_test_whole.h"
#include "iron_desk_measure.h"
#include "iron_desk_smooth.h"
#include "iron_desk_test_live.h"
#include "iron_desk_tone.h"

using namespace iron_desk_test;

namespace {

#define SAY(...) (std::snprintf(label, sizeof label, __VA_ARGS__), label)

constexpr float kPitches[] = {40.0f, 60.0f, 100.0f, 300.0f, 1000.0f, 3000.0f, 8000.0f, 12000.0f, 15000.0f};

// --- a wire, and home ----------------------------------------------------------------------------

void test_none_is_a_wire() {
  const Stereo x = mix(0.0f);
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through(x, {{kPlace, place}, {kAmount, 0}, {kGain, 7}, {kStrip, 9}, {kIron, 1}});
    double off = 0.0;
    for (size_t i = kLate; i < y.size(); ++i) {
      off = std::max(off, std::fabs(static_cast<double>(y.left[i]) - x.left[i - kLate]));
      off = std::max(off, std::fabs(static_cast<double>(y.right[i]) - x.right[i - kLate]));
    }
    EXPECT(db(off) < -120.0, SAY("%s at no amount is the input 31 samples late (off by %.1f dB)", place_name(place), db(off)));
  }
}

void test_flat_at_home() {
  double row[sizeof kPitches / sizeof *kPitches] = {};
  const float strips[3] = {7, 19, 1};
  for (int place = 0; place < 3; ++place) {
    const double middle = gain_at(400.0f, -18.0f, {{kPlace, place}, {kStrip, strips[place]}});
    int at = 0;
    for (float hz : kPitches) {
      const double off = gain_at(hz, -18.0f, {{kPlace, place}, {kStrip, strips[place]}}) - middle;
      row[at++] += off;
      EXPECT(std::fabs(off) < 0.5, SAY("%s is flat within 0.5 dB at home: %.2f dB at %.0f Hz", place_name(place), off, hz));
    }
  }
  double worst = 0.0;
  for (double off : row) worst = std::max(worst, std::fabs(off));
  std::printf("three desks in a row at home: within %.2f dB from 40 Hz to 15 kHz\n", worst);
  EXPECT(worst < 1.0, SAY("channel, group and sum in a row are flat within 1 dB (%.2f)", worst));

  // A mix whose loud passages stand at home keeps its level and its image.
  const Stereo x = mix(-9.0f);
  Stereo y = x;
  for (int place = 0; place < 3; ++place) y = through(y, {{kPlace, place}, {kStrip, strips[place]}});
  const double level = db(rms(y.left) / rms(x.left));
  EXPECT(std::fabs(level) < 0.5, SAY("a mix at home keeps its level through all three (%.2f dB)", level));
  const auto width = [](const Stereo& s) {
    double side = 0.0, mid = 0.0;
    for (size_t i = 0; i < s.size(); ++i) {
      side += std::pow(static_cast<double>(s.left[i]) - s.right[i], 2.0);
      mid += std::pow(static_cast<double>(s.left[i]) + s.right[i], 2.0);
    }
    return 0.5 * db(side / mid);
  };
  EXPECT(std::fabs(width(y) - width(x)) < 0.3, SAY("and its width (%.2f dB)", width(y) - width(x)));
}

// --- lows ----------------------------------------------------------------------------------------

void test_lows_bloom_and_hold() {
  // The level of a dying note against the note that went in, at moments.
  const auto over = [](float level, double at) {
    std::vector<float> x = sine(55.0f, 1.5f, kRate, gain(level));
    for (size_t i = 0; i < x.size(); ++i) x[i] *= std::exp(-static_cast<float>(i) / (0.6f * kRate));
    const std::vector<float> y = through(x, {{kPlace, 2}});
    const size_t from = static_cast<size_t>(at * kRate), to = from + 4800;
    return db(rms(y, from + kLate, to + kLate) / rms(x, from, to));
  };
  const double quiet = over(-18.0f, 0.3), some = over(-8.0f, 0.3), stroke = over(-2.0f, 0.02), body = over(-2.0f, 0.3),
               late = over(-2.0f, 0.5);
  std::printf("a dying 55 Hz note at the sum: %.2f dB more at home, %.2f at -8, and at -2 dBFS %.2f at the stroke, %.2f and %.2f "
              "at 0.3 and 0.5 s\n", quiet, some, stroke, body, late);
  EXPECT(quiet < 0.3, "a low note at home is as it came");
  EXPECT(some > quiet + 0.4 && body > some + 1.0, "it blooms as the level rises");
  EXPECT(body > stroke + 1.0, "the bloom comes behind the stroke");
  EXPECT(late > stroke + 0.5, "and it holds while the note dies away");

  // The iron bends the lows first: its third harmonic by pitch.
  const Settings sum = {{kPlace, 2}};
  const double deep = harmonic(41.0f, -8.0f, 3, {}), middle = harmonic(1000.0f, -8.0f, 3, {});
  EXPECT(deep > middle + 8.0, SAY("a low note bends first: third harmonic %.1f dB at 41 Hz, %.1f at 1 kHz", deep, middle));
  const double without = gain_at(41.0f, -4.0f, {{kPlace, 2}, {kIron, 0}}), with = gain_at(41.0f, -4.0f, sum);
  EXPECT(with > without + 1.5, SAY("the bloom is the iron's (%.2f dB with, %.2f without)", with, without));
}

// --- the middle ----------------------------------------------------------------------------------

void test_middle_comes_forward() {
  const auto forward = [](float peak_db, const Settings& settings) {
    const Stereo x = mix(peak_db), y = through(x, settings);
    const auto change = [&](double low, double high) { return band(y.left, low, high) - band(x.left, low, high); };
    return change(500.0, 2000.0) - 0.5 * (change(100.0, 250.0) + change(4000.0, 12000.0));
  };
  for (int place = 0; place < 3; ++place) {
    const double home = forward(-9.0f, {{kPlace, place}}), pushed = forward(-9.0f, {{kPlace, place}, {kGain, 14}});
    std::printf("%s: the middle stands %.2f dB before the ends at home and %.2f when pushed by 14 dB\n", place_name(place), home, pushed);
    EXPECT(home < 0.35 && pushed > (place == 0 ? 1.8 : 0.6), SAY("the middle comes forward when a %s is pushed", place_name(place)));
  }
}

// --- strokes, and how it bends -------------------------------------------------------------------

void test_strokes_are_rounded() {
  // A stroke: a short bright front on a low body.
  std::vector<float> x(24000, 0.0f);
  for (size_t i = 0; i < 20000; ++i) {
    const double t = static_cast<double>(i) / kRate;
    x[2000 + i] = static_cast<float>(0.6 * std::exp(-400.0 * t) * std::sin(2.0 * kPi * 2500.0 * t) + 0.7 * std::exp(-14.0 * t) * std::sin(2.0 * kPi * 180.0 * t));
  }
  const auto read = [&](float g, double* front, double* body, double* top) {
    std::vector<float> driven = x;
    for (float& v : driven) v *= g;
    const std::vector<float> y = through(driven, {});
    const size_t at = 2000 + kLate;
    *front = db(rms(y, at, at + 240) / rms(driven, 2000, 2240));
    *body = db(rms(y, at + 2400, at + 7200) / rms(driven, 4400, 9200));
    *top = db(peak(y) / peak(driven));
  };
  double front, body, top;
  read(gain(-12.0f), &front, &body, &top);
  EXPECT(std::fabs(front) < 0.4, SAY("a soft stroke keeps its front (%.2f dB)", front));
  read(gain(4.0f), &front, &body, &top);
  std::printf("a stroke at +4: peak %.2f dB, first 5 ms %.2f dB, body %.2f dB\n", top, front, body);
  EXPECT(top < -0.9 && top > -4.0 && front < -0.5 && front > -3.0, "a loud one is rounded a little");
  EXPECT(body > -3.0 && std::fabs(body - front) < 1.5, "and keeps its shape");

  // Never hard: at every level the harmonics fall away steeply.
  for (float level : {-6.0f, 0.0f, 6.0f}) {
    const double third = harmonic(200.0f, level, 3, {}), ninth = harmonic(200.0f, level, 9, {});
    EXPECT(ninth < third - 14.0, SAY("no hard edge at %.0f dBFS: third %.1f, ninth %.1f dB", level, third, ninth));
  }
  // The octave first, the twelfth as the rail comes near.
  for (float level : {-18.0f, -8.0f}) {
    EXPECT(harmonic(440.0f, level, 2, {}) > harmonic(440.0f, level, 3, {}) + 6.0, SAY("the octave leads at %.0f dBFS", level));
  }
  const double rise2 = harmonic(440.0f, 4.0f, 2, {}) - harmonic(440.0f, -8.0f, 2, {});
  const double rise3 = harmonic(440.0f, 4.0f, 3, {}) - harmonic(440.0f, -8.0f, 3, {});
  EXPECT(rise3 > rise2 + 5.0, SAY("near the rail the odd ones catch up (%.1f dB against %.1f)", rise3, rise2));

  // Nothing folds back that is heard: a 5 kHz tone 10 dB under full scale and at full scale.
  for (float level : {-10.0f, 0.0f}) {
    const std::vector<float> y = through(sine(5000.0f, 0.5f, kRate, gain(level)), {});
    double worst = 0.0;
    for (int n = 5; n < 30; ++n) {
      double hz = std::fmod(5000.0 * n, 48000.0);
      if (hz > 24000.0) hz = 48000.0 - hz;
      if (hz > 100.0 && hz < 20000.0 && std::fabs(std::remainder(hz, 5000.0)) > 1.0) worst = std::max(worst, tone_level(y, hz, kRate, 12000));
    }
    EXPECT(db(worst) - level < -70.0, SAY("fold-back at %.0f dBFS stays under -70 dB (%.1f)", level, db(worst) - level));
  }
}

// --- the equaliser -------------------------------------------------------------------------------

void test_equaliser() {
  const auto at = [](float hz, Settings settings) {
    settings.push_back({kAmount, 0});
    return gain_at(hz, -18.0f, settings);
  };
  for (int i = 0; i < 4; ++i) {
    const Settings up = {{kLow, 12}, {kLowAt, i}};
    const double corner = at(kLowHz[i], up), dip = std::min(at(2.6f * kLowHz[i], up), at(3.2f * kLowHz[i], up));
    EXPECT_NEAR(at(0.45f * kLowHz[i], up), 12.0, 1.2, SAY("low at %.0f Hz lifts what lies under it", kLowHz[i]));
    EXPECT(corner > 4.0 && corner < 10.0, SAY("its corner is at %.0f Hz (%.1f dB there)", kLowHz[i], corner));
    EXPECT(dip < -0.4 && dip > -2.5, SAY("and it dips over it (%.1f dB)", dip));
  }
  for (int i = 0; i < 6; ++i) {
    const float hz = kMiddleHz[i];
    EXPECT_NEAR(at(hz, {{kMiddle, 18}, {kMiddleAt, i}}), 18.0, 0.4, SAY("middle lifts 18 dB at %.0f Hz", hz));
    EXPECT_NEAR(at(1.4f * hz, {{kMiddle, 10}, {kMiddleAt, i}}) + at(1.4f * hz, {{kMiddle, -10}, {kMiddleAt, i}}), 0.0, 0.1,
                "a cut is the boost undone");
  }
  // Half an octave off: broader low down, narrower high up; broad for a small move.
  const float step = 1.4142f;
  const double wide = at(360.0f * step, {{kMiddle, 12}, {kMiddleAt, 0}}), narrow = at(4800.0f * step, {{kMiddle, 12}, {kMiddleAt, 4}});
  EXPECT(wide > narrow + 1.0, SAY("a coil for a low pitch is wider (%.1f dB half an octave off at 360 Hz, %.1f at 4.8 kHz)", wide, narrow));
  const double small = at(1600.0f * step, {{kMiddle, 4}}) / 4.0, large = at(1600.0f * step, {{kMiddle, 18}}) / 18.0;
  EXPECT(small > large + 0.05, SAY("a small move is wider than a large one (%.2f and %.2f of it left)", small, large));
  EXPECT_NEAR(at(18000.0f, {{kHigh, 16}}), 12.0, 1.5, "high opens the top");
  EXPECT(at(1000.0f, {{kHigh, 16}}) < 0.5, "and leaves the middle alone");
  for (int i = 1; i < 5; ++i) {
    const float hz = kLowCutHz[i];
    const double octave = at(hz * 0.5f, {{kLowCut, i}}), two = at(hz * 0.25f, {{kLowCut, i}});
    EXPECT_NEAR(at(hz, {{kLowCut, i}}), -3.0, 0.4, SAY("low cut at %.0f Hz", hz));
    EXPECT_NEAR(octave - two, 18.0, 1.5, "falls 18 dB an octave");
  }

  // Turned far on something loud, the coil gives way and does not scream.
  const Settings far = {{kMiddle, 18}, {kMiddleAt, 2}};
  const double soft = gain_at(1600.0f, -36.0f, far), loud = gain_at(1600.0f, -10.0f, far);
  // The same into the amplifier with no coil in the way: what that one holds.
  const double pair = gain_at(1600.0f, static_cast<float>(soft) - 10.0f, {});
  std::printf("middle at +18 dB: %.1f dB for a soft tone, %.1f for one at -10 dBFS, of which the amplifier holds %.1f\n", soft, loud, -pair);
  EXPECT(soft > 17.0 && loud < soft - 3.0 && loud > 9.0, "a large boost of a loud tone is held back");
  EXPECT(soft - loud > 1.5 - pair, "and it is the coil that gives way");
  EXPECT(harmonic(1600.0f, -10.0f, 3, far) < -36.0 && harmonic(1600.0f, -10.0f, 5, far) < -60.0, "and stays round");
  double worst = 0.0;
  for (int i = 0; i < 6; ++i) {
    const std::vector<float> y = through(noise(0.5f, kRate, 1.0f), {{kMiddle, 18}, {kMiddleAt, i}, {kLow, 16}, {kHigh, 16}, {kGain, 24}, {kAmount, 2}});
    worst = std::max(worst, peak(y));
  }
  EXPECT(worst < 6.0, SAY("everything turned up on full noise stays held (%.2f)", worst));
}

// --- places and strips ---------------------------------------------------------------------------

void test_places_and_strips() {
  const Settings hot = {{kGain, 8}};
  const auto with_place = [&](int place) { Settings s = hot; s.push_back({kPlace, place}); return s; };
  const double low[3] = {gain_at(45.0f, -18.0f, with_place(0)), gain_at(45.0f, -18.0f, with_place(1)), gain_at(45.0f, -18.0f, with_place(2))};
  EXPECT(low[2] > low[1] + 0.3 && low[1] > low[0] + 0.3, SAY("the sum works its iron hardest (%.2f, %.2f, %.2f dB at 45 Hz)", low[0], low[1], low[2]));
  Stereo one{sine(5000.0f, 0.5f, kRate, 0.1f), silence(0.5f, kRate)};
  const double across[2] = {db(tone_level(through(one, {}).right, 5000, kRate, 9600) / 0.1), db(tone_level(through(one, {{kPlace, 2}}).right, 5000, kRate, 9600) / 0.1)};
  EXPECT(across[0] < -110.0 && across[1] > -62.0 && across[1] < -45.0, SAY("only a bus leaks from side to side (%.0f and %.0f dB)", across[0], across[1]));

  double least = 9.0, most = -9.0;
  for (int strip = 1; strip <= 32; ++strip) {
    const double g = gain_at(1000.0f, -18.0f, {{kStrip, strip}});
    least = std::min(least, g), most = std::max(most, g);
  }
  EXPECT(most - least > 0.12 && most - least < 0.35, SAY("strips differ in level by up to 0.3 dB (%.2f)", most - least));
  const Stereo x = mix(-6.0f);
  const Stereo a = through(x, {{kStrip, 5}}), b = through(x, {{kStrip, 6}}), again = through(x, {{kStrip, 5}});
  double apart = 0.0;
  for (size_t i = 0; i < x.size(); ++i) apart = std::max(apart, std::fabs(static_cast<double>(a.left[i]) - b.left[i]));
  EXPECT(a.left == again.left && a.right == again.right, "a strip is the same strip every time");
  EXPECT(db(apart) > -50.0, SAY("and not its neighbour (%.1f dB apart)", db(apart)));

  // Eight parts through eight strips, against the same eight through one.
  std::vector<float> many(48000, 0.0f), same(48000, 0.0f), plain(48000, 0.0f);
  for (int part = 0; part < 8; ++part) {
    const std::vector<float> tone = sine(110.0f * (part + 1), 1.0f, kRate, 0.12f);
    const std::vector<float> y = through(tone, {{kStrip, part + 2}}), z = through(tone, {});
    for (size_t i = 0; i < many.size(); ++i) many[i] += y[i], same[i] += z[i], plain[i] += i < kLate ? 0.0f : tone[i - kLate];
  }
  EXPECT(std::fabs(db(rms(many) / rms(plain))) < 0.3, SAY("eight strips add up to the eight parts (%.2f dB)", db(rms(many) / rms(plain))));
  for (size_t i = 0; i < many.size(); ++i) many[i] -= same[i];
  EXPECT(db(rms(many) / rms(plain)) > -50.0, "and not to eight times one strip");
}

void test_hiss() {
  const std::vector<float> x = sine(100.0f, 1.0f, kRate, 1.0e-6f);
  const auto level = [&](float knob, int place) { return db(rms(through(x, {{kHiss, knob}, {kPlace, place}}), 24000)); };
  EXPECT(level(0.0f, 0) < -115.0, "no hiss at rest");
  const double some = level(0.5f, 0), whole = level(1.0f, 0), sum = level(1.0f, 2);
  EXPECT(some > -82.0 && whole > some + 12.0 && whole < -50.0, SAY("hiss rises with its knob (%.1f and %.1f dBFS)", some, whole));
  EXPECT(sum > whole + 3.0, SAY("a bus has more of it (%.1f dBFS)", sum));
  prepare({{kHiss, 1}});
  run(desk(), x);
  render(desk(), 6.0f, kRate);
  EXPECT(peak(render(desk(), 0.5f, kRate).left) == 0.0, "it is gone with the sound");
}
// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<IronDesk, iron_desk::Weight> whole(desk(), "iron-desk", kPlace, kGain, 7);
  whole.keeps_its_promises();
  whole.hisses_by_itself(kStrip, kHiss, 1.0f);
  // Weight: the lows of the sum stand up, more under a note that is held than
  // under the same note soft; a stroke is rounded; the lows are one in the middle.
  for (int place = 0; place < 3; ++place) {
    const auto [front, later] = whole.step(place, 700.0f, -16.0f);
    EXPECT(front < later - (place == 2 ? 0.1 : place == 1 ? 1.2 : 0.6), SAY("%s: a stroke is rounded, its first moment at %+.2f dB and later %+.2f", place_name(place), front, later));
  }
  const double lows = whole.turned(2, 45.0f, -18.0f), soft = whole.turned(2, 45.0f, -50.0f), middle = whole.turned(2, 1500.0f, -18.0f);
  EXPECT(lows > 1.5 && lows - middle > 1.2, SAY("the lows of the sum weigh %+.2f dB with the middle at %+.2f", lows, middle));
  EXPECT(lows > soft + 0.2, SAY("and more when they stand than when they are soft (%+.2f)", soft));
  const double wider = whole.wider(2, 45.0f);
  EXPECT(wider < -2.0, SAY("and are one in the middle: %+.2f dB of what tells the sides apart", wider));
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "iron-desk";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 6.0f;
  // With every knob right up, three bands of the equaliser make full noise nine
  // times as large and Output makes that four times as large again: 36 from a
  // desk that held nothing. What single knobs may do is in iron_desk_tone.h.
  spec.max_peak = 28.0f;
  check_effect(desk(), spec, kRate);

  test_none_is_a_wire();
  test_flat_at_home();
  test_lows_bloom_and_hold();
  test_middle_comes_forward();
  test_strokes_are_rounded();
  test_a_mix_gets_warmer();
  test_gain_keeps_the_loudness();
  test_a_sharp_front_turns_soft();
  test_low_cut_spares_the_iron();
  test_no_knob_runs_away();
  test_harmonics_fall_away();
  test_the_top_stays_clean();
  test_a_chord_stays_a_chord();
  test_it_gives_way_before_it_bends();
  test_equaliser();
  test_places_and_strips();
  test_hiss();
  test_no_knob_clicks();
  test_a_full_core_lets_go();
  test_blocks_and_rates();
  test_bad_input();

  circuit_alone = false;
  test_none_is_a_wire();
  test_hiss();
  test_no_knob_clicks();
  test_a_full_core_lets_go();
  test_blocks_and_rates();
  test_bad_input();
  test_the_whole_desk();
  test_cost();
  return finish("iron-desk");
}
