#pragma once

// What makes the drums of Struck Filters played and not repeated: strokes
// that are never twice the same, a touch and a listener that change the tone
// all the way, and the five drums of a kit.

#include "struck_filters_measure.h"

// How loud the second filter, about eight semitones up, rings beside the
// first a moment after a stroke, wherever chance has tuned it.
static double second_beside_first(const Mono& x, double hz) {
  double power = 0.0;
  for (double up = 5.0; up <= 11.0; up += 0.5) power += std::pow(tone_level(x, hz * std::exp2(up / 12.0), kRate, at(0.03), at(0.18)), 2.0);
  return db(std::sqrt(power) / tone_level(x, hz, kRate, at(0.03), at(0.18)));
}
static double deviation(const std::vector<double>& x) {
  double mean = 0.0, sum = 0.0;
  for (double v : x) mean += v / x.size();
  for (double v : x) sum += (v - mean) * (v - mean) / x.size();
  return std::sqrt(sum);
}

static void check_life() {
  // One key struck twelve times with the same force, each time out of silence.
  const auto strokes = [](float drift) {
    fresh({{p::kDrift, drift}, {p::kRing, 0.8f}, {p::kChoke, 1.0f}, {p::kNoise, 0.0f}, {p::kBendTime, 0.01f}, {p::kTune, 0.0f}, {p::kShake, 0.0f}, {p::kHit, 0.8f}});
    std::vector<Mono> all;
    for (int i = 0; i < 12; ++i) {
      device.note_on(1, 220.0f, 0.7f);
      all.push_back(heard(0.2f));
      device.note_off(1);
      render(device, 1.0f, kRate);
    }
    return all;
  };
  const auto tones = [](const std::vector<Mono>& all) {
    std::vector<double> x;
    for (const Mono& one : all) x.push_back(second_beside_first(one, 220.0));
    return deviation(x);
  };
  const std::vector<Mono> none = strokes(0.0f), some = strokes(p::kParamDefault[p::kDrift]), all = strokes(1.0f);
  size_t twins = 0, twins_none = 0;
  double furthest = 0.0;
  for (size_t i = 1; i < 12; ++i) {
    twins += some[i] == some[i - 1];
    twins_none += none[i] == none[i - 1];
  }
  for (const Mono& one : some) furthest = std::max(furthest, std::fabs(cents_off(one, 220.0, 0.05, 0.2)));
  HOLDS(twins_none == 11, "with Drift at none a stroke is the last one again (%zu of 11)", twins_none);
  HOLDS(twins == 0 && tones(some) > 1.3, "at rest no two strokes have one tone (it moves by %.1f dB)", tones(some));
  HOLDS(tones(all) > 5.0, "and with all of Drift far less (%.1f dB)", tones(all));
  HOLDS(furthest < 14.0, "while the pitch keeps to its key (%.1f cents at most)", furthest);
  // The hand of the row is late, never early, never by much, never the same.
  const auto late = [](float drift, float rate, double step) {
    fresh({{p::kPlay, 1.0f}, {p::kRow, 6.0f}, {p::kRate, rate}, {p::kDrift, drift}, {p::kRing, 0.04f}, {p::kHit, 1.0f}, {p::kNoise, 0.0f},
           {p::kTune, 12.0f}, {p::kBend, 0.0f}, {p::kSecondLevel, 0.0f}, {p::kAccent, 0.0f}, {p::kTouch, 0.0f}});
    device.note_on(1, 440.0f, 0.8f);
    const Mono x = heard(static_cast<float>(16.0 * step - 0.01));
    std::vector<double> by;
    for (int s = 0; s < 16; ++s) {
      size_t i = at(s * step);
      const size_t end = std::min(x.size(), at((s + 0.9) * step));
      while (i < end && std::fabs(x[i]) < 0.003f) ++i;
      by.push_back(1000.0 * (i / kRate - s * step));
    }
    return by;
  };
  const std::vector<double> strict = late(0.0f, 120.0f, 0.125), loose = late(1.0f, 120.0f, 0.125), quick = late(1.0f, 240.0f, 0.0625);
  HOLDS(deviation(strict) < 0.05, "with Drift at none the row is a clock (%.3f ms)", deviation(strict));
  HOLDS(deviation(loose) > 3.0 && *std::max_element(loose.begin(), loose.end()) < 32.0, "with all of it a hand (it strays by %.1f ms, %.1f at most)",
        deviation(loose), *std::max_element(loose.begin(), loose.end()));
  HOLDS(*std::max_element(quick.begin(), quick.end()) < 14.5, "which stays inside a quick step (%.1f ms)", *std::max_element(quick.begin(), quick.end()));
  // Keys let go and ways of playing changed while strokes are on their way.
  fresh({{p::kPlay, 2.0f}, {p::kRow, 6.0f}, {p::kRate, 240.0f}, {p::kDrift, 1.0f}, {p::kRing, 12.0f}, {p::kChoke, 1.0f}, {p::kNoiseTime, 0.01f}});
  livemix::kit::Rng dice;
  dice.seed(5u);
  for (int e = 0; e < 300; ++e) {
    const int key = static_cast<int>(5.0f * dice.uniform());
    if (dice.uniform() < 0.5f) device.note_on(key, note_hz(40.0f + 5.0f * key), 0.8f);
    else device.note_off(key);
    if (e % 10 == 0) device.set_param(p::kPlay, static_cast<float>(1 + (e / 10) % 4));
    render(device, 0.02f * dice.uniform(), kRate);
  }
  for (int key = 0; key < 5; ++key) device.note_off(key);
  render(device, 2.0f, kRate);
  // And one let go just as its second stroke is on its way, many times over.
  device.set_param(p::kPlay, 1.0f);
  double left = 0.0;
  for (int turn = 0; turn < 30; ++turn) {
    device.note_on(1, 110.0f, 0.8f);
    if (turn == 0) HOLDS(loudest(render(device, 0.002f, kRate)) > 0.0, "the first stroke answers the hand at once");
    render(device, turn == 0 ? 0.061f : 0.063f, kRate);
    device.note_off(1);
    render(device, 0.6f, kRate);
    left = std::max(left, loudest(render(device, 0.05f, kRate)));
  }
  HOLDS(left < 1.0e-4, "nothing it left is still held (%.2g)", left);
  HOLDS(loudest(render(device, 0.2f, kRate)) == 0.0, "a stroke on its way falls with its key");
}

static void check_swing() {
  // A hard stroke loses its first bloom sooner than the ring that follows,
  // and strokes piled on a ring that has not died settle.
  const Sets ring = with(kBare, {{p::kRing, 8.0f}, {p::kTouch, 0.0f}, {p::kHit, 0.3f}});
  const Mono x = stroke(ring, 50, 1.0f, 1.2f);
  const auto falls = [&](double from) { return db(rms(x, at(from), at(from + 0.05)) / rms(x, at(from + 0.3), at(from + 0.35))); };
  HOLDS(falls(0.05) > falls(0.8) + 0.8, "a hard stroke falls faster at first (%.1f dB, then %.1f)", falls(0.05), falls(0.8));
  strike(ring, note_hz(50), 1.0f);
  const double one = loudest(render(device, 0.1f, kRate));
  double piled = 0.0;
  for (int i = 0; i < 24; ++i) {
    device.note_on(1, note_hz(50), 1.0f);
    piled = std::max(piled, loudest(render(device, 4.0f / note_hz(50), kRate)));
  }
  HOLDS(piled < 2.0 * one, "strokes piled on a ring settle (%.2f times one)", piled / one);
}

static void check_touch_and_tap() {
  // Touch: how much of a stroke lies over the note, struck softly and hard.
  const auto over_note = [](float touch, float gain) {
    const Mono x = stroke({{p::kTouch, touch}, {p::kDrift, 0.0f}, {p::kTune, 0.0f}, {p::kNoise, 0.0f}}, 50, gain, 0.4f);
    return db(over(x, 300.0, 0.0, 0.3) / rms(x, 0, at(0.3)));
  };
  double before = -1.0;
  for (float touch : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const double range = over_note(touch, 1.0f) - over_note(touch, 0.35f);
    HOLDS(touch == 0.0f ? std::fabs(range) < 1.0 : range > before + 1.0, "Touch %.2f: force moves the tone by %.1f dB", touch, range);
    before = range;
  }
  // And beside the tick itself, a hard stroke wakes more of the second filter.
  const auto second = [](float gain) {
    return second_beside_first(stroke({{p::kTouch, 1.0f}, {p::kHit, 1.0f}, {p::kDrift, 0.0f}, {p::kNoise, 0.0f}, {p::kShake, 0.0f},
                                       {p::kGrit, 0.0f}, {p::kBend, 0.0f}, {p::kRing, 4.0f}}, 45, gain, 0.3f), 55.0);
  };
  HOLDS(second(1.0f) > second(0.35f) + 4.0, "a hard stroke wakes the second filter (%.1f and %.1f dB)", second(0.35f), second(1.0f));
  // A finger that leaps an octave is followed in milliseconds and not at once.
  strike({{p::kBend, 0.0f}}, 220.0f, 0.7f);
  render(device, 0.1f, kRate);
  device.note_finger(1, 0, 12.0f);
  render(device, 0.001f, kRate);
  const float soon = device.meter(StruckFilters::kMeterPitch);
  render(device, 0.04f, kRate);
  HOLDS(soon > 0.5f && soon < 6.0f && device.meter(StruckFilters::kMeterPitch) > 11.9f, "a leap of a finger is eased (%.1f, then %.1f)", soon,
        device.meter(StruckFilters::kMeterPitch));
  // Tap: from under the pitch to over it, the click stands higher over the note at every quarter.
  before = -300.0;
  for (float tap : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const Mono x = stroke({{p::kTap, tap}, {p::kDrift, 0.0f}, {p::kTune, 0.0f}, {p::kNoise, 0.0f}, {p::kHit, 0.7f}}, 50, 0.7f, 0.4f);
    const double click = db(over(x, 2500.0, 0.0, 0.01) / rms(x, at(0.05), at(0.2)));
    HOLDS(click > before + 2.0, "Tap %.2f lets the click out to %.1f dB beside the note", tap, click);
    before = click;
  }
  for (float midi : {38.0f, 62.0f, 86.0f}) {
    const double top = db(peak(stroke({{p::kTap, 1.0f}, {p::kHit, 1.0f}, {p::kDrift, 0.0f}}, midi, 0.7f, 0.2f)));
    HOLDS(top < -13.0, "and the bare stroke is no louder than a drum may be (key %.0f: %.1f dBFS)", midi, top);
  }
}

static void check_kit() {
  // Five keys on the row that uses all five drums, 250 ms to a step.
  const float keys[5] = {38, 50, 57, 62, 69};
  fresh({{p::kPlay, 2.0f}, {p::kRow, 6.0f}, {p::kRate, 60.0f}, {p::kDrift, 0.0f}, {p::kNoise, 0.0f}, {p::kRing, 0.8f}, {p::kSpread, 0.0f}});
  for (float key : keys) device.note_on(static_cast<int>(key), note_hz(key), 0.8f);
  const Mono x = heard(4.0f);
  const auto step_of = [](int drum) {
    const auto& row = livemix::struck_filters_rows::kRows[6];
    int s = 0;
    while (s < row.steps && row.step[s].offset != drum) ++s;
    return s;
  };
  const auto cents = [&](int drum, float up, double from, double to) {
    const double start = 0.25 * step_of(drum);
    return cents_off(x, note_hz(keys[drum] - 12.0f + up), start + from, start + to);
  };
  HOLDS(std::fabs(cents(0, 0.0f, 0.15, 0.25)) < 30.0, "the lowest key is a bass drum on its own pitch (%.0f cents)", cents(0, 0.0f, 0.15, 0.25));
  HOLDS(std::fabs(cents(3, 24.0f, 0.09, 0.19)) < 12.0, "the fourth is wood two octaves over its key (%.1f cents)", cents(3, 24.0f, 0.09, 0.19));
  const double drop = 0.25 * step_of(4);
  const double starts = pitch_at(x, drop + 0.012, 2), ends = pitch_at(x, drop + 0.15, 4);
  HOLDS(starts < 0.85 * ends, "the fifth is a drop that rises (%.0f to %.0f Hz)", starts, ends);
  const auto high = [&](int drum) {
    const double start = 0.25 * step_of(drum);
    return db(over(x, 700.0, start + 0.02, start + 0.1) / rms(x, at(start + 0.02), at(start + 0.1)));
  };
  HOLDS(high(2) > high(1) + 20.0 && high(2) > high(0) + 20.0, "and the third is metal, high over the skins (%.0f, %.0f, %.0f dB over 700 Hz)",
        high(2), high(1), high(0));
}

static void check_chance_of_place() {
  // By chance a drum is struck now in its middle and now at its rim.
  fresh({{p::kPlay, 4.0f}, {p::kRow, 6.0f}, {p::kRate, 60.0f}, {p::kDrift, 0.0f}, {p::kNoise, 0.0f}, {p::kRing, 0.5f}, {p::kTune, 0.0f},
         {p::kBend, 0.0f}, {p::kShake, 0.0f}, {p::kAccent, 0.0f}});
  device.note_on(1, 220.0f, 0.8f);
  std::vector<double> tones;
  for (int s = 0; s < 16; ++s) {
    const Mono x = heard(0.25f);
    const double low = tone_level(x, 220.0, kRate, at(0.03), at(0.18)), high = tone_level(x, 440.0, kRate, at(0.03), at(0.18));
    tones.push_back(second_beside_first(x, low > high ? 220.0 : 440.0));
  }
  HOLDS(deviation(tones) > 3.0, "by chance the place on the skin changes too (the second tone moves by %.1f dB)", deviation(tones));
}
