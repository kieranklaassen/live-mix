#pragma once

// Part of punch_desk_test.cpp: hiss, clicks, bad input, blocks, rates, cost.

namespace {

void test_hiss() {
  std::vector<float> x = sine(200.0f, 5.0f, kRate, 1.0e-4f);
  for (size_t i = at(1.0); i < x.size(); ++i) x[i] = 0.0f;
  const Stereo quiet = through({}, x, x), half = through({{kHiss, 0.5f}}, x, x), full = through({{kHiss, 1.0f}}, x, x);
  const double low = db(rms(half.left, at(1.2), at(2.2))), high = db(rms(full.left, at(1.2), at(2.2)));
  std::printf("hiss: %.0f dBFS half way and %.0f at the top\n", low, high);
  EXPECT(peak(quiet.left, at(1.2)) < 1.0e-6, "no hiss at rest");
  EXPECT_NEAR(low, -72.0, 1.5, "half the hiss is -72 dBFS");
  EXPECT_NEAR(high, -52.0, 1.5, "all of it is -52 dBFS");
  EXPECT(std::fabs(correlation(full.left, full.right, at(1.2), at(2.2))) < 0.05, "the two sides hiss by themselves");
  EXPECT(peak(full.left, at(4.3)) == 0.0, "and it fades away in a silence");
}

// The loudest sample over 5 kHz between two moments.
double edge(const std::vector<float>& x, size_t from, size_t to) {
  kit::Curve cut;
  cut.init(kRate);
  cut.low_cut(5000.0f);
  kit::Section one, two;
  double most = 0.0;
  for (size_t i = 0; i < std::min(to, x.size()); ++i) {
    float l = x[i], r = 0.0f;
    one.process(&l, &r, cut);
    two.process(&l, &r, cut);
    if (i > from) most = std::max(most, std::fabs(static_cast<double>(l)));
  }
  return most;
}

// A knob thrown from one end to the other while a tone sounds, against the
// tone with the knob standing at each end.
void test_clicks() {
  std::vector<float> x = sine(110.0f, 0.5f, kRate, 0.3f);
  const std::vector<float> above = sine(415.0f, 0.5f, kRate, 0.15f);
  for (size_t i = 0; i < x.size(); ++i) x[i] += above[i];
  // Where a knob does something: bands up, driven.
  const Knobs patch = {{kGain, 6.0f}, {kLow, 6.0f}, {kMiddle, -6.0f}, {kHigh, 6.0f}, {kStrip, 5.0f}};
  double worst = -200.0;
  int which = 0;
  for (int id = 0; id < kNumParams; ++id) {
    for (int way = 0; way < 2; ++way) {
      const float a = way ? kParamMax[id] : kParamMin[id], b = way ? kParamMin[id] : kParamMax[id];
      const double before = edge(through(with(patch, {{id, a}}), x), at(0.2), at(0.45));
      const double after = edge(through(with(patch, {{id, b}}), x), at(0.2), at(0.45));
      device.init(kRate);
      for (const Knob& knob : patch) device.set_param(knob.id, knob.value);
      device.set_param(id, a);
      const std::vector<float> first(x.begin(), x.begin() + 12800), rest(x.begin() + 12800, x.end());
      Stereo y = run(device, first);
      device.set_param(id, b);
      y = concat(y, run(device, rest));
      const double over = db(edge(y.left, at(0.2), at(0.45)) - std::max(before, after));
      if (over > worst) worst = over, which = id;
      std::snprintf(label, sizeof label, "knob %d thrown %s: %.0f dBFS over 5 kHz beyond what stands there", id, way ? "down" : "up", over);
      EXPECT(over < (id == kOutput ? -40.0 : -54.0), label);
    }
  }
  std::printf("the loudest edge of a thrown knob: %.0f dBFS (knob %d)\n", worst, which);
  // And turned by hand, twice the way in half a second, in steps of a block.
  for (int id = 0; id < kNumParams; ++id) {
    device.init(kRate);
    for (const Knob& knob : patch) device.set_param(knob.id, knob.value);
    std::vector<float> y;
    double most = 0.0;
    for (int end = 0; end < 2; ++end) most = std::max(most, edge(through(with(patch, {{id, end ? kParamMax[id] : kParamMin[id]}}), x), at(0.1), at(0.45)));
    most = std::max(most, edge(through(patch, x), at(0.1), at(0.45)));
    for (size_t done = 0; done + 128 <= x.size(); done += 128) {
      const float turn = 0.5f - 0.5f * std::cos(4.0f * kit::kPi * static_cast<float>(done) / static_cast<float>(x.size()));
      device.set_param(id, kit::lerp(kParamMin[id], kParamMax[id], turn));
      const Stereo part = run(device, std::vector<float>(x.begin() + done, x.begin() + done + 128));
      y.insert(y.end(), part.left.begin(), part.left.end());
    }
    const double over = db(edge(y, at(0.1), at(0.45)) - most);
    std::snprintf(label, sizeof label, "knob %d turned by hand: %.0f dBFS over 5 kHz beyond what stands there", id, over);
    EXPECT(over < (id == kOutput ? -36.0 : -54.0), label);
  }
}

void test_bad_input() {
  std::vector<float> x = noise(0.5f, kRate, 0.5f);
  for (size_t i = 3000; i < 3400; ++i) x[i] = std::nanf("");
  x[5000] = INFINITY, x[5001] = -INFINITY, x[5002] = 1.0e30f;
  for (size_t i = 6000; i < 7000; ++i) x[i] = i % 2 ? 5000.0f : -5000.0f;
  for (int place = 0; place < 3; ++place) {
    const Knobs knobs = {{kPlace, static_cast<float>(place)}, {kGain, 18.0f}, {kAmount, 2.0f}, {kSnap, 1.0f}, {kIron, 1.0f}, {kLow, 12.0f}, {kHigh, 12.0f}};
    const Stereo y = through(knobs, x, x);
    EXPECT(finite(y.left) && finite(y.right), "input that is no number does no harm");
    device.set_param(kGain, 0.0f);
    const std::vector<float> tail = render(device, 8.0f, kRate).left;
    EXPECT(peak(tail, at(7.5)) == 0.0, "and it is silent again after it");
  }
}

void test_blocks_and_rates() {
  // Alike at any block, across a silence in which knobs were turned.
  const std::vector<float> first = scaled(stroke(80.0f, 0.9f, 0.4096f * 1.0f), 1.0f);
  const Knobs patch = {{kGain, 6.0f}, {kLow, 5.0f}, {kHigh, 3.0f}, {kHiss, 0.4f}, {kPlace, 1.0f}};
  Stereo kept[3];
  const int blocks[3] = {1, 128, 2048};
  for (int i = 0; i < 3; ++i) {
    device.init(kRate);
    for (const Knob& knob : patch) device.set_param(knob.id, knob.value);
    std::vector<float> x = first;
    x.resize(2048 * 190, 0.0f);
    Stereo y = run(device, x, blocks[i]);
    for (const Knob& knob : Knobs{{kLow, -8.0f}, {kPlace, 2.0f}, {kSnap, 0.9f}, {kStrip, 12.0f}, {kShelves, 1.0f}}) device.set_param(knob.id, knob.value);
    std::vector<float> late(1500, 0.0f);
    late.insert(late.end(), first.begin(), first.end());
    late.resize(2048 * 12, 0.0f);
    kept[i] = concat(y, run(device, late, blocks[i]));
  }
  double apart = 0.0;
  for (int i = 1; i < 3; ++i)
    for (size_t n = 0; n < kept[0].size(); ++n) apart = std::max(apart, std::fabs(static_cast<double>(kept[i].left[n]) - kept[0].left[n]));
  std::printf("blocks of 1, 128 and 2048 across a silence: %.0f dBFS apart\n", db(apart));
  EXPECT(apart < 1.0e-6, "the output does not depend on the block across a silence");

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
    const std::vector<float> y = through({{kGain, 8.0f}}, std::vector<float>(1, 0.0f), rate);
    EXPECT(finite(y), "runs at the rate");
  }
  std::printf("44.1 and 96 kHz: within %.2f dB of 48\n", most);
  EXPECT(most < 0.35, "the levels are the same at every rate");
}

void test_cost() {
  const std::vector<float> x = noise(4.0f, kRate, 0.3f);
  const Knobs bands = {{kLow, 4.0f}, {kMiddle, -3.0f}, {kHigh, 4.0f}, {kHiss, 0.3f}};
  const auto cost = [&](const Knobs& knobs) {
    double least = 1.0e9;
    for (int turn = 0; turn < 2; ++turn) {
      const std::clock_t start = std::clock();
      through(knobs, x);
      least = std::min(least, static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC / 4.0 * 100.0);
    }
    return least;
  };
  const double none = cost({{kAmount, 0.0f}});
  double most = 0.0;
  for (int place = 0; place < 3; ++place) {
    const Knobs here = {{kPlace, static_cast<float>(place)}};
    const double plain = cost(here), all = cost(with(here, bands));
    most = std::max(most, all);
    std::printf("cost of a %s: %.2f %% of real time, %.2f %% with the equaliser and hiss (native)\n", kPlaces[place], plain, all);
  }
  std::printf("cost with no amount: %.2f %%\n", none);
  EXPECT(most < 12.0, "a place costs little");  // a loaded machine; the figure that counts is the module's
}

}  // namespace
