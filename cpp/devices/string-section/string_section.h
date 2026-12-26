#pragma once

// String Section: the strings of an orchestra, forty people with a bow each.
//
//   keys ─► the seating: which rows play which key ─► a gesture for each group
//                                                        │  (each player's own delay)
//                                                        ▼
//   player: hand ─► length ┐
//           arm  ─► speed, weight ─► string (hair that grips and slips) ─► wood
//                                                        │
//   ten rows of four ─► the stage, left to right and front to back ─► room ─► out
//
// - A chord does not add players. The forty who are there share its keys out, as
//   an orchestrator would: the tune on top to the first violins, the bottom to the
//   low ones, nobody outside the notes their instrument sings on, no key left out.
// - What a group shares is when a note is wanted and how it is meant to grow and
//   sink. What a player has alone is everything else: a delay, a tuning, a roll, a
//   string, hair that runs out, wood.
// - There is no copy of anything, no chorus and no envelope: a chord is loud
//   because the bows go fast and beats because no two people are quite in tune.

#include "../../kit/kit.h"
#include "params.gen.h"
#include "string_section_row.h"

namespace livemix {

class StringSection : public kit::DeviceBase<string_section::kNumParams> {
 public:
  // Keys that sound at once: one for each row of four players.
  static constexpr int kVoices = 10;
  // Keys that go down within this long of each other are one chord.
  static constexpr float kChordSeconds = 0.06f;
  // How long those whose key was let go wait before they join a key still held.
  static constexpr float kReturnSeconds = 0.4f;

  void init(float sample_rate);
  void set_param(int id, float value);
  void process(int frames);
  void note_on(int note_id, float frequency, float gain);
  void note_off(int note_id);
  // Axis 0 draws the fingers along by semitones, 1 is how loud they play from
  // nothing, 0, to full, 1, and 2 moves the bows from the board, 0, to the bridge, 1.
  void note_finger(int note_id, int axis, float value);
  float meter(int index) const;

  // For a measuring program: who sits in which chair, from the basses in front, four
  // by four, to the back of the first violins.
  const string_section::Player& chair(int index) const { return player(index); }

 private:
  static constexpr int kKeys = 64;
  static constexpr int kPlayers = string_section::kRowsInAll * 4;
  static constexpr int kMostUnits = 10;
  static constexpr float kOutput = 0.053f;
  // Basses set an octave under the others play no higher than this.
  static constexpr float kBassesEnd = 50.0f;

  // Some players who are given a key together, the lower unit before the higher.
  struct Unit {
    int first = 0, count = 0;  // into order_
    int group = 0;
  };

  void apply(int id);
  void wake();
  void control();
  void deal();
  void seat();
  void begin_again();
  float likes(int group, float note) const;
  bool takes(int index, float note, float* shift) const;
  static float deeper(float note) { return note - 12.0f > 23.5f ? -12.0f : 0.0f; }
  float moves(const Unit& unit, int key) const;
  string_section::Gesture gesture(int group, const string_section::Key& key, float goes);
  void cue(string_section::Player& player, int key, const string_section::Gesture& gesture);
  string_section::Player& player(int index) { return rows_[index >> 2].players[index & 3]; }
  const string_section::Player& player(int index) const { return rows_[index >> 2].players[index & 3]; }
  bool sustains() const { return ask_.way != string_section::kShort && ask_.way != string_section::kThrown && ask_.way != string_section::kPlucked; }
  int find(int note_id) const;

  string_section::Row rows_[string_section::kRowsInAll];
  string_section::Key keys_[kKeys];
  string_section::Stage stage_;
  string_section::Room room_;
  string_section::Asked ask_;
  kit::Rng hands_;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  kit::Smoother volume_, room_mix_, mute_;
  // Who plays now, from the lowest chair up.
  int order_[kPlayers] = {};
  Unit units_[kMostUnits];
  int unit_count_ = 0, playing_ = 0;
  float middle_[string_section::kGroups] = {};
  float ways_[string_section::kGroups] = {};
  int strokes_[string_section::kGroups] = {};
  // How each group takes the swell: a little behind, and with a tide of its own.
  string_section::Wander tides_[string_section::kGroups], lags_[string_section::kGroups];
  float swells_[string_section::kGroups] = {};
  float dt_ = 1.0f / 750.0f, pace_ = 1.0f, usual_ = 0.65f;
  float muted_ = 0.0f, seats_gain_ = 1.0f;
  float returns_in_ = 0.0f;  // seconds until the keys that are held are dealt again, or 0
  long now_ = 0, last_on_ = 0;
  uint32_t count_ = 0;
  bool live_ = false, dealt_ = true, again_ = false, slept_ = true;
};

}  // namespace livemix

#include "string_section_deal.h"
#include "string_section_sound.h"
