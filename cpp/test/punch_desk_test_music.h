#pragma once

// Part of punch_desk_test.cpp: strokes, lows, the equaliser, places, strips.

namespace {

// Strokes over a bed of two tones and noise, two each half second, at `level` rms.
std::vector<float> band(float level) {
  std::vector<float> mix = plus(plus(sine(110.0f, 2.0f, kRate, 0.2f), sine(277.0f, 2.0f, kRate, 0.15f)), noise(2.0f, kRate, 0.06f));
  for (int hit = 0; hit < 8; ++hit) {
    const std::vector<float> drum = stroke(hit % 2 ? 190.0f : 60.0f, 0.7f, 0.24f);
    for (size_t i = 0; i < drum.size(); ++i) mix[at(0.25 * hit) + i] += drum[i];
  }
  return scaled(mix, gain(level) / static_cast<float>(rms(mix)));
}
// What became of the fronts and of the bodies in it, in dB.
Blow in_band(const std::vector<float>& out, const std::vector<float>& mix) {
  Blow mean = {0.0, 0.0};
  for (int hit = 1; hit < 8; ++hit) {
    const size_t from = at(0.25 * hit), body = from + at(0.03), end = from + at(0.12);
    mean.front += db(peak(out, from, from + at(0.005)) / peak(mix, from, from + at(0.005))) / 7.0;
    mean.body += db(rms(out, body, end) / rms(mix, body, end)) / 7.0;
  }
  return mean;
}

void test_strokes() {
  // Alone and at the defaults: a front that is kept, a body that is held.
  for (int place = 0; place < 3; ++place) {
    for (float hz : {60.0f, 190.0f}) {
      const std::vector<float> x = stroke(hz, 0.8f);
      const Blow was = blow(x), out = blow(on_time(through(in(place), x)));
      EXPECT(out.front - was.front > -0.35, say("%s, a stroke at %g Hz: front %+.2f dB, body %+.2f dB", kPlaces[place], hz, out.front - was.front, out.body - was.body));
    }
  }
  // Driven: the front comes to stand over the body, the more the more snap.
  const std::vector<float> x = stroke(190.0f, 0.8f);
  const Blow was = blow(x);
  double stands[5];
  for (int i = 0; i < 5; ++i) {
    const Blow out = blow(on_time(through({{kGain, 8.0f}, {kSnap, 0.25f * static_cast<float>(i)}}, x)));
    stands[i] = (out.front - out.body) - (was.front - was.body);
    if (i > 0) EXPECT(stands[i] > stands[i - 1] + 0.4, "each quarter of Snap brings the front further out");
  }
  std::printf("driven by 8 dB, front over body: %+.1f %+.1f %+.1f %+.1f %+.1f dB as Snap goes up\n", stands[0], stands[1], stands[2], stands[3], stands[4]);
  EXPECT(stands[2] > 1.5 && stands[4] > stands[0] + 4.0, "the front of a driven stroke comes to stand over its body");
  // The body thickens: overtones of its note grow, from twice to eight times it.
  const std::vector<float> kick = stroke(62.0f, 0.8f), thick = on_time(through({{kGain, 8.0f}, {kPlace, 1.0f}}, kick));
  const auto share = [](const std::vector<float>& y) {
    double over = 0.0;
    for (int n = 2; n < 9; ++n) over += std::pow(tone_level(y, 62.0 * n, kRate, at(0.03), at(0.15)), 2.0);
    return db(std::sqrt(over) / tone_level(y, 62.0, kRate, at(0.03), at(0.15)));
  };
  EXPECT(share(thick) > share(kick) + 6.0, say("the body of a driven kick thickens: its overtones against its note go from %.1f to %.1f dB", share(kick), share(thick)));

  // In a passage the fronts stand: the regulator is up and the reservoir full.
  const std::vector<float> mix = band(-11.0f);
  for (int place = 0; place < 3; ++place) {
    const std::vector<float> y = on_time(through(in(place), mix));
    const Blow got = in_band(y, mix);
    // A plain curve that takes as much off the whole flattens them.
    float knee = 4.0f;
    std::vector<float> curved;
    do {
      knee *= 0.97f;
      curved = mix;
      for (float& v : curved) v = knee * std::tanh(v / knee);
    } while (rms(curved) > rms(y));
    const Blow plain = in_band(curved, mix);
    EXPECT(got.front > -1.2 && got.front > got.body && got.front - got.body > plain.front - plain.body + 1.5, say("%s, a mix 10 dB over home: fronts %+.1f dB, bodies %+.1f; through a plain curve %+.1f and %+.1f", kPlaces[place], got.front, got.body, plain.front, plain.body));
  }
  // The figures for the display, and home, where all three in a row do little.
  const float given = device.meter(0);
  EXPECT(given > 0.5f && device.meter(1) > 0.1f, say("the display: %.2f dB given, core %.2f", given, device.meter(1)));
  const std::vector<float> home = band(-21.0f);
  std::vector<float> row = home;
  for (int place = 0; place < 3; ++place) row = on_time(through(in(place, {{kStrip, 4.0f}}), row));
  const double kept = db(rms(row) / rms(home));
  EXPECT(std::fabs(kept) < 0.6 && device.meter(0) < 0.4f * given, say("a mix at home keeps its level through all three: %+.2f dB", kept));
}

// Pushed hard a mix is held, but not crushed, and does not swell between beats.
void test_pushed() {
  const std::vector<float> mix = band(-11.0f);
  double held[3];
  for (int place = 0; place < 3; ++place) {
    held[place] = db(rms(through(in(place, {{kGain, 12.0f}}), mix)) / rms(mix));
    // A quiet tone beside kicks: how far it moves over a beat.
    std::vector<float> x;
    for (int hit = 0; hit < 4; ++hit) x = then(x, stroke(60.0f, 0.6f, 0.5f));
    const Knobs pushed = in(place, {{kGain, 8.0f}});
    const std::vector<float> y = plus(through(pushed, plus(x, sine(1000.0f, 2.0f, kRate, 0.003f))), through(pushed, x), -1.0f);
    double least = 100.0, most = -100.0;
    for (double when = 1.0; when < 1.49; when += 0.01) {
      const double level = db(tone_level(y, 1000.0, kRate, at(when), at(when + 0.01)) / 0.003);
      least = std::min(least, level), most = std::max(most, level);
    }
    EXPECT(held[place] > -5.5 && held[place] < -1.0 && most < 1.5 && most - least < 5.0, say("%s: driven by 12 dB a loud mix is held by %.1f dB; beside a kick at gain 8 a quiet tone stands at %+.1f to %+.1f dB", kPlaces[place], -held[place], least, most));
  }
  EXPECT(held[1] < held[0] - 0.7 && held[1] < held[2] - 0.7, "a group holds the furthest");
}

// Iron is heard over its whole way, and on sounds without lows as well.
void test_iron() {
  double lift[5], bend[5];
  for (int i = 0; i < 5; ++i) {
    const float iron = 0.25f * static_cast<float>(i);
    lift[i] = response({{kIron, iron}, {kSnap, 0.0f}}, 4000.0f, -18.0f);
    bend[i] = harmonic(through({{kPlace, 1.0f}, {kIron, iron}}, sine(80.0f, 0.7f, kRate, gain(-3.0f))), 80.0, 3);
    if (i > 0) EXPECT(lift[i] > lift[i - 1] + 0.01, "each quarter of the iron rings more");
    if (i > 1) EXPECT(bend[i] > bend[i - 1] + 1.0, "each quarter of the iron bends the lows more");
  }
  const auto third = [](float hz, float iron) { return harmonic(through({{kPlace, 2.0f}, {kIron, iron}}, sine(hz, 1.0f, kRate, gain(-6.0f))), hz, 3); };
  EXPECT(third(50.0f, 0.5f) > third(300.0f, 0.5f) + 6.0 && third(50.0f, 0.0f) < third(300.0f, 0.0f) + 1.0, "the iron, and only the iron, bends the deepest first");
  std::printf("iron in quarters: 4 kHz at %+.2f %+.2f %+.2f %+.2f %+.2f dB, third harmonic of 80 Hz %.0f %.0f %.0f %.0f %.0f dB\n", lift[0], lift[1], lift[2], lift[3], lift[4], bend[0], bend[1], bend[2], bend[3], bend[4]);
  EXPECT(lift[4] > 0.7 && lift[4] < 2.5, "the winding lifts what has no lows, a little");
}

void test_tight_lows() {
  // No bump and no overhang, and pushed lows are held shorter than the rest.
  for (float hz : {15.0f, 22.0f, 31.0f, 45.0f, 63.0f, 90.0f}) EXPECT(response({{kPlace, 2.0f}}, hz, -18.0f) < 0.05, "no bump in the lows");
  const std::vector<float> x = then(sine(50.0f, 0.3f, kRate, 0.5f), silence(0.3f, kRate));
  const std::vector<float> y = on_time(through({{kPlace, 2.0f}}, x));
  const double after = db(rms(y, at(0.31), at(0.4)) / rms(x, at(0.1), at(0.3)));
  const Knobs iron = {{kPlace, 2.0f}, {kIron, 0.8f}};
  const double deep = response(iron, 45.0f, -2.0f), middle = response(iron, 400.0f, -2.0f);
  std::printf("lows: 50 Hz is %.0f dB down 10 ms after it stops; pushed, 45 Hz gives way by %.1f dB and 400 Hz by %.1f\n", after, -deep, -middle);
  EXPECT(after < -20.0, "a low note stops when it is stopped");
  EXPECT(deep < middle - 1.5, "pushed lows give way before the rest");
}

// The curve of the equaliser alone, from an impulse.
struct Drawn {
  std::vector<float> x;
  double operator()(double hz) const {
    double re = 0.0, im = 0.0;
    const double turn = 2.0 * kPi * hz / kRate;
    for (size_t i = 0; i < x.size(); ++i) re += x[i] * std::cos(turn * static_cast<double>(i)), im -= x[i] * std::sin(turn * static_cast<double>(i));
    return db(std::sqrt(re * re + im * im));
  }
};
Drawn draw(const Knobs& knobs) { return {through(with({{kAmount, 0.0f}}, knobs), impulse(0.2f, kRate))}; }
// Between the points of half the gain, in octaves.
double width(const Drawn& curve, double centre) {
  const double half = 0.5 * curve(centre);
  double up = centre, down = centre;
  while (std::fabs(curve(up)) > std::fabs(half) && up < 20000.0) up *= 1.02;
  while (std::fabs(curve(down)) > std::fabs(half) && down > 20.0) down /= 1.02;
  return std::log2(up / down);
}

void test_equaliser() {
  const int gains[3] = {kLow, kMiddle, kHigh}, places[3] = {kLowAt, kMiddleAt, kHighAt};
  const float* const hz[3] = {kLowHz, kMiddleHz, kHighHz};
  double worst = 0.0;
  for (int band = 0; band < 3; ++band) {
    for (int place = 0; place < kPlacesOfBand; ++place) {
      const Drawn curve = draw({{gains[band], 9.0f}, {places[band], static_cast<float>(place)}});
      const double at_place = curve(hz[band][place]), off = std::max(curve(hz[band][place] * 0.8), curve(hz[band][place] * 1.25));
      EXPECT(hz[band][place] > 6000.0f || off < at_place - 0.3, "each choice has its top where it says");
      worst = std::max(worst, std::fabs(at_place - 9.0));
    }
  }
  EXPECT(worst < 0.3, "each band gives what is asked, where it is asked");
  // Gentle for small moves, gripping for large ones; and mirrored.
  const double small = width(draw({{kMiddle, 2.0f}, {kMiddleAt, 2.0f}}), 1500.0), large = width(draw({{kMiddle, 12.0f}, {kMiddleAt, 2.0f}}), 1500.0);
  EXPECT(small > 2.0 * large && large < 1.2, say("the middle band is %.1f octaves wide at 2 dB and %.1f at 12", small, large));
  double unlike = 0.0;
  const Drawn up = draw({{kLow, 10.0f}, {kMiddle, 7.0f}, {kHigh, 11.0f}, {kShelves, 1.0f}});
  const Drawn down = draw({{kLow, -10.0f}, {kMiddle, -7.0f}, {kHigh, -11.0f}, {kShelves, 1.0f}});
  for (double f = 30.0; f < 20000.0; f *= 1.3) unlike = std::max(unlike, std::fabs(up(f) + down(f)));
  EXPECT(unlike < 0.1, "boost and cut mirror each other");
  // Shelves reach the ends; bells come back.
  const Drawn shelf = draw({{kLow, 9.0f}, {kHigh, 9.0f}, {kShelves, 1.0f}}), bell = draw({{kLow, 9.0f}, {kHigh, 9.0f}});
  EXPECT(shelf(25.0) > 8.0 && shelf(20000.0) > 7.0 && bell(25.0) < 3.0 && bell(20000.0) < 6.0, "a shelf lifts everything beyond its place, a bell its place alone");
  // A boost goes into the amplifier: what it lifts bends first.
  const std::vector<float> tone = sine(100.0f, 0.4f, kRate, 0.25f);
  EXPECT(harmonic(through({{kLow, 12.0f}, {kIron, 0.0f}}, tone), 100.0, 3) > harmonic(through({{kIron, 0.0f}}, tone), 100.0, 3) + 18.0,
         "a boost drives the amplifier behind it");
}

void test_places_and_strips() {
  double third[3];
  for (int place = 0; place < 3; ++place) {
    third[place] = harmonic(through(in(place, {{kIron, 0.0f}}), sine(300.0f, 0.4f, kRate, gain(-1.0f))), 300.0, 3);
  }
  EXPECT(third[1] > third[0] + 1.0 && third[2] > third[0] + 1.0, "a group and the sum bend more than a channel");
  // Only where channels are added do the two sides meet.
  const std::vector<float> loud = sine(6000.0f, 0.3f, kRate, 0.1f), none = silence(0.3f, kRate);
  EXPECT(db(peak(through({}, loud, none).right)) < -120.0, "the sides of a channel are apart");
  const double across = db(rms(through({{kPlace, 2.0f}}, loud, none).right, at(0.1)) / rms(loud, at(0.1)));
  EXPECT(across < -55.0 && across > -90.0, "a trace crosses where channels are added");

  // Strips: up to 0.3 dB and 3 % between two of them, each always the same.
  double least = 10.0, most = -10.0, first = 1e9, last = 0.0;
  const std::vector<float> tone = sine(1000.0f, 0.1f, kRate, gain(-18.0f));
  for (int strip = 1; strip <= 32; ++strip) {
    const double level = db(rms(through({{kStrip, static_cast<float>(strip)}}, tone), at(0.03)) / rms(tone, at(0.03)));
    least = std::min(least, level), most = std::max(most, level);
  }
  for (int strip = 1; strip <= 32; strip += 3) {
    const Drawn curve = draw({{kStrip, static_cast<float>(strip)}, {kMiddle, 12.0f}, {kMiddleAt, 2.0f}});
    double where = 1400.0;
    while (curve(where + 4.0) > curve(where)) where += 4.0;
    first = std::min(first, where), last = std::max(last, where);
  }
  EXPECT(most - least > 0.1 && most - least < 0.32 && last / first > 1.005 && last / first < 1.035,
         say("32 strips: %.2f dB from the quietest to the loudest, corners %.1f %% apart", most - least, 100.0 * (last / first - 1.0)));
  const std::vector<float> x = noise(0.2f, kRate, 0.9f);
  const std::vector<float> nine = through({{kStrip, 9.0f}, {kGain, 6.0f}}, x);
  EXPECT(nine == through({{kStrip, 9.0f}, {kGain, 6.0f}}, x) && nine != through({{kStrip, 10.0f}, {kGain, 6.0f}}, x), "a number is always the same strip");

  // Eight strips added up against the same strip eight times: the same mix,
  // but no longer one circuit eight times over.
  std::vector<float> desk(at(0.5), 0.0f), apart = desk, dry = desk;
  for (int strip = 1; strip <= 8; ++strip) {
    const std::vector<float> part = sine(110.0f * static_cast<float>(strip + 1), 0.5f, kRate, 0.12f);
    const std::vector<float> own = on_time(through({{kStrip, static_cast<float>(strip)}}, part)), same = on_time(through({}, part));
    desk = plus(desk, own), apart = plus(plus(apart, own), same, -1.0f), dry = plus(dry, part);
  }
  const double level = db(rms(desk, at(0.1), at(0.4)) / rms(dry, at(0.1), at(0.4))), unlike = db(rms(apart, at(0.1), at(0.4)) / rms(dry, at(0.1), at(0.4)));
  EXPECT(std::fabs(level) < 0.2 && unlike > -50.0 && unlike < -25.0, say("eight strips: %+.2f dB of the plain mix, %.0f dB from eight times one strip", level, unlike));
}

}  // namespace
