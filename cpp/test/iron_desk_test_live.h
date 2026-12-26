#pragma once

// The Iron Desk under the hand and under a host: knobs moved while it sounds,
// blocks of any size, other sample rates, bad input, sleep and cost.

#include "iron_desk_measure.h"

namespace iron_desk_test {

inline bool is_choice(int id) { return id == kPlace || id == kLowCut || id == kLowAt || id == kMiddleAt; }

// A low tone on a pushed desk while one control moves: the loudest 5 ms over
// 5 kHz, against the louder of the two ends at which it stands still.
inline void test_no_knob_clicks() {
  char label[160];
  const std::vector<float> x = sine(110.0f, 1.2f, kRate, 0.25f);
  const Settings base = {{kGain, 3}, {kLow, 4}, {kMiddle, 6}, {kHigh, 4}};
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

// A core that a loud low note has filled lets go quietly when what drives it
// is turned to its floor, in one step or as fast as a hand: no peak over the
// louder of what went in and what stands before and after.
inline void test_a_full_core_lets_go() {
  double worst = -200.0;
  const auto fall = [&](int id, float from, float to, const Settings& base) {
    for (float level : {0.0f, 6.0f}) {
      for (int steps : {1, 15}) {
        for (size_t at = 40000; at < 41200; at += 300) {  // a turn of 40 Hz, in quarters
          prepare(base);
          desk().set_param(id, from);
          const std::vector<float> x = sine(40.0f, 1.6f, kRate, gain(level));
          std::vector<float> y;
          const auto play = [&](size_t begin, size_t end) {
            const std::vector<float> out = run(desk(), std::vector<float>(x.begin() + static_cast<long>(begin), x.begin() + static_cast<long>(end))).left;
            y.insert(y.end(), out.begin(), out.end());
          };
          play(0, at);
          for (int i = 1; i <= steps; ++i) {
            desk().set_param(id, from + (to - from) * static_cast<float>(i) / static_cast<float>(steps));
            play(at + static_cast<size_t>(i - 1) * 16, at + static_cast<size_t>(i) * 16);
          }
          play(at + static_cast<size_t>(steps) * 16, x.size());
          const auto most = [&](size_t begin, size_t end) {
            return peak(std::vector<float>(y.begin() + static_cast<long>(begin), y.begin() + static_cast<long>(end)));
          };
          const double stands = std::max({static_cast<double>(gain(level)), static_cast<double>(most(at - 4800, at)), static_cast<double>(most(y.size() - 4800, y.size()))});
          worst = std::max(worst, db(most(at, y.size()) / stands));
        }
      }
    }
  };
  for (int place = 0; place < 3; ++place) {
    const float p = static_cast<float>(place);
    for (float g : {0.0f, 18.0f}) {
      fall(kIron, 1.0f, 0.0f, {{kPlace, p}, {kGain, g}});
      fall(kAmount, 2.0f, 0.0f, {{kPlace, p}, {kGain, g}, {kIron, 1}});
      fall(kAmount, 2.0f, 0.3f, {{kPlace, p}, {kGain, g}});
      for (int next = 0; next < 3; ++next) {
        if (next != place) fall(kPlace, p, static_cast<float>(next), {{kGain, g}, {kAmount, 2}, {kIron, 1}});
      }
    }
    fall(kGain, 24.0f, -6.0f, {{kPlace, p}});
    fall(kGain, 24.0f, -6.0f, {{kPlace, p}, {kAmount, 2}, {kIron, 1}});
  }
  std::printf("a drive turned down under a loud 40 Hz note leaves a peak of %+.1f dB at the most over what stands\n", worst);
  EXPECT(worst < 2.0, "a full core lets go quietly");
}

inline void test_blocks_and_rates() {
  char label[160];
  // Sound, a silence long enough to sleep in, and sound again, with knobs moved in the silence.
  const Settings settings = {{kPlace, 2}, {kGain, 6}, {kHiss, 0.6f}, {kLow, 5}, {kMiddle, 8}, {kLowCut, 1}};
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
    const Settings hot = {{kPlace, 2}, {kGain, 6}, {kLow, 6}, {kMiddle, 9}, {kMiddleAt, 3}, {kHigh, 6}};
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
  prepare({{kGain, 24}, {kMiddle, 18}, {kAmount, 2}});
  std::vector<float> x = noise(1.0f, kRate, 0.5f);
  for (size_t i = 0; i < 4000; i += 97) {
    x[i] = i % 2 ? std::nanf("") : (i % 3 ? INFINITY : -3.0e30f);
  }
  const Stereo y = run(desk(), x);
  for (size_t i = 0; i < 4000; i += 97) x[i] = 0.0f;
  prepare({{kGain, 24}, {kMiddle, 18}, {kAmount, 2}});
  EXPECT(finite(y.left) && y.left == run(desk(), x).left, "what is no number is taken as silence");
  EXPECT(peak(y.left) < 3.0, "and the rest stays held, with the desk as hot as it goes");
  prepare({});
  const std::vector<float> after = run(desk(), sine(440.0f, 1.0f, kRate, 0.1f)).left;
  EXPECT(finite(after) && rms(after, 24000) > 0.05, "and leaves nothing behind");

  // The readings for the display: quiet asleep, and near home at home.
  prepare({});
  run(desk(), sine(60.0f, 1.0f, kRate, kit::kHome));
  EXPECT(std::fabs(desk().meter(0)) < 1.0f && desk().meter(1) > 0.01f && desk().meter(1) < 0.3f, "the level and the core are read at home");
  render(desk(), 6.0f, kRate);
  EXPECT(desk().meter(0) < -50.0f && desk().meter(1) == 0.0f, "and rest asleep");
  EXPECT(std::fabs(desk().meter(3)) < 0.01f, "with the level turned by nothing");
  for (int i : {2, 4, 5, 6}) EXPECT(desk().meter(i) == 0.0f, "and nothing given, forward, rounded or bent");
  prepare({{kGain, 10}});
  run(desk(), sine(400.0f, 1.0f, kRate, 0.3f));
  EXPECT(desk().meter(3) < -1.0f && desk().meter(3) > -9.0f, "pushed, the level is turned down");
  EXPECT(desk().meter(4) > 0.2f && desk().meter(6) > 0.02f && desk().meter(6) < 0.3f, "the middle comes forward and some of the wave is bent");
}

inline void test_cost() {
  const Stereo x = mix(-3.0f);
  const char* names[4] = {"channel", "channel with its equaliser", "group", "sum"};
  const Settings settings[4] = {{}, {{kLowCut, 1}, {kLow, 4}, {kMiddle, 4}, {kHigh, 4}}, {{kPlace, 1}}, {{kPlace, 2}}};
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

}  // namespace iron_desk_test
