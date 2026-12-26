#pragma once

// A player of steps: the keys a hand holds in, one note after another out. It
// is the clock of an arpeggio, of a row of up to sixteen steps and of a pulse
// that strikes whatever is held. Not part of kit.h: a device that needs it
// includes this beside the kit.
//
//   #include "../../kit/kit.h"
//   #include "../../kit/steps.h"
//
//   kit::StepPlayer<16> steps_;              // room for 16 held keys
//   static constexpr kit::RowStep kRow[4] = {
//       {kit::RowStep::kPlay, 0, 1.0f}, {kit::RowStep::kHold}, {kit::RowStep::kRest}, {kit::RowStep::kPlay, 1}};
//
//   // init:      steps_.init(sample_rate(), kSeed);
//   // controls:  steps_.set_order(kit::kUp);  steps_.set_octaves(2);  steps_.set_row(kRow, 4);
//   //            steps_.set_rate(112.0f, 4.0f);  steps_.set_gate(0.6f);  steps_.set_swing(0.3f);
//   // note_on:   steps_.note_on(id, frequency, gain);      note_off:  steps_.note_off(id);
//   // awake:     idle_.wake(voices_sound || steps_.running())    (a row may rest for long)
//   // each sample, before the voices:
//   if (steps_.tick()) {
//     const kit::StepEvent& e = steps_.event();
//     const int slides = e.slides();         // voices that go on at a new pitch, no new attack
//     for (int i = 0; i < slides; ++i) slide(e.off[i].id, e.on[i]);
//     for (int i = slides; i < e.offs; ++i) release(e.off[i].id);
//     for (int i = slides; i < e.ons; ++i) strike(e.on[i].id, e.on[i].frequency, e.on[i].gain, e.accent);
//   }
//
// A device that can also be played by hand hands every key to the player all
// the same, ticks it all the same, and says set_on(false): keys that are down
// already are then there when the steps are switched on, and what a step had
// sounding is ended when they are switched off.
//
// Time. A step begins on the first sample at or after its place, counted from
// the sample of the first key: step k of a rate of r steps a second at
// ceil(k · sample_rate / r), for hours. What is left of a step is counted
// down in a double, one sample at a time, and the next step's length added to
// what remains, so nothing is rounded but that one sum a step. The calls are
// a sample each, so the notes cannot depend on the block size.
//
// Chance. Each step draws the same three numbers whatever it does and
// whatever the controls say, so turning Chance thins the notes and does not
// shuffle the ones that stay. The same seed and the same keys at the same
// samples give the same notes.
//
// Cost: a subtraction and two compares a sample (3 ns in WebAssembly); a
// step sorts the held keys.

#include <cmath>
#include <cstdint>

#include "math.h"

namespace livemix {
namespace kit {

// Which of the held keys a step takes. Every order goes through the octaves
// set by set_octaves; two keys at one pitch are two keys, the older first.
enum StepOrder : int {
  kTogether = 0,  // all of them at once, each step an octave on
  kNewest,        // the key pressed last, each step an octave on
  kLowest,        // the lowest key, each step an octave on: a row's offsets then count from the root
  kUp,            // from the lowest up, then the same an octave higher
  kDown,          // from the highest down, beginning in the top octave
  kUpDown,        // up and down again, neither end struck twice: 1 2 3 2 1 2 3 2
  kAsPlayed,      // in the order they were pressed
  kByChance,      // any of them, never the one just played while there is another
  kNumStepOrders,
};

// One step of a row.
struct RowStep {
  enum Kind : int {
    kPlay = 0,  // strikes a note
    kHold,      // what sounds goes on through this step; after a rest, a rest
    kRest,      // nothing sounds
    kSlide,     // what sounds goes on at this step's own note, with no new attack; after a rest, a kPlay
  };
  Kind kind = kPlay;
  int offset = 0;       // keys of the chord above (or below) the one the order gives, -24..24. Past the
                        // chord's end it goes on in the next octave: with one key down, 1 is its octave
  float accent = 0.0f;  // 0..1, handed on in the event; what it does is the device's
  float chance = 1.0f;  // 0..1, how often a kPlay or a kSlide sounds. A slide not drawn holds
};

// One note of an event. `id` is that of the key whose pitch sounds (with an
// offset, not the key the order stood on), `frequency` that key's own times a
// power of two: never rounded to any scale, and held to no range (many
// octaves and a far offset can put it over hearing).
struct StepNote {
  int id = -1;
  float frequency = 0.0f;  // Hz
  float gain = 0.0f;       // the key's
};

// What happens on one sample: the notes that end, then the notes that begin.
// Both lists live in the player until its next tick.
struct StepEvent {
  const StepNote* off = nullptr;
  const StepNote* on = nullptr;
  int offs = 0;
  int ons = 0;
  bool slid = false;    // the notes in `off` are not ended but go on as those in `on`, one for one
  int step = 0;         // which step of the row this is, 0..15
  int64_t count = 0;    // how many steps since the first key, 0 for the first
  float accent = 0.0f;  // the step's, 0..1
  float random = 0.0f;  // new with every step, 0..1: a value to hold for a stroke

  // How many of the notes slide: the first of each list. The rest of `off`
  // end and the rest of `on` begin.
  int slides() const { return slid ? (offs < ons ? offs : ons) : 0; }
};

template <int MaxKeys>
class StepPlayer {
 public:
  static constexpr int kMaxKeys = MaxKeys;
  static constexpr int kMaxSteps = 16;
  static constexpr int kMaxOctaves = 6;
  // With kTogether, a key this soon after the first one after silence is a
  // finger of the same chord and joins the first step where it sounds.
  static constexpr float kJoinSeconds = 0.06f;

  // No key, one step that plays, 120 beats a minute in fours, gate 0.5, even,
  // one octave, no latch, chance 1. Call from the device's init.
  void init(float sample_rate, uint32_t seed) {
    rate_ = (sample_rate > 1000.0f && sample_rate < 1.0e7f) ? static_cast<double>(sample_rate) : 48000.0;
    rng_.seed(seed);
    keys_count_ = 0;
    sounding_count_ = 0;
    ended_count_ = 0;
    late_from_ = -1;
    stamp_ = 0;
    running_ = false;
    on_ = true;
    order_ = kUp;
    octaves_ = 1;
    latch_ = false;
    chance_ = 1.0f;
    row_[0] = RowStep();
    row_count_ = 1;
    gate_ = 0.5;
    swing_ = 0.0;
    step_samples_ = rate_ / 8.0;
    event_ = StepEvent();
    begin();
  }

  // --- the controls, any of them at any moment -------------------------------------------------

  // Off: the keys are kept account of and nothing plays; what sounds ends at
  // the next tick. On again: step one at the next tick, if a key is down.
  void set_on(bool on) {
    if (on == on_) return;
    on_ = on;
    restart();
  }

  void set_order(int order) { order_ = clamp_int(order, 0, kNumStepOrders - 1); }
  // How many octaves an order goes through, 1..6.
  void set_octaves(int octaves) { octaves_ = clamp_int(octaves, 1, kMaxOctaves); }

  // Up to 16 steps, copied. A row that is changed while it runs goes on from
  // the step it is at; none (or a null) is one step that plays.
  void set_row(const RowStep* steps, int count) {
    row_count_ = (steps == nullptr || count < 1) ? 1 : (count < kMaxSteps ? count : kMaxSteps);
    if (steps == nullptr || count < 1) {
      row_[0] = RowStep();
    } else {
      for (int i = 0; i < row_count_; ++i) row_[i] = steps[i];
    }
    row_at_ %= row_count_;
    place_gate();
  }

  // Over all steps, times each step's own: 0..1. The first step after silence
  // is left out of it, so a key pressed is always answered.
  void set_chance(float chance) { chance_ = chance > 0.0f ? (chance < 1.0f ? chance : 1.0f) : 0.0f; }

  // Beats a minute and steps a beat (4 for sixteenths of a four-four bar, 3
  // for triplets, 0.5 for a step every two beats). From one step in 100 s to
  // one in 16 samples. The step that runs keeps its place and goes on at the
  // new rate.
  void set_rate(float beats_a_minute, float steps_a_beat) {
    const double hz = static_cast<double>(beats_a_minute) * static_cast<double>(steps_a_beat) / 60.0;
    double samples = hz > 0.01 ? rate_ / hz : rate_ * 100.0;  // (not a number: the slowest)
    if (samples < 16.0) samples = 16.0;
    if (samples == step_samples_) return;
    const double ratio = samples / step_samples_;
    step_samples_ = samples;
    length_ *= ratio;
    left_ *= ratio;
    place_gate();
  }

  // How much of its step a note sounds, 0..1. At 1 it ends on the sample the
  // next one begins. A note held on over further steps ends in the last of
  // them. A sounding note follows at once.
  void set_gate(float gate) {
    gate_ = gate > 0.0f ? (gate < 1.0f ? static_cast<double>(gate) : 1.0) : 0.0;
    place_gate();
  }

  // The second step of every pair comes later: 0 even, 1 as in triplets (a
  // third of a step late). Heard from the next step on.
  void set_swing(float swing) {
    swing_ = swing > 0.0f ? (swing < 1.0f ? static_cast<double>(swing) / 3.0 : 1.0 / 3.0) : 0.0;
  }

  // On: keys that are let go stay in the player until the first key pressed
  // with none down, which begins a new chord while the steps run on. Off: the
  // ones no finger is on are let go now.
  void set_latch(bool latch) {
    if (latch == latch_) return;
    latch_ = latch;
    if (latch_) return;
    for (int i = keys_count_ - 1; i >= 0; --i) {
      if (!keys_[i].down) drop(i, true);
    }
    stop_if_empty();
  }

  // --- the keys --------------------------------------------------------------------------------

  // A key goes down: id, frequency in Hz, gain. With none down before, the
  // next tick is the first step. An id that is down already is pressed anew.
  // With no room left the oldest key makes way. Anything that is no
  // frequency is ignored.
  void note_on(int id, float frequency, float gain) {
    if (!(frequency > 0.0f && frequency < 1.0e6f)) return;
    if (!(gain >= 0.0f && gain < 1.0e6f)) return;
    if (latch_ && !any_down()) keys_count_ = 0;  // what sounds of the old chord ends with its gate
    const int same = find(id);
    if (same >= 0) drop(same, false);
    if (keys_count_ == MaxKeys) drop(0, true);
    Key& key = keys_[keys_count_++];
    key.id = id;
    key.frequency = frequency;
    key.gain = gain;
    key.stamp = ++stamp_;
    key.down = true;
    if (!running_) {
      begin();
      running_ = on_;
    } else if (order_ == kTogether && count_ == 0 && sounding_count_ > 0 && sounding_count_ < MaxKeys &&
               !sounds(id) && length_ - left_ < static_cast<double>(kJoinSeconds) * rate_) {
      if (late_from_ < 0) late_from_ = sounding_count_;
      sort();
      // The one of the chord's notes, as the step's offset turns it, that is
      // this key's.
      StepNote note;
      for (int r = 0; r < keys_count_ && (r == 0 || note.id != id); ++r) note = note_at(r, octave_, row_[row_at_].offset);
      sounding_[sounding_count_++] = note;
    }
  }

  // A key is let go. If its note sounds, the note ends at the next tick; with
  // no key left the player stops, and the next key begins at step one.
  void note_off(int id) {
    const int i = find(id);
    if (i < 0) return;
    if (latch_) {
      keys_[i].down = false;
      return;
    }
    drop(i, true);
    stop_if_empty();
  }

  // Every key is let go, held by a latch or not, and what sounds ends.
  void stop() {
    keys_count_ = 0;
    stop_if_empty();
  }

  // Back to step one at the next tick, with the keys that are held.
  void restart() {
    end_all();
    begin();
    running_ = on_ && keys_count_ > 0;
  }

  // --- each sample ------------------------------------------------------------------------------

  // On by one sample. True when something begins or ends on it: see event().
  bool tick() {
    const bool changed = ended_count_ > 0 || late_from_ >= 0;
    if (!running_) {
      if (!changed) return false;
      open_event();
      return true;
    }
    if (left_ <= kHair) {
      forget_late();
      open_event();
      next_step();
      left_ -= 1.0;
      return event_.offs > 0 || event_.ons > 0;
    }
    const bool gate = left_ <= gate_at_ && sounding_count_ > 0;
    left_ -= 1.0;
    if (!changed && !gate) return false;
    if (gate) forget_late();
    open_event();
    if (gate) {
      end_all();
      take_ended();
    }
    return event_.offs > 0 || event_.ons > 0;
  }

  // What the last tick that returned true brought.
  const StepEvent& event() const { return event_; }

  // --- what it is doing -------------------------------------------------------------------------

  // It is on, keys are held (or latched) and the clock runs.
  bool running() const { return running_; }
  int held() const { return keys_count_; }
  int sounding() const { return sounding_count_; }
  // The row's step it stands on, for a display.
  int step() const { return row_at_; }

  // Steps since the first key, with the part of this one that is gone, as if
  // there were no swing: divided by steps a beat it is beats, and a slow wave
  // read from it stands still against the row. After a tick it is the place of
  // the sample to come. 0 while stopped.
  double steps() const {
    if (!running_ || count_ < 0) return 0.0;
    const double gone = (length_ - left_) / step_samples_;
    return static_cast<double>(count_) + ((count_ & 1) != 0 ? swing_now_ : 0.0) + gone;
  }

 private:
  // A step whose place falls on a sample is not put on the next one by the
  // last bit of a sum.
  static constexpr double kHair = 1.0e-6;

  struct Key {
    int id;
    float frequency;
    float gain;
    uint32_t stamp;  // higher is later
    bool down;       // a finger is on it; false is held by the latch alone
  };

  // --- time

  void begin() {
    count_ = -1;
    row_at_ = 0;
    left_ = 0.0;
    length_ = step_samples_;
    swing_now_ = 0.0;
    gate_at_ = -1.0;
    octave_ = 0;
    rising_ = true;
    has_last_ = false;
  }

  // The step that begins on this sample.
  void next_step() {
    ++count_;
    row_at_ = count_ == 0 ? 0 : (row_at_ + 1) % row_count_;
    // A pair of steps is two steps long whatever the swing: the first one
    // takes what the second gives. The second one goes by the swing its
    // first began with.
    const bool second = (count_ & 1) != 0;
    if (!second) swing_now_ = swing_;
    length_ = step_samples_ * (second ? 1.0 - swing_now_ : 1.0 + swing_now_);
    left_ += length_;

    const RowStep& step = row_[row_at_];
    const float drawn = rng_.uniform();
    const float which = rng_.uniform();
    event_.random = rng_.uniform();
    event_.step = row_at_;
    event_.count = count_;
    event_.accent = clamp(step.accent, 0.0f, 1.0f);
    const bool sounds_now = drawn < step.chance * (count_ == 0 ? 1.0f : chance_);

    switch (step.kind) {
      case RowStep::kHold:
        break;
      case RowStep::kSlide:
      case RowStep::kPlay: {
        // The order moves on whether or not the note is drawn, so that
        // chance leaves gaps in a tune and does not bend it.
        choose(which);
        const bool slide = step.kind == RowStep::kSlide && sounding_count_ > 0;
        if (slide && !sounds_now) break;
        end_all();
        take_ended();
        if (!sounds_now) break;
        strike(step.offset);
        event_.slid = slide;
        event_.on = sounding_;
        event_.ons = sounding_count_;
        break;
      }
      case RowStep::kRest:
      default:
        end_all();
        take_ended();
        break;
    }
    place_gate();
  }

  // Where in this step the gate closes, as what is left of it then; never
  // when the next step takes the note on.
  void place_gate() {
    const RowStep::Kind next = row_[(row_at_ + 1) % row_count_].kind;
    const bool carried = next == RowStep::kHold || next == RowStep::kSlide;
    gate_at_ = carried ? -1.0e9 : (gate_ >= 1.0 ? -1.0e9 : length_ * (1.0 - gate_) + kHair);
  }

  // --- which key

  // Moves the order on: root_ is the rank (in pitch) of the key this step
  // takes, octave_ the octave it takes it in.
  void choose(float drawn) {
    sort();
    if (octave_ >= octaves_) octave_ = octaves_ - 1;
    const int top = keys_count_ - 1;
    switch (order_) {
      case kTogether:
      case kNewest:
      case kLowest:
        if (has_last_) octave_ = (octave_ + 1) % octaves_;
        root_ = order_ == kNewest ? rank_of(keys_[top]) : 0;
        break;
      case kDown:
        if (!has_last_ || !below()) {
          root_ = top;
          octave_ = octaves_ - 1;
        }
        break;
      case kUpDown:
        if (!has_last_) {
          root_ = 0;
        } else if (rising_) {
          if (!above()) {
            rising_ = false;
            if (!below()) root_ = 0;
          }
        } else if (!below()) {
          rising_ = true;
          if (!above()) root_ = 0;
        }
        break;
      case kAsPlayed: {
        int next = -1;
        for (int i = 0; has_last_ && i <= top && next < 0; ++i) {
          if (keys_[i].stamp > last_.stamp) next = i;
        }
        if (has_last_ && next < 0) octave_ = (octave_ + 1) % octaves_;
        root_ = rank_of(keys_[next < 0 ? 0 : next]);
        break;
      }
      case kByChance: {
        const int all = keys_count_ * octaves_;
        int last = -1;
        for (int r = 0; has_last_ && r <= top; ++r) {
          if (keys_[sorted_[r]].stamp == last_.stamp) last = octave_ * keys_count_ + r;
        }
        const int choices = last >= 0 && all > 1 ? all - 1 : all;
        int pick = static_cast<int>(drawn * static_cast<float>(choices));
        if (pick >= choices) pick = choices - 1;
        if (choices < all && pick >= last) ++pick;
        root_ = pick % keys_count_;
        octave_ = pick / keys_count_;
        break;
      }
      case kUp:
      default:
        if (!has_last_ || !above()) {
          root_ = 0;
          octave_ = 0;
        }
        break;
    }
    last_ = keys_[sorted_[root_]];
    has_last_ = true;
  }

  // The next key over the last one played, or the lowest an octave on. The
  // last one is looked for by its pitch and not by its place, so keys that
  // come and go do not make the order jump or stumble.
  bool above() {
    for (int r = 0; r < keys_count_; ++r) {
      if (before(last_, keys_[sorted_[r]])) {
        root_ = r;
        return true;
      }
    }
    if (octave_ + 1 >= octaves_) return false;
    ++octave_;
    root_ = 0;
    return true;
  }
  bool below() {
    for (int r = keys_count_ - 1; r >= 0; --r) {
      if (before(keys_[sorted_[r]], last_)) {
        root_ = r;
        return true;
      }
    }
    if (octave_ == 0) return false;
    --octave_;
    root_ = keys_count_ - 1;
    return true;
  }

  // From low to high, at one pitch the older first.
  static bool before(const Key& a, const Key& b) {
    return a.frequency < b.frequency || (a.frequency == b.frequency && a.stamp < b.stamp);
  }
  void sort() {
    for (int i = 0; i < keys_count_; ++i) {
      int at = i;
      while (at > 0 && before(keys_[i], keys_[sorted_[at - 1]])) {
        sorted_[at] = sorted_[at - 1];
        --at;
      }
      sorted_[at] = i;
    }
  }
  int rank_of(const Key& key) const {
    for (int r = 0; r < keys_count_; ++r) {
      if (keys_[sorted_[r]].stamp == key.stamp) return r;
    }
    return 0;
  }

  // The key `offset` keys of the chord from rank `rank`, the chord repeating
  // in every octave. Call sort() first.
  StepNote note_at(int rank, int octave, int offset) const {
    const int place = rank + clamp_int(offset, -24, 24);
    const int turns = place >= 0 ? place / keys_count_ : -((keys_count_ - 1 - place) / keys_count_);
    const Key& key = keys_[sorted_[place - turns * keys_count_]];
    StepNote note;
    note.id = key.id;
    note.frequency = std::ldexp(key.frequency, octave + turns);
    note.gain = key.gain;
    return note;
  }

  void strike(int offset) {
    sounding_count_ = 0;
    const int first = order_ == kTogether ? 0 : root_;
    const int last = order_ == kTogether ? keys_count_ - 1 : root_;
    for (int r = first; r <= last; ++r) sounding_[sounding_count_++] = note_at(r, octave_, offset);
  }

  // --- the lists

  int find(int id) const {
    for (int i = 0; i < keys_count_; ++i) {
      if (keys_[i].id == id) return i;
    }
    return -1;
  }
  bool any_down() const {
    for (int i = 0; i < keys_count_; ++i) {
      if (keys_[i].down) return true;
    }
    return false;
  }
  bool sounds(int id) const {
    for (int i = 0; i < sounding_count_; ++i) {
      if (sounding_[i].id == id) return true;
    }
    return false;
  }

  // Takes key i out, and with `silence` ends its note.
  void drop(int i, bool silence) {
    const int id = keys_[i].id;
    for (int k = i + 1; k < keys_count_; ++k) keys_[k - 1] = keys_[k];
    --keys_count_;
    for (int s = 0; silence && s < sounding_count_; ++s) {
      if (sounding_[s].id != id) continue;
      // A key that joined late and left before any tick was never heard.
      const bool heard = late_from_ < 0 || s < late_from_;
      if (heard) {
        end(sounding_[s]);
        if (late_from_ >= 0) --late_from_;
      }
      for (int k = s + 1; k < sounding_count_; ++k) sounding_[k - 1] = sounding_[k];
      --sounding_count_;
      if (late_from_ >= sounding_count_) late_from_ = -1;
      return;
    }
  }

  // Never more than MaxKeys notes wait to be told of as ended: a note begins
  // only in a tick, and each tick empties the list first.
  void end(const StepNote& note) {
    if (ended_count_ < MaxKeys) ended_[ended_count_++] = note;
  }
  void end_all() {
    const int heard = late_from_ >= 0 ? late_from_ : sounding_count_;
    for (int s = 0; s < heard; ++s) end(sounding_[s]);
    sounding_count_ = 0;
    late_from_ = -1;
  }
  // A key that would have joined on the very sample the gate closes or the
  // next step begins waits for its own step.
  void forget_late() {
    if (late_from_ < 0) return;
    sounding_count_ = late_from_;
    late_from_ = -1;
  }
  void stop_if_empty() {
    if (keys_count_ > 0) return;
    end_all();
    running_ = false;
  }

  // This sample's event: what the keys did since the last one.
  void open_event() {
    event_.slid = false;
    event_.on = sounding_;
    event_.ons = 0;
    if (late_from_ >= 0) {
      event_.on = sounding_ + late_from_;
      event_.ons = sounding_count_ - late_from_;
      late_from_ = -1;
    }
    event_.offs = 0;
    take_ended();
  }
  // Hands the ended notes over to the event, behind those it has.
  void take_ended() {
    for (int i = 0; i < ended_count_; ++i) told_[event_.offs++] = ended_[i];
    ended_count_ = 0;
    event_.off = told_;
  }

  Key keys_[MaxKeys] = {};  // in the order they were pressed
  int sorted_[MaxKeys] = {};  // indices into keys_, from low to high
  StepNote sounding_[MaxKeys];
  StepNote ended_[MaxKeys];     // since the last tick
  StepNote told_[2 * MaxKeys];  // the event's
  RowStep row_[kMaxSteps];
  StepEvent event_;
  Rng rng_;
  Key last_ = {};  // the key the order stands on
  double rate_ = 48000.0;
  double step_samples_ = 6000.0;  // an even step
  double length_ = 6000.0;        // this one, with its swing
  double left_ = 0.0;             // of this step, in samples
  double gate_at_ = -1.0;         // the gate closes when so much is left
  double gate_ = 0.5;
  double swing_ = 0.0;      // how late the second of a pair is, in steps
  double swing_now_ = 0.0;  // the same for the pair that runs
  int64_t count_ = -1;
  uint32_t stamp_ = 0;
  float chance_ = 1.0f;
  int keys_count_ = 0;
  int sounding_count_ = 0;
  int ended_count_ = 0;
  int late_from_ = -1;  // the notes from here on joined since the last tick
  int row_count_ = 1;
  int row_at_ = 0;
  int order_ = kUp;
  int octaves_ = 1;
  int octave_ = 0;
  int root_ = 0;
  bool rising_ = true;  // kUpDown's way
  bool has_last_ = false;
  bool latch_ = false;
  bool running_ = false;
  bool on_ = true;
};

}  // namespace kit
}  // namespace livemix
