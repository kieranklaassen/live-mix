#pragma once

#include "../../kit/bowed/bowed.h"
#include "params.gen.h"

namespace livemix {
namespace solo_violin {

// A violin, in numbers. What each of them means is said in kit/bowed/instrument.h.
constexpr bowed::Instrument a_violin() {
  bowed::Instrument it;
  it.strings[0] = {195.556f, 0.34f, 4.0f, 5.0f, 6.0e-5f, 260.0f, 120.0f, 5200.0f, 3800.0f, -2.0f, 0.9f, 900.0f};
  it.strings[1] = {293.333f, 0.24f, 3.8f, 5.3f, 5.0e-5f, 300.0f, 130.0f, 7000.0f, 5000.0f, 0.0f, 0.6f, 1100.0f};
  it.strings[2] = {440.0f, 0.19f, 3.4f, 5.6f, 4.0e-5f, 340.0f, 140.0f, 9000.0f, 6500.0f, 1.0f, 0.4f, 1300.0f};
  it.strings[3] = {660.0f, 0.18f, 3.0f, 7.0f, 5.5e-5f, 460.0f, 170.0f, 14000.0f, 9500.0f, -1.0f, 0.55f, 1600.0f};
  it.lowest_hz = 40.0f, it.highest_hz = 4400.0f;

  it.draw_slowest = 0.07f, it.draw_range = 8.0f, it.draw_usual = 5.0f, it.hair = 0.65f;
  it.bow_far = 0.2f, it.bow_near = 0.11f, it.pluck_far = 0.42f, it.pluck_near = 0.14f, it.follows = 0.65f;
  it.heavy_from = 0.3f, it.full_bow = 0.135f, it.pluck = 2.2f;
  it.pluck_quick = 0.0002f, it.pluck_soft = 0.0018f, it.pluck_lags = 0.012f, it.pluck_edge = 1.7f;
  it.turns_in = 0.026f, it.turn_floats = 0.97f, it.turn_eases = 1.8f, it.rounds = 7.0f;
  it.turns_soft = 5.6f, it.turns_loud = 2.1f;
  it.soft_far = 20.6f, it.loud_far = 3.3f, it.leans_press = 0.1f, it.leans_roll = 1.0f;
  it.touches = 0.052f, it.touches_more = 9.0f, it.rings = 4.0f, it.springs = true;
  it.moves = 0.65f, it.rustles = 1.2f, it.opens = 0.6f, it.settles = 6.0f, it.sways_least = 0.5f, it.roll_floats = 1.7f;
  it.plain_edge = 24.0f, it.thins = 0.75f, it.pads = 0.5f;

  it.spans = 5.0f, it.easy_up = 10.0f, it.board_up = 30.0f, it.high_costs = 0.9f, it.high_costs_top = 0.05f, it.open_costs = 32.0f;
  it.way_near = 0.034f, it.way_step = 0.028f, it.way_leap = 0.010f;
  it.slide_least = 0.08f, it.slide_more = 0.1f, it.slide_far = 0.010f;
  it.roll = 0.6f, it.roll_low = 60.0f, it.roll_low_span = 10.0f, it.roll_narrows = 0.25f, it.roll_slows = 0.08f;
  it.flat = 6.0f, it.flat_hz = 0.01f, it.flat_low = 0.0f, it.flat_low_note = 60.0f;
  it.trembles = 14.0f, it.trembles_low = 0.5f, it.trembles_low_note = 62.0f, it.trembles_high = 0.015f, it.trembles_high_hz = 700.0f;

  const float coupled[3][bowed::Instrument::kCoupled] = {{282.0f, 400.0f, 446.0f, 470.0f, 548.0f, 700.0f, 900.0f, 1150.0f},
                                                         {14.0f, 26.0f, 38.0f, 24.0f, 34.0f, 28.0f, 28.0f, 28.0f},
                                                         {0.02f, 0.012f, 0.0f, 0.015f, 0.03f, 0.025f, 0.022f, 0.02f}};
  for (int k = 0; k < bowed::Instrument::kCoupled; ++k) {
    it.coupled_hz[k] = coupled[0][k];
    it.coupled_q[k] = coupled[1][k];
    it.coupled_ease[k] = coupled[2][k];
  }
  it.wolf = 2, it.wolf_tame = 0.006f, it.wolf_wild = 2.3f, it.stiff = 0.012f;

  it.lows = 11;
  const float low[] = {278.0f, 398.0f, 448.0f, 482.0f, 550.0f, 640.0f, 735.0f, 830.0f, 905.0f, 1000.0f, 1090.0f};
  for (int k = 0; k < it.lows; ++k) it.low_hz[k] = low[k];
  it.low_q = 12.0f, it.low_q_more = 2.0f, it.space = 18.0f, it.space_more = 0.009f;
  it.crowd_q = 46.0f, it.crowd_q_loose = 24.0f, it.crowd_q_more = 0.005f, it.crowd_uneven = 5.0f;
  const float at[] = {120.0f, 196.0f, 240.0f, 290.0f, 400.0f, 560.0f, 840.0f, 1250.0f, 1750.0f, 2350.0f, 3050.0f, 3900.0f, 5100.0f, 9000.0f};
  const float db[] = {-40.0f, -22.0f, -9.0f, -3.3f, -4.3f, -0.4f, -0.3f, -18.5f, -19.0f, -11.0f, -4.3f, -5.0f, -8.0f, -14.0f};
  for (int k = 0; k < bowed::Instrument::kOutline; ++k) it.outline_hz[k] = at[k], it.outline_db[k] = db[k];
  it.woods = 3, it.tilts_low = 420.0f, it.tilts_high = 2000.0f;
  it.wood[0] = {1.0f, 0x0F1DD1u, 0.0f, 0.0f, 0.0f};
  it.wood[1] = {1.035f, 0x0C1EA2u, -1.5f, -0.5f, 4.0f};
  it.wood[2] = {0.955f, 0x0DA2Cu, 2.5f, 1.0f, -6.0f};
  it.beams_from = 500.0f, it.beams_over = 2500.0f, it.sways_from = 300.0f, it.sways_over = 900.0f;
  it.box_hz = 240.0f, it.box_q = 0.8f, it.bare_low = 5000.0f, it.bare_high = 320.0f;
  it.near_hz = 5000.0f, it.near = 0.45f, it.air_hz = 10000.0f, it.air = 2.2f, it.saddle_hz = 14000.0f;
  it.rasp = 0.11f, it.rumble = 6.0f, it.rumble_hz = 1500.0f, it.rasp_climbs = 0.0f, it.mute_hz = 7500.0f, it.mute_range = 0.12f;
  it.evens = 0.55f, it.output = 0.5f, it.enough = 1.5f;

  it.heard_from = 180.0f, it.heard_to = 9000.0f, it.learnt_hz = 195.998f;
  // One row for each wood.
  const float learnt[3][49] = {
      {-5.9f, -2.9f, -1.5f, -2.6f, -1.0f, -1.3f, 2.7f, -0.3f, -3.1f, -2.8f, -1.8f, 0.4f,
       -2.9f, -1.1f, 0.5f, -2.7f, -2.8f, -1.3f, 2.5f, -2.3f, -3.7f, -2.8f, -1.3f, 1.1f,
       -4.3f, -1.2f, -2.4f, -4.8f, -9.9f, -3.3f, -5.8f, -3.1f, -8.9f, -6.2f, -3.7f, -5.3f,
       -3.0f, -5.2f, -4.9f, -5.6f, -7.1f, -6.0f, -7.5f, -1.9f, -10.5f, -6.2f, -2.3f, -9.7f,
       -2.0f},
      {-6.5f, -4.8f, -2.9f, -0.4f, -2.4f, -3.7f, -0.9f, 0.4f, -2.1f, -2.8f, -2.5f, -1.7f,
       -4.6f, -3.7f, -2.2f, 0.9f, -2.8f, -3.8f, -1.0f, -2.4f, -4.2f, -1.9f, -3.2f, -2.0f,
       -5.1f, -7.2f, -4.7f, -0.6f, -7.9f, -6.9f, -2.4f, -6.9f, -6.5f, -7.5f, -7.0f, -4.1f,
       -9.4f, -7.0f, -6.2f, -4.9f, -12.2f, -9.5f, -5.4f, -9.4f, -10.0f, -8.6f, -7.6f, -5.7f,
       -8.7f},
      {-5.2f, -1.0f, -1.3f, 0.7f, -1.2f, 2.8f, 0.5f, -1.2f, -0.9f, -0.8f, 1.7f, -2.6f,
       -1.6f, 0.0f, -0.1f, -1.2f, -1.0f, 3.3f, -2.2f, -3.8f, -0.6f, -0.7f, 3.9f, -4.4f,
       -2.2f, -3.0f, -1.0f, -3.9f, -3.0f, -1.8f, -5.8f, -3.9f, -2.2f, 0.0f, 0.2f, -7.8f,
       -6.1f, -7.6f, -1.7f, -0.4f, -1.1f, -2.9f, -3.8f, 0.9f, -2.5f, -6.1f, -0.4f, -13.6f,
       -7.8f}};
  it.learnt_count = 49;
  for (int w = 0; w < it.woods; ++w) {
    for (int k = 0; k < it.learnt_count; ++k) it.wood[w].learnt[k] = learnt[w][k];
  }

  it.room = 1.0f, it.room_low = 200.0f, it.room_edge = 3600.0f;
  return it;
}

struct Violin {
  static constexpr bowed::Instrument kIs = a_violin();
  static constexpr const float* kMin = kParamMin;
  static constexpr const float* kMax = kParamMax;
  static constexpr const float* kDefault = kParamDefault;
};

}  // namespace solo_violin
}  // namespace livemix
