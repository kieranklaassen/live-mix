#pragma once

// Part of punch_desk_test.cpp: hiss, clicks, bad input, blocks, rates, cost.

namespace {

void test_hiss() {
  const std::vector<float> x = then(sine(200.0f, 1.0f, kRate, 1.0e-4f), silence(4.0f, kRate));
  const Stereo half = through({{kHiss, 0.5f}}, x, x), full = through({{kHiss, 1.0f}}, x, x);
  EXPECT(peak(through({}, x), at(1.2)) < 1.0e-6, "no hiss at rest");
  EXPECT_NEAR(db(rms(half.left, at(1.2), at(2.2))), -72.0, 1.5, "half the hiss is -72 dBFS");
  EXPECT_NEAR(db(rms(full.left, at(1.2), at(2.2))), -52.0, 1.5, "all of it is -52 dBFS");
  EXPECT(std::fabs(correlation(full.left, full.right, at(1.2), at(2.2))) < 0.05, "the two sides hiss by themselves");
  EXPECT(peak(full.left, at(4.3)) == 0.0, "and it fades away in a silence");
}

// The loudest sample over 5 kHz between two moments.
double edge(const std::vector<float>& x, size_t from, size_t to) {
  kit::Curve cut;
  cut.init(kRate);
  cut.low_cut(5000.0f);
  kit::Section once, twice;
  double most = 0.0;
  for (size_t i = 0; i < std::min(to, x.size()); ++i) {
    float l = x[i], r = 0.0f;
    once.process(&l, &r, cut), twice.process(&l, &r, cut);
    if (i > from) most = std::max(most, std::fabs(static_cast<double>(l)));
  }
  return most;
}

// A knob thrown from one end to the other while a tone sounds, and turned by
// hand twice the way in half a second, a step each block, against the tone
// with the knob standing still.
void test_clicks() {
  const std::vector<float> x = plus(sine(110.0f, 0.5f, kRate, 0.3f), sine(415.0f, 0.5f, kRate, 0.15f));
  // Where a knob does something: bands up, driven.
  const Knobs patch = {{kGain, 6.0f}, {kLow, 6.0f}, {kMiddle, -6.0f}, {kHigh, 6.0f}, {kStrip, 5.0f}};
  const double plain = edge(through(patch, x), at(0.1), at(0.45));
  const auto moved = [&](int id, const std::function<float(double)>& where) {
    lay(patch);
    std::vector<float> y;
    for (size_t done = 0; done + 128 <= x.size(); done += 128) {
      device.set_param(id, kit::lerp(kParamMin[id], kParamMax[id], where(static_cast<double>(done) / static_cast<double>(x.size()))));
      y = then(y, run(device, std::vector<float>(x.begin() + static_cast<long>(done), x.begin() + static_cast<long>(done) + 128)).left);
    }
    return edge(y, at(0.1), at(0.45));
  };
  double worst = -200.0;
  int which = 0;
  for (int id = 0; id < kNumParams; ++id) {
    const double still = std::max(edge(through(with(patch, {{id, kParamMin[id]}}), x), at(0.1), at(0.45)), edge(through(with(patch, {{id, kParamMax[id]}}), x), at(0.1), at(0.45)));
    const double up = moved(id, [](double t) { return t < 0.5 ? 0.0f : 1.0f; }), down = moved(id, [](double t) { return t < 0.5 ? 1.0f : 0.0f; });
    const double hand = moved(id, [](double t) { return static_cast<float>(0.5 - 0.5 * std::cos(4.0 * kPi * t)); });
    const double thrown = db(std::max(up, down) - still), turned = db(hand - std::max(still, plain));
    if (std::max(thrown, turned) > worst) worst = std::max(thrown, turned), which = id;
    std::snprintf(label, sizeof label, "knob %d thrown: %.0f dBFS over 5 kHz beyond what stands there; turned by hand %.0f", id, thrown, turned);
    EXPECT(thrown < (id == kOutput ? -40.0 : -54.0) && turned < (id == kOutput ? -36.0 : -54.0), label);
  }
  say("the loudest edge of a knob that moves: %.0f dBFS (knob %d)", worst, which);
}

void test_bad_input() {
  std::vector<float> x = noise(0.5f, kRate, 0.5f);
  for (size_t i = 3000; i < 3400; ++i) x[i] = std::nanf("");
  x[5000] = INFINITY, x[5001] = -INFINITY, x[5002] = 1.0e30f;
  for (size_t i = 6000; i < 7000; ++i) x[i] = i % 2 ? 5000.0f : -5000.0f;
  for (int place = 0; place < 3; ++place) {
    const Stereo y = through(in(place, {{kGain, 18.0f}, {kAmount, 2.0f}, {kSnap, 1.0f}, {kIron, 1.0f}, {kLow, 12.0f}, {kHigh, 12.0f}}), x, x);
    EXPECT(finite(y.left) && finite(y.right), "input that is no number does no harm");
    device.set_param(kGain, 0.0f);
    EXPECT(peak(render(device, 8.0f, kRate).left, at(7.5)) == 0.0, "and it is silent again after it");
  }
}

void test_blocks_and_rates() {
  // Alike at any block, across a silence in which knobs were turned.
  const std::vector<float> first = stroke(80.0f, 0.9f, 0.4096f);
  const Knobs patch = {{kGain, 6.0f}, {kLow, 5.0f}, {kHigh, 3.0f}, {kHiss, 0.4f}, {kPlace, 1.0f}};
  Stereo kept[3];
  const int blocks[3] = {1, 128, 2048};
  for (int i = 0; i < 3; ++i) {
    lay(patch);
    std::vector<float> x = first;
    x.resize(2048 * 190, 0.0f);
    Stereo y = run(device, x, blocks[i]);
    for (const Knob& knob : Knobs{{kLow, -8.0f}, {kPlace, 2.0f}, {kSnap, 0.9f}, {kStrip, 12.0f}, {kShelves, 1.0f}}) device.set_param(knob.id, knob.value);
    std::vector<float> late = then(std::vector<float>(1500, 0.0f), first);
    late.resize(2048 * 12, 0.0f);
    kept[i] = concat(y, run(device, late, blocks[i]));
  }
  double apart = 0.0;
  for (int i = 1; i < 3; ++i)
    for (size_t n = 0; n < kept[0].size(); ++n) apart = std::max(apart, std::fabs(static_cast<double>(kept[i].left[n]) - kept[0].left[n]));
  EXPECT(apart < 1.0e-6, say("blocks of 1, 128 and 2048 across a silence: %.0f dBFS apart", db(apart)));

  // Alike at every rate.
  double most = 0.0;
  for (float rate : {44100.0f, 96000.0f}) {
    for (float level : {-18.0f, -2.0f}) {
      for (float hz : {60.0f, 500.0f, 6500.0f}) {
        const Knobs knobs = {{kPlace, 2.0f}, {kHigh, 6.0f}};
        most = std::max(most, std::fabs(response(knobs, hz, level, rate) - response(knobs, hz, level)));
      }
      const auto third = [&](float r) { return harmonic(through({{kPlace, 2.0f}}, sine(500.0f, 0.4f, r, gain(level)), r), 500.0, 3, r); };
      EXPECT_NEAR(third(rate), third(kRate), 1.0, "the harmonics are the same at every rate");
    }
  }
  EXPECT(most < 0.35, "the levels are the same at every rate");
}

void test_cost() {
  const std::vector<float> x = noise(4.0f, kRate, 0.3f);
  double most = 0.0;
  for (int place = 0; place < 3; ++place) {
    const std::clock_t start = std::clock();
    through(in(place, {{kLow, 4.0f}, {kMiddle, -3.0f}, {kHigh, 4.0f}, {kHiss, 0.3f}}), x);
    most = std::max(most, static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC / 4.0 * 100.0);
  }
  // A loaded machine; the figure that counts is the module's.
  EXPECT(most < 12.0, say("cost of the dearest place with everything on: %.2f %% of real time (native)", most));
}

}  // namespace
