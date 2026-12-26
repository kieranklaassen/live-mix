#pragma once

#include "../../kit/bowed/bowed.h"
#include "params.gen.h"

namespace livemix {
namespace solo_viola {

// A viola, in numbers. What each of them means is said in kit/bowed/instrument.h.
constexpr bowed::Instrument a_viola() {
  bowed::Instrument it;
  it.strings[0] = {130.37f, 0.55f, 4.2f, 4.8f, 8.0e-5f, 280.0f, 130.0f, 3000.0f, 2200.0f, -5.0f, 1.1f, 600.0f};
  it.strings[1] = {195.556f, 0.37f, 3.9f, 5.1f, 6.0e-5f, 300.0f, 130.0f, 4800.0f, 3500.0f, -1.0f, 0.7f, 850.0f};
  it.strings[2] = {293.333f, 0.26f, 3.6f, 5.3f, 5.0e-5f, 330.0f, 140.0f, 6400.0f, 4600.0f, 1.0f, 0.5f, 1000.0f};
  it.strings[3] = {440.0f, 0.23f, 3.3f, 5.6f, 4.0e-5f, 360.0f, 150.0f, 9000.0f, 6400.0f, 3.0f, 0.2f, 1100.0f};
  it.lowest_hz = 32.0f, it.highest_hz = 3600.0f;

  it.draw_slowest = 0.06f, it.draw_range = 8.0f, it.draw_usual = 5.8f, it.hair = 0.64f;
  it.bow_far = 0.205f, it.bow_near = 0.12f, it.pluck_far = 0.42f, it.pluck_near = 0.14f, it.follows = 0.65f;
  it.heavy_from = 0.36f, it.full_bow = 0.135f, it.pluck = 2.2f;
  it.pluck_quick = 0.00025f, it.pluck_soft = 0.0022f, it.pluck_lags = 0.012f, it.pluck_edge = 1.8f;
  it.turns_in = 0.024f, it.turn_floats = 0.97f, it.turn_eases = 1.5f, it.rounds = 5.0f;
  it.turns_soft = 5.6f, it.turns_loud = 2.1f;
  it.soft_far = 20.0f, it.loud_far = 3.0f, it.leans_press = 0.1f, it.leans_roll = 1.4f;
  it.touches = 0.052f, it.touches_more = 9.0f, it.rings = 4.0f, it.springs = true;
  it.moves = 0.8f, it.opens = 0.7f, it.settles = 9.0f, it.rustles = 1.0f, it.sways_least = 0.5f, it.roll_floats = 1.7f;
  it.plain_edge = 15.0f, it.thins = 0.75f, it.pads = 0.45f;

  it.spans = 5.0f, it.easy_up = 9.0f, it.board_up = 29.0f, it.high_costs = 1.0f, it.high_costs_top = 0.1f, it.open_costs = 32.0f;
  it.way_near = 0.034f, it.way_step = 0.028f, it.way_leap = 0.012f;
  it.slide_least = 0.09f, it.slide_more = 0.11f, it.slide_far = 0.011f;
  it.roll = 0.68f, it.roll_low = 55.0f, it.roll_low_span = 10.0f, it.roll_narrows = 0.35f, it.roll_slows = 0.12f;
  it.flat = 7.0f, it.flat_hz = 0.014f, it.flat_low = 0.0f, it.flat_low_note = 60.0f;
  it.trembles = 15.0f, it.trembles_low = 0.7f, it.trembles_low_note = 57.0f, it.trembles_high = 0.02f, it.trembles_high_hz = 500.0f;

  const float coupled[3][bowed::Instrument::kCoupled] = {{222.0f, 332.0f, 368.0f, 410.0f, 445.0f, 560.0f, 720.0f, 920.0f},
                                                         {14.0f, 26.0f, 40.0f, 24.0f, 32.0f, 28.0f, 28.0f, 28.0f},
                                                         {0.016f, 0.01f, 0.0f, 0.012f, 0.022f, 0.02f, 0.018f, 0.016f}};
  for (int k = 0; k < bowed::Instrument::kCoupled; ++k) {
    it.coupled_hz[k] = coupled[0][k];
    it.coupled_q[k] = coupled[1][k];
    it.coupled_ease[k] = coupled[2][k];
  }
  it.wolf = 2, it.wolf_tame = 0.004f, it.wolf_wild = 0.36f, it.stiff = 0.009f;

  it.lows = 11;
  const float low[] = {220.0f, 328.0f, 366.0f, 402.0f, 446.0f, 520.0f, 600.0f, 690.0f, 770.0f, 860.0f, 950.0f};
  for (int k = 0; k < it.lows; ++k) it.low_hz[k] = low[k];
  it.low_q = 11.0f, it.low_q_more = 1.8f, it.space = 15.0f, it.space_more = 0.0095f;
  it.crowd_q = 34.0f, it.crowd_q_loose = 14.0f, it.crowd_q_more = 0.004f;
  const float at[] = {80.0f, 131.0f, 175.0f, 220.0f, 300.0f, 370.0f, 440.0f, 600.0f, 900.0f, 1250.0f, 1900.0f, 2600.0f, 4200.0f, 8000.0f};
  const float db[] = {-40.0f, -15.0f, -6.0f, 0.0f, -2.0f, 3.0f, 2.0f, -3.0f, -4.0f, -11.0f, -9.0f, -3.0f, -8.0f, -20.0f};
  for (int k = 0; k < bowed::Instrument::kOutline; ++k) it.outline_hz[k] = at[k], it.outline_db[k] = db[k];
  it.woods = 3, it.tilts_low = 330.0f, it.tilts_high = 1500.0f;
  it.wood[0] = {1.0f, 0x0A170u, 0.0f, 0.0f, 0.0f};
  it.wood[1] = {1.05f, 0x0A15Eu, -2.0f, 2.0f, 3.5f};
  it.wood[2] = {0.95f, 0x0A1D4u, 2.5f, -1.0f, -6.0f};
  it.beams_from = 400.0f, it.beams_over = 2200.0f, it.sways_from = 230.0f, it.sways_over = 750.0f;
  it.box_hz = 185.0f, it.box_q = 0.8f, it.bare_low = 4000.0f, it.bare_high = 250.0f;
  it.near_hz = 3800.0f, it.near = 0.4f, it.air_hz = 9500.0f, it.air = 1.4f, it.saddle_hz = 12000.0f;
  it.rasp = 0.125f, it.rumble = 5.0f, it.rumble_hz = 1300.0f, it.rasp_climbs = 0.0f, it.mute_hz = 6500.0f, it.mute_range = 0.115f;
  it.evens = 0.55f, it.output = 0.5f, it.enough = 1.5f;

  it.heard_from = 120.0f, it.heard_to = 7500.0f, it.learnt_hz = 130.813f;
  // One row for each wood.
  const float learnt[3][49] = {
      {-5.1f, -3.2f, -1.3f, -3.7f, -2.2f, -1.7f, 0.2f, -1.9f, -2.2f, 1.3f, -0.2f, -1.6f,
       -1.6f, -2.5f, -1.3f, -3.5f, -1.5f, -1.3f, 0.9f, -2.2f, -2.2f, 1.0f, -1.1f, -2.8f,
       -0.8f, -1.3f, 0.3f, -2.7f, -2.8f, -0.9f, -1.4f, -2.5f, -6.5f, -4.1f, -1.4f, -5.6f,
       -3.2f, -5.4f, -1.1f, -6.7f, -3.4f, -2.1f, -4.2f, -15.8f, -7.1f, -10.0f, -6.2f, -3.9f,
       -5.8f},
      {-5.9f, -4.1f, -4.9f, -2.5f, -5.6f, -2.9f, -2.5f, -2.4f, -2.6f, -2.7f, 0.8f, -1.6f,
       -3.7f, -3.1f, -4.0f, -3.2f, -4.0f, -1.6f, -1.4f, -1.7f, -2.0f, -2.7f, 1.0f, -1.9f,
       -2.4f, -1.4f, -1.1f, -0.1f, -4.4f, -3.8f, -2.8f, -2.9f, -3.9f, -5.3f, -3.9f, -2.3f,
       -3.2f, -4.6f, -1.5f, -7.1f, -6.1f, -5.6f, -9.6f, -8.9f, -4.2f, -5.1f, -9.8f, -10.1f,
       -5.2f},
      {-5.0f, -0.5f, -2.6f, -1.3f, -1.3f, 1.0f, -1.2f, -1.2f, 1.3f, 0.1f, 0.0f, 0.3f,
       -1.0f, 0.1f, -1.5f, -0.4f, -1.3f, 1.7f, -1.3f, -2.4f, 1.3f, -0.4f, 0.7f, 0.3f,
       -1.3f, 1.0f, -1.4f, -2.3f, 1.4f, -0.0f, 2.1f, -3.9f, 0.3f, 1.5f, 4.3f, -6.1f,
       -3.2f, -0.5f, -6.0f, -3.6f, 1.7f, -1.0f, -3.0f, -4.3f, -3.0f, -8.2f, -1.5f, -0.6f,
       -6.7f}};
  it.learnt_count = 49;
  for (int w = 0; w < it.woods; ++w) {
    for (int k = 0; k < it.learnt_count; ++k) it.wood[w].learnt[k] = learnt[w][k];
  }

  it.room = 1.0f, it.room_low = 170.0f, it.room_edge = 3300.0f;
  return it;
}

struct Viola {
  static constexpr bowed::Instrument kIs = a_viola();
  static constexpr const float* kMin = kParamMin;
  static constexpr const float* kMax = kParamMax;
  static constexpr const float* kDefault = kParamDefault;
};

}  // namespace solo_viola
}  // namespace livemix
