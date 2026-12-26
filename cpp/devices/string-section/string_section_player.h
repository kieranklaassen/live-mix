#pragma once

#include "string_section_kind.h"

namespace livemix {
namespace string_section {

// What a finger on glass has said about one key so far.
struct Felt {
  float bend = 0.0f, press = 0.0f, slide = 0.5f;
  bool pressed = false;
};

// A key that is down, or whose players have not all left it yet.
struct Key {
  int id = -1;        // -1 once it is up
  float note = 0.0f, gain = 0.0f;
  long born = 0;
  uint32_t order = 0;
  int was = -1;       // the id it had, for a finger that moves a note ringing on
  int players = 0;    // who still sound for it
  bool deals = false; // has to be given players
  Felt felt;
};

// What a group means to do with one note, all of it together. Each player follows
// that and adds something of their own.
struct Gesture {
  float from_db = 6.0f;   // how far under its best the note begins
  float opens = 0.4f;     // seconds until it is there
  float falls_db = 3.0f;  // and how far it sinks after
  float breath_db = 1.0f, breath_rate = 0.3f, breath = 0.0f;  // the slow breathing under a held note
  float roll_waits = 0.25f, roll_wide = 1.0f, roll_rate = 1.0f;
  float slides = 0.2f;    // how many of them slide
  float spread = 0.03f;   // seconds from the first player to the last
  float dip = 1.5f;       // dB the bow gives at a join
  float way = 1.0f;       // down or up
  float pace = 1.0f;      // seconds from note to note
  float shift = 0.0f;     // semitones from the key: the basses under a chord
  float length = 1.0f;    // of a short stroke, against its usual one
  float lean_db = 0.0f;   // of a row of strokes the first is leant on
  float late = 0.0f;      // seconds the whole group comes after the others
};

// Something of a player's that is never still: it goes from one place to another, now
// quickly and now slowly, by itself.
struct Wander {
  float value = 0.0f, to = 0.0f, left = 0.0f;
  void step(Rng& rng, float dt, float shortest, float longest) {
    left -= dt;
    if (left <= 0.0f) {
      left = shortest * std::pow(longest / shortest, rng.uniform());
      pace = 2.5f / left;
      to = clamp(0.8f * rng.gaussian(), -1.6f, 1.6f);
    }
    value += (to - value) * min(1.0f, dt * pace);
  }
  float pace = 1.0f;
};

enum Cue { kNothing = 0, kStarts, kJoins, kTurnsTo };

// One player: two hands, an ear and a chair. Everything here goes on at the pace of
// the control clock; what comes out are the figures the string is played with.
class Player {
 public:
  // For good: who sits there.
  void sit(int group, int chair, uint32_t seed, float rate) {
    group_ = group;
    rate_ = rate;
    rng_.seed(seed);
    const Kind& kind = kKinds[group];
    quick_ = 1.0f + 0.09f * rng_.gaussian() * 0.7f;
    quick_ = clamp(quick_, 0.88f, 1.13f);
    broad_ = clamp(1.0f + 0.3f * rng_.gaussian() * 0.7f, 0.5f, 1.6f);
    late_ = rng_.uniform();
    // Those in front lead.
    late_ = clamp(late_ * 0.8f + 0.03f * static_cast<float>(chair), 0.0f, 1.0f);
    strong_ = 0.9f * rng_.gaussian();
    stands_ = 0.06f * rng_.gaussian();
    low_string_ = rng_.bipolar();
    (void)kind;
    leave_chair();
  }
  // Tuned for the evening: the offset each keeps, in cents, given by the group so
  // that they lie about the note and not beside it.
  void tune(float cents) { own_cents_ = cents; }

  void leave_chair() {
    cue_ = kNothing;
    key = -1;
    on_ = lifting_ = false;
    speed_ = weight_ = 0.0f;
    dynamic_ = colour_ = leads_ = accent_ = 0.0f;
    knob_ = 0.4f;
    string_ = 1;
    at_ = to_ = from_ = 2.0f;
    travel_ = 1.0f;
    rolled_ = turn_ = miss_ = mend_ = wander_ = 0.0f;
    hair_ = 0.0f;
    bend_ = 0.0f;
    slide_ = 0.5f;
    way_ = 1.0f;
    ring_ = 0.0f;
    pull_ = 0;
    stops_in_ = -1.0f;
    down_ = 0.0f;
    followed_ = -1.0f;
    fall_ = false;
    dip_left_ = 0.0f;
    hz = 220.0f;
    heard_ = 0;
  }

  // The group has given this player a key. What was cued and has not begun is
  // forgotten.
  void cue(int which, int key_index, float note, const Gesture& gesture, float seconds) {
    cue_ = which;
    cue_key_ = key_index;
    cue_note_ = note;
    cue_gesture_ = gesture;
    cue_in_ = seconds;
    stops_in_ = -1.0f;
  }
  // How high up it plays for its group, from 0 to 1 an octave further.
  float height() const { return clamp((hz_to_midi(hz) - kRounder[group_]) * (1.0f / 12.0f), 0.0f, 1.0f); }
  void hush() { hushed_ = true; }
  void stop(float seconds) {
    hushed_ = true;
    if (!sounds() && cue_ == kNothing) return;
    stops_in_ = seconds;
    // A note that was never begun is still played, if only just.
    if (cue_ != kNothing) stops_in_ = max(seconds, cue_in_ + 0.05f);
  }

  bool sounds() const { return on_ || pull_ > 0; }
  bool waits() const { return cue_ != kNothing; }
  bool lifting() const { return lifting_ || stops_in_ >= 0.0f; }
  bool rings() const { return ring_ > 0.0f; }
  int wanted_key() const { return cue_ != kNothing ? cue_key_ : key; }
  int key_after(float dt) const { return cue_ != kNothing && cue_in_ <= dt ? cue_key_ : key; }  // a note begins as hard as its own key
  bool free() const { return cue_ == kNothing && (!on_ || lifting_ || stops_in_ >= 0.0f); }
  bool leaves() const { return lifting_ && away_ > 0.07f; }  // for good: what comes now is a new note
  float late() const { return late_; }
  float note() const { return static_cast<float>(kKinds[group_].open[string_]) + at_; }
  float way() const { return way_; }
  float goal() const { return cue_ != kNothing ? cue_note_ : static_cast<float>(kKinds[group_].open[string_]) + to_; }
  // For whoever watches: the place along the hair that is at the string, from the hand,
  // 0, to the tip, 1; and the same below nothing while the bow is off the string.
  float bow_at() const { return on_ && weight_ > 0.0f ? hair_at_ : -hair_at_; }
  // Told once a note how much the wood gives of it against its other notes, a player
  // leans in or holds back by most of that.
  bool asks_wood() const { return asks_wood_; }
  static constexpr int kHeard = 10;  // partials an ear weighs
  void hears_wood(float db, const float* plain, const float* drawn) {
    asks_wood_ = false;
    even_db_ = clamp(-0.7f * db, -7.0f, 7.0f);
    for (int n = 0; n < kHeard; ++n) {
      plain_heard_[n] = plain[n];
      drawn_heard_[n] = drawn[n];
    }
  }
  float means() const { return midi_to_hz(static_cast<float>(kKinds[group_].open[string_]) + to_); }
  bool bows() const { return on_ && std::fabs(speed_) > 0.0f; }
  int string() const { return string_; }
  // Under this many hertz the tone is left as it is, over it lifted or taken away.
  float round_hz(bool harmonics) const { return kRound[group_] * (harmonics ? 0.4f : 1.0f - 0.5f * height()); }
  bool rests() const { return way_kind_ == kThrown || way_kind_ == kPlucked; }  // left to ring by itself
  bool is_short() const { return way_kind_ == kShort; }
  bool slides() const { return travel_ < 1.0f && travel_step_ < 14.0f; }
  Rng& rng() { return rng_; }

  int key = -1;        // whose note this is
  float hz = 220.0f;   // as the finger means it, for the ear

  void step(const Asked& ask, const Felt* felt, float gain, float dt);
  void lay(const Asked& ask, Strings& strings, int lane, int stretch, Four* gains, Four* sharps, Four* rasps, bool still);
  // Cents the ear heard over the note, and how many seconds it listened.
  void mend(float cents, float seconds) {
    if (!on_ || travel_ < 1.0f || trembles_ || std::fabs(cents) > 150.0f) return;
    mend_ = clamp(mend_ - clamp(cents, -25.0f, 25.0f) * min(0.45f, (since_ < 0.4f ? 16.0f : 6.0f) * seconds), -60.0f, 140.0f);
  }
  bool bowed() const { return on_ && weight_ > 0.0f; }

 private:
  static constexpr float kHair = 0.62f;  // metres of it

  void begin(const Asked& ask);
  void join(const Asked& ask, bool turns);
  void leans();
  void watch_bow(float dt);
  void new_bow(float loose);
  void accent(float db, float seconds);
  int choose_string(float note, bool stays);
  void arm(const Asked& ask, float gain, float dt);
  void hand(const Asked& ask, float dt);
  void roll(const Asked& ask, bool goes_on);
  // dB against a middling touch. Softer is a little softer, and above all another
  // colour; only the last bit goes down to nothing.
  // dB against a middling touch: over that the last stretch rises as evenly as the rest.
  static float loudness(float dynamic) { return dynamic < 0.65f ? 26.0f * std::log10(max(dynamic, 0.02f) * (1.0f / 0.65f)) : 19.0f * (dynamic - 0.65f); }

  Rng rng_;
  int group_ = 0;
  float rate_ = 48000.0f;
  // Of the player, for good.
  float quick_ = 1.0f, broad_ = 1.0f, late_ = 0.5f, strong_ = 0.0f, stands_ = 0.0f, low_string_ = 0.0f, own_cents_ = 0.0f;
  // What is to come.
  int cue_ = kNothing, cue_key_ = -1;
  float cue_in_ = 0.0f, cue_note_ = 60.0f, stops_in_ = -1.0f;
  Gesture cue_gesture_, plan_;
  // The right arm.
  bool on_ = false, lifting_ = false, turning_ = false, trembles_ = false, choked_ = false, snaps_ = false, heard_turn_ = false;
  float hair_at_ = 0.5f;  // only to be looked at
  int way_kind_ = kJoined;
  float way_ = 1.0f, towards_ = 1.0f, since_ = 0.0f, since_turn_ = 0.0f, note_age_ = 0.0f, hair_ = 0.0f, turned_from_ = 0.0f, turn_long_ = 0.05f;
  float speed_ = 0.0f, weight_ = 0.0f, away_ = 0.0f, attack_ = 0.1f, dynamic_ = 0.0f, down_ = 0.0f, arch_ = 1.0f, fade_ = 1.0f, bite_ = 0.0f, scratch_ = 0.5f;
  float own_from_ = 1.0f, own_opens_ = 1.0f, own_falls_ = 1.0f, own_breath_ = 0.0f, breath_ = 0.0f, own_db_ = 0.0f;
  float dip_ = 0.0f, dip_at_ = 0.01f, dip_back_ = 0.03f, dip_left_ = 0.0f, changing_ = 0.0f;
  float beat_left_ = 0.0f, beat_long_ = 0.1f, odd_ = 1.0f, waver_ = 0.0f, waver_to_ = 0.0f, waver_left_ = 0.0f;
  float was_ = 0.0f, struck_ = 0.7f, touch_ = 0.03f, lands_ = 1.0f, moved_ = 0.0f, slaps_ = 0.0f, thumps_ = 0.0f, colour_ = 0.0f, leads_ = 0.0f, glass_ = 0.0f, flicker_ = 0.0f, flicker_to_ = 0.0f, flicker_left_ = 0.0f, knob_ = 0.4f;
  // How loud a note of these partials is once a shelf has lifted what lies over `round`.
  static float heard(const float* partials, float ratio, float lift) {
    float power = 1.0e-12f;
    for (int n = 0; n < kHeard; ++n) {
      const float r = ratio * static_cast<float>(n + 1), rr = r * r;
      power += partials[n] * (1.0f + rr * lift * lift) / (1.0f + rr);
    }
    return power;
  }
  float plain_heard_[kHeard] = {1.0f}, drawn_heard_[kHeard] = {1.0f};
  float rub_ = 0.0f;    // metres a second of hair over a string that does not sing yet
  float stops_ = 0.0f;  // seconds the hair lies still on a string that rang
  float accent_ = 0.0f, accent_long_ = 0.05f;
  float lasts_ = 1.0f, tint_ = 0.0f, shifts_ = 0.0f, falls_ = 0.5f;  // of this bow: how long, what colour, where, and how far its turn is heard
  float followed_ = -1.0f, behind_ = 0.1f, takes_ = 1.0f;  // the swell, as this player takes it
  Wander leaning_, straying_, hurrying_;  // force, place and speed, each by itself
  // The left hand.
  int string_ = 1;
  float at_ = 2.0f, from_ = 2.0f, to_ = 2.0f, travel_ = 1.0f, travel_step_ = 0.0f, miss_ = 0.0f, mend_ = 0.0f;
  float rolled_ = 0.0f, turn_ = 0.0f, roll_waits_ = 0.2f, roll_grows_ = 0.3f, roll_wide_ = 1.0f, roll_rate_ = 1.0f, roll_since_ = 0.0f;
  float rolls_left_ = 1.0f, rolls_now_ = 1.0f;
  float rate_drift_ = 0.0f, wide_drift_ = 0.0f, wander_ = 0.0f, sway_ = 0.0f, drift_ = 0.0f, drift_to_ = 0.0f, drift_left_ = 0.0f;
  bool fall_ = false;
  float bend_ = 0.0f, slide_ = 0.5f;
  // A finger that plucks.
  int pull_ = 0;
  float pull_force_ = 0.0f, pull_slip_ = 0.001f, ring_ = 0.0f, held_ = 1.0f;
  int heard_ = 0;
  // What the string was last told.
  float place_ = 0.1f, told_hz_ = 0.0f, told_ring_ = 0.0f, told_edge_ = 0.0f, lag_ = 3.0f;
  int told_string_ = -1;
  bool asks_wood_ = false, hushed_ = false;
  float even_db_ = 0.0f;
  float gain_ = 0.0f, sharp_ = 0.0f, rasp_ = 0.0f;
};

}  // namespace string_section
}  // namespace livemix
