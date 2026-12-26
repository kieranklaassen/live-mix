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
  static constexpr int kMostWoods = 3;

  // One maker's box beside another's: how much smaller than the first (its notes go
  // up by that), another tree, and dB that the low, the middle and the high part of
  // the outline are over the first one's. What a player has learnt of it: dB for each
  // semitone from `learnt_hz` up.
  struct Wood {
    float smaller = 1.0f;
    uint32_t grown = 0;
    float low = 0.0f, middle = 0.0f, high = 0.0f;
    float learnt[kMostLearnt] = {};
  };

  // The strings, from the low one up, and how far a finger may drag a note.
  BowedString::Make strings[kStrings] = {};
  float lowest_hz = 0.0f, highest_hz = 0.0f;
  // Semitones the lowest string goes on under its nut, on a board of its own with a
  // gate over the nut: open it is as deep as that, and stopped where it is not.
  float extends = 0.0f;

  // The bow: metres a second at the slowest and how many times that at the fastest,
  // the usual speed turned over, and the metres of hair there are.
  float draw_slowest = 0.0f, draw_range = 0.0f, draw_usual = 0.0f, hair = 0.0f;
  // Where it stands, as a share of the open string, at the board and against that at
  // the bridge; the same for the plucking finger; and how it follows a shorter string.
  float bow_far = 0.0f, bow_near = 0.0f, pluck_far = 0.0f, pluck_near = 0.0f, follows = 0.0f;
  float heavy_from = 0.0f;   // kg/s: from here on a string needs a firmer bow
  float full_bow = 0.0f;     // the middle of the playable weights, as a share of the upper edge
  float pluck = 0.0f;        // newtons, on a string of 1 kg/s
  // Seconds in which a hard finger lets go and what a soft one takes over that, the
  // share of a period it takes besides, and how much more of its edge a string keeps when no hair lies on it.
  float pluck_quick = 0.0f, pluck_soft = 0.0f, pluck_lags = 0.0f, pluck_edge = 1.0f;
  float turns_in = 0.0f, turn_floats = 0.0f, turn_eases = 1.0f;  // seconds a turn takes, how much of the weight goes meanwhile, how far the arm slows into it
  // Seconds after which a bow turns under a held note, very soft and very loud, however
  // much hair is left: nobody draws one to its end.
  float turns_soft = 0.0f, turns_loud = 0.0f;
  float rounds = 0.0f;       // dB less edge for each octave a note lies over 500 Hz
  // From a breath to all there is: dB a very soft key and a very hard one lie farther
  // out than the usual touch would take them, how much lighter and heavier the bow lies
  // with that, and how much narrower and wider the finger rolls. The colour stays nearly
  // what it is: players who are 10 or 20 dB softer keep it within 2.
  float soft_far = 0.0f, loud_far = 0.0f, leans_press = 0.0f, leans_roll = 0.0f;
  // How a thrown stick meets the string: seconds it stays there and periods more, and
  // whether the string rings on under it as long as it can.
  float touches = 0.0f, touches_more = 0.0f;
  float rings = 0.0f;        // seconds a string of 220 Hz sings on when the stick is off it
  bool springs = false;
  float plain_edge = 15.0f;  // dB from the usual place of the bow to the farthest
  float thins = 0.0f;        // how much of the low part is left out at the bridge
  float pads = 0.0f;         // by which power of its shortness a finger takes more of a string's edge

  // How far the arm goes from where it means to be over a held note, in tenths of a
  // second to some seconds: speed, weight and place each by itself. 0 is not at all.
  float moves = 0.0f;
  float opens = 0.0f;        // how many times longer a slow note takes to come out of the air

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
  float rustles = 0.0f;      // how much of the hair is heard where any note of its own begins
  float settles = 0.0f;      // and how much of it is heard for a while where a joined one does
  float roll_floats = 1.0f;  // how unlike the last each turn of it comes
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
  float crowd_q = 0.0f, crowd_q_loose = 0.0f, crowd_q_more = 0.0f, crowd_uneven = 3.0f;
  float outline_hz[kOutline] = {}, outline_db[kOutline] = {};
  int woods = 1;
  Wood wood[kMostWoods] = {};  // no two trees are alike
  float tilts_low = 1.0f, tilts_high = 1.0f;  // Hz: where a wood's low and high part lie
  float beams_from = 0.0f, beams_over = 1.0f;  // from where on each part throws its own way
  float sways_from = 0.0f, sways_over = 1.0f, sways_least = 0.1f;  // and comes and goes as the player moves
  float box_hz = 0.0f, box_q = 0.0f;           // under this it moves no air
  float bare_low = 0.0f, bare_high = 0.0f;     // the strings by themselves
  float near_hz = 0.0f, near = 0.0f, air_hz = 0.0f, air = 0.0f;  // over the last resonance
  float saddle_hz = 0.0f;    // the edge a wave loses over the bridge
  float rasp = 0.0f, rumble = 0.0f, rumble_hz = 420.0f;            // the hair's own noise, and by which
  float rasp_climbs = 0.0f;                    // power of the pitch it is more higher up
  float mute_hz = 0.0f, mute_range = 0.0f;
  float evens = 0.0f;        // by which power of its impedance a string is louder
  float output = 0.0f, enough = 0.0f;
  float heard_from = 0.0f, heard_to = 0.0f, learnt_hz = 1.0f;
  int learnt_count = 1;

  // The room round it.
  float room = 1.0f, room_low = 0.0f, room_edge = 0.0f;
};

}  // namespace bowed
}  // namespace livemix
