#pragma once

// The Glue Desk under the hand and under a host: knobs moved while it sounds,
// blocks of any size, other sample rates, bad input, sleep and cost.

#include "glue_desk_measure.h"

namespace glue_desk_test {

inline bool is_choice(int id) { return id == kPlace || id == kStrip || id == kEnds; }

// A low tone on a pushed desk while one control moves: the loudest 5 ms over
// 5 kHz, against the louder of the two ends at which it stands still.
inline void test_no_knob_clicks() {
  char label[160];
  const std::vector<float> x = sine(110.0f, 1.2f, kRate, 0.25f);
  const Settings base = {{kGain, 3}, {kLow, 4}, {kLowMid, 6}, {kHighMid, -4}, {kHigh, 4}, {kThreshold, -14}};
  const auto with = [&](int id, float value) {
    Settings s = base;
    s.push_back({id, value});
    return s;
  };
  double worst = -200.0;
  for (int id = 0; id < kNumParams; ++id) {
    const float low = kParamMin[id], high = kParamMax[id];
    const double still = std::max(loudest_top(through(x, with(id, low)), 24000), loudest_top(through(x, with(id, high)), 24000));
    // Once over the whole range and back as a hand turns, then thrown from end to end.
    for (int thrown = 0; thrown < 2; ++thrown) {
      prepare(with(id, low));
      std::vector<float> y;
      for (size_t n = 0; n < x.size(); n += 64) {
        if (n >= 14400 && (thrown || is_choice(id)) && (n / 64) % 60 == 0) {
          const int turn = static_cast<int>(n / 64 / 60);
          const float at = thrown ? static_cast<float>(turn % 2) : 0.5f - 0.5f * std::cos(1.1f * turn);
          desk().set_param(id, is_choice(id) ? std::round(low + at * (high - low)) : low + at * (high - low));
        } else if (n >= 14400 && !thrown && !is_choice(id)) {
          const float at = 0.5f - 0.5f * std::cos(6.2832f * static_cast<float>(n - 14400) / static_cast<float>(x.size() - 14400));
          desk().set_param(id, low + at * (high - low));
        }
        const std::vector<float> piece(x.begin() + static_cast<long>(n), x.begin() + static_cast<long>(std::min(x.size(), n + 64)));
        const Stereo out = run(desk(), piece);
        y.insert(y.end(), out.left.begin(), out.left.end());
      }
      const double moved = loudest_top(y, 13000);
      // The tone stands at -12 dBFS. A gain thrown by 30 dB bends on its way.
      const double room = id == kGain && thrown ? -64.0 : -76.0;
      std::snprintf(label, sizeof label, "%s of control %d leaves no click (%.1f dBFS over 5 kHz, %.1f standing)",
                    thrown ? "a throw" : "a turn", id, moved, still);
      EXPECT(moved < std::max(room, still + 3.0), label);
      if (still < -90.0 && !(id == kGain && thrown)) worst = std::max(worst, moved);
    }
  }
  std::printf("a knob that moves under a tone at -12 dBFS leaves %.1f dBFS over 5 kHz at the most\n", worst);
}

inline void test_blocks_and_rates() {
  char label[160];
  // Sound, a silence long enough to sleep in, and sound again, with knobs moved in the silence.
  const Settings settings = {{kPlace, 2}, {kGain, 6}, {kHiss, 0.6f}, {kLow, 5}, {kLowMid, 8}, {kLowCut, 40}, {kThreshold, -20}, {kAuto, 1}};
  const Stereo part = mix(-3.0f);
  const auto play = [&](int block) {
    prepare(settings);
    Stereo out = run(desk(), part.left, part.right, block);
    out = concat(out, run(desk(), silence(262144.0f / kRate, kRate), block));
    desk().set_param(kGain, 12.0f);
    desk().set_param(kLow, -4.0f);
    return concat(out, run(desk(), part.left, part.right, block));
  };
  const Stereo a = play(128);
  for (int block : {1, 2048}) {
    const Stereo b = play(block);
    double off = 0.0;
    for (size_t i = 0; i < a.size(); ++i) off = std::max(off, std::fabs(static_cast<double>(a.left[i]) - b.left[i]));
    std::snprintf(label, sizeof label, "blocks of %d and of 128 give the same across a silence (off by %g)", block, off);
    EXPECT(off < 1.0e-6, label);
  }

  for (float rate : {44100.0f, 96000.0f}) {
    const Settings hot = {{kPlace, 2}, {kGain, 6}, {kLow, 6}, {kLowMid, 9}, {kHighMid, 6}, {kHigh, 6}};
    double off = 0.0;
    for (float hz : {50.0f, 200.0f, 1000.0f, 3200.0f, 10000.0f}) {
      off = std::max(off, std::fabs(gain_at(hz, -10.0f, hot, rate) - gain_at(hz, -10.0f, hot)));
    }
    std::snprintf(label, sizeof label, "at %.0f Hz the desk is the same within 0.5 dB (%.2f)", rate, off);
    EXPECT(off < 0.5, label);
    prepare({}, rate);
    run(desk(), noise(0.3f, rate, 0.5f));
    render(desk(), 6.0f, rate);
    EXPECT(peak(render(desk(), 0.2f, rate).left) == 0.0, "and falls silent");
  }
}

inline void test_bad_input() {
  prepare({{kGain, 24}, {kLowMid, 15}, {kAmount, 2}});
  std::vector<float> x = noise(1.0f, kRate, 0.5f);
  for (size_t i = 0; i < 4000; i += 97) {
    x[i] = i % 2 ? std::nanf("") : (i % 3 ? INFINITY : -3.0e30f);
  }
  const Stereo y = run(desk(), x);
  for (size_t i = 0; i < 4000; i += 97) x[i] = 0.0f;
  prepare({{kGain, 24}, {kLowMid, 15}, {kAmount, 2}});
  EXPECT(finite(y.left) && y.left == run(desk(), x).left && peak(y.left) < 2.0, "what is no number is taken as silence");
  prepare({});
  const std::vector<float> after = run(desk(), sine(440.0f, 1.0f, kRate, 0.1f)).left;
  EXPECT(finite(after) && rms(after, 24000) > 0.05, "and leaves nothing behind");

  // The readings: at rest with nothing to hold, telling what is held, and at rest again asleep.
  prepare({{kPlace, 2}});
  run(desk(), sine(300.0f, 0.5f, kRate, kit::kHome));
  EXPECT(desk().meter(0) == 0.0f && desk().meter(1) < 0.2f && std::fabs(desk().meter(2) + 18.0f) < 1.5f, "nothing is held at home, and the level is read");
  run(desk(), sine(300.0f, 0.5f, kRate, 1.0f));
  EXPECT(desk().meter(0) < -3.0f && desk().meter(0) > -9.0f && desk().meter(1) > 0.5f, "the hold and the fader's giving way are read");
  EXPECT(desk().meter(4) > 0.3f && desk().meter(4) < 0.9f * -desk().meter(0), "and the part of the hold that half a second has left there");
  EXPECT(desk().meter(5) > 0.005f && desk().meter(5) < 0.3f, SAY("and how much of the wave is bent (%.3f)", desk().meter(5)));
  render(desk(), 30.0f, kRate);
  EXPECT(desk().meter(0) == 0.0f && desk().meter(1) == 0.0f && desk().meter(2) == -60.0f, "and rest asleep");
  EXPECT(desk().meter(4) == 0.0f && desk().meter(5) == 0.0f, "with nothing kept and nothing bent");

  // The turn of the level is what a tone comes out by, with what is given back;
  // what the desk does to the balance has four readings of its own.
  if (!circuit_alone) return;
  for (int place = 0; place < 3; ++place) {
    prepare({{kPlace, static_cast<float>(place)}, {kGain, 8}, {kThreshold, -14}, {kRatio, 4}, {kMakeup, 3}});
    const std::vector<float> in = sine(300.0f, 2.0f, kRate, 0.15f), out = run(desk(), in).left;
    const size_t from = in.size() * 3 / 4;
    const double heard = 20.0 * std::log10(rms(out, from) / rms(in, from));
    EXPECT(std::fabs(heard - desk().meter(3)) < 0.6, SAY("on a %s the turn is read: %.2f dB, heard %.2f", place_name(place), desk().meter(3), heard));
  }
}

inline void test_cost() {
  const Stereo x = mix(-3.0f);
  const char* names[4] = {"channel", "channel with its equaliser", "group", "sum"};
  const Settings settings[4] = {{}, {{kLowCut, 60}, {kLow, 4}, {kLowMid, 4}, {kHighMid, 4}, {kHigh, 4}}, {{kPlace, 1}}, {{kPlace, 2}}};
  for (int i = 0; i < 4; ++i) {
    double least = 1.0e9;
    for (int pass = 0; pass < 3; ++pass) {
      prepare(settings[i]);
      const double start = cpu_seconds();
      run(desk(), x.left, x.right);
      least = std::min(least, cpu_seconds() - start);
    }
    std::printf("cost of a %s: %.2f %% of real time (native)\n", names[i], 100.0 * least / (static_cast<double>(x.size()) / kRate));
    EXPECT(least < 0.1, "far under real time");
  }
}

}  // namespace glue_desk_test
