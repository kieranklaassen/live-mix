#pragma once

#include "../../kit/bowed/bowed.h"
#include "params.gen.h"

namespace livemix {
namespace solo_cello {

// A cello, in numbers. What each of them means is said in kit/bowed/instrument.h.
constexpr bowed::Instrument a_cello() {
  bowed::Instrument it;
  // C, G, D and A, a pure fifth from one to the next as they are tuned by ear.
  it.strings[0] = {65.186f, 1.5f, 4.2f, 5.37f, 8.0e-5f, 320.0f, 190.0f, 1900.0f, 1400.0f, -8.5f, 1.3f, 380.0f};
  it.strings[1] = {97.778f, 1.0f, 3.8f, 5.61f, 6.0e-5f, 360.0f, 180.0f, 3600.0f, 2700.0f, 0.5f, 0.75f, 600.0f};
  it.strings[2] = {146.667f, 0.72f, 3.4f, 5.43f, 4.0e-5f, 420.0f, 170.0f, 5400.0f, 3700.0f, 2.5f, 0.5f, 700.0f};
  it.strings[3] = {220.0f, 0.55f, 3.2f, 5.66f, 2.5e-5f, 420.0f, 170.0f, 8000.0f, 5600.0f, 5.0f, 0.1f, 800.0f};
  it.lowest_hz = 26.0f, it.highest_hz = 3600.0f;

  it.draw_slowest = 0.05f, it.draw_range = 8.0f, it.draw_usual = 7.0f, it.hair = 0.66f;
  it.bow_far = 0.21f, it.bow_near = 0.135f, it.pluck_far = 0.42f, it.pluck_near = 0.14f, it.follows = 0.45f;
  it.heavy_from = 0.7f, it.full_bow = 0.135f, it.pluck = 2.2f;
  it.pluck_quick = 0.00035f, it.pluck_soft = 0.0045f, it.pluck_lags = 0.02f;
  it.turns_in = .02f, it.turn_floats = 0.97f, it.turns_soft = 5.6f, it.turns_loud = 2.1f;
  it.moves = 0.8f, it.sways_least = 0.5f, it.roll_floats = 1.7f, it.plain_edge = 11.0f;

  it.spans = 5.0f, it.easy_up = 8.0f, it.board_up = 31.0f, it.high_costs = 1.1f, it.high_costs_top = 0.1f, it.open_costs = 32.0f;
  it.way_near = 0.055f, it.way_step = 0.028f, it.way_leap = 0.012f;
  it.slide_least = 0.1f, it.slide_more = 0.12f, it.slide_far = 0.012f;
  it.roll = 0.54f, it.roll_low = 50.0f, it.roll_low_span = 13.0f, it.roll_narrows = 0.55f, it.roll_slows = 0.17f;
  it.flat = 10.0f, it.flat_hz = 0.023f, it.flat_low = 0.2f, it.flat_low_note = 52.0f;
  it.trembles = 16.5f, it.trembles_low = 1.0f, it.trembles_low_note = 50.0f, it.trembles_high = 0.035f, it.trembles_high_hz = 350.0f;

  const float coupled[3][bowed::Instrument::kCoupled] = {{97.0f, 138.0f, 174.0f, 219.0f, 292.0f, 368.0f, 455.0f, 570.0f},
                                                         {14.0f, 18.0f, 60.0f, 26.0f, 26.0f, 28.0f, 30.0f, 30.0f},
                                                         {0.008f, 0.004f, 0.0f, 0.014f, 0.010f, 0.012f, 0.011f, 0.009f}};
  for (int k = 0; k < bowed::Instrument::kCoupled; ++k) {
    it.coupled_hz[k] = coupled[0][k];
    it.coupled_q[k] = coupled[1][k];
    it.coupled_ease[k] = coupled[2][k];
  }
  it.wolf = 2, it.wolf_tame = 0.002f, it.wolf_wild = 0.19f, it.stiff = 0.004f;

  it.lows = 11;
  const float low[] = {97.0f, 138.0f, 174.0f, 204.0f, 238.0f, 283.0f, 340.0f, 402.0f, 470.0f, 540.0f, 596.0f};
  for (int k = 0; k < it.lows; ++k) it.low_hz[k] = low[k];
  it.low_q = 9.0f, it.low_q_more = 1.4f, it.space = 9.0f, it.space_more = 0.0125f;
  it.crowd_q = 34.0f, it.crowd_q_loose = 14.0f, it.crowd_q_more = 0.004f;
  // A box too small for the lowest notes, a plain up to two and a half thousand with
  // the bridge's own hill at its end, and a steep fall behind it.
  const float at[] = {60.0f, 97.0f, 138.0f, 204.0f, 300.0f, 450.0f, 600.0f, 800.0f, 1100.0f, 1500.0f, 2100.0f, 2700.0f, 3600.0f, 5200.0f};
  const float db[] = {-44.0f, -9.0f, -6.0f, 0.0f, 1.0f, 0.0f, -2.0f, -3.0f, -3.0f, -0.5f, 5.5f, 1.0f, -8.5f, -20.5f};
  for (int k = 0; k < bowed::Instrument::kOutline; ++k) it.outline_hz[k] = at[k], it.outline_db[k] = db[k];
  it.wood[0].grown = 0x0CE110u;
  it.beams_from = 250.0f, it.beams_over = 1500.0f, it.sways_from = 130.0f, it.sways_over = 480.0f;
  it.box_hz = 98.0f, it.box_q = 0.9f, it.bare_low = 2600.0f, it.bare_high = 160.0f;
  it.near_hz = 2200.0f, it.near = 0.6f, it.air_hz = 9000.0f, it.air = 2.4f, it.saddle_hz = 9000.0f;
  it.rasp = 0.04f, it.rumble = 2.0f, it.mute_hz = 5200.0f, it.mute_range = 0.105f;
  it.evens = 0.55f, it.output = 0.5f, it.enough = 2.1f;

  it.heard_from = 60.0f, it.heard_to = 4500.0f, it.learnt_hz = 65.406f;
  const float learnt[] = {
      -6.0f, -2.2f, -4.1f, -1.7f, -2.3f, -1.3f, -2.4f, -1.9f, -0.8f, -1.7f, -0.1f, -2.1f,
      -4.5f, -1.1f, -1.9f, -0.7f, -1.4f, 0.5f, -1.4f, -1.9f, 0.4f, -1.7f, 2.0f, 0.6f,
      -2.1f, -0.4f, -1.1f, 1.5f, 0.1f, 1.0f, 0.5f, 0.1f, 1.5f, -0.0f, 3.3f, 1.1f,
      -0.9f, 1.1f, 2.1f, 4.3f, 1.9f, 4.6f, 3.0f, 3.0f, 3.5f, -1.6f, 3.5f, 5.4f,
      2.3f};
  it.learnt_count = 49;
  for (int k = 0; k < it.learnt_count; ++k) it.wood[0].learnt[k] = learnt[k];

  it.room = 1.0f, it.room_low = 140.0f, it.room_edge = 3000.0f;
  return it;
}

struct Cello {
  static constexpr bowed::Instrument kIs = a_cello();
  static constexpr const float* kMin = kParamMin;
  static constexpr const float* kMax = kParamMax;
  static constexpr const float* kDefault = kParamDefault;
};

}  // namespace solo_cello
}  // namespace livemix
