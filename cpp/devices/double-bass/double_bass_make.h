#pragma once

#include "../../kit/bowed/bowed.h"
#include "params.gen.h"

namespace livemix {
namespace double_bass {

// A double bass, in numbers. What each of them means is said in kit/bowed/instrument.h.
constexpr bowed::Instrument a_double_bass() {
  bowed::Instrument it;
  it.strings[0] = {41.25f, 3.5f, 4.4f, 5.0f, 6.0e-5f, 330.0f, 150.0f, 1200.0f, 850.0f, -7.0f, 1.2f, 210.0f};
  it.strings[1] = {55.0f, 2.6f, 4.2f, 5.1f, 8.0e-5f, 340.0f, 150.0f, 1600.0f, 1150.0f, -2.0f, 0.8f, 270.0f};
  it.strings[2] = {73.333f, 1.85f, 3.8f, 5.2f, 6.0e-5f, 360.0f, 160.0f, 2300.0f, 1650.0f, 1.0f, 0.5f, 340.0f};
  it.strings[3] = {97.778f, 1.35f, 3.6f, 5.3f, 5.0e-5f, 380.0f, 160.0f, 3300.0f, 2400.0f, 3.0f, 0.2f, 420.0f};
  it.lowest_hz = 24.0f, it.highest_hz = 1800.0f, it.extends = 4.0f;

  it.draw_slowest = 0.05f, it.draw_range = 8.0f, it.draw_usual = 7.0f, it.hair = 0.56f;
  it.bow_far = 0.2f, it.bow_near = 0.15f, it.pluck_far = 0.46f, it.pluck_near = 0.4f, it.follows = 0.45f;
  it.heavy_from = 1.3f, it.full_bow = 0.17f, it.pluck = 4.2f;
  it.pluck_quick = 0.0003f, it.pluck_soft = 0.0025f, it.pluck_lags = 0.006f, it.pluck_edge = 2.4f;
  it.turns_in = 0.034f, it.turn_floats = 0.6f, it.leans_edge = 34.0f; it.leans_loud = 0.6f;
  it.soft_far = 20.0f, it.loud_far = 3.0f, it.leans_place = 0.6f, it.leans_press = 0.25f, it.leans_roll = 1.9f;
  it.touches = 0.05f, it.touches_more = 2.6f, it.rings = 2.6f, it.springs = true;
  it.moves = 1.0f, it.opens = 1.0f, it.sways_least = 0.35f, it.roll_floats = 1.7f;
  it.plain_edge = 24.0f, it.thins = 0.75f, it.pads = 0.3f;

  it.spans = 3.0f, it.easy_up = 7.0f, it.board_up = 26.0f, it.high_costs = 1.3f, it.high_costs_top = 0.2f, it.open_costs = 14.0f;
  it.way_near = 0.038f, it.way_step = 0.032f, it.way_leap = 0.018f;
  it.slide_least = 0.13f, it.slide_more = 0.14f, it.slide_far = 0.014f;
  it.roll = 0.5f, it.roll_low = 43.0f, it.roll_low_span = 14.0f, it.roll_narrows = 0.45f, it.roll_slows = 0.15f;
  it.flat = 9.0f, it.flat_hz = 0.04f, it.flat_low = 0.2f, it.flat_low_note = 45.0f;
  it.trembles = 17.0f, it.trembles_low = 1.0f, it.trembles_low_note = 43.0f, it.trembles_high = 0.05f, it.trembles_high_hz = 200.0f;

  const float coupled[3][bowed::Instrument::kCoupled] = {{62.0f, 101.0f, 113.0f, 152.0f, 190.0f, 240.0f, 300.0f, 390.0f},
                                                         {14.0f, 20.0f, 50.0f, 24.0f, 26.0f, 28.0f, 30.0f, 30.0f},
                                                         {0.0022f, 0.0011f, 0.0f, 0.003f, 0.0028f, 0.0032f, 0.003f, 0.003f}};
  for (int k = 0; k < bowed::Instrument::kCoupled; ++k) {
    it.coupled_hz[k] = coupled[0][k];
    it.coupled_q[k] = coupled[1][k];
    it.coupled_ease[k] = coupled[2][k];
  }
  it.wolf = 2, it.wolf_tame = 0.0008f, it.wolf_wild = 0.075f, it.stiff = 0.0016f;

  it.lows = 11;
  const float low[] = {62.0f, 99.0f, 115.0f, 146.0f, 178.0f, 214.0f, 250.0f, 298.0f, 350.0f, 410.0f, 475.0f};
  for (int k = 0; k < it.lows; ++k) it.low_hz[k] = low[k];
  it.low_q = 8.0f, it.low_q_more = 1.3f, it.space = 6.0f, it.space_more = 0.0115f;
  it.crowd_q = 32.0f, it.crowd_q_loose = 13.0f, it.crowd_q_more = 0.005f;
  const float at[] = {22.0f, 33.0f, 41.0f, 62.0f, 100.0f, 150.0f, 240.0f, 350.0f, 500.0f, 750.0f, 1100.0f, 1600.0f, 2500.0f, 4500.0f};
  const float db[] = {-34.0f, -9.0f, -3.0f, 1.0f, 1.0f, 0.0f, 4.0f, 0.0f, -4.0f, -3.0f, -1.0f, -5.0f, -15.0f, -30.0f};
  for (int k = 0; k < bowed::Instrument::kOutline; ++k) it.outline_hz[k] = at[k], it.outline_db[k] = db[k];
  it.woods = 3, it.tilts_low = 110.0f, it.tilts_high = 600.0f;
  it.wood[0] = {1.0f, 0x0BA55u, 0.0f, 0.0f, 0.0f};
  it.wood[1] = {1.06f, 0x0B1A5u, -2.5f, 1.5f, 5.0f};
  it.wood[2] = {0.93f, 0x0B00Bu, 3.0f, -1.0f, -6.0f};
  it.beams_from = 160.0f, it.beams_over = 1000.0f, it.sways_from = 80.0f, it.sways_over = 300.0f;
  it.box_hz = 36.0f, it.box_q = 0.8f, it.bare_low = 1700.0f, it.bare_high = 80.0f;
  it.near_hz = 1500.0f, it.near = 0.5f, it.air_hz = 7500.0f, it.air = 1.6f, it.saddle_hz = 5500.0f;
  it.rasp = 0.045f, it.rumble = 2.6f, it.mute_hz = 3400.0f, it.mute_range = 0.11f;
  it.evens = 0.55f, it.output = 0.5f, it.enough = 2.1f;

  it.heard_from = 30.0f, it.heard_to = 3000.0f, it.learnt_hz = 32.703f;
  // One row for each wood.
  const float learnt[3][49] = {
      {1.7f, 2.9f, 2.4f, 2.6f, -0.6f, 2.1f, 1.7f, 3.0f, 3.4f, 4.5f, 6.3f, 6.6f,
       5.5f, 3.8f, 3.3f, 2.7f, 3.2f, 3.8f, 2.4f, 3.4f, 2.8f, 3.4f, 4.8f, 4.4f,
       2.3f, 1.2f, 3.1f, 2.8f, 3.8f, 6.4f, 3.5f, 1.3f, 2.9f, 3.8f, 3.6f, 6.6f,
       4.7f, 2.0f, 3.2f, 3.0f, 3.0f, 7.0f, 2.7f, -1.0f, 1.1f, 2.3f, 0.0f, 5.9f,
       12.3f},
      {1.5f, 2.8f, 1.3f, 1.6f, -0.8f, 0.6f, 0.8f, 0.2f, 2.0f, 1.4f, 3.3f, 3.9f,
       4.9f, 3.4f, 1.3f, 1.4f, 0.4f, 2.3f, 2.5f, 1.4f, 0.7f, 1.7f, 3.0f, 3.2f,
       2.6f, -0.3f, -0.3f, 1.7f, 1.7f, 3.0f, 4.6f, 2.6f, -0.9f, 1.8f, 3.7f, 3.5f,
       5.4f, 1.6f, 0.9f, 0.0f, 1.7f, 2.4f, 4.9f, 1.0f, -6.5f, 2.4f, 0.7f, 3.7f,
       1.3f},
      {1.5f, 3.8f, 3.1f, 2.7f, 0.8f, 3.3f, 4.9f, 4.7f, 6.4f, 6.8f, 8.4f, 5.9f,
       5.0f, 4.8f, 4.0f, 4.3f, 4.1f, 3.2f, 5.1f, 4.5f, 4.7f, 4.4f, 4.2f, 2.0f,
       2.3f, 4.3f, 3.8f, 4.4f, 6.5f, 3.0f, 2.4f, 4.1f, 4.1f, 4.3f, 6.8f, 3.7f,
       2.0f, 5.7f, 3.4f, 3.7f, 6.0f, 0.0f, 1.0f, 2.6f, 4.2f, 3.9f, 2.7f, 6.1f,
       3.5f}};
  it.learnt_count = 49;
  for (int w = 0; w < it.woods; ++w) {
    for (int k = 0; k < it.learnt_count; ++k) it.wood[w].learnt[k] = learnt[w][k];
  }

  it.room = 1.12f, it.room_low = 90.0f, it.room_edge = 2700.0f;
  return it;
}

struct Bass {
  static constexpr bowed::Instrument kIs = a_double_bass();
  static constexpr const float* kMin = kParamMin;
  static constexpr const float* kMax = kParamMax;
  static constexpr const float* kDefault = kParamDefault;
};

}  // namespace double_bass
}  // namespace livemix
