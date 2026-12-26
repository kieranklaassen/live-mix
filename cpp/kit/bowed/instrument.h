#pragma once

#include "string.h"

namespace livemix {
namespace bowed {

// What a bowed instrument is: every number in which a violin, a viola, a cello and
// a double bass are not alike. How a string is bowed, how a hand goes from note to
// note and how a line is shaped is the same work for all of them and stands in the
// files beside this one; how big, how heavy and how quick is said here, and each
// instrument fills in a table of its own (`cpp/devices/<id>/<id>_make.h`).
struct Instrument {
  static constexpr int kStrings = 4;
  static constexpr int kCoupled = 8;
  static constexpr int kMostLows = 12;
  static constexpr int kOutline = 14;
  static constexpr int kMostLearnt = 64;

  // The strings, from the low one up, and how far a finger may drag a note.
  BowedString::Make strings[kStrings] = {};
  float lowest_hz = 0.0f, highest_hz = 0.0f;

  // The bow: metres a second at the slowest and how many times that at the fastest,
  // the usual speed turned over, and the metres of hair there are.
  float draw_slowest = 0.0f, draw_range = 0.0f, draw_usual = 0.0f, hair = 0.0f;
  // Where it stands, as a share of the open string, at the board and against that at
  // the bridge; the same for the plucking finger; and how it follows a shorter string.
  float bow_far = 0.0f, bow_near = 0.0f, pluck_far = 0.0f, pluck_near = 0.0f, follows = 0.0f;
  float heavy_from = 0.0f;   // kg/s: from here on a string needs a firmer bow
  float full_bow = 0.0f;     // the middle of the playable weights, as a share of the upper edge
  float pluck = 0.0f;        // newtons, on a string of 1 kg/s

  // The hand: semitones that lie under it, how far up a string is still easy and
  // where it ends, for the lower strings and for the highest.
  float spans = 0.0f, easy_up = 0.0f, board_up = 0.0f, high_costs = 0.0f, high_costs_top = 0.0f;
  float open_costs = 0.0f;   // what keeps a slow note off an open string
  // Seconds a finger's way takes in the middle: a semitone, up to a fourth, a leap.
  float way_near = 0.0f, way_step = 0.0f, way_leap = 0.0f;
  float slide_least = 0.0f, slide_more = 0.0f, slide_far = 0.0f;  // and one that is heard
  // How wide a finger rolls at the full, in semitones, and from which note down (over
  // how many semitones) it rolls narrower and slower.
  float roll = 0.0f, roll_low = 0.0f, roll_low_span = 1.0f, roll_narrows = 0.0f, roll_slows = 0.0f;
  // What a bow takes off the pitch: cents, more for each hertz, less under a note.
  float flat = 0.0f, flat_hz = 0.0f, flat_low = 0.0f, flat_low_note = 0.0f;
  float trembles = 0.0f, trembles_low = 0.0f, trembles_low_note = 0.0f, trembles_high = 0.0f, trembles_high_hz = 0.0f;

  // The bridge and the resonances that move it: how high, how narrow, how easily
  // moved (s/kg), which of them is the wolf and how far that one can give way.
  float coupled_hz[kCoupled] = {}, coupled_q[kCoupled] = {}, coupled_ease[kCoupled] = {};
  int wolf = 0;
  float wolf_tame = 0.0f, wolf_wild = 0.0f, stiff = 0.0f;

  // The body as it is heard: the low resonances by name, the crowd over them (cycles
  // from one to the next and their width), and the outline of it all in dB.
  int lows = 0;
  float low_hz[kMostLows] = {};
  float low_q = 0.0f, low_q_more = 0.0f, space = 0.0f, space_more = 0.0f;
  float crowd_q = 0.0f, crowd_q_loose = 0.0f, crowd_q_more = 0.0f;
  float outline_hz[kOutline] = {}, outline_db[kOutline] = {};
  uint32_t grown = 0;        // no two trees are alike
  float beams_from = 0.0f, beams_over = 1.0f;  // from where on each part throws its own way
  float sways_from = 0.0f, sways_over = 1.0f;  // and comes and goes as the player moves
  float box_hz = 0.0f, box_q = 0.0f;           // under this it moves no air
  float bare_low = 0.0f, bare_high = 0.0f;     // the strings by themselves
  float near_hz = 0.0f, near = 0.0f, air_hz = 0.0f, air = 0.0f;  // over the last resonance
  float saddle_hz = 0.0f;    // the edge a wave loses over the bridge
  float rasp = 0.0f, rumble = 0.0f;            // the hair's own noise
  float mute_hz = 0.0f, mute_range = 0.0f;
  float evens = 0.0f;        // by which power of its impedance a string is louder
  float output = 0.0f, enough = 0.0f;
  // What a player has learnt of it: dB for each semitone from `learnt_hz` up.
  float heard_from = 0.0f, heard_to = 0.0f, learnt_hz = 1.0f;
  int learnt_count = 1;
  float learnt[kMostLearnt] = {};

  // The room round it.
  float room = 1.0f, room_low = 0.0f, room_edge = 0.0f;
};

}  // namespace bowed
}  // namespace livemix
