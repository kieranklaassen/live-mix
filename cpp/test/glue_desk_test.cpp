// Glue Desk: a strip, a group or the sum of a big, clean desk with a
// compressor in each. What it promises, measured: it is clean until it is
// pushed and then firm and a little bright, its bus compressor holds a mix
// together with slow fronts let through, its channels grab, and its equaliser
// reaches every pitch.

#include "desk_test_whole.h"
#include "glue_desk_measure.h"
#include "glue_desk_smooth.h"
#include "glue_desk_test_breath.h"
#include "glue_desk_test_holds.h"
#include "glue_desk_test_live.h"

using namespace glue_desk_test;

namespace {

constexpr float kPitches[] = {40.0f, 60.0f, 100.0f, 300.0f, 1000.0f, 3000.0f, 8000.0f, 12000.0f, 15000.0f};

// --- a wire, and home ----------------------------------------------------------------------------

void test_none_is_a_wire() {
  const Stereo x = mix(0.0f);
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through(x, {{kPlace, place}, {kAmount, 0}, {kGain, 20}, {kStrip, 9}, {kThreshold, -36}, {kMakeup, 12}, {kHiss, 1}});
    double off = 0.0;
    for (size_t i = kLate; i < y.size(); ++i) {
      off = std::max(off, std::fabs(static_cast<double>(y.left[i]) - x.left[i - kLate]));
      off = std::max(off, std::fabs(static_cast<double>(y.right[i]) - x.right[i - kLate]));
    }
    EXPECT(off == 0.0, SAY("a %s at no amount is the input 31 samples late, bit for bit (off by %g)", place_name(place), off));
  }
  // A trace of it is a trace: no step on the way to none. So
  // little of it hears itself as soft and is brought up by 9 dB and more, and a
  // hundredth of what that adds is 0.2.
  const double trace = db(rms(through(x, {{kPlace, 2}, {kAmount, 0.01f}, {kGain, 12}}).left) / rms(x.left));
  EXPECT(std::fabs(trace) < 0.2, SAY("and next to none is next to that (%.3f dB)", trace));
}

double width(const Stereo& s) {
  double side = 0.0, mid = 0.0;
  for (size_t i = 0; i < s.size(); ++i) {
    side += std::pow(static_cast<double>(s.left[i]) - s.right[i], 2.0);
    mid += std::pow(static_cast<double>(s.left[i]) + s.right[i], 2.0);
  }
  return 0.5 * db(side / mid);
}

void test_flat_at_home() {
  double row[sizeof kPitches / sizeof *kPitches] = {};
  const float strips[3] = {7, 19, 1};
  for (int place = 0; place < 3; ++place) {
    const Settings s = {{kPlace, place}, {kStrip, strips[place]}};
    int at = 0;
    for (float hz : kPitches) {
      const double off = gain_at(hz, -18.0f, s);
      row[at++] += off;
      EXPECT(std::fabs(off) < 0.5, SAY("%s is flat within 0.5 dB at home: %.2f dB at %.0f Hz", place_name(place), off, hz));
    }
  }
  double worst = 0.0;
  for (double off : row) worst = std::max(worst, std::fabs(off - row[4]));
  std::printf("three desks in a row at home: within %.2f dB from 40 Hz to 15 kHz\n", worst);
  EXPECT(worst < 1.0, SAY("channel, group and sum in a row are flat within 1 dB (%.2f)", worst));

  // A mix whose loud passages stand at home keeps its level and its image.
  const Stereo x = mix(-9.0f);
  Stereo y = x;
  for (int place = 0; place < 3; ++place) y = through(y, {{kPlace, place}, {kStrip, strips[place]}});
  const double level = db(rms(y.left) / rms(x.left));
  std::printf("a mix with its peaks at -9 dBFS through all three: %.2f dB\n", level);
  EXPECT(std::fabs(level) < 0.5, SAY("a mix at home keeps its level through all three (%.2f dB)", level));
  EXPECT(std::fabs(width(y) - width(x)) < 0.3, SAY("and its width (%.2f dB)", width(y) - width(x)));
  // Pushed, it is held as one: what is left and what is right stay as far apart.
  const Stereo sides{sine(440.0f, 0.6f, kRate, 0.3f), sine(550.0f, 0.6f, kRate, 0.15f)};
  const Stereo loud = through(sides, {{kPlace, 2}, {kGain, 12}});
  const double apart = db(tone_level(loud.left, 440.0, kRate, 14400) / tone_level(loud.right, 550.0, kRate, 14400)) - 6.02;
  EXPECT(std::fabs(apart) < 0.6, SAY("a pushed sum keeps the picture (%.2f dB)", apart));
}

// --- clean, then firm and bright -----------------------------------------------------------------

void test_clean_then_firm_and_bright() {
  const float off = 12.0f;  // the compressor guards from here on
  for (int place = 0; place < 3; ++place) {
    const auto at = [&](float push) { return Settings{{kPlace, place}, {kThreshold, off}, {kGain, push}}; };
    // Clean: at home the harmonics are far down. Pushed as far as Gain goes the odd ones lead.
    const double third = harmonic(400.0f, -18.0f, 3, at(0)), second = harmonic(400.0f, -18.0f, 2, at(0));
    const double third_hot = harmonic(400.0f, -18.0f, 3, at(24)), second_hot = harmonic(400.0f, -18.0f, 2, at(24));
    std::printf("%s: second and third at home %.0f and %.0f dB, pushed by 24 dB %.0f and %.0f\n", place_name(place), second, third, second_hot, third_hot);
    EXPECT(third < -90.0 && second < -70.0, SAY("a %s is clean at home (%.0f and %.0f dB)", place_name(place), second, third));
    EXPECT(third_hot > second_hot + 6.0 && third_hot > -39.0, SAY("a pushed %s bends firmly, the odd ones first (%.0f and %.0f dB)", place_name(place), second_hot, third_hot));

    // Firm: 6 dB more at the top of its range bring 2 or less.
    const double more = 6.0 + gain_at(400.0f, 6.0f, at(6)) - gain_at(400.0f, 0.0f, at(6));
    const double early = 6.0 + gain_at(400.0f, -18.0f, at(0)) - gain_at(400.0f, -24.0f, at(0));
    EXPECT(early > 5.8 && more < 2.8, SAY("a %s stands firm: 6 dB more bring %.1f at home and %.1f when it is hot", place_name(place), early, more));
  }
  // Bright: under a loud chord the top of the sound falls less than the rest.
  for (int place = 0; place < 3; ++place) {
    const auto tilt = [&](float push) {
      std::vector<float> x = sine(220.0f, 1.0f, kRate, 0.2f);
      for (float hz : {330.0f, 440.0f, 660.0f}) {
        const std::vector<float> tone = sine(hz, 1.0f, kRate, 0.1f);
        for (size_t i = 0; i < x.size(); ++i) x[i] += tone[i];
      }
      const std::vector<float> top = sine(11000.0f, 1.0f, kRate, 0.004f);
      for (size_t i = 0; i < x.size(); ++i) x[i] += top[i];
      const std::vector<float> y = through(x, {{kPlace, place}, {kGain, push}});
      return db(tone_level(y, 11000.0, kRate, 24000) / 0.004) - db(tone_level(y, 330.0, kRate, 24000) / 0.1);
    };
    const double home = tilt(-10.0f), hot = tilt(12.0f);
    std::printf("%s: 11 kHz stands %.2f dB over the middle at home and %.2f when pushed\n", place_name(place), home, hot);
    EXPECT(std::fabs(home) < 0.2 && hot > 1.0 && hot < 5.0, SAY("a %s turns a little bright when pushed (%.2f dB)", place_name(place), hot));
  }
  // Of what it holds of a loud note, most goes slowly, by the fader, and little by the wave.
  const std::vector<float> loud = burst(200.0f, 2.2f, 0.2, 1.2, -60.0f, 0.0f);
  for (float threshold : {-7.0f, 12.0f}) {
    const Settings s = {{kGain, 4}, {kThreshold, threshold}};
    const double whole = gain_at(200.0f, -60.0f, s) - gain_at(200.0f, 0.0f, s);
    // A tone over what bends is turned down by the fader alone.
    std::vector<float> x = loud;
    const std::vector<float> high = sine(4000.0f, 2.2f, kRate, 0.002f);
    for (size_t i = 0; i < x.size(); ++i) x[i] += high[i];
    const std::vector<float> y = through(x, s);
    const auto level = [&](double at) {
      const size_t from = static_cast<size_t>(at * kRate);
      return db(tone_level(std::vector<float>(y.begin() + from, y.begin() + from + 960), 4000.0, kRate, 0));
    };
    const double slow = level(0.1) - level(1.1);
    std::printf("a loud note is held by %.1f dB, %.1f of them by the fader (threshold %.0f)\n", whole, slow, threshold);
    EXPECT(whole > 3.0 && slow > 0.6 * whole, "it gives way before it bends");
    EXPECT(level(0.1) - level(0.202) < 0.9 * slow, "it takes some milliseconds");
  }
}

// A kick, by its peak and its first 5 ms, at each place.
void test_strokes() {
  std::vector<float> x(24000, 0.0f);
  for (size_t i = 0; i < 20000; ++i) {
    const double t = static_cast<double>(i) / kRate;
    x[2000 + i] = static_cast<float>(0.5 * std::exp(-500.0 * t) * std::sin(2.0 * kPi * 2500.0 * t) + 0.7 * std::exp(-14.0 * t) * std::sin(2.0 * kPi * 180.0 * t));
  }
  for (int place = 0; place < 3; ++place) {
    for (float level : {-12.0f, 3.0f}) {
      std::vector<float> stroke = x;
      for (float& v : stroke) v *= gain(level);
      const std::vector<float> y = through(stroke, {{kPlace, place}, {kGain, level > 0.0f ? 6.0f : 0.0f}, {kMakeup, 0}});
      const size_t at = 2000 + kLate;
      const double top = db(peak(y) / peak(stroke)), front = db(rms(y, at, at + 240) / rms(stroke, 2000, 2240)),
                   body = db(rms(y, at + 2400, at + 7200) / rms(stroke, 4400, 9200));
      if (level > 0.0f) std::printf("a stroke at %+.0f in a %s: peak %.1f dB, first 5 ms %.1f, body %.1f\n", level, place_name(place), top, front, body);
      EXPECT(level > 0.0f || (std::fabs(front) < 0.3 && std::fabs(top) < 0.4), SAY("a soft stroke keeps its front in a %s (%.2f dB)", place_name(place), front));
      EXPECT(level < 0.0f || (front > -3.0 && front > body + 1.0), SAY("a loud one keeps its front and its body is held in a %s (%.1f and %.1f dB)", place_name(place), front, body));
    }
  }
}

// --- the equaliser -------------------------------------------------------------------------------

void test_equaliser() {
  const auto at = [](float hz, Settings settings) {
    settings.push_back({kAmount, 0});
    return gain_at(hz, -18.0f, settings);
  };
  // Every pitch from 30 Hz to 16 kHz can be lifted and lowered by 14 dB or more.
  double least = 99.0;
  for (float hz = 30.0f; hz <= 16001.0f; hz *= 1.6877f) {
    double best = 0.0;
    for (float db : {15.0f, -15.0f}) {
      double far = 0.0;
      if (hz >= 30.0f && hz <= 450.0f) far = std::max(far, std::fabs(at(hz, {{kLow, db}, {kLowAt, hz}, {kEnds, 1}})));
      if (hz >= 100.0f && hz <= 2500.0f) far = std::max(far, std::fabs(at(hz, {{kLowMid, db}, {kLowMidAt, hz}})));
      if (hz >= 600.0f && hz <= 10000.0f) far = std::max(far, std::fabs(at(hz, {{kHighMid, db}, {kHighMidAt, hz}})));
      if (hz >= 1500.0f) far = std::max(far, std::fabs(at(std::min(hz, 16000.0f), {{kHigh, db}, {kHighAt, hz}, {kEnds, 1}})));
      best = best == 0.0 ? far : std::min(best, far);
    }
    least = std::min(least, best);
  }
  std::printf("the equaliser reaches %.1f dB both ways at every pitch from 30 Hz to 16 kHz\n", least);
  EXPECT(least > 14.0, SAY("it reaches everything (%.1f dB at the least)", least));

  // Its width is what the knob says, at every gain, between the points of half the gain.
  for (float width : {0.3f, 1.0f, 2.5f}) {
    const float half = std::exp2(0.5f * width);
    for (float db : {-12.0f, 6.0f}) {
      const Settings s = {{kLowMid, db}, {kLowMidAt, 1000}, {kLowMidWidth, width}};
      const double edge = 0.5 * (at(1000.0f * half, s) + at(1000.0f / half, s));
      EXPECT_NEAR(edge, 0.5 * db, 0.4, SAY("a bell of %.1f octaves is that wide at %.0f dB", width, db));
    }
    const Settings s = {{kHighMid, 9}, {kHighMidAt, 3000}, {kHighMidWidth, width}};
    EXPECT_NEAR(0.5 * (at(3000.0f * half, s) + at(3000.0f / half, s)), 4.5, 0.4, "and so is the upper one");
  }
  // A narrow cut takes out one ring and leaves the note a third away.
  const Settings notch = {{kLowMid, -15}, {kLowMidAt, 800}, {kLowMidWidth, 0.2f}};
  EXPECT(at(800.0f, notch) < -14.5 && at(1008.0f, notch) > -2.0, SAY("a narrow cut is one for surgery (%.1f dB a third away)", at(1008.0f, notch)));

  // Shelves go on to the end, bells come back.
  EXPECT(at(35.0f, {{kLow, 12}, {kLowAt, 200}}) > 11.0 && at(35.0f, {{kLow, 12}, {kLowAt, 200}, {kEnds, 1}}) < 2.0, "Low is a shelf or a bell");
  EXPECT(at(16000.0f, {{kHigh, 12}, {kHighAt, 3000}}) > 11.0 && at(16000.0f, {{kHigh, 12}, {kHighAt, 3000}, {kEnds, 1}}) < 2.0, "and so is High");
  EXPECT(std::fabs(at(1000.0f, {{kLow, 15}, {kHigh, 15}})) < 1.0, "the ends leave the middle alone");
  for (float hz : {60.0f, 200.0f}) {
    const Settings s = {{kLowCut, hz}};
    EXPECT_NEAR(at(hz, s), -3.0, 0.4, SAY("low cut at %.0f Hz", hz));
    EXPECT_NEAR(at(0.5f * hz, s) - at(0.25f * hz, s), 18.0, 1.5, "falls 18 dB an octave");
  }
  // What is lifted is what is held: a lifted low is caught by the compressor.
  const auto lifted = [](float level) { return gain_at(60.0f, level, {{kLow, 12}, {kThreshold, -20}}); };
  EXPECT(lifted(-14.0f) < lifted(-40.0f) - 5.0, "the compressor stands behind the equaliser");
}

// --- places and strips ---------------------------------------------------------------------------

void test_places_and_strips() {
  Stereo one{sine(5000.0f, 0.5f, kRate, 0.1f), silence(0.5f, kRate)};
  const double across[2] = {db(tone_level(through(one, {}).right, 5000, kRate, 9600) / 0.1), db(tone_level(through(one, {{kPlace, 2}}).right, 5000, kRate, 9600) / 0.1)};
  EXPECT(across[0] < -110.0 && across[1] > -80.0 && across[1] < -60.0, SAY("only a bus leaks from side to side, and little (%.0f and %.0f dB)", across[0], across[1]));

  double least = 9.0, most = -9.0;
  for (int strip = 1; strip <= 32; ++strip) {
    const double g = gain_at(1000.0f, -18.0f, {{kStrip, strip}});
    least = std::min(least, g), most = std::max(most, g);
  }
  EXPECT(most - least > 0.12 && most - least < 0.35, SAY("strips differ in level by up to 0.3 dB (%.2f)", most - least));
  // And in their corners: the slope of a cut tells.
  least = 9.0, most = -99.0;
  for (int strip = 1; strip <= 32; ++strip) {
    const double g = gain_at(200.0f, -30.0f, {{kStrip, strip}, {kLowCut, 300}}) - gain_at(1000.0f, -30.0f, {{kStrip, strip}});
    least = std::min(least, g), most = std::max(most, g);
  }
  EXPECT(most - least > 0.15 && most - least < 0.7, SAY("and in their corners by up to 3 %% (%.2f dB on a cut's slope)", most - least));
  const Stereo x = mix(-3.0f);
  const Stereo a = through(x, {{kStrip, 5}, {kGain, 10}}), b = through(x, {{kStrip, 6}, {kGain, 10}}), again = through(x, {{kStrip, 5}, {kGain, 10}});
  double apart = 0.0;
  for (size_t i = 0; i < x.size(); ++i) apart = std::max(apart, std::fabs(static_cast<double>(a.left[i]) - b.left[i]));
  EXPECT(a.left == again.left && a.right == again.right, "a strip is the same strip every time");
  EXPECT(db(apart) > -50.0, SAY("and not its neighbour (%.1f dB apart)", db(apart)));

  // Eight parts through eight strips, against the same eight added up plainly.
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
  EXPECT(some > -82.0 && whole > some + 12.0 && whole < -48.0, SAY("hiss rises with its knob (%.1f and %.1f dBFS)", some, whole));
  EXPECT(sum > whole + 3.0, SAY("a bus has more of it (%.1f dBFS)", sum));
  prepare({{kHiss, 1}});
  run(desk(), x);
  render(desk(), 6.0f, kRate);
  EXPECT(peak(render(desk(), 0.5f, kRate).left) == 0.0, "it is gone with the sound");
}
// --- what the whole desk does to the balance -----------------------------------------------------

void test_the_whole_desk() {
  whole_desk::Whole<GlueDesk, glue_desk::Together> whole(desk(), "glue-desk", kPlace, kGain, 6);
  whole.keeps_its_promises();
  whole.hisses_by_itself(kStrip, kHiss, 1.0f);
  // Together: the whole of a sound goes down and comes back as one.
  for (int place = 1; place < 3; ++place) {
    const double soft = whole.turned(place, 700.0f, -34.0f), loud = whole.turned(place, 700.0f, -4.0f);
    const double top_soft = whole.turned(place, 9000.0f, -34.0f);
    EXPECT(soft - loud > (place == 1 ? 6.0 : 3.5) && soft - loud < 13.0, SAY("a %s brings a soft tone to %+.2f dB and a loud one to %+.2f", place_name(place), soft, loud));
    EXPECT(top_soft > whole.turned(place, 9000.0f, 0.0f), SAY("and the highs go with it (%+.2f)", top_soft));
  }
  // Narrow and wide at once.
  const double low = whole.wider(2, 45.0f);
  const double high = whole.wider(2, 12000.0f);
  EXPECT(low < -4.0 && high > 1.5, SAY("the sum has the sides %+.2f dB in the lows and %+.2f in the highs", low, high));
}

}  // namespace

int main() {
  Conformance spec;
  spec.name = "glue-desk";
  spec.num_params = kNumParams;
  spec.mins = kParamMin;
  spec.maxs = kParamMax;
  spec.defaults = kParamDefault;
  spec.tail_seconds = 6.0f;
  // Output and Make-up add up to 30 dB, the equaliser what its bands lift, and
  // the balance of the whole, behind the amplifiers, up to 2 dB more at the sum.
  spec.max_peak = 60.0f;
  check_effect(desk(), spec, kRate);

  test_none_is_a_wire();
  test_flat_at_home();
  test_clean_then_firm_and_bright();
  test_strokes();
  test_harmonics_fall_away();
  test_the_top_stays_clean();
  test_a_push_stays_dull();
  test_a_chord_stays_a_chord();
  test_how_far_it_holds();
  test_how_soon();
  test_how_it_lets_go();
  test_it_makes_one_of_a_mix();
  test_it_does_not_pump();
  test_gain_is_given_back();
  test_the_shortest_attack_flattens();
  test_a_drive_that_falls();
  test_it_wakes_as_it_began();
  test_equaliser();
  test_places_and_strips();
  test_hiss();
  test_hiss_is_each_strips_own();
  test_no_knob_clicks();
  test_blocks_and_rates();
  test_bad_input();

  circuit_alone = false;
  test_none_is_a_wire();
  test_a_drive_that_falls();
  test_it_wakes_as_it_began();
  test_hiss_is_each_strips_own();
  test_no_knob_clicks();
  test_blocks_and_rates();
  test_bad_input();
  test_the_whole_desk();
  test_cost();
  return finish("glue-desk");
}
