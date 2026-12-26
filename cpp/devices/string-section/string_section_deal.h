#pragma once

// String Section, keys and players: who plays what. See string_section.h.

#include "string_section.h"

namespace livemix {

inline int StringSection::find(int note_id) const {
  for (int k = 0; k < kKeys; ++k) {
    if (keys_[k].id == note_id) return k;
  }
  return -1;
}

inline void StringSection::note_on(int note_id, float frequency, float gain) {
  if (!(frequency > 0.0f) || note_id < 0) return;
  if (!(gain >= 0.0f)) gain = 0.7f;
  note_off(note_id);
  if (!live_) {
    wake();
    live_ = true;
  }
  // A place nobody plays for any more, or else the oldest key gives up its own.
  int place = -1, oldest = 0;
  for (int k = 0; k < kKeys && place < 0; ++k) {
    if (keys_[k].id < 0 && keys_[k].players == 0 && !keys_[k].deals) place = k;
    if (keys_[k].id >= 0 && (keys_[oldest].id < 0 || keys_[k].order < keys_[oldest].order)) oldest = k;
  }
  if (place < 0) {
    note_off(keys_[oldest].id);
    place = oldest;
  }
  const float gap = static_cast<float>(now_ - last_on_) / sample_rate();
  if (gap > kChordSeconds) {
    pace_ += 0.6f * (kit::clamp(gap, 0.08f, 2.0f) - pace_);
    last_on_ = now_;
  }
  string_section::Key& key = keys_[place];
  key = string_section::Key();
  key.id = key.was = note_id;
  key.note = kit::hz_to_midi(kit::clamp(frequency, 24.0f, 4200.0f));
  key.gain = kit::clamp(gain, 0.02f, 1.0f);
  key.born = now_;
  key.order = ++count_;
  key.deals = true;
  dealt_ = false;
  returns_in_ = 0.0f;
}

inline void StringSection::note_off(int note_id) {
  if (note_id < 0) return;
  const int k = find(note_id);
  if (k < 0) return;
  string_section::Key& key = keys_[k];
  key.id = -1;
  if (key.deals) return;  // it goes on being dealt, and is played as short as it was
  // A line: where the next key came while this one was still held, the players who
  // had not gone over with the others go now. Where this one came over a key that is
  // still held, they go back to it: at once if nobody has it, and else when no other
  // key has come for a while, so that a tune over a held chord does not fall back
  // into it between its notes.
  int next = -1;
  if (sustains()) {
    float nearest = 13.0f;
    int under = -1;
    for (int j = 0; j < kKeys; ++j) {
      const string_section::Key& other = keys_[j];
      if (other.id < 0 || other.deals) continue;
      const float after = static_cast<float>(other.born - key.born) / sample_rate(), ago = static_cast<float>(now_ - other.born) / sample_rate();
      const float far = std::fabs(other.note - key.note);
      if (after > kChordSeconds && ago < 0.25f && far < nearest) {
        nearest = far;
        next = j;
      }
      if (-after > kChordSeconds && (under < 0 || other.order > keys_[under].order)) under = j;
    }
    if (next < 0 && under >= 0) {
      bool alone = true;
      for (int i = 0; i < kPlayers; ++i) alone = alone && (player(i).wanted_key() != under || player(i).free());
      if (alone) next = under;
      if (!alone) returns_in_ = kReturnSeconds;
    }
  }
  string_section::Gesture together[string_section::kGroups];
  bool drawn[string_section::kGroups] = {};
  for (int i = 0; i < kPlayers; ++i) {
    string_section::Player& one = player(i);
    if (one.key == k && one.rings()) one.hush();
    if (one.wanted_key() != k || (!one.sounds() && !one.waits())) continue;
    const int group = (i >> 2) / string_section::kRowsOfGroup;
    float shift = 0.0f;
    if (next >= 0 && takes(i, keys_[next].note, &shift)) {
      if (!drawn[group]) together[group] = gesture(group, keys_[next], keys_[next].note - key.note);
      drawn[group] = true;
      string_section::Gesture mine = together[group];
      mine.shift = shift;
      cue(one, next, mine);
    } else {
      one.stop((0.006f + 0.07f * ask_.apart) * (0.4f * one.late() + 0.6f * hands_.uniform()));
    }
  }
}

inline void StringSection::note_finger(int note_id, int axis, float value) {
  if (!live_ || note_id < 0 || axis < 0 || axis > 2 || std::isnan(value)) return;
  // The key that is down under this id, or else the newest that was.
  int k = find(note_id);
  if (k < 0) {
    for (int j = 0; j < kKeys; ++j) {
      if (keys_[j].was == note_id && keys_[j].players > 0 && (k < 0 || keys_[j].order > keys_[k].order)) k = j;
    }
  }
  if (k < 0) return;
  string_section::Felt& felt = keys_[k].felt;
  if (axis == 0) felt.bend = kit::clamp(value, -48.0f, 48.0f);
  if (axis == 1) {
    felt.press = kit::clamp(value, 0.0f, 1.0f);
    felt.pressed = true;
  }
  if (axis == 2) felt.slide = kit::clamp(value, 0.0f, 1.0f);
}

// Who sits where, by the knobs that say who plays.
inline void StringSection::seat() {
  using namespace string_section;
  const int part = static_cast<int>(param(kPart) + 0.5f);  // 0 all, 1 the firsts, down to 5 the basses
  const int seats = static_cast<int>(param(kSeats) + 0.5f);  // one each, four, eight
  const int rows = seats == 2 ? 2 : 1, chairs = seats == 0 ? 1 : 4;
  // Fewer people sit a little nearer, so that they are not simply softer.
  seats_gain_ = seats == 2 ? 1.0f : (seats == 1 ? 1.3f : 1.75f);
  playing_ = 0;
  unit_count_ = 0;
  for (int g = 0; g < kGroups; ++g) {
    if (part != 0 && g != kGroups - part) continue;
    // The back row before the front one: the front has the upper note.
    for (int r = rows - 1; r >= 0; --r) {
      for (int p = 0; p < chairs; ++p) order_[playing_++] = (g * kRowsOfGroup + r) * 4 + p;
    }
  }
}

// How little a group likes to play a note: nothing where it sings, more towards
// the ends of the instrument, a great deal past them.
inline float StringSection::likes(int group, float note) const {
  const string_section::Kind& kind = string_section::kKinds[group];
  float cost = 0.8f * kit::max(0.0f, kind.easy_low - note) + 0.7f * kit::max(0.0f, note - kind.easy_high);
  cost += 6.0f * (kit::max(0.0f, kind.low - note) + kit::max(0.0f, note - kind.high));
  return cost;
}

// Whether somebody may be handed a note in the middle of a line: who is seated, and
// where the basses are set apart, how far under the note they play it.
inline bool StringSection::takes(int index, float note, float* shift) const {
  bool seated = false;
  for (int i = 0; i < playing_ && !seated; ++i) seated = order_[i] == index;
  if (!seated) return false;
  if (static_cast<int>(param(string_section::kPart) + 0.5f) != 0) return true;
  const int group = (index >> 2) / string_section::kRowsOfGroup, basses = static_cast<int>(param(string_section::kBasses) + 0.5f);
  if (group != 0 || basses == 0) return likes(group, note) < 9.0f;
  if (basses == 2 || note - 12.0f >= kBassesEnd) return false;
  *shift = deeper(note);
  return true;
}

inline float StringSection::moves(const Unit& unit, int k) const {
  float cost = 0.0f;
  for (int i = 0; i < unit.count; ++i) {
    const string_section::Player& one = player(order_[unit.first + i]);
    if (one.wanted_key() == k || !one.sounds()) continue;
    const bool held = one.wanted_key() >= 0 && keys_[one.wanted_key()].id >= 0;
    cost += (held ? 1.6f : 0.0f) + 0.12f * kit::min(std::fabs(one.goal() - keys_[k].note), 24.0f);
  }
  return cost / static_cast<float>(unit.count);
}

// Gives every row its key. From the lowest row to the highest and from the lowest
// key to the highest, so that no two voices cross; every key has somebody; and of
// all the ways to do that the one that costs the players least.
inline void StringSection::deal() {
  using namespace string_section;
  if (dealt_) return;
  dealt_ = true;
  const bool long_notes = sustains();
  int held[kKeys], count = 0;
  for (int k = 0; k < kKeys; ++k) {
    if (keys_[k].deals || (keys_[k].id >= 0 && long_notes)) held[count++] = k;
  }
  if (count == 0 || playing_ == 0) return;
  for (int i = 1; i < count; ++i) {
    const int k = held[i];
    int j = i;
    for (; j > 0 && keys_[held[j - 1]].note > keys_[k].note; --j) held[j] = held[j - 1];
    held[j] = k;
  }
  const int basses = static_cast<int>(param(kBasses) + 0.5f);  // as written, an octave below, resting
  const bool all = static_cast<int>(param(kPart) + 0.5f) == 0;
  const int apart = all && basses != 0 ? playing_ / kGroups : 0;  // players who are not dealt to
  const int players = playing_ - apart;
  // In rows of four where there are enough of them, in twos, or one by one.
  int size = all ? (playing_ > kGroups ? 4 : 1) : 1;
  while (size > 1 && players / size < count) size /= 2;
  int most = kit::clamp_int(players / size, 1, kMostUnits);
  if (all && players / size > kMostUnits) most = kMostUnits;
  // Of more keys than rows the oldest inside the chord are left out.
  while (count > most) {
    int out = count > 2 ? 1 : 0;
    for (int i = out; i < count - (count > 2 ? 1 : 0); ++i) {
      if (keys_[held[i]].order < keys_[held[out]].order) out = i;
    }
    keys_[held[out]].deals = false;
    for (int i = out; i + 1 < count; ++i) held[i] = held[i + 1];
    --count;
  }
  // In smaller rows where a whole one would have to play what its instrument has not got.
  int given[kMostUnits];
  for (bool within = false; !within;) {
    for (int u = 0; u < most; ++u) {
      const int from = players * u / most, to = players * (u + 1) / most;
      units_[u] = {apart + from, to - from, (order_[apart + from] >> 2) / kRowsOfGroup};
    }

    // The cheapest way up to each unit with each key as the last one given out.
    static constexpr float kNever = 1.0e9f, kRests = 7.0f;
    float best[kMostUnits + 1][kVoices + 1];
    int came[kMostUnits + 1][kVoices + 1];  // the key before, and whether this unit rests
    bool rests[kMostUnits + 1][kVoices + 1];
    for (int k = 0; k <= count; ++k) best[0][k] = k == 0 ? 0.0f : kNever;
    for (int u = 1; u <= most; ++u) {
      const Unit& unit = units_[u - 1];
      for (int k = 0; k <= count; ++k) {
        // At rest: nothing new is given out.
        best[u][k] = best[u - 1][k] + kRests + (all ? 0.0f : 100.0f);
        came[u][k] = k;
        rests[u][k] = true;
        if (k == 0) continue;
        const float cost = likes(unit.group, keys_[held[k - 1]].note) * (all ? 1.0f : 0.0f) + moves(unit, held[k - 1]);
        const bool torn = u > 1 && units_[u - 2].group == unit.group;
        const float same = best[u - 1][k] + cost + (torn ? 0.0f : 0.5f), up = best[u - 1][k - 1] + cost + (torn && all ? 1.5f : 0.0f);
        const float least = same < up ? same : up;
        if (least < best[u][k]) {
          best[u][k] = least;
          came[u][k] = same < up ? k : k - 1;
          rests[u][k] = false;
        }
      }
    }
    for (int u = most, k = count; u > 0; --u) {
      given[u - 1] = rests[u][k] ? -1 : held[k - 1];
      k = came[u][k];
    }
    // A group alone shares its keys out evenly, and what is over goes to the top.
    if (!all) {
      for (int u = 0; u < most; ++u) given[u] = held[count - 1 - (most - 1 - u) * count / most];
    }
    within = true;
    for (int u = 0; u < most; ++u) {
      const Kind& kind = kKinds[units_[u].group];
      if (all && given[u] >= 0 && (keys_[given[u]].note < kind.low - 0.5f || keys_[given[u]].note > kind.high + 0.5f)) within = false;
    }
    if (size == 1 || players / (size / 2) > kMostUnits) within = true;
    if (!within) {
      size /= 2;
      most = players / size;
    }
  }
  unit_count_ = most;

  // Down and up by turns, all of a group the same way.
  Gesture together[kGroups][kVoices];
  bool drawn[kGroups][kVoices] = {};
  // Where there is time the groups do not change as one: each hears the others and
  // comes a little after somebody, and it is not always the same group that leads.
  float after[kGroups];
  const float calm = sustains() ? smooth_step((pace_ - 0.7f) * 1.4f) : 0.0f;
  for (int g = 0; g < kGroups; ++g) {
    const float u = hands_.uniform();
    after[g] = ask_.apart * u * (sustains() ? calm * (g == kGroups - 1 ? 0.1f : 0.36f) : 0.024f);
  }
  auto give = [&](int index, int key, float shift) {
    Player& one = player(index);
    const int group = (index >> 2) / kRowsOfGroup;
    if (one.wanted_key() == key && !one.free() && !keys_[key].deals) return;
    int slot = 0;
    while (slot < count - 1 && held[slot] != key) ++slot;
    if (!drawn[group][slot]) together[group][slot] = gesture(group, keys_[key], one.sounds() ? keys_[key].note - one.goal() : 0.0f);
    drawn[group][slot] = true;
    Gesture mine = together[group][slot];
    mine.shift = shift;
    mine.late = all ? after[group] : 0.0f;
    cue(one, key, mine);
  };
  for (int u = 0; u < most; ++u) {
    if (given[u] < 0) continue;
    for (int i = 0; i < units_[u].count; ++i) give(order_[units_[u].first + i], given[u], 0.0f);
  }
  if (apart > 0 && basses == 1) {
    // Under the lowest note, where the instrument goes that deep.
    const float note = keys_[held[0]].note;
    if (note - 12.0f < kBassesEnd) {
      for (int i = 0; i < apart; ++i) give(order_[i], held[0], deeper(note));
    }
  }
  for (int k = 0; k < kKeys; ++k) {
    if (!keys_[k].deals) continue;
    keys_[k].deals = false;
    // Up again before anybody had it: it is played, and left at once.
    if (keys_[k].id >= 0) continue;
    for (int i = 0; i < kPlayers; ++i) {
      if (player(i).wanted_key() == k) player(i).stop(0.05f);
    }
  }
}

// How a group means to play a note. The same for all of it, and never the same twice.
inline string_section::Gesture StringSection::gesture(int group, const string_section::Key& key, float goes) {
  using namespace string_section;
  Gesture g;
  const float loose = 2.0f * ask_.hand;
  const float far = std::fabs(goes);
  if (usual_ <= 0.0f) usual_ = key.gain;
  // Where the line leans in: a harder key than the last few, a higher note.
  const float height = middle_[group] > 0.0f ? key.note - middle_[group] : 0.0f;
  const float lean = clamp(4.0f * (key.gain - usual_) + 0.06f * height + 0.03f * goes, -1.0f, 1.0f);
  usual_ += 0.1f * (key.gain - usual_);
  middle_[group] = middle_[group] > 0.0f ? middle_[group] + 0.25f * (key.note - middle_[group]) : key.note;
  const float slow = smooth_step((pace_ - 0.12f) * 1.5f);
  g.pace = pace_;
  // Out of nothing only where the touch is very soft.
  const float softly = clamp(1.7f - 2.0f * key.gain, 0.0f, 1.0f);
  g.from_db = (3.6f + 5.0f * softly) * (0.25f + 0.75f * slow) * clamp(1.0f + 0.35f * loose * hands_.gaussian(), 0.3f, 1.8f);
  g.opens = (0.12f + 0.5f * clamp(pace_, 0.1f, 1.8f)) * std::exp2(0.4f * lean + 0.6f * loose * clamp(hands_.gaussian(), -1.6f, 1.6f));
  g.falls_db = 5.6f * clamp(1.0f - 0.5f * lean + 0.4f * loose * hands_.gaussian(), 0.0f, 2.4f);
  // Where a line goes up or leans in, a long note may as well go on growing into the
  // next one; and now and then one simply stays.
  const float turn = hands_.uniform();
  if (turn < 0.22f + 0.45f * clamp(lean + 0.12f * goes, -0.3f, 0.8f)) {
    g.falls_db *= -0.45f;
    g.opens *= 1.5f;
  } else if (turn > 0.88f) {
    g.falls_db *= 0.25f;
  }
  g.breath_db = 1.1f * loose * (0.5f + hands_.uniform());
  g.breath_rate = 0.2f + 0.2f * hands_.uniform();
  g.breath = hands_.uniform();
  g.roll_waits = 0.28f * std::exp(0.35f * loose * hands_.bipolar()) * clamp(0.15f + 0.7f * pace_, 0.2f, 1.1f) * std::exp2(-0.5f * lean);
  g.roll_wide = std::exp2(0.35f * lean + 0.2f * loose * hands_.bipolar());
  g.roll_rate = 1.0f + 0.05f * lean + 0.02f * loose * hands_.bipolar();
  g.slides = clamp(1.1f * ask_.slide * ask_.slide * (far > 2.5f ? 0.8f : 1.0f) * (1.0f + 0.7f * lean) * (0.4f + hands_.uniform()), 0.0f, 1.0f);
  if (ask_.slide > 0.95f) g.slides = 1.0f;
  g.dip = 0.4f + 1.8f * hands_.uniform() * loose + (far > 5.5f ? 1.0f : 0.0f);
  // The softer, the less they are sure of each other's moment.
  const float soft = clamp(1.9f - 1.3f * key.gain * (0.35f + ask_.swell), 0.7f, 1.9f);
  g.spread = (0.004f + 0.075f * ask_.apart) * soft * clamp(0.35f + 0.8f * pace_, 0.35f, 1.0f) + 0.3f * ask_.attack * ask_.apart;
  if (ask_.way == kShort) g.spread = (0.008f + 0.075f * ask_.apart) * soft;
  // From the first bow that touches to the last, and from the first finger.
  if (ask_.way == kThrown) g.spread = (0.004f + 0.046f * ask_.apart) * soft;
  if (ask_.way == kPlucked) g.spread = (0.005f + 0.046f * ask_.apart) * soft;
  if (!sustains()) g.length = std::exp(0.13f * loose * clamp(hands_.gaussian(), -1.6f, 1.6f));
  // Quick strokes go by fours, and the first of them is leant on.
  if (pace_ < 0.45f && !sustains()) {
    constexpr float kFours[4] = {1.6f, -0.9f, 0.5f, -0.7f};
    g.lean_db = kFours[strokes_[group] & 3] * (0.6f + 0.8f * hands_.uniform());
    ++strokes_[group];
  } else {
    strokes_[group] = 1;
  }
  ways_[group] = ways_[group] > 0.0f ? -1.0f : 1.0f;
  g.way = ways_[group];
  return g;
}

inline void StringSection::cue(string_section::Player& one, int key, const string_section::Gesture& gesture) {
  using namespace string_section;
  int which = kStarts;
  if (sustains() && one.sounds() && !one.leaves() && ask_.way != kTrembling) which = ask_.way == kEachBow ? kTurnsTo : kJoins;
  if (ask_.way == kTrembling && one.sounds()) which = kJoins;
  // In a line most of them are there at once and a few a little after.
  const float own = 0.5f * one.late() + 0.5f * hands_.uniform();
  const float line = smooth_step((pace_ - 0.9f) * 1.6f);
  const float seconds = which == kStarts ? 0.001f + gesture.spread * own : lerp(min(0.55f * gesture.spread, 0.05f * ask_.apart + 0.002f), gesture.spread, line) * own * lerp(own, 1.0f, line);
  one.cue(which, key, keys_[key].note + gesture.shift, gesture, seconds + gesture.late * (which == kStarts ? 1.0f : 0.7f));
}

// The way to play has been changed under sounding notes: everybody takes it up.
inline void StringSection::begin_again() {
  again_ = false;
  if (!sustains()) return;
  for (int i = 0; i < kPlayers; ++i) {
    string_section::Player& one = player(i);
    const int k = one.wanted_key();
    if (k < 0 || keys_[k].id < 0 || keys_[k].deals || one.lifting()) continue;
    const int group = (i >> 2) / string_section::kRowsOfGroup;
    string_section::Gesture g = gesture(group, keys_[k], 0.0f);
    one.cue(string_section::kStarts, k, one.goal(), g, 0.002f + 0.08f * hands_.uniform());
  }
}

}  // namespace livemix
