#pragma once

// The input of the Cassette Desk, its corners, and what happens when a control
// is thrown.

#include "cassette_desk_test_sound.h"

namespace cassette_desk_test {

using namespace livemix::cassette_desk;

constexpr float kOn = 1.0f, kOff = 2.0f;  // the choices of Tape after By place

// A cheap input that is turned up gets tight and boxy: its own corners close
// in from both ends. The adding amplifier of a group stays full.
inline void test_corners() {
  const auto lean = [](float place, float drive, float hz) {
    const Setting here = still({{kPlace, place}, {kGain, drive}, {kTape, kOff}});
    return response(here, hz, -46.0f) - response(here, 1000.0f, -46.0f);
  };
  double before = 1.0;
  for (float drive : {0.0f, 12.0f, 24.0f, 30.0f}) {
    const double low = lean(0.0f, drive, 50.0f), top = lean(0.0f, drive, 12000.0f);
    say("gain %g: a channel's input leaves %+.1f dB at 50 Hz and %+.1f at 12 kHz", drive, low, top);
    EXPECT(low < before - 0.05 && top < 0.3, label);
    if (drive == 0.0f) EXPECT(std::fabs(low) < 0.3 && std::fabs(top) < 0.3, "with no gain it is whole");
    before = low;
  }
  EXPECT(before < -5.0 && before > -12.0 && lean(0.0f, 30.0f, 12000.0f) < -2.0, "at the top it is thin and slow");
  EXPECT(std::fabs(lean(1.0f, 30.0f, 50.0f)) < 0.6 && std::fabs(lean(1.0f, 30.0f, 12000.0f)) < 0.6, "a group has neither");
}

// Whatever holds the lows, letting go of it under a loud low note throws
// nothing out: no sample is far over what stands before or after.
inline void test_letting_go() {
  const std::vector<float> x = sine(40.0f, 2.0f, kRate, 0.9f);
  for (float place : {0.0f, 1.0f, 2.0f})
    for (int id : {static_cast<int>(kGain), static_cast<int>(kAmount), static_cast<int>(kTape), static_cast<int>(kLow)}) {
      const float from = id == kTape ? kOn : kParamMax[id], to = id == kTape ? kOff : kParamMin[id];
      double most_of = 0.0;
      start(still({{kPlace, place}, {kGain, 12.0f}, {id, to}}));
      most_of = peak(run(desk, x).left);
      start(still({{kPlace, place}, {kGain, 12.0f}, {id, from}}));
      const Stereo first = run(desk, std::vector<float>(x.begin(), x.begin() + 48150));
      most_of = std::max<double>(most_of, peak(first.left));
      desk.set_param(id, to);
      const Stereo then = run(desk, std::vector<float>(x.begin() + 48150, x.end()));
      say("place %g, control %d let go under 40 Hz: %.2f at the most, %.2f standing", place, id, peak(then.left), most_of);
      EXPECT(peak(then.left) < 1.2 * most_of && then.size() > 1000, label);
    }
}

// Every knob thrown from end to end and back while a low tone sounds, against
// the same tone with the knob standing at either end.
inline void test_clicks() {
  const std::vector<float> x = sine(110.0f, 1.0f, kRate, 0.35f);
  const Setting busy = {{kLow, 3.0f}, {kHigh, 3.0f}, {kGain, 4.0f}, {kWow, 0.6f}};
  double worst = -200.0;
  for (int id = 0; id < kNumParams; ++id) {
    const float ends[2] = {kParamMin[id], kParamMax[id]};
    double calm = 0.0;
    for (float value : ends) {
      start(with(busy, {{id, value}}));
      calm = std::max(calm, edge(run(desk, x).left, 24000, 48000));
    }
    start(with(busy, {{id, ends[0]}}));
    Stereo y = run(desk, std::vector<float>(x.begin(), x.begin() + 24000));
    for (int part = 0; part < 4; ++part) {
      desk.set_param(id, ends[1 - part % 2]);
      const auto from = x.begin() + 24000 + part * 6000;
      y = concat(y, run(desk, std::vector<float>(from, from + 6000)));
    }
    const double moved = edge(y.left, 24000, 48000);
    const double over = db(std::max(moved - calm, 1.0e-9));
    worst = std::max(worst, over);
    std::snprintf(label, sizeof label, "control %d thrown end to end: %.0f dBFS over 5 kHz, %.0f standing still", id, db(moved), db(calm));
    EXPECT(over < -58.0, label);
  }
  say("of %d controls thrown end to end the loudest adds %.0f dBFS over 5 kHz", static_cast<int>(kNumParams), worst);
}

}  // namespace cassette_desk_test
