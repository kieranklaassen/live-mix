#pragma once

// Part of punch_desk_test.cpp: strokes, lows, the equaliser, places, strips.

namespace {

void test_strokes() {
  // On its own track at the defaults: a front that is kept or gains.
  for (int place = 0; place < 3; ++place) {
    for (float hz : {60.0f, 190.0f}) {
      const std::vector<float> x = stroke(hz, 0.8f);
      const Blow in = blow(x), out = blow(on_time(through({{kPlace, static_cast<float>(place)}}, x)));
      std::printf("%s, a stroke at %g Hz: front %+.1f dB, body %+.1f dB\n", kPlaces[place], hz, out.front - in.front, out.body - in.body);
      std::snprintf(label, sizeof label, "%s: the front of a stroke at %g Hz is kept or gains (%+.2f dB)", kPlaces[place], hz, out.front - in.front);
      EXPECT(out.front - in.front > -0.35, label);
    }
  }
  // Driven: the front comes to stand over the body, the more the more snap.
  const std::vector<float> x = stroke(190.0f, 0.8f);
  const Blow in = blow(x);
  double stands[3];
  for (int i = 0; i < 3; ++i) {
    const Blow out = blow(on_time(through({{kGain, 8.0f}, {kSnap, 0.5f * static_cast<float>(i)}}, x)));
    stands[i] = (out.front - out.body) - (in.front - in.body);
  }
  // A plain bend of the same height, which knows no time, flattens the front.
  std::vector<float> flat = x;
  for (float& v : flat) v = 0.55f * std::tanh(v / 0.55f);
  const Blow plain = blow(flat);
  const double plainly = (plain.front - plain.body) - (in.front - in.body);
  std::printf("driven by 8 dB, front over body against the stroke itself: %+.1f, %+.1f and %+.1f dB at no, half and full snap; a plain curve %+.1f\n",
              stands[0], stands[1], stands[2], plainly);
  EXPECT(stands[1] > 1.5, "the front of a driven stroke comes to stand over its body");
  EXPECT(stands[1] > stands[0] + 1.5 && stands[2] > stands[1] + 2.5, "and further with more snap");
  EXPECT(plainly < -0.5, "which no curve without a memory does");
  // The body thickens: overtones of its note grow, from twice to eight times it.
  const std::vector<float> kick = stroke(62.0f, 0.8f), thick = on_time(through({{kGain, 8.0f}, {kPlace, 1.0f}}, kick));
  const auto share = [](const std::vector<float>& y) {
    double over = 0.0;
    for (int n = 2; n < 9; ++n) over += std::pow(tone_level(y, 62.0 * n, kRate, at(0.03), at(0.15)), 2.0);
    return db(std::sqrt(over) / tone_level(y, 62.0, kRate, at(0.03), at(0.15)));
  };
  std::printf("the body of a kick, its overtones against its note: %.1f dB before, %.1f dB after\n", share(kick), share(thick));
  EXPECT(share(thick) > share(kick) + 6.0, "the body of a driven stroke thickens");
  // What tells this desk from another on a pushed mix: strokes over a bed.
  std::vector<float> mix = sine(110.0f, 2.0f, kRate, 0.2f), bed = noise(2.0f, kRate, 0.06f);
  const std::vector<float> chord = sine(277.0f, 2.0f, kRate, 0.15f);
  for (size_t i = 0; i < mix.size(); ++i) mix[i] += bed[i] + chord[i];
  for (int hit = 0; hit < 8; ++hit) {
    const std::vector<float> drum = stroke(hit % 2 ? 190.0f : 60.0f, 0.7f, 0.24f);
    for (size_t i = 0; i < drum.size(); ++i) mix[at(0.25 * hit) + i] += drum[i];
  }
  mix = scaled(mix, gain(-11.0f) / static_cast<float>(rms(mix)));
  const std::vector<float> y = on_time(through({{kPlace, 2.0f}}, mix));
  // The gain of the strokes' fronts over the gain of what lies between them.
  const auto stand_out = [&](const std::vector<float>& out) {
    double sum = 0.0;
    for (int hit = 1; hit < 8; ++hit) {
      const size_t from = at(0.25 * hit), body = from + at(0.03), end = from + at(0.12);
      sum += db(peak(out, from, from + at(0.005)) / peak(mix, from, from + at(0.005))) - db(peak(out, body, end) / peak(mix, body, end));
    }
    return sum / 7.0;
  };
  // A plain curve that takes as much off the whole.
  float knee = 4.0f;
  std::vector<float> curved;
  do {
    knee *= 0.97f;
    curved = mix;
    for (float& v : curved) v = knee * std::tanh(v / knee);
  } while (rms(curved) > rms(y));
  std::printf("a mix 10 dB over home on the sum, %.1f dB quieter for it: fronts over bodies %+.1f dB, through a plain curve %+.1f\n",
              db(rms(y) / rms(mix)), stand_out(y), stand_out(curved));
  EXPECT(stand_out(y) > 0.0 && stand_out(y) > stand_out(curved) + 0.5, "on a pushed mix the fronts stand further out than a curve would leave them");
  // The figures for the display: the supply drawn on here, and little at home.
  const float given = device.meter(0);
  std::printf("the display: %.2f dB given, core %.2f\n", given, device.meter(1));
  EXPECT(given > 0.8f && device.meter(1) > 0.1f, "the meters show the supply and the core at work");
  // At home the same mix keeps its level through a channel, a group and the sum.
  const std::vector<float> home = scaled(mix, gain(-21.0f) / static_cast<float>(rms(mix)));
  std::vector<float> row = home;
  for (int place = 0; place < 3; ++place) row = on_time(through({{kPlace, static_cast<float>(place)}, {kStrip, 4.0f}}, row));
  std::printf("the mix at home through all three: %+.2f dB\n", db(rms(row) / rms(home)));
  EXPECT(std::fabs(db(rms(row) / rms(home))) < 0.5, "a mix at home keeps its level through three desks");
  EXPECT(device.meter(0) < 0.4f * given, "and draws far less on the supply");
}

void test_tight_lows() {
  // No bump and no overhang, and pushed lows are held shorter than the rest.
  double highest = -100.0;
  for (float hz : {15.0f, 22.0f, 31.0f, 45.0f, 63.0f, 90.0f}) highest = std::max(highest, response({{kPlace, 2.0f}}, hz, -18.0f));
  EXPECT(highest < 0.05, "no bump in the lows");
  std::vector<float> x = sine(50.0f, 0.6f, kRate, 0.5f);
  for (size_t i = at(0.3); i < x.size(); ++i) x[i] = 0.0f;
  const std::vector<float> y = on_time(through({{kPlace, 2.0f}}, x));
  const double after = db(rms(y, at(0.31), at(0.4)) / rms(x, at(0.1), at(0.3)));
  const double deep = response({{kPlace, 2.0f}, {kIron, 0.8f}}, 45.0f, -2.0f), middle = response({{kPlace, 2.0f}, {kIron, 0.8f}}, 400.0f, -2.0f);
  std::printf("lows: %+.2f dB at the most at home; 50 Hz is %.0f dB down 10 ms after it stops; pushed, 45 Hz gives way by %.1f dB and 400 Hz by %.1f\n",
              highest, after, -deep, -middle);
  EXPECT(after < -20.0, "a low note stops when it is stopped");
  EXPECT(deep < middle - 1.5, "pushed lows give way before the rest");
}

// The curve of the equaliser alone, from an impulse.
struct Drawn {
  std::vector<float> x;
  double operator()(double hz) const {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
      const double phase = 2.0 * kPi * hz * static_cast<double>(i) / kRate;
      re += x[i] * std::cos(phase);
      im -= x[i] * std::sin(phase);
    }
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
      worst = std::max(worst, std::fabs(curve(hz[band][place]) - 9.0));
      if (hz[band][place] < 6000.0f) {
        const double off = std::max(curve(hz[band][place] * 0.8), curve(hz[band][place] * 1.25));
        EXPECT(off < curve(hz[band][place]) - 0.3, "each choice has its top where it says");
      }
    }
  }
  std::printf("equaliser: at its place each band is within %.2f dB of what is asked\n", worst);
  EXPECT(worst < 0.3, "each band gives what is asked, where it is asked");
  // Gentle for small moves, gripping for large ones; and mirrored.
  const double small = width(draw({{kMiddle, 2.0f}, {kMiddleAt, 2.0f}}), 1500.0), large = width(draw({{kMiddle, 12.0f}, {kMiddleAt, 2.0f}}), 1500.0);
  std::printf("the middle band is %.1f octaves wide at 2 dB and %.1f at 12\n", small, large);
  EXPECT(small > 2.0 * large && large < 1.2, "the width shrinks as the gain grows");
  double unlike = 0.0;
  const Drawn up = draw({{kLow, 10.0f}, {kMiddle, 7.0f}, {kHigh, 11.0f}, {kShelves, 1.0f}});
  const Drawn down = draw({{kLow, -10.0f}, {kMiddle, -7.0f}, {kHigh, -11.0f}, {kShelves, 1.0f}});
  for (double f = 30.0; f < 20000.0; f *= 1.3) unlike = std::max(unlike, std::fabs(up(f) + down(f)));
  EXPECT(unlike < 0.1, "boost and cut mirror each other");
  // Shelves reach the ends; bells come back.
  const Drawn shelf = draw({{kLow, 9.0f}, {kHigh, 9.0f}, {kShelves, 1.0f}}), bell = draw({{kLow, 9.0f}, {kHigh, 9.0f}});
  EXPECT(shelf(25.0) > 8.0 && shelf(20000.0) > 7.0, "a shelf lifts everything beyond its place");
  EXPECT(bell(25.0) < 3.0 && bell(20000.0) < 6.0, "a bell lifts its place");
  // A boost goes into the amplifier: what it lifts bends first.
  const std::vector<float> tone = sine(100.0f, 0.4f, kRate, 0.25f);
  EXPECT(harmonic(through({{kLow, 12.0f}, {kIron, 0.0f}}, tone), 100.0, 3) > harmonic(through({{kIron, 0.0f}}, tone), 100.0, 3) + 18.0,
         "a boost drives the amplifier behind it");
}

void test_places_and_strips() {
  double third[3], loss[3];
  for (int place = 0; place < 3; ++place) {
    const std::vector<float> y = through({{kPlace, static_cast<float>(place)}, {kIron, 0.0f}}, sine(300.0f, 0.4f, kRate, gain(-1.0f)));
    third[place] = harmonic(y, 300.0, 3);
    loss[place] = -1.0 - level_at(y, 300.0);
  }
  std::printf("a tone at -1 dBFS in a channel, a group and the sum: third harmonic %.0f, %.0f and %.0f dB, held by %.1f, %.1f and %.1f dB\n",
              third[0], third[1], third[2], loss[0], loss[1], loss[2]);
  EXPECT(third[1] > third[0] + 1.0 && third[2] > third[1] + 1.0, "a group bends more than a channel and the sum more than a group");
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
    double best = -100.0, where = 0.0;
    for (double f = 1400.0; f < 1600.0; f += 4.0)
      if (curve(f) > best) best = curve(f), where = f;
    first = std::min(first, where), last = std::max(last, where);
  }
  std::printf("32 strips: %.2f dB from the quietest to the loudest, corners %.1f %% apart\n", most - least, 100.0 * (last / first - 1.0));
  EXPECT(most - least > 0.1 && most - least < 0.32, "strips differ in gain by up to 0.3 dB");
  EXPECT(last / first > 1.005 && last / first < 1.035, "strips differ in their corners by up to 3 %");
  const std::vector<float> x = noise(0.2f, kRate, 0.9f);
  const std::vector<float> nine = through({{kStrip, 9.0f}, {kGain, 6.0f}}, x);
  EXPECT(nine == through({{kStrip, 9.0f}, {kGain, 6.0f}}, x) && nine != through({{kStrip, 10.0f}, {kGain, 6.0f}}, x), "a number is always the same strip");

  // Eight strips added up against the same strip eight times: the same mix,
  // but no longer one circuit eight times over.
  std::vector<float> desk(at(0.5), 0.0f), copies = desk, dry = desk;
  for (int strip = 1; strip <= 8; ++strip) {
    const std::vector<float> part = sine(110.0f * static_cast<float>(strip + 1), 0.5f, kRate, 0.12f);
    const std::vector<float> own = on_time(through({{kStrip, static_cast<float>(strip)}}, part)), same = on_time(through({}, part));
    for (size_t i = 0; i < desk.size(); ++i) desk[i] += own[i], copies[i] += same[i], dry[i] += part[i];
  }
  std::vector<float> apart = desk;
  for (size_t i = 0; i < apart.size(); ++i) apart[i] -= copies[i];
  const double unlike = db(rms(apart, at(0.1), at(0.4)) / rms(dry, at(0.1), at(0.4)));
  std::printf("eight strips: level %+.2f dB of the plain mix, %.0f dB from eight times one strip\n", db(rms(desk, at(0.1), at(0.4)) / rms(dry, at(0.1), at(0.4))), unlike);
  EXPECT(std::fabs(db(rms(desk, at(0.1), at(0.4)) / rms(dry, at(0.1), at(0.4)))) < 0.2, "a mix keeps its level on eight strips");
  EXPECT(unlike > -50.0 && unlike < -25.0, "eight strips are not one strip eight times");
}

}  // namespace
