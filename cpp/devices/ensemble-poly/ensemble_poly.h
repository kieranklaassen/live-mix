#pragma once

// Ensemble Poly: six voices of one oscillator each, a filter that sings, and
// one row of buckets behind them that makes a choir of it.
//
//   keys ─► chords, unison or arpeggio ─► six voices ─► sum ─► bucket effect ─► out
//
//   a voice (waves.h):  oscillator + sub ─► mixer ─► four-pole filter ─► level
//                              ▲                          ▲                ▲
//   (voice.h)      glide, drift, bend, vibrato     contour, drift   contour or gate
//
// - Six voices and no more, as in the machine it is thought of as. A seventh
//   key takes the one that rings most quietly, or the oldest that is held but
//   never the lowest. Nothing is faded for it: the oscillator gets another
//   pitch and the contour fills on from where it stood, so there is no edge.
// - Parts are not alike (kParts), and Drift says by how much. At none the six
//   are the same voice, and exactly in tune.
// - One key of twelve can be lowered, in every octave. Which of the twelve a
//   note is goes by the nearest key; the pitch it was given is not rounded.
// - A hand's vibrato comes late and is never the same twice. The slow
//   oscillator reaches pitch only as each note's own hand gets into it.
// - In unison all six play the newest key. Moving to another key while one is
//   down slides there in some 25 to 100 ms, longer for a far key and never twice the same, each voice at
//   its own pace, and fills the contour on.
// - A finger bends its note with the filter behind it, presses it louder and
//   brighter, and by its place on the key darkens or opens the filter.
//
// Everything slow is worked out three thousand times a second. The device
// falls asleep on a sample it counts itself and stands still until the next
// key, so nothing depends on the block size, and no two notes after a silence
// begin alike.

#include "../../kit/kit.h"
#include "../../kit/steps.h"
#include "bucket_effects.h"
#include "params.gen.h"
#include "voice.h"
#include "waves.h"

namespace livemix {

class EnsemblePoly : public kit::DeviceBase<ensemble_poly::kNumParams> {
 public:
  static constexpr int kVoices = ensemble_poly_detail::kVoices;

  enum Wave : int { kSaw = 0, kSquare, kThin, kMoving };
  enum Shape : int { kContour = 0, kGate };
  enum Goal : int { kToPitch = 0, kToFilter, kToLevel };
  enum Play : int { kChords = 0, kUnison, kUp, kDown, kUpDown, kLeft };
  enum Meter : int { kMeterVoices = 0, kMeterSlow, kMeterSweep, kMeterStep, kMeterNewest, kMeterEach };
  // What each of the six voices tells the display, in this order.
  enum VoiceMeter : int { kVoiceKey = 0, kVoiceOff, kVoiceOpen, kVoiceLevel, kVoiceMeters };

  void init(float sample_rate) {
    using namespace ensemble_poly;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    twice_ = sr < 64000.0f;
    const int ticks = twice_ ? 2 : 1;
    period_ = sr < 64000.0f ? 16 : 32;
    control_seconds_ = static_cast<float>(period_) / sr;
    const float control_rate = 1.0f / control_seconds_;
    down_.init();
    kit::Rng rng;
    rng.seed(0x6E5E3B1Eu);
    chance_.seed(0x51D3A7u);
    for (Bank& bank : banks_) bank.prepare(inner_rate(), period_ * ticks);
    for (int v = 0; v < kVoices; ++v) {
      Voice& voice = voices_[v];
      voice = Voice();
      voice.wander.seed(rng.next_u32());
      voice.wander.set_rate(0.21f + 0.05f * static_cast<float>(v), control_rate);
      voice.corner_wander.seed(rng.next_u32());
      voice.corner_wander.set_rate(0.13f + 0.03f * static_cast<float>(v), control_rate);
      width_phase_[v] = rng.uniform();
      bank_of(v).set_phase(lane_of(v), rng.uniform());
      gain_[v] = gain_step_[v] = drift_pitch_[v] = drift_corner_[v] = 0.0f;
    }
    uneven_.seed(rng.next_u32());
    uneven_.set_rate(0.37f, control_rate);
    slow_phase_ = 0.0f;
    slow_ = 0.0f;
    keys_.reset();
    steps_.init(sr, 0x7A11u);
    steps_.set_on(false);
    steps_.set_octaves(2);
    steps_.set_gate(0.55f);
    meeting_.prepare(sr, period_);
    effects_.prepare(sr, period_);
    offset_.set_cutoff(4.0f, sr);
    offset_.reset();
    for (kit::Smoother& knob : slow_knobs_) knob.set_time(0.008f, control_rate);
    saw_.set_time(kSmoothingSeconds, sr);
    pulse_.set_time(kSmoothingSeconds, sr);
    sub_.set_time(kSmoothingSeconds, sr);
    corner_.set_time(kSmoothingSeconds, sr);
    sharp_.set_time(kSmoothingSeconds, sr);
    held_.set_time(kSmoothingSeconds, sr);
    gated_.set_time(0.01f, sr);
    volume_.set_time(kSmoothingSeconds, sr);
    open_ = 1.0f - kit::time_to_coeff(0.002f, sr);
    close_ = 1.0f - kit::time_to_coeff(0.006f, sr);
    follow_ = 1.0f - kit::time_to_coeff(0.02f, sr);
    feel_quick_ = pace(0.006f);
    bend_quick_ = pace(0.004f);
    vibrato_pace_ = pace(0.12f);
    hold_ = static_cast<long>(0.2f * sr);
    quiet_ = hold_;
    stamp_ = 0;
    clock_.reset(period_);
    play_ = kChords;
    mixer_.sub_shift = 1;
    for (int id = 0; id < kNumParams; ++id) apply(id);
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;  // NaN
    if (!(gain == gain)) gain = 0.5f;
    frequency = kit::clamp(frequency, 8.0f, 12000.0f);
    gain = kit::clamp(gain, 0.0f, 1.0f);
    if (asleep()) wake();
    quiet_ = 0;
    steps_.note_on(note_id, frequency, gain);
    const bool joined = keys_.count() > 0;
    const Key& key = keys_.press(note_id, frequency, gain);
    if (play_ == kChords) {
      release(note_id, false);
      strike(key, frequency, gain, false);
    } else if (play_ == kUnison) {
      strike_all(key, joined, true);
    }
  }

  void note_off(int note_id) {
    steps_.note_off(note_id);
    const bool newest = keys_.count() > 0 && keys_.newest().id == note_id;
    keys_.lift(note_id);
    if (play_ == kChords) {
      release(note_id, false);
    } else if (play_ == kUnison && newest) {
      if (keys_.count() > 0) {
        strike_all(keys_.newest(), true, false);
      } else {
        let_all_go();
      }
    }
  }

  void note_finger(int note_id, int axis, float value) {
    if (!(value == value) || axis < 0 || axis > 2 || asleep()) return;
    if (Key* key = keys_.find(note_id)) move(key->finger, axis, value);
    uint32_t newest = 0;
    for (const Voice& voice : voices_) {
      if (voice.sounding && voice.id == note_id && voice.stamp > newest) newest = voice.stamp;
    }
    for (Voice& voice : voices_) {
      if (!voice.sounding || voice.id != note_id || voice.stamp != newest) continue;
      // The finger takes over from the touch in some 30 ms, and is then
      // followed as fast as it moves.
      if (axis == 1 && voice.finger.press < 0.0f) voice.feel_pace = pace(0.02f);
      move(voice.finger, axis, value);
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      if (asleep()) {
        out_left_[i] = out_right_[i] = 0.0f;
        continue;
      }
      if (steps_.tick()) step();
      if (clock_.tick()) control();
      mixer_.saw = saw_.next();
      mixer_.pulse = pulse_.next();
      mixer_.sub = sub_.next();
      mixer_.corner = corner_.next();
      mixer_.sharp = sharp_.next();
      mixer_.held = held_.next();
      if (sub_shift_ != mixer_.sub_shift && mixer_.sub < 1.0e-4f) {
        // The other octave comes in once the first has gone.
        mixer_.sub_shift = sub_shift_;
        aim_sub();
      }

      const bool sounding = levels();
      float mono;
      if (twice_) {
        const float first = tick();
        mono = down_.down(first, tick());
      } else {
        mono = tick();
      }
      mono = meeting_.process(offset_.process(mono));
      float left, right;
      effects_.process(mono, &left, &right);
      const float volume = volume_.next();
      out_left_[i] = kit::soft_clip(left * volume);
      out_right_[i] = kit::soft_clip(right * volume);
      quiet_ = sounding || steps_.running() ? 0 : quiet_ + 1;
    }
  }

  float meter(int index) const {
    switch (index) {
      case kMeterVoices: {
        int count = 0;
        for (const Voice& voice : voices_) count += voice.sounding ? 1 : 0;
        return static_cast<float>(count);
      }
      case kMeterSlow: return asleep() ? 0.0f : slow_;
      case kMeterSweep: return asleep() ? 0.0f : effects_.sweep();
      case kMeterStep: return steps_.running() ? static_cast<float>(steps_.steps()) : 0.0f;
      case kMeterNewest: return static_cast<float>(newest_voice() + 1);
      default: return voice_meter((index - kMeterEach) / kVoiceMeters, (index - kMeterEach) % kVoiceMeters);
    }
  }

 private:
  using Voice = ensemble_poly_detail::Voice;
  using Bank = ensemble_poly_detail::VoiceBank;
  using Key = ensemble_poly_detail::Key;
  using Finger = ensemble_poly_detail::Finger;
  using Contour = ensemble_poly_detail::Contour;

  static constexpr float kVoiceGain = 0.58f;
  static constexpr float kSawInto = 0.44f;    // the mixer's inputs
  static constexpr float kPulseInto = 0.36f;
  static constexpr float kSubInto = 0.42f;
  static constexpr float kContourOctaves = 5.0f;
  static constexpr float kMiddleOctave = 8.03135971f;  // log2 of middle C
  static constexpr float kStacked = 0.46f;    // a voice's share of six on one key
  static constexpr float kChord = 0.06f;      // keys closer than this are one chord

  // Knobs that are followed once a control period.
  enum Slow : int {
    kCutoffKnob = 0,  // octaves, log2 of hertz
    kResonanceKnob,
    kContourKnob,
    kFollowKnob,
    kSlowPitch,
    kSlowFilter,
    kSlowLevel,
    kDriftKnob,
    kLowKnob,
    kWidthKnob,
    kMovingKnob,
    kSlowKnobs,
  };

  static int choice(float value) { return static_cast<int>(value + 0.5f); }
  bool asleep() const { return quiet_ >= hold_; }
  float inner_rate() const { return twice_ ? 2.0f * sample_rate() : sample_rate(); }
  Bank& bank_of(int v) { return banks_[v / Bank::kLanes]; }
  static int lane_of(int v) { return v % Bank::kLanes; }
  float knob(int id) const { return slow_knobs_[id].value; }
  float pace(float seconds) const { return 1.0f - std::exp(-control_seconds_ / seconds); }

  static void move(Finger& finger, int axis, float value) {
    if (axis == 0) finger.bend = kit::clamp(value, -48.0f, 48.0f);
    if (axis == 1) finger.press = kit::clamp(value, 0.0f, 1.0f);
    if (axis == 2) finger.slide = kit::clamp(value, 0.0f, 1.0f);
  }

  // --- for the display -------------------------------------------------------

  // The voice that was struck last and still sounds; -1 for none.
  int newest_voice() const {
    int newest = -1;
    for (int v = 0; v < kVoices; ++v) {
      if (voices_[v].sounding && (newest < 0 || voices_[v].stamp > voices_[newest].stamp)) newest = v;
    }
    return newest;
  }

  // One voice: the key it plays, with its glide, its bend and what a lowered
  // key is down by; how many cents its own parts put it off that; how far its
  // filter is open, in hertz; and its level, 0 while it rests. The slow wave is
  // left out of all of them: it is a reading of its own.
  float voice_meter(int v, int which) const {
    if (v < 0 || v >= kVoices || !voices_[v].sounding) return 0.0f;
    const Voice& voice = voices_[v];
    const ensemble_poly_detail::Parts& parts = ensemble_poly_detail::kParts[v];
    const float drift = knob(kDriftKnob);
    const float octave = voice.pitch + voice.bend - voice.low;
    switch (which) {
      case kVoiceKey: return 60.0f + 12.0f * (octave - kMiddleOctave);
      case kVoiceOff: {
        const float stacked = voice.weight < 1.0f ? (3.0f + 15.0f * drift) * parts.spread : 0.0f;
        return stacked + drift * (6.0f + 10.0f * drift) * (parts.pitch + drift_pitch_[v]);
      }
      case kVoiceOpen: {
        const float corner = knob(kCutoffKnob) + knob(kFollowKnob) * (octave - kMiddleOctave) +
                             kContourOctaves * knob(kContourKnob) * voice.contour.level() +
                             1.9f * (voice.feel - 0.6f) + 4.0f * voice.place +
                             drift * (0.5f * parts.corner + 0.35f * drift_corner_[v]);
        return std::exp2(kit::clamp(corner, 4.0f, 14.3f));
      }
      default: {
        const float level = voice.contour.level();
        return (level + gated_.value * (voice.gate - level)) * (0.26f + 0.74f * voice.feel);
      }
    }
  }

  // --- keys to voices --------------------------------------------------------

  // The voice for a note: the one that still rings at this very pitch, else
  // the one that has rested longest, else the quietest that has been let go,
  // else the oldest that is held and is not the lowest.
  int pick(float struck) const {
    int rested = -1, ringing = -1, oldest = -1, lowest = 0;
    for (int v = 0; v < kVoices; ++v) {
      const Voice& voice = voices_[v];
      if (voice.sounding && !voice.held && std::fabs(voice.struck - struck) < 1.0f / 1200.0f) return v;
      if (!voice.sounding && (rested < 0 || voice.stamp < voices_[rested].stamp)) rested = v;
      if (voice.sounding && !voice.held && (ringing < 0 || voice.amp < voices_[ringing].amp)) ringing = v;
      if (voice.struck < voices_[lowest].struck) lowest = v;
    }
    if (rested >= 0) return rested;
    if (ringing >= 0) return ringing;
    for (int v = 0; v < kVoices; ++v) {
      if (v != lowest && (oldest < 0 || voices_[v].stamp < voices_[oldest].stamp)) oldest = v;
    }
    return oldest;
  }

  // Where a slide to `struck` begins: the nearest note played before, not
  // counting the other keys of the same chord.
  float nearest(float struck) const {
    float from = struck, closest = 1.0e9f;
    for (const Voice& voice : voices_) {
      if (voice.stamp == 0 || voice.age < kChord) continue;
      const float away = std::fabs(voice.struck - struck);
      if (away >= closest) continue;
      closest = away;
      from = voice.pitch;
    }
    return from;
  }

  void strike(const Key& key, float hz, float touch, bool by_step) {
    const float struck = std::log2(hz);
    const float glide = param(ensemble_poly::kGlide);
    const float from = glide > 0.0f ? nearest(struck) : struck;
    const int v = pick(struck);
    Voice& voice = voices_[v];
    begin(v, key, struck, touch, ++stamp_);
    by_step_[v] = by_step;
    voice.weight = 1.0f;
    voice.pitch = from;
    voice.slide_pace = pace(slide_seconds(v, glide, 0.0f, struck - from));
    tune(v, true);
  }

  // All six on one key. `joined`: another key is down, and the hand moves over
  // from it. `anew`: the contour fills on, as it does for a key that is struck
  // and does not for one that is found again under the hand.
  void strike_all(const Key& key, bool joined, bool anew) {
    const float struck = std::log2(key.hz);
    const float glide = param(ensemble_poly::kGlide);
    // No two moves of a hand take the same time: from half to twice the usual.
    const float whim = std::exp2(kit::clamp(0.5f * chance_.gaussian(), -1.0f, 1.0f));
    const uint32_t stamp = ++stamp_;
    for (int v = 0; v < kVoices; ++v) {
      Voice& voice = voices_[v];
      const bool slides = voice.stamp != 0 && (glide > 0.0f || (joined && voice.weight < 1.0f));
      const float from = slides ? voice.pitch : struck;
      const float away = struck - from;
      const float hand = joined ? whim * (0.010f + 0.0012f * 12.0f * std::fabs(away)) : 0.0f;
      const float touch = anew ? key.gain : voice.touch;
      const bool sounded = voice.sounding;
      if (anew || !sounded) {
        begin(v, key, struck, touch, stamp);
      } else {
        voice.id = key.id;
        voice.stamp = stamp;
        voice.struck = struck;
        voice.finger = key.finger;
        voice.lowered = is_low(struck);
      }
      by_step_[v] = false;
      voice.weight = kStacked;
      if (!sounded) voice.share = kStacked;
      voice.pitch = from;
      voice.slide_pace = pace(slide_seconds(v, glide, hand, away));
      tune(v, true);
    }
  }

  // A capacitor that is filled through the glide's resistor: it is there in
  // three of its time constants, later for a fall than for a rise.
  static float slide_seconds(int v, float glide, float hand, float away) {
    const float own = 1.0f + 0.3f * ensemble_poly_detail::kParts[v].slide;
    return kit::max(kit::max(glide * (1.0f / 3.0f), hand) * own * (away < 0.0f ? 1.2f : 1.0f), 1.0e-4f);
  }

  void begin(int v, const Key& key, float struck, float touch, uint32_t stamp) {
    Voice& voice = voices_[v];
    voice.id = key.id;
    voice.held = true;
    voice.stamp = stamp;
    voice.age = 0.0f;
    voice.touch = touch;
    voice.struck = struck;
    voice.lowered = is_low(struck);
    voice.finger = key.finger;
    voice.vibrato *= 0.3f;
    voice.feel_pace = pace(0.004f);
    if (!voice.sounding) {
      voice.sounding = true;
      voice.contour.reset();
      voice.gate = 0.0f;
      voice.feel = feel_of(voice);
      voice.bend = voice.finger.bend * (1.0f / 12.0f);
      voice.place = voice.finger.slide - 0.5f;
      voice.low = voice.lowered ? knob(kLowKnob) : 0.0f;
      voice.vibrato = 0.0f;
      voice.share = voice.weight;
      gain_[v] = level_of(voice);
      gain_step_[v] = 0.0f;
    }
    voice.contour.strike();
    set_contour(voice, v);
  }

  void release(int id, bool by_step) {
    for (int v = 0; v < kVoices; ++v) {
      if (voices_[v].id == id && voices_[v].held && by_step_[v] == by_step) let_go(voices_[v]);
    }
  }
  static void let_go(Voice& voice) {
    voice.held = false;
    voice.contour.let_go();
  }
  void let_all_go() {
    for (Voice& voice : voices_) {
      if (voice.held) let_go(voice);
    }
  }

  // What the arpeggio has to say on this sample. A hand that plays it leans on
  // the first of every four and is never quite even.
  void step() {
    const kit::StepEvent& event = steps_.event();
    for (int i = 0; i < event.offs; ++i) release(event.off[i].id, true);
    for (int i = 0; i < event.ons; ++i) {
      const kit::StepNote& note = event.on[i];
      Key key;
      if (const Key* down = keys_.find(note.id)) key = *down;
      key.id = note.id;
      const float lean = (event.count & 3) == 0 ? 0.05f : -0.03f;
      const float touch = kit::clamp(note.gain + lean + 0.14f * (event.random - 0.5f), 0.0f, 1.0f);
      strike(key, kit::clamp(note.frequency, 8.0f, 12000.0f), touch, true);
    }
  }

  void set_play(int play) {
    if (play == play_) return;
    let_all_go();
    play_ = play;
    steps_.set_latch(play == kLeft);
    steps_.set_order(play == kDown     ? kit::kDown
                     : play == kUpDown ? kit::kUpDown
                     : play == kLeft   ? kit::kByChance
                                       : kit::kUp);
    steps_.set_on(play >= kUp);
    if (keys_.count() == 0 || asleep()) return;
    if (play == kUnison) strike_all(keys_.newest(), false, true);
    if (play == kChords) {
      for (int i = kit::clamp_int(keys_.count() - kVoices, 0, Keys::kMost); i < keys_.count(); ++i) {
        strike(keys_.at(i), keys_.at(i).hz, keys_.at(i).gain, false);
      }
    }
  }

  // --- once a control period -------------------------------------------------

  void control() {
    for (kit::Smoother& smoother : slow_knobs_) smoother.next();
    slow_phase_ += param(ensemble_poly::kLfoRate) * control_seconds_ * (1.0f + 0.07f * uneven_.next());
    slow_phase_ -= std::floor(slow_phase_);
    // A triangle whose corners a capacitor has taken off.
    const float t = slow_phase_ < 0.25f   ? 4.0f * slow_phase_
                    : slow_phase_ < 0.75f ? 2.0f - 4.0f * slow_phase_
                                          : 4.0f * slow_phase_ - 4.0f;
    slow_ = t * (1.4f - 0.4f * t * t);
    for (int v = 0; v < kVoices; ++v) {
      width_phase_[v] += kWidthHz * (1.0f + 0.12f * ensemble_poly_detail::kParts[v].corner) * control_seconds_;
      width_phase_[v] -= std::floor(width_phase_[v]);
      Voice& voice = voices_[v];
      drift_pitch_[v] = voice.wander.next();
      drift_corner_[v] = voice.corner_wander.next();
      if (!voice.sounding) continue;
      voice.age += control_seconds_;
      voice.feel += voice.feel_pace * (feel_of(voice) - voice.feel);
      voice.feel_pace += 0.02f * (feel_quick_ - voice.feel_pace);
      voice.share += feel_quick_ * (voice.weight - voice.share);
      voice.bend += bend_quick_ * (voice.finger.bend * (1.0f / 12.0f) - voice.bend);
      voice.place += feel_quick_ * (voice.finger.slide - 0.5f - voice.place);
      voice.low += feel_quick_ * ((voice.lowered ? knob(kLowKnob) : 0.0f) - voice.low);
      voice.pitch += voice.slide_pace * (voice.struck - voice.pitch);
      const float late = kit::clamp((voice.age - 0.28f - 0.06f * (1.0f + ensemble_poly_detail::kParts[v].time)) * 1.4f, 0.0f, 1.0f);
      voice.vibrato += vibrato_pace_ * (late * (0.65f + 0.6f * voice.feel) - voice.vibrato);
      set_contour(voice, v);
      tune(v, false);
      gain_step_[v] = (level_of(voice) - gain_[v]) / static_cast<float>(period_);
    }
    meeting_.control();
    effects_.control();
  }

  float feel_of(const Voice& voice) const {
    return voice.finger.press < 0.0f ? voice.touch : voice.finger.press;
  }

  float level_of(const Voice& voice) const {
    const float depth = knob(kSlowLevel);
    const float trembles = 1.0f - depth * (0.5f - 0.5f * slow_);
    return kVoiceGain * voice.share * (0.26f + 0.74f * voice.feel) * trembles;
  }

  // Pitch, width and filter of one voice as everything stands now.
  void tune(int v, bool at_once) {
    const Voice& voice = voices_[v];
    const ensemble_poly_detail::Parts& parts = ensemble_poly_detail::kParts[v];
    const float drift = knob(kDriftKnob);
    float cents = drift * (6.0f + 10.0f * drift) * (parts.pitch + drift_pitch_[v]);
    if (voice.weight < 1.0f) cents += (3.0f + 15.0f * drift) * parts.spread;
    const float octave = voice.pitch + voice.bend - voice.low + cents * (1.0f / 1200.0f) +
                         knob(kSlowPitch) * voice.vibrato * slow_;
    Bank& bank = bank_of(v);
    const int lane = lane_of(v);
    bank.set_pitch(lane, std::exp2(octave));

    const float swing = width_phase_[v] < 0.5f ? 4.0f * width_phase_[v] - 1.0f : 3.0f - 4.0f * width_phase_[v];
    bank.set_width(lane, knob(kWidthKnob) + knob(kMovingKnob) * 0.19f * (1.0f + swing), at_once);

    const float corner = knob(kCutoffKnob) + knob(kFollowKnob) * (octave - kMiddleOctave) +
                         kContourOctaves * knob(kContourKnob) * voice.contour.level() +
                         1.9f * (voice.feel - 0.6f) + 4.0f * voice.place +
                         knob(kSlowFilter) * slow_ +
                         drift * (0.5f * parts.corner + 0.35f * drift_corner_[v]);
    bank.set_filter(lane, std::exp2(kit::clamp(corner, 4.0f, 14.3f)), knob(kResonanceKnob));
  }

  void set_contour(Voice& voice, int v) {
    // The same capacitor is off for all four times.
    const float own = std::exp2(0.45f * knob(kDriftKnob) * ensemble_poly_detail::kParts[v].time);
    const float per = own / sample_rate();
    const float fill = kit::min(Contour::kFillSpans * per / param(ensemble_poly::kAttack), 1.0f);
    const float fall = kit::min(Contour::kFallSpans * per / param(ensemble_poly::kDecay), 1.0f);
    const float empty = kit::min(Contour::kFallSpans * per / param(ensemble_poly::kRelease), 1.0f);
    voice.contour.set(fill, fall, param(ensemble_poly::kSustain), empty, follow_);
  }

  bool is_low(float struck) const {
    const int low = choice(param(ensemble_poly::kLowKey));
    if (low == 0) return false;
    const int key = static_cast<int>(std::floor(12.0f * (struck - kMiddleOctave) + 0.5f)) + 1200;
    return key % 12 == low - 1;
  }

  // --- each sample -----------------------------------------------------------

  // The level of every voice. True while one sounds.
  bool levels() {
    const float gated = gated_.next();
    const float per_tick = twice_ ? 0.5f : 1.0f;
    bool any[2] = {false, false};
    for (int v = 0; v < kVoices; ++v) {
      Voice& voice = voices_[v];
      if (!voice.sounding) {
        bank_of(v).set_level(lane_of(v), 0.0f, per_tick);
        continue;
      }
      const float level = voice.contour.next();
      voice.gate += voice.held ? open_ * (1.0f - voice.gate) : -close_ * voice.gate;
      const float shape = level + gated * (voice.gate - level);
      gain_[v] += gain_step_[v];
      voice.amp = shape * gain_[v];
      if (!voice.held && shape < Contour::kNothing) {
        voice.sounding = false;
        voice.amp = 0.0f;
        voice.vibrato = 0.0f;
      }
      any[v / Bank::kLanes] = true;
      bank_of(v).set_level(lane_of(v), voice.amp, per_tick);
    }
    // Four voices that rest are not worked: they stand still until one plays.
    working_[0] = any[0];
    working_[1] = any[1];
    return any[0] || any[1];
  }

  float tick() {
    float sum = 0.0f;
    if (working_[0]) sum += banks_[0].tick(mixer_);
    if (working_[1]) sum += banks_[1].tick(mixer_);
    return sum;
  }

  // --- knobs -----------------------------------------------------------------

  // Before the first key after a sleep: a knob moved in the silence is there.
  void wake() {
    for (kit::Smoother& smoother : slow_knobs_) smoother.snap(smoother.target);
    mixer_.sub_shift = sub_shift_;
    aim_sub();
    kit::Smoother* const fast[] = {&saw_, &pulse_, &sub_, &gated_, &volume_, &corner_, &sharp_, &held_};
    for (kit::Smoother* smoother : fast) smoother->snap(smoother->target);
    down_.reset();
    offset_.reset();
    meeting_.reset();
    effects_.wake();
    clock_.reset(period_);
  }

  void aim_sub() {
    const bool changing = sub_shift_ != mixer_.sub_shift;
    const float knob = param(ensemble_poly::kSub);
    sub_.set_target(changing ? 0.0f : kSubInto * knob * (0.7f + 0.6f * knob));
  }

  void apply(int id) {
    using namespace ensemble_poly;
    const float value = param(id);
    switch (id) {
      case kWave: {
        const int wave = choice(value);
        saw_.set_target(wave == kSaw ? kSawInto : 0.0f);
        pulse_.set_target(wave == kSaw ? 0.0f : wave == kThin ? 1.45f * kPulseInto : kPulseInto);
        slow_knobs_[kWidthKnob].set_target(wave == kThin ? 0.07f : 0.5f);
        // The square comes from a slow comparator, so its edges are slopes. The
        // thin pulse comes through a small capacitor, which leaves it no body.
        sharp_.set_target(wave == kSquare ? 0.0f : 1.0f);
        held_.set_target(wave == kSquare ? 1.0f : wave == kThin ? -0.85f : 0.0f);
        const float corner = wave == kSquare ? 1300.0f : 700.0f;
        corner_.set_target(1.0f - kit::time_to_coeff(1.0f / (kit::kTwoPi * corner), inner_rate()));
        slow_knobs_[kMovingKnob].set_target(wave == kMoving ? 1.0f : 0.0f);
        break;
      }
      case kSubOctave:
        sub_shift_ = choice(value) + 1;
        aim_sub();
        break;
      case kSub: aim_sub(); break;
      case kCutoff: slow_knobs_[kCutoffKnob].set_target(std::log2(value)); break;
      case kResonance: slow_knobs_[kResonanceKnob].set_target(value); break;
      case kEnvAmount: slow_knobs_[kContourKnob].set_target(value); break;
      case kKeyFollow: slow_knobs_[kFollowKnob].set_target(value); break;
      case kAmpShape: gated_.set_target(choice(value) == kGate ? 1.0f : 0.0f); break;
      case kLfoAmount:
      case kLfoTo: {
        const int to = choice(param(kLfoTo));
        const float amount = param(kLfoAmount);
        slow_knobs_[kSlowPitch].set_target(to == kToPitch ? amount * amount * std::sqrt(amount) * (5.0f / 12.0f) : 0.0f);
        slow_knobs_[kSlowFilter].set_target(to == kToFilter ? 2.2f * amount : 0.0f);
        slow_knobs_[kSlowLevel].set_target(to == kToLevel ? 0.95f * amount : 0.0f);
        break;
      }
      case kDrift: slow_knobs_[kDriftKnob].set_target(value); break;
      case kEffect:
      case kEffectAmount: effects_.set(choice(param(kEffect)), param(kEffectAmount)); break;
      case kPlay: set_play(choice(value)); break;
      case kTempo: steps_.set_rate(value, 4.0f); break;
      case kLowKey:
        for (Voice& voice : voices_) voice.lowered = is_low(voice.struck);
        break;
      case kLowCents: slow_knobs_[kLowKnob].set_target(value * (1.0f / 1200.0f)); break;
      case kVolume: volume_.set_target(kit::db_to_gain(value)); break;
      default: break;  // the contour's times, glide and the slow rate are read where they are used
    }
  }

  static constexpr float kWidthHz = 0.55f;

  Voice voices_[kVoices];
  bool by_step_[kVoices] = {};
  float width_phase_[kVoices] = {};
  float drift_pitch_[kVoices] = {};
  float drift_corner_[kVoices] = {};
  float gain_[kVoices] = {};
  float gain_step_[kVoices] = {};
  Bank banks_[2];  // eight places, of which six are used
  bool working_[2] = {};
  ensemble_poly_detail::Mixer mixer_;
  ensemble_poly_detail::Meeting meeting_;
  ensemble_poly_detail::BucketEffects effects_;
  using Keys = ensemble_poly_detail::Keys;
  Keys keys_;
  kit::StepPlayer<Keys::kMost> steps_;
  kit::Halfband2x down_;
  kit::DcBlocker offset_;
  kit::Smoother slow_knobs_[kSlowKnobs];
  kit::Smoother saw_, pulse_, sub_, gated_, volume_, corner_, sharp_, held_;
  kit::Drift uneven_;
  kit::Rng chance_;
  kit::ControlClock clock_;
  bool twice_ = true;
  int period_ = 16;
  float control_seconds_ = 0.0003f;
  float slow_phase_ = 0.0f;
  float slow_ = 0.0f;
  float open_ = 0.01f, close_ = 0.01f, follow_ = 0.01f;
  float feel_quick_ = 0.06f, bend_quick_ = 0.1f, vibrato_pace_ = 0.001f;
  int play_ = kChords;
  int sub_shift_ = 1;
  uint32_t stamp_ = 0;
  long quiet_ = 1;
  long hold_ = 1;
};

}  // namespace livemix
