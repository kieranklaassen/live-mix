#pragma once

// Fingertip: every note is a finger on a surface that answers.
//
//   key ─► which finger (its own, the nearest, the one) ─► Finger: where it is
//                                                           │ how hard, how far to the front
//        ┌── Pipe, Strand, Throat or Surface ◄──────────────┘◄── Ear: is it on the note?
//        └─► places left and right ─► + ◄── Body, one for each material ─► room ─► volume
//
// - A finger is one voice (hand.h). It slides, lands a little off, mends that,
//   shakes, leans, and all of it reaches the material as pressure, place and
//   pitch. Five materials answer (pipe.h, strand.h, throat.h, surface.h).
//   Each is worked as what it is, so a light touch is thin, a hard one opens,
//   and a slow start is full of air because the note has not caught yet.
// - Which finger plays a key is read from the hand. A key that goes down while
//   another has been down for longer than a chord takes is, by choice, that
//   finger moving; one that goes down sooner is another finger of the chord.
//   A finger that slid remembers the keys still down under it and goes back
//   to the last of them.
// - A caught finger is out of the hand: it does not slide, it is not let go,
//   and it is the last to be taken for another note.
//
// Control runs on a clock of 64 samples that restarts when a key finds nothing
// sounding, so the output does not depend on the block size. Asleep once every
// voice and body has rung out.

#include "../../kit/kit.h"
#include "body.h"
#include "hand.h"
#include "params.gen.h"
#include "pipe.h"
#include "strand.h"
#include "surface.h"
#include "throat.h"

#if defined(__clang__) && defined(__wasm__) && !defined(__wasm_simd128__)
#pragma clang attribute push(__attribute__((target("simd128"))), apply_to = function)
#endif

namespace livemix {

class Fingertip : public kit::DeviceBase<fingertip::kNumParams> {
 public:
  static constexpr int kVoices = 10;
  // Keys closer together than this are one chord.
  static constexpr float kChordSeconds = 0.06f;
  static constexpr int kKeysUnder = 8;  // keys one finger remembers
  enum Material : int { kAirPipe = 0, kString, kThroat, kGlass, kSkin, kMaterials };
  enum Fingers : int { kEach = 0, kNearest, kOne };
  enum Holding : int { kFree = 0, kCaughtNow, kFirstChord };

  void init(float sample_rate) {
    using namespace fingertip;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    chunk_seconds_ = static_cast<float>(kChunk) / sr;
    for (Voice& voice : voices_) {
      voice.sounding = voice.pending = voice.held = voice.caught = false;
      voice.count = 0;
      voice.stamp = 0;
      voice.follow = 0.0f;
    }
    for (int m = 0; m < kMaterials; ++m) {
      bodies_[m].begin(m);
      stale_[m] = true;
    }
    for (int k = 0; k < kNumKnobs; ++k) knobs_[k].set_time(k == kFrontKnob ? 0.1f : k == kBodyKnob || k == kRingKnob ? 0.07f : 0.02f, sr / static_cast<float>(kChunk));
    volume_.set_time(0.02f, sr);
    snap_knobs();
    chunk_left_ = 0;
    room_ = guard_ = 1.0f;
    room_step_ = guard_step_ = top_ = 0.0f;
    now_ = 0;
    chord_at_ = 0;
    last_key_at_ = -(int64_t{1} << 40);
    hold_ = choice(kHold);
    stamp_ = 0;
    idle_.reset(sr, 0.12f);
  }

  void set_param(int id, float value) {
    if (!store_param(id, value)) return;
    if (id == fingertip::kHold) set_hold(choice(id));
    if (!primed() || count_sounding() == 0) {
      snap_knobs();
      return;
    }
    for (int k = 0; k < kNumKnobs; ++k) {
      if (knob_param(k) == id) knobs_[k].set_target(param(id));
    }
    if (id == fingertip::kVolume) volume_.set_target(kit::db_to_gain(param(id)));
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;  // NaN
    frequency = kit::clamp(frequency, kMinHz, kMaxHz);
    if (!(gain == gain)) gain = 0.5f;
    gain = kit::clamp(gain, 0.0f, 1.0f);
    if (count_sounding() == 0) restart();
    const int64_t window = static_cast<int64_t>(kChordSeconds * sample_rate());
    if (!any_down()) chord_at_ = now_;
    const Key key{note_id, frequency, gain, {}};
    // A key that comes soon after the last is played by a hand in a hurry.
    const float since = seconds_since(last_key_at_);
    last_key_at_ = now_;
    // An id that is still down somewhere has left that key.
    for (Voice& voice : voices_) forget(voice, note_id);
    const bool in_chord = now_ - chord_at_ <= window;
    const bool caught = hold_ == kFirstChord && in_chord;
    const float hurry = since <= kChordSeconds ? 0.0f : kit::clamp((0.36f - since) * (1.0f / 0.24f), 0.0f, 1.0f);
    const int way = choice(fingertip::kFingers);
    Voice* finger = caught || way == kEach ? nullptr : finger_for(std::log2(frequency), way, window);
    if (finger) {
      slide(*finger, key, now_ - finger->key_at <= window, hurry);
      let_go_of_the_empty();
      return;
    }
    let_go_of_the_empty();
    // A hand that plays a line takes its last finger with it as it goes on.
    if (way != kEach && since > kChordSeconds) {
      for (Voice& voice : voices_) voice.passed = voice.passed || !voice.held;
    }
    bool same = false;
    Voice& voice = pick(key, &same);
    voice.stamp = ++stamp_;
    voice.key_at = now_;
    voice.next = key;
    voice.next_down = true;
    voice.next_caught = caught;
    voice.next_in_chord = in_chord;
    voice.next_hurry = hurry;
    voice.next_late = in_chord && now_ != chord_at_ ? kLate * param(fingertip::kLife) : 0.0f;
    if (same) {
      again(voice);
    } else if (voice.sounding) {
      voice.pending = true;
      voice.held = voice.caught = false;
      voice.count = 0;
      voice.fade_step = 1.0f / (kStealSeconds * sample_rate());
      voice.follow = kit::max(voice.follow, expected(gain));
    } else {
      start(voice);
    }
  }

  void note_off(int note_id) {
    for (Voice& voice : voices_) {
      if (!voice.sounding) continue;
      const bool top = voice.count > 0 && voice.keys[voice.count - 1].id == note_id;
      forget(voice, note_id);
      // The finger goes back to the key that is still down under it.
      if (top && voice.count > 0 && !voice.caught) {
        voice.now = voice.keys[voice.count - 1];
        voice.finger.go(std::log2(voice.now.hz), voice.now.feel, habits_, false, 0.3f, seconds_since(voice.key_at), voice.now.gain);
        voice.key_at = now_;
      }
    }
    let_go_of_the_empty();
  }

  // A real finger moves: it bends its note, presses it, or goes from the front
  // of the key to the back. The newest note of that id hears it.
  void note_finger(int note_id, int axis, float value) {
    if (!(value == value) || axis < 0 || axis > 2) return;
    Voice* voice = nullptr;
    for (Voice& v : voices_) {
      if (!v.sounding || !(v.pending ? v.next.id == note_id : v.has(note_id))) continue;
      if (!voice || v.stamp > voice->stamp) voice = &v;
    }
    if (!voice) return;
    if (voice->pending) {
      feel(voice->next.feel, axis, value);
      return;
    }
    if (voice->now.id == note_id) feel(voice->now.feel, axis, value);
    for (int i = 0; i < voice->count; ++i) {
      if (voice->keys[i].id == note_id) feel(voice->keys[i].feel, axis, value);
    }
    if (voice->first) voice->finger.begin_at(voice->now.feel);
  }

  void process(int frames) {
    frames = begin_block(frames);
    bool ringing = false;
    for (const fingertip::Body& body : bodies_) ringing = ringing || body.awake();
    if (!idle_.wake(count_sounding() > 0 || ringing)) {
      silence_output(frames);
      now_ += frames;
      return;
    }
    clear_input(frames);
    int done = 0;
    while (done < frames) {
      if (chunk_left_ == 0) {
        control();
        chunk_left_ = kChunk;
      }
      const int n = kit::clamp_int(frames - done, 1, chunk_left_);
      float left[kChunk] = {}, right[kChunk] = {}, into[kMaterials][kChunk] = {};
      for (Voice& voice : voices_) {
        if (voice.sounding) render(voice, n, left, right, into[voice.material]);
      }
      for (int m = 0; m < kMaterials; ++m) {
        if (bodies_[m].awake()) bodies_[m].render(into[m], n, left, right);
      }
      for (int i = 0; i < n; ++i) {
        room_ += room_step_;
        guard_ += guard_step_;
        const float volume = volume_.next() * room_;
        const float l = left[i] * volume, r = right[i] * volume;
        top_ = kit::max(top_, kit::max(std::fabs(l), std::fabs(r)));
        out_left_[done + i] = kit::soft_clip(l * guard_);
        out_right_[done + i] = kit::soft_clip(r * guard_);
      }
      chunk_left_ -= n;
      done += n;
      now_ += n;
    }
    idle_.settle(output_peak(frames), frames);
  }

  // Each finger's pitch in hertz and its pressure, nothing where there is no
  // finger, and one more than its pressure where it is caught; then how many
  // are caught, and how far the newest is rolled; then how far to the front
  // each finger lies.
  float meter(int index) const {
    if (index < 0) return 0.0f;
    if (index < 2 * kVoices) {
      const Voice& voice = voices_[index / 2];
      if (!voice.sounding || voice.pending) return 0.0f;
      return (index & 1) ? voice.shown + (voice.caught ? 1.0f : 0.0f) : std::exp2(voice.finger.pitch());
    }
    if (index > 2 * kVoices + 1) {
      const int v = index - 2 * kVoices - 2;
      return v < kVoices && voices_[v].sounding && !voices_[v].pending ? voices_[v].lies : 0.0f;
    }
    float caught = 0.0f, roll = 0.0f;
    uint32_t newest = 0;
    for (const Voice& voice : voices_) {
      if (!voice.sounding || voice.pending) continue;
      caught += voice.caught ? 1.0f : 0.0f;
      if (voice.stamp >= newest) {
        newest = voice.stamp;
        roll = voice.finger.roll();
      }
    }
    return index == 2 * kVoices ? caught : roll;
  }

 private:
  static constexpr int kChunk = fingertip::kChunk;
  static constexpr float kMinHz = 20.0f;
  static constexpr float kMaxHz = 8000.0f;
  static constexpr float kStealSeconds = 0.005f;
  static constexpr float kQuiet = 1.5e-6f;

  enum Knob : int {
    kFrontKnob = 0, kPressKnob, kTouchKnob, kTipKnob, kCaughtKnob, kBodyKnob, kRingKnob, kAirKnob, kWidthKnob,
    kVibratoKnob, kNumKnobs
  };
  static int knob_param(int knob) {
    using namespace fingertip;
    static const int kIds[kNumKnobs] = {kFront, kPress, kTouch, kTip, kCaughtLevel, kBody, kRing, kAir, kWidth, kVibrato};
    return kIds[knob];
  }
  float knob(int k) const { return knobs_[k].value; }
  int choice(int id) const { return static_cast<int>(param(id) + 0.5f); }

  struct Key {
    int id;
    float hz;
    float gain;
    fingertip::Feel feel;
  };
  static void feel(fingertip::Feel& feel, int axis, float value) {
    if (axis == 0) {
      const float bend = kit::clamp(value, -48.0f, 48.0f) * (1.0f / 12.0f);
      feel.bends = feel.bends || std::fabs(bend) > 0.0005f;
      feel.bend = bend;
    } else if (axis == 1) {
      feel.press = kit::clamp(value, 0.0f, 1.0f);
      feel.presses = true;
    } else {
      feel.slide = kit::clamp(value, 0.0f, 1.0f);
      feel.slides = feel.slides || std::fabs(feel.slide - 0.5f) > 0.004f;
      feel.there = true;
    }
  }

  struct Voice {
    fingertip::Finger finger;
    fingertip::Ear ear;
    fingertip::Pipe pipe;
    fingertip::Strand strand;
    fingertip::Throat throat;
    fingertip::Surface surface;
    Key keys[kKeysUnder];  // the keys down under this finger, the newest last
    int count = 0;
    Key now{-1, 220.0f, 0.0f, {}};   // the key the finger is on, or was
    Key next{-1, 220.0f, 0.0f, {}};  // the note that begins, at once or when an old one has faded
    float next_late = 0.0f, next_hurry = 0.0f;
    bool next_down = false, next_caught = false, next_in_chord = false, pending = false;
    int material = 0;
    float late = 0.0f;               // seconds until the finger lands
    float from = 0.0f, at = 0.0f, reached = 0.0f, haste = 1.0f, even = 1.0f;  // how far into its pressure it is
    float strike = 0.0f, shown = 0.0f, lies = 0.0f, firm = 0.0f, kept = 0.0f, side = 0.0f, caught_gain = 1.0f, hz = 220.0f;
    fingertip::Line left, right, feed;
    float fade = 1.0f, fade_step = 0.0f, follow = 0.0f, loudest = 0.0f;
    int64_t key_at = 0;
    uint32_t looks = 0;
    uint32_t stamp = 0;
    bool sounding = false;
    bool held = false;      // on the surface: by a key or because it is caught
    bool caught = false, in_chord = false, first = false;
    bool passed = false;    // let go, and the hand has gone on

    bool has(int id) const {
      if (now.id == id) return true;
      for (int i = 0; i < count; ++i) {
        if (keys[i].id == id) return true;
      }
      return false;
    }
  };

  // --- the hand -------------------------------------------------------------

  int count_sounding() const {
    int count = 0;
    for (const Voice& voice : voices_) count += voice.sounding ? 1 : 0;
    return count;
  }
  float seconds_since(int64_t then) const { return static_cast<float>(now_ - then) / sample_rate(); }
  bool any_down() const {
    for (const Voice& voice : voices_) {
      if (voice.sounding && (voice.pending ? voice.next_down || voice.next_caught : voice.held)) return true;
    }
    return false;
  }

  static void forget(Voice& voice, int id) {
    int kept = 0;
    for (int i = 0; i < voice.count; ++i) {
      if (voice.keys[i].id != id) voice.keys[kept++] = voice.keys[i];
    }
    voice.count = kept;
    if (voice.pending && voice.next.id == id) voice.next_down = false;
  }
  void let_go_of_the_empty() {
    for (Voice& voice : voices_) voice.held = voice.count > 0 || voice.caught;
  }

  // The finger that a new key moves, or none. One that a key has only just
  // brought down is another finger of the same chord. One that has said where on
  // its key it lies is a real one: it is there, and does not go elsewhere unless
  // there is only one.
  Voice* finger_for(float pitch, int way, int64_t window) {
    Voice* best = nullptr;
    float least = 1.0e9f;
    for (Voice& voice : voices_) {
      if (!voice.sounding || voice.pending || !voice.held || voice.caught) continue;
      if (way == kNearest && (voice.now.feel.there || now_ - voice.key_at <= window)) continue;
      const float apart = way == kOne ? -static_cast<float>(voice.stamp) : std::fabs(voice.finger.where() - pitch);
      if (apart < least) {
        least = apart;
        best = &voice;
      }
    }
    return best;
  }

  void slide(Voice& voice, const Key& key, bool quick, float hurry) {
    if (voice.count == kKeysUnder) {
      for (int i = 1; i < kKeysUnder; ++i) voice.keys[i - 1] = voice.keys[i];
      --voice.count;
    }
    voice.keys[voice.count++] = key;
    voice.now = key;
    voice.finger.go(std::log2(key.hz), key.feel, habits_, quick, hurry, seconds_since(voice.key_at), key.gain);
    voice.key_at = now_;
    voice.stamp = ++stamp_;
  }

  // The voice a new note takes: the one that still rings at its place, the one
  // the same key waits for already, an idle one, the quietest let go, the quietest held, the quietest caught.
  Voice& pick(const Key& key, bool* same) {
    const int material = choice(fingertip::kMaterial);
    for (Voice& voice : voices_) {
      if (voice.sounding && !voice.pending && !voice.held && voice.material == material && voice.finger.resting() && voice.finger.straight() &&
          std::fabs(voice.finger.goal() - std::log2(key.hz)) < 2.0e-4f) {
        *same = true;
        return voice;
      }
    }
    // Struck twice while a voice fades out for it, a key does not take a second one.
    for (Voice& voice : voices_) {
      if (voice.sounding && voice.pending && !voice.next_caught && voice.next.id == key.id) return voice;
    }
    int best = -1, best_rank = 9;
    for (int v = 0; v < kVoices; ++v) {
      const Voice& voice = voices_[v];
      const int rank = !voice.sounding ? 0 : voice.pending ? (voice.next_caught ? 5 : 4) : !voice.held ? 1 : !voice.caught ? 2 : 3;
      const bool better = best < 0 || rank < best_rank ||
                          (rank == best_rank && (rank == 0 || voice.follow == voices_[best].follow ? voice.stamp < voices_[best].stamp
                                                                                                   : voice.follow < voices_[best].follow));
      if (better) {
        best = v;
        best_rank = rank;
      }
    }
    return voices_[best];
  }

  void set_hold(int hold) {
    if (hold == hold_) return;
    hold_ = hold;
    for (Voice& voice : voices_) {
      if (!voice.sounding) continue;
      if (hold == kFree) {
        voice.caught = voice.next_caught = false;
      } else if (voice.pending) {
        voice.next_caught = voice.next_caught || (voice.next_down && (hold == kCaughtNow || voice.next_in_chord));
      } else if (voice.held && (hold == kCaughtNow || voice.in_chord)) {
        voice.caught = true;
      }
    }
    let_go_of_the_empty();
  }

  // --- a note begins ----------------------------------------------------------

  static float expected(float gain) { return kLevel * loudness(0.6f * gain) + 1.0e-4f; }
  static float loudness(float press) { return kLeast + (1.0f - kLeast) * std::pow(press, 1.35f); }

  void take_next(Voice& voice) {
    voice.keys[0] = voice.next;
    voice.count = voice.next_down ? 1 : 0;
    voice.caught = voice.next_caught;
    voice.in_chord = voice.next_in_chord;
    voice.held = voice.count > 0 || voice.caught;
    voice.now = voice.next;
    voice.strike = voice.next.gain + 0.02f;
    voice.at = 0.0f;
    voice.pending = voice.passed = false;
  }

  void start(Voice& voice) {
    take_next(voice);
    const uint32_t seed = 0xF1A6E5u + voice.stamp * 2654435761u + static_cast<uint32_t>(voice.next.hz * 16.0f);
    voice.finger.land(std::log2(voice.next.hz), habits_, seed);
    voice.finger.begin_at(voice.next.feel);
    voice.finger.pace(1.0f / chunk_seconds_);
    voice.ear.begin();
    voice.late = voice.next_late * voice.finger.chance();
    voice.haste = haste(voice);
    voice.even = -1.0f;
    voice.looks = 0;
    voice.side = ((voice.stamp & 1) ? 1.0f : -1.0f) * (0.45f + 0.55f * voice.finger.chance());
    voice.from = voice.reached = voice.shown = voice.kept = 0.0f;
    voice.material = choice(fingertip::kMaterial);
    voice.hz = voice.next.hz;
    switch (voice.material) {
      case kAirPipe: voice.pipe.begin(seed ^ 0x9E37u); break;
      case kString: voice.strand.begin(seed ^ 0x9E37u, voice.next.hz, sample_rate()); break;
      case kThroat: voice.throat.begin(voice.finger.chance(), seed ^ 0x9E37u); break;
      default: voice.surface.begin(seed ^ 0x9E37u); break;
    }
    voice.fade = 1.0f;
    voice.fade_step = 0.0f;
    voice.follow = expected(voice.now.gain);
    voice.loudest = 0.0f;
    voice.caught_gain = voice.caught ? kit::db_to_gain(knob(kCaughtKnob)) : 1.0f;
    voice.first = true;
    voice.sounding = true;
    bodies_[voice.material].wake();
    aim_body(voice.material);
  }

  // How quickly this finger gets into its touch: a hard one sooner than a soft
  // one, one in a hurry sooner still, and never two alike.
  float haste(Voice& voice) const {
    const float life = param(fingertip::kLife);
    return (0.7f + 0.6f * voice.now.gain) * (1.0f + 0.9f * voice.next_hurry) * std::exp2(life * (1.3f * voice.finger.own() + 1.4f * (voice.finger.chance() - 0.5f)));
  }

  // The pressure of a real finger. One that lifts takes its pressure with it a
  // moment before its key. So the material gives way a little slower than the
  // finger does, and what is left as the key goes up is what rings out. What is
  // caught is to stay: it follows a finger that presses harder at once and one
  // that eases off slowly, and once the finger has gone it stays as it was.
  static float pressed(Voice& voice, float dt) {
    const float real = voice.finger.press().value;
    float kept = real;
    if (voice.caught) {
      kept = voice.kept - (voice.count > 0 ? kTires * dt : 0.0f);
    } else if (voice.kept > real + 1.0e-4f) {
      kept = voice.held ? voice.kept - (voice.kept - real) * kit::min(dt / kGives, 1.0f) : voice.kept;
    }
    voice.kept = kit::max(kept, real);
    return voice.kept;
  }

  // The same key again while it still rings: the finger comes back to it.
  void again(Voice& voice) {
    take_next(voice);
    voice.late = 0.0f;
    voice.from = voice.reached * 0.6f;
    voice.haste = haste(voice);
    voice.finger.again(habits_, voice.next_hurry);
    voice.follow = kit::max(voice.follow, expected(voice.now.gain));
  }

  // The first note of a silence: knobs where they point, the clock with it.
  void restart() {
    snap_knobs();
    chunk_left_ = 0;
    room_ = guard_ = 1.0f;
    room_step_ = guard_step_ = top_ = 0.0f;
    fresh_ = true;
  }
  void snap_knobs() {
    for (int k = 0; k < kNumKnobs; ++k) knobs_[k].snap(param(knob_param(k)));
    volume_.snap(kit::db_to_gain(param(fingertip::kVolume)));
    take_habits();
    bodies_set_ = false;
  }
  void take_habits() {
    using namespace fingertip;
    habits_.slide = param(kSlide);
    habits_.settle = param(kSettle);
    habits_.vibrato = knob(kVibratoKnob);
    habits_.rate = param(kVibratoRate);
    habits_.delay = param(kVibratoDelay);
    habits_.life = param(kLife);
    habits_.swell = param(kSwell);
  }

  // --- once a chunk -------------------------------------------------------------

  void control() {
    using namespace fingertip;
    bool moved = !bodies_set_;
    for (int k = 0; k < kNumKnobs; ++k) {
      if (knobs_[k].settled()) continue;
      knobs_[k].next();
      moved = moved || k == kBodyKnob || k == kRingKnob || k == kWidthKnob;
    }
    take_habits();
    for (int m = 0; m < kMaterials; ++m) {
      stale_[m] = stale_[m] || moved;
      if (bodies_[m].awake()) aim_body(m);
    }
    bodies_set_ = true;
    float crowd = 0.0f;
    bool fed[kMaterials] = {};
    // A hand that lands with many fingers has one weight to share among them.
    int landing = 0;
    for (const Voice& voice : voices_) landing += voice.sounding && (voice.pending ? voice.fade <= 0.0f : voice.strike > 0.0f && voice.late <= 0.0f) ? 1 : 0;
    share_ = landing > 1 ? std::pow(static_cast<float>(landing), -0.45f) : 1.0f;
    for (Voice& voice : voices_) {
      if (!voice.sounding) continue;
      step(voice);
      if (!voice.sounding) continue;
      // A real finger takes the room of one that presses as usual, whatever it
      // does, or it would move the level of all the others as it presses.
      const float there = voice.held && !voice.pending ? kit::lerp(kUsual, voice.firm, voice.finger.press().made()) : voice.shown;
      crowd += there * there * (voice.caught ? kit::min(voice.caught_gain, 1.0f) : 1.0f);
      fed[voice.material] = true;
    }
    for (int m = 0; m < kMaterials; ++m) {
      if (bodies_[m].awake()) bodies_[m].settle(fed[m]);
    }
    // Many fingers make room for one another, softly.
    const float wanted = std::pow(1.0f + 0.75f * kit::max(crowd - 0.6f, 0.0f), -0.62f);
    const float now = fresh_ ? wanted : room_ + (wanted - room_) * kit::min(chunk_seconds_ / 0.06f, 1.0f);
    fresh_ = false;
    room_step_ = (now - room_) * kPerChunk;
    // What would still meet the clip is turned down before it does.
    const float safe = top_ > kGuard ? kGuard / top_ : 1.0f;
    const float held = safe < guard_ ? guard_ + (safe - guard_) * 0.5f : guard_ + (1.0f - guard_) * kit::min(chunk_seconds_ / 0.35f, 1.0f);
    guard_step_ = (kit::min(held, kit::max(safe, guard_ * 0.5f)) - guard_) * kPerChunk;
    top_ *= 1.0f - kit::min(chunk_seconds_ / 0.12f, 1.0f);
  }

  void aim_body(int m) {
    if (stale_[m]) bodies_[m].aim(knob(kBodyKnob), knob(kRingKnob), knob(kWidthKnob), sample_rate());
    stale_[m] = false;
  }

  void step(Voice& voice) {
    using namespace fingertip;
    const float dt = chunk_seconds_, sr = sample_rate();
    if (voice.fade <= 0.0f) {
      if (!voice.pending) {
        voice.sounding = false;
        return;
      }
      start(voice);
    }
    const bool first = voice.first;
    voice.first = false;
    voice.follow = kit::max(voice.loudest, voice.follow * 0.95f);
    voice.loudest = 0.0f;
    float strike = 0.0f;
    if (voice.late > 0.0f) {
      voice.late -= dt;
    } else {
      strike = voice.strike;
      voice.strike = 0.0f;
      if (voice.held) {
        // A real finger brings its own pressure, and waits for no made attack.
        const float attack = kit::lerp(kit::min(param(kAttack), 0.05f), param(kAttack), voice.finger.press().made());
        // Flesh far back on the surface takes its time to be heard, the front
        // speaks at once.
        const float prompt = std::exp2(2.4f * (knob(kFrontKnob) - 0.42f));
        voice.at = kit::min(voice.at + dt * voice.haste * prompt * kPrompt[voice.material] / attack, 1.0f);
        voice.reached = voice.from + (1.0f - voice.from) * ease(voice.at * (1.6f - 0.6f * voice.at));
      } else {
        voice.reached *= std::exp(-5.0f * dt * std::exp2(1.6f * (knob(kFrontKnob) - 0.42f)) / (voice.passed ? kit::min(param(kRelease), kPassed) : param(kRelease)));
        if (voice.reached < 3.0e-4f) voice.reached = 0.0f;
      }
    }
    voice.finger.step(dt, voice.now.feel, habits_);

    // How hard: the key and the knob, what the finger is like, its roll, and
    // that a finger on its way presses less.
    const Finger& finger = voice.finger;
    const float life = habits_.life, lift = finger.lift() * (voice.material == kString ? 0.75f : 1.0f);
    const float made_press = finger.press().made(), made_front = finger.slide().made();
    // The more touch counts, the further apart a soft and a hard key lie.
    const float struck = kUsualKey * std::pow(voice.now.gain * (1.0f / kUsualKey), knob(kTouchKnob) * (0.7f + 0.6f * knob(kTouchKnob)));
    const float strength = kit::lerp(pressed(voice, dt), struck, made_press);
    float press = strength * (0.3f + 1.07f * knob(kPressKnob));
    press *= 1.0f + made_press * ((1.0f + life * (0.12f * finger.own() + 0.02f * finger.drift())) * (1.0f - lift) * (1.0f + 0.2f * finger.tone()) * finger.weight() - 1.0f);
    press = kit::max(press, 0.0f);
    press /= std::sqrt(std::sqrt(1.0f + press * press * press * press));
    const float reached = voice.reached;
    Touch touch;
    // The colour goes further than the level does.
    touch.press = kit::clamp(1.35f * press * (0.3f + 0.7f * std::sqrt(reached)) - 0.18f, 0.0f, 1.2f);
    // The slightest touch of a key sounds; a real finger that presses no more is
    // heard no more.
    touch.loud = loudness(press) - kLeast * (1.0f - made_press) * (1.0f - ease(press * 8.0f));
    touch.reach = reached;
    touch.level = touch.loud * reached;
    voice.firm = press;
    voice.shown = press * reached;
    // The front of a key is the front of the surface; its middle is the knob.
    const float back = 2.0f * finger.slide().value - 1.0f, front = knob(kFrontKnob);
    touch.front = back > 0.0f ? front * (1.0f - back) : front - (1.0f - front) * back;
    touch.front = kit::clamp(touch.front + made_front * (0.09f * finger.tone() + 0.12f * (finger.weight() - 1.0f) + life * (0.05f * finger.own() + 0.008f * finger.drift())), 0.0f, 1.0f);
    voice.lies = touch.front;
    touch.tip = knob(kTipKnob);
    // As the finger lifts, the air under it is heard.
    // Its first quarter is under the tone and has to come up quickly.
    const float air = knob(kAirKnob) < 0.38f ? 0.38f * std::pow(knob(kAirKnob) * (1.0f / 0.38f), 0.7f) : knob(kAirKnob);
    touch.air = kit::min(air * (1.0f + 0.9f * lift) + 0.15f * lift, 1.0f);
    touch.ring = 0.06f * std::exp2(7.6f * knob(kRingKnob));
    if (voice.passed && !voice.held) touch.ring *= 0.3f;
    touch.strike = strike > 0.0f ? kit::min(strike * (0.42f + 1.16f * knob(kPressKnob)) + 0.02f, 1.2f) : 0.0f;
    touch.share = share_;
    touch.down = voice.held;
    touch.first = first;
    voice.hz = std::exp2(finger.pitch());
    // A note bent past all that sounds stays where the materials still answer.
    touch.hz = kit::clamp(voice.hz, 16.0f, kit::min(0.2f * sr, 1.1f * kMaxHz));
    if (voice.material != kThroat) {
      const float sure = voice.held && finger.resting() ? kit::clamp((reached - 0.35f) * 3.0f, 0.0f, 1.0f) * kit::max(1.0f - 2.5f * finger.bending(), 0.1f) : 0.0f;
      voice.ear.correct(voice.hz, dt, sure);
      touch.hz *= std::exp2(voice.ear.trim());
    }
    switch (voice.material) {
      case kAirPipe: voice.pipe.aim(touch, sr); break;
      case kString: voice.strand.aim(touch, sr); break;
      case kThroat: voice.throat.aim(touch, std::exp2(0.55f * (knob(kBodyKnob) - 0.5f)), sr); break;
      default: voice.surface.aim(touch, voice.material == kSkin, sr); break;
    }

    const float to = voice.caught ? kit::db_to_gain(knob(kCaughtKnob)) : 1.0f;
    voice.caught_gain += (to - voice.caught_gain) * kit::min(dt / 0.05f, 1.0f);
    // The back of a surface is heard through what carries it, the front from
    // the finger itself.
    const float edge = touch.front * touch.front;
    const float close = 0.4f + 1.4f * touch.front - 0.45f * edge * edge, far = 1.25f - 0.6f * touch.front;
    // The place of the finger, not its shaking: the body has its colour.
    if (first || (++voice.looks & 3) == 0) {
      const float even = bodies_[voice.material].evened(std::exp2(finger.place()), close / far);
      voice.even = first || voice.even < 0.0f ? even : voice.even + (even - voice.even) * 0.4f;
    }
    // A low note is full of harmonics and needs less of all of them.
    const float deep = touch.hz < 150.0f ? std::pow(touch.hz * (1.0f / 150.0f), 0.3f) : 1.0f;
    const float loud = kLevel * deep * kLoud[voice.material] * voice.caught_gain * voice.even;
    const float place = kit::clamp(0.24f * (finger.pitch() - 8.03f), -0.6f, 0.6f) + 0.85f * voice.side;
    // Bars and skins stand in a row, further apart than the notes of one string.
    const float pan = kit::clamp(knob(kWidthKnob) * place * (voice.material == kSkin ? 1.7f : 1.0f), -0.95f, 0.95f);
    const float direct = loud * close * bodies_[voice.material].direct();
    voice.left.aim(direct * std::sqrt(0.5f * (1.0f - pan)), first);
    voice.right.aim(direct * std::sqrt(0.5f * (1.0f + pan)), first);
    voice.feed.aim(loud * far, first);

    if (!voice.held && !voice.pending && reached == 0.0f && voice.strike == 0.0f && voice.late <= 0.0f && voice.follow < kQuiet) voice.sounding = false;
  }

  void render(Voice& voice, int n, float* left, float* right, float* into) {
    float x[kChunk], y[kChunk];
    switch (voice.material) {
      case kAirPipe: voice.pipe.render(n, x, y); break;
      case kString: voice.strand.render(n, x, y); break;
      case kThroat: voice.throat.render(n, x, y); break;
      default: voice.surface.render(n, x, y); break;
    }
    if (voice.material != kThroat) voice.ear.listen(x, n, voice.hz, sample_rate());
    float loudest = 0.0f;
    for (int i = 0; i < n; ++i) {
      voice.fade = kit::max(voice.fade - voice.fade_step, 0.0f);
      const float l = x[i] * voice.fade * voice.left.next(), r = x[i] * voice.fade * voice.right.next();
      const float f = y[i] * voice.fade * voice.feed.next();
      left[i] += l;
      right[i] += r;
      into[i] += f;
      loudest = kit::max(loudest, std::fabs(l) + std::fabs(r) + std::fabs(f));
    }
    voice.loudest = kit::max(voice.loudest, loudest);
  }

  static constexpr float kLeast = 0.05f;  // how loud a touch without weight is
  static constexpr float kLevel = 0.115f;
  static constexpr float kGuard = 0.4f;
  static constexpr float kPassed = 0.14f;  // seconds a finger needs to leave when the hand goes on
  static constexpr float kUsual = 0.68f, kUsualKey = 0.72f;
  static constexpr float kGives = 0.045f;  // seconds
  static constexpr float kTires = 0.4f;   // of the pressure on a caught key a second, as its finger eases off
  static constexpr float kLate = 0.028f;  // seconds the last finger of a chord may be behind
  // How soon each of them speaks.
  static constexpr float kPrompt[kMaterials] = {0.75f, 1.6f, 1.7f, 0.9f, 1.0f};
  static constexpr float kLoud[kMaterials] = {0.225f, 4.0f, 2.05f, 2.65f, 5.6f};

  Voice voices_[kVoices];
  fingertip::Body bodies_[kMaterials];
  bool stale_[kMaterials] = {true, true, true, true, true};  // a body that has not heard of its knobs
  bool bodies_set_ = false, fresh_ = true;
  kit::Smoother knobs_[kNumKnobs];
  kit::Smoother volume_;
  fingertip::Finger::Habits habits_;
  kit::IdleGate idle_;
  float chunk_seconds_ = 0.001f, share_ = 1.0f;
  int chunk_left_ = 0;
  float room_ = 1.0f, room_step_ = 0.0f, guard_ = 1.0f, guard_step_ = 0.0f, top_ = 0.0f;
  int64_t now_ = 0, chord_at_ = 0, last_key_at_ = 0;  // samples
  int hold_ = 0;
  uint32_t stamp_ = 0;
};

}  // namespace livemix

#if defined(__clang__) && defined(__wasm__) && !defined(__wasm_simd128__)
#pragma clang attribute pop
#endif
