#pragma once

// A bowed instrument and the one who plays it. `Of` is the instrument: its table
// (instrument.h) and the ranges of its knobs, which are the same for all of them.
//
//   key ─► which string ─► left hand ──► length of the string ┐
//                     └──► right arm ──► speed and weight ────┤
//                                                             ▼
//   four strings (hair that grips and slips, twist, stiffness, finger or nut)
//        ▲ │
//        │ ▼  one bridge, moved by all four and by eight resonances of the box
//        └─┴──► twice the rate down to once ─► mute ─► a crowd of resonances ─► room ─► out
//
// - There is no envelope and no filter that follows one. A note is loud because
//   the bow is fast, bright because it is near the bridge or leans in, and it
//   begins the way a string begins that has to find its first clean period.
// - A key is not a voice: it is a finger on one of four strings. Which one is
//   settled by where the hand is. Four keys sound at once at the most.
// - The strings that are not played hang from the same bridge and ring along.
// - The left hand listens. A string under a heavy bow is flat and a body that
//   gives way pulls at the pitch, and the finger mends both by ear.

#include "../kit.h"
#include "arm.h"
#include "body.h"
#include "player.h"
#include "string.h"

namespace livemix {
namespace bowed {

// Every bowed instrument has these knobs, in this order. One that is made in more
// than one wood has a knob for that as well, and it stands before the volume.
enum Knob : int {
  kStroke = 0,
  kStrokeRate,
  kPress,
  kSpeed,
  kPlace,
  kAttack,
  kRelease,
  kSwell,
  kVibrato,
  kVibratoRate,
  kVibratoDelay,
  kLeftHand,
  kSlide,
  kString,
  kSympathy,
  kWolf,
  kRosin,
  kBody,
  kMute,
  kRoom,
  kTouch,
  kHand,
  kVolume,
  kKnobs,
};

template <class Of>
class Bowed : public kit::DeviceBase<kKnobs + (Of::kIs.woods > 1 ? 1 : 0)> {
  using Base = kit::DeviceBase<kKnobs + (Of::kIs.woods > 1 ? 1 : 0)>;

 public:
  static constexpr int kCount = kKnobs + (Of::kIs.woods > 1 ? 1 : 0);
  // One for each string.
  static constexpr int kStrings = Instrument::kStrings;
  // Keys that go down within this long of each other are fingers of one chord; a
  // later one, while another is held, is the same finger on its way.
  static constexpr float kGathers = 0.06f;

  void init(float sample_rate);
  void set_param(int id, float value);
  void process(int frames);
  void note_on(int note_id, float frequency, float gain);
  void note_off(int note_id);
  // Axis 0 drags the finger along the string by semitones, 1 presses the bow
  // from 0 to 1, 2 moves the bow from the board, 0, to the bridge, 1.
  void note_finger(int note_id, int axis, float value);
  float meter(int index) const;

 private:
  using Base::begin_block, Base::clear_input, Base::init_base, Base::kSmoothingSeconds, Base::out_left_, Base::out_right_;
  using Base::output_peak, Base::param, Base::primed, Base::sample_rate, Base::silence_output, Base::store_param;
  static constexpr int kKeys = 64;
  // Of the readings: those of the newest note alone, those of the wood, and the parts its wave is cut into.
  static constexpr int kNewest = 7, kWoods = 12, kShape = 32;
  static constexpr float kStill = 2.0e-6f;  // metres a second: a string that does not move
  static constexpr float kSway = 2.8f;
  static constexpr float kSets = 0.35f;  // of the time a slip takes: how long the rosin needs to set

  enum LeftHandWay { kSings = 0, kSlurs, kFreshBow, kLightly };

  // What a finger on glass has said about one note so far.
  struct Felt {
    float bend = 0.0f, press = 0.0f, slide = 0.5f;
    bool pressed = false;
  };

  struct Key {
    int id = -1;
    float hz = 0.0f, gain = 0.0f;
    int string = -1;       // where it sounds, or did
    bool waiting = false;  // has not been given a string yet
    bool brief = false;    // and was up again before it had one
    long born = 0;
    uint32_t order = 0;
    Felt felt;
  };

  // A finger that pulls the string aside and lets it go.
  struct Pull {
    int left = 0, aside = 0, slip = 0;
    float force = 0.0f;
  };

  struct Voice {
    BowedString string;
    LeftHand hand;
    RightArm arm;
    Ear ear;
    Pull pull;
    int key = -1;           // the id that is held here, or -1
    int rings = -1;         // the id that is heard here, held or not
    Felt felt;
    float bend = 0.0f, slide = 0.5f, held = 1.0f;  // the same, as far as the hand has followed
    float open_hz = 0.0f;   // the string as it is tuned for this note
    float designed_hz = 0.0f, designed_ring = 0.0f, designed_edge = 0.0f;
    float level = 0.0f;     // of the wave at the bridge, over the last step
    float seen = 0.0f;      // the same, held long enough for an eye; nothing that sounds reads it
    float place = 0.1f;     // of the bow, as a share of the sounding length
    float speed = 0.0f, speed_step = 0.0f, weight = 0.0f, weight_step = 0.0f;
    float gain = 0.0f, gain_step = 0.0f;  // into the body
    float sharp = 0.0f, sharp_step = 0.0f, dull = 0.0f;  // how much more of its edge
    float thin = 0.0f;      // how much less of the rest
    bool plucked = false;   // the last hand on it was a finger and not a bow
    float light = 0.0f;     // how lightly the finger touches it: 1 on the string's own nodes, less over a stop
    float rasp = 0.0f, rasp_step = 0.0f;  // the hair's own noise
    float settling = 0.0f;                // and its low part while the string settles
    float hang = 0.0f, hang_step = 0.0f;  // how firmly it hangs on the bridge
    float ear_time = 0.0f;
    float evened = 1.0f, evened_to = 1.0f, evened_for = 0.0f;  // what the player gives a note the wood answers badly
    float bowed = 0.0f;     // how much of what the ear mends is owed to the bow
    float hz = 0.0f;        // as it sounds now
    float meant = 0.0f;     // as the finger means it, without what the ear mends
    bool runs = false;
    bool free = true;       // nobody has a finger on it
    bool left = false;      // the finger has gone over to another string
    bool taken = false;     // the bow comes over to it from another one and has not got there
    float comes = 1.0f;     // how far it has
  };

  void apply(int id);
  void choose_wood();
  void wake();
  void control();
  void give_strings();
  void start(int voice, Key& key, float wait, bool joined, float way, bool rolling);
  void move(int voice, Key& key);
  void step_voice(int voice);
  void feel(Voice& voice, const Key& key);
  float reach(int voice, float hz);
  float trembles_flat(float hz) const;
  float cost(int voice, float hz, bool can_take_held) const;
  // What each of so many strings gets of one arm.
  static float share_of(int strings) { return strings < 2 ? 1.0f : (strings == 2 ? 0.78f : (strings == 3 ? 0.57f : 0.39f)); }
  static float pulled(Pull& pull, float* flesh);
  float semitones(int voice, float hz) const { return 12.0f * std::log2(hz / Of::kIs.strings[voice].open_hz); }
  static float note_of(float hz) { return 69.0f + 12.0f * std::log2(hz * (1.0f / 440.0f)); }
  // How far down a string goes that has a board of its own under its nut.
  static float under(int voice) { return voice == 0 ? Of::kIs.extends : 0.0f; }
  // How well a string gives a note to a finger that only touches it: 1 where one of its
  // own partials is that note, 0.7 over a finger that stops it two octaves under, else 0.
  float lightly(int voice, float hz) const {
    if (static_cast<int>(param(kLeftHand) + 0.5f) != kLightly) return 0.0f;
    const float up = semitones(voice, hz);
    const float own[] = {12.0f, 19.02f, 24.0f, 27.86f, 31.02f};
    for (float node : own) {
      if (std::fabs(up - node) < 0.35f) return 1.0f;
    }
    return up > 23.6f ? 0.7f : 0.0f;
  }
  int stroke() const { return static_cast<int>(param(kStroke) + 0.5f); }
  bool sustains() const { return stroke() == kLong || stroke() == kTremolo; }
  Key* find(int id) {
    for (Key& key : keys_) {
      if (key.id == id) return &key;
    }
    return nullptr;
  }

  Voice voices_[kStrings];
  Key keys_[kKeys];
  Bridge bridge_;
  Body body_;
  Room room_;
  Asked ask_;
  Phrase line_;
  kit::Halfband2x half_;
  kit::Svf mute_, box_;
  kit::OnePole bare_low_;
  kit::DcBlocker bare_high_;
  kit::OnePole near_, top_;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  kit::Rng hands_, hair_;
  kit::Smoother volume_, body_mix_, room_mix_, mute_hz_, mute_gain_;
  float dt_ = 1.0f / 1500.0f, inner_rate_ = 96000.0f, grain_scale_ = 1.0f;
  float dull_a_[kStrings] = {};
  float scrape_ = 0.0f, scrape_a_ = 0.4f, grit_ = 1.0f;
  float rumble_ = 0.0f, rumble_a_ = 0.03f;
  float breath_ = 0.0f, breath_a_ = 0.03f;
  float loud_ = 0.0f, loud_up_ = 0.01f, loud_down_ = 1.0e-4f;
  float rough_ = 0.0f, rough_a_ = 0.2f, roughness_ = 0.1f;
  float lowest_hz_ = 26.0f;
  int times_ = 2;
  long now_ = 0, last_on_ = 0, last_up_ = 0;
  uint32_t order_ = 0;
  bool live_ = false, slept_ = false;
  float way_ = -1.0f;
  float hand_at_ = 2.0f;  // where the first finger lies, in semitones over the open strings
  int newest_ = 3;
  bool slid_ = false;       // the last join was a slide one hears
  float last_far_ = 0.0f;   // and how many semitones it went
};

}  // namespace bowed
}  // namespace livemix

#include "play.h"
#include "sound.h"
