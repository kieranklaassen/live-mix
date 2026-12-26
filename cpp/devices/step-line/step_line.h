#pragma once

// Step Line: one oscillator, one filter, one envelope, and a row of steps that
// plays them on whatever keys are down.
//
//   saw ───┐
//   pulse ─┼─► mixer         ─► four stages, 24 dB ─► level ─► out
//   sub ───┤                         ▲                  ▲
//   noise ─┘   Cutoff, keys, envelope, slow wave   envelope or gate
//
//   keys ─► by hand, or the row ─► pitch on a capacitor ─► the oscillator
//             ▲
//            Rate ─► the slow wave: one turn a step
//
// - One voice. By hand the newest key plays and the one under it comes back
//   when it is let go; keys that overlap slide. In a row the steps strike,
//   hold, rest or slide (rows.h), and its slides are its own.
// - Everything the oscillator gives is one phase (step_line_osc.h). The four
//   are added in an amplifier that gives way as they pile up and then bends
//   their lows, softly; the last amplifier is of the same kind.
// - The filter is the kit's BitingPole, at twice the rate: it keeps the bass
//   at full resonance and sings from about nine tenths up.
// - The envelope's capacitor is not emptied by a new key.
// - Off tune: each note starts a little beside its pitch, by a new amount, and
//   wanders from there. The mean of it is the pitch.
// - Wobble has a side for each hand of the slow wave: to the right it opens and
//   closes the filter from the first moment; to the left it is a player's
//   vibrato, late and uneven, that leans into a held note and eases off, and
//   on a long one leans in again.
//
// Both outputs carry the same signal.

#include <cstdint>

#include "../../kit/four_pole.h"
#include "../../kit/kit.h"
#include "../../kit/steps.h"
#include "params.gen.h"
#include "rows.h"
#include "step_line_hand.h"
#include "step_line_osc.h"

namespace livemix {

class StepLine : public kit::DeviceBase<step_line::kNumParams> {
 public:
  static constexpr int kVoices = 1;
  static constexpr int kMaxHeld = 16;
  enum Meter : int {
    kMeterStep = 0, kMeterContour, kMeterCutoff, kMeterWave, kMeterPitch, kMeterBeside, kMeterLevel, kMeterStrikes,
    kNumMeters
  };

  void init(float sample_rate) {
    using namespace step_line;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    const float control_rate = sr / kControl;
    steps_.init(sr, 0x57E9A11Eu);
    osc_.reset();
    contour_.init(sr);
    filter_.prepare(2.0f * sr, 2 * kControl);
    over_.init();
    mixer_.init_mixer(2.0f * sr);
    last_.init_last(2.0f * sr);
    couple_in_.set_cutoff(kCoupleInHz, 2.0f * sr);
    couple_out_.set_cutoff(kCoupleOutHz, sr);
    path_.init(control_rate);
    touch_.init(control_rate);
    rocking_.init(control_rate, 0x0C0A57E9u);
    dip_.reset();
    wander_.seed(0x3A9D21B7u);
    wander_.set_rate(0.31f, sr);
    rng_.seed(0x6B1D4C35u);
    noise_.seed(0x91E10DA5u);
    noise_scale_ = std::sqrt(sr / 48000.0f);
    beside_.set_time(0.05f, control_rate);
    beside_.snap(0.0f);
    slide_.init(control_rate);
    slide_.snap(0.5f);
    accent_.set_time(0.004f, control_rate);
    accent_.snap(0.0f);
    for (kit::Smoother& s : knobs_) s.set_time(0.008f, control_rate);
    for (kit::Smoother& s : sub_shape_) s.set_time(0.012f, control_rate);
    for (kit::Smoother& s : width_by_) s.set_time(0.012f, control_rate);
    rest_left_ = static_cast<int>(kRestSeconds * sr);
    clear_circuit();
    held_ = 0;
    now_ = 0;
    struck_at_ = -(int64_t{1} << 40);
    stir_ = 0.0f;
    sounding_ = -1;
    by_hand_ = true;
    steps_.set_on(false);
    awake_ = false;
    fresh_ = false;
    wave_phase_ = 0.0f;
    wave_ = 0.0f;
    cutoff_now_ = 0.0f;
    played_ = kPivot;
    besides_ = 0.0f;
    strikes_ = 0;
    row_wave_ = false;
    for (int id = 0; id < kNumParams; ++id) apply(id);
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;
    frequency = kit::clamp(frequency, 8.0f, 12000.0f);
    if (!(gain == gain)) gain = 0.5f;
    gain = kit::clamp(gain, 0.0f, 1.0f);
    const int same = find(note_id);
    if (same >= 0) drop(same);
    const bool overlapping = held_ > 0;
    if (held_ == kMaxHeld) drop(0);
    Key& key = keys_[held_++];
    key = Key();
    key.id = note_id;
    key.pitch = to_semitones(frequency);
    key.gain = gain;
    steps_.note_on(note_id, frequency, gain);
    awake_ = true;
    if (!by_hand_) return;
    // The keys of a chord land together: until one has been heard there is
    // nothing to slide from.
    const bool heard = now_ - struck_at_ > static_cast<int64_t>(kChordSeconds * sample_rate());
    if (overlapping && heard && contour_.held()) {
      join(key, key.pitch, true, 0.0f);
    } else {
      strike(key, key.pitch, 0.0f);
    }
  }

  void note_off(int note_id) {
    const int index = find(note_id);
    if (index < 0) return;
    const bool newest = index == held_ - 1;
    drop(index);
    steps_.note_off(note_id);
    awake_ = true;
    if (!by_hand_ || !newest) return;
    if (held_ > 0) {
      join(keys_[held_ - 1], keys_[held_ - 1].pitch, true, 0.0f);
    } else {
      contour_.let_go();
    }
  }

  // Axis 0 bends by semitones, 1 presses, 2 is the place on the key.
  void note_finger(int note_id, int axis, float value) {
    if (!(value == value) || axis < 0 || axis > 2) return;
    value = axis == 0 ? kit::clamp(value, -48.0f, 48.0f) : kit::clamp(value, 0.0f, 1.0f);
    const int index = find(note_id);
    if (index >= 0) {
      Key& key = keys_[index];
      (axis == 0 ? key.bend : axis == 1 ? key.press : key.place) = value;
    }
    if (note_id != sounding_ || !contour_.active()) return;
    if (axis == 0) {
      path_.bend_to(value);
    } else if (axis == 1) {
      touch_.press_to(value);
    } else {
      slide_.to(value);
    }
  }

  float meter(int index) const {
    switch (index) {
      case kMeterStep:
        return steps_.running() ? static_cast<float>(steps_.step() + 1) : 0.0f;
      case kMeterContour:
        return contour_.level();
      case kMeterCutoff:
        return contour_.active() ? cutoff_now_ : 0.0f;
      case kMeterWave:
        return contour_.active() ? wave_ : 0.0f;
      case kMeterPitch:
        return contour_.active() ? std::exp2(played_ * (1.0f / 12.0f)) : 0.0f;
      case kMeterBeside:
        return contour_.active() ? 100.0f * besides_ : 0.0f;
      case kMeterLevel:
        return contour_.active() ? (contour_.level() + (contour_.gate() - contour_.level()) * hold_) * amp_ : 0.0f;
      case kMeterStrikes:
        return static_cast<float>(strikes_);
      default:
        return 0.0f;
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!awake_ && !steps_.running()) {
      silence_output(frames);
      now_ += frames;
      return;
    }
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      if (steps_.tick() && !by_hand_) step();
      const float out = contour_.active() ? sound() : ring_out();
      out_left_[i] = out;
      out_right_[i] = out;
      ++now_;
    }
    awake_ = contour_.active() || rest_ > 0;
  }

 private:
  struct Key {
    int id = -1;
    float pitch = 0.0f;  // semitones over 1 Hz
    float gain = 0.7f;
    float bend = 0.0f;
    float press = -1.0f;  // none sent
    float place = 0.5f;
  };

  // The knobs that are smoothed on the control clock.
  enum Knob : int {
    kbSaw = 0, kbPulse, kbSub, kbNoise, kbWidth, kbCutoff, kbResonance, kbEnv, kbFollow, kbWobble, kbHold,
    kbOff, kbVolume, kNumKnobs
  };

  static constexpr int kControl = 8;               // samples
  static constexpr float kPivot = 84.3763f;        // C3 in semitones over 1 Hz
  static constexpr float kEnvOctaves = 6.0f;
  static constexpr float kWobbleOctaves = 2.6f;
  static constexpr float kShakeSemitones = 2.2f;
  static constexpr float kPlaceOctaves = 2.4f;     // each way from the middle of the key
  static constexpr float kOffCents = 48.0f;        // as far as a note ever starts beside its pitch
  static constexpr float kCoupleInHz = 6.0f;
  static constexpr float kCoupleOutHz = 9.0f;
  static constexpr float kRestSeconds = 0.4f;      // what the last capacitor needs to be empty
  static constexpr float kChordSeconds = 0.06f;  // keys this close are fingers of one chord
  static constexpr float kHiss = 2.0e-5f;          // of the circuit itself: it starts a filter that sings
  static constexpr float kLoudness = 1.46f;

  static float to_semitones(float hz) { return 12.0f * std::log2(hz); }

  int find(int id) const {
    for (int i = 0; i < held_; ++i) {
      if (keys_[i].id == id) return i;
    }
    return -1;
  }
  void drop(int index) {
    for (int i = index; i + 1 < held_; ++i) keys_[i] = keys_[i + 1];
    --held_;
  }

  // --- notes ----------------------------------------------------------------

  // How busy the hand is, 0..1: quick strokes one after another are played
  // shorter and brighter than one by itself.
  void stir() {
    const float gone = static_cast<float>(now_ - struck_at_) / sample_rate();
    stir_ = kit::min(1.0f, stir_ * std::exp(-1.6f * kit::min(gone, 20.0f)) + (gone < 0.5f ? 0.3f : 0.0f));
    struck_at_ = now_;
  }

  float attack_seconds(float gain) {
    return kit::max(0.0015f, param(step_line::kAttack) * (1.45f - 0.65f * gain) * (1.0f + 0.08f * rng_.bipolar()));
  }

  void strike(const Key& key, float pitch, float accent) {
    // (Two keys on one sample: the first has not sounded, so the second is as fresh.)
    const bool fresh = !contour_.active() || fresh_;
    if (fresh) {
      for (kit::Smoother& s : knobs_) s.snap(s.target);
      for (kit::Smoother& s : sub_shape_) s.snap(s.target);
      for (kit::Smoother& s : width_by_) s.snap(s.target);
      row_wave_ = !by_hand_;
      wave_phase_ = 0.0f;
    }
    stir();
    sounding_ = key.id;
    path_.go(pitch, key.bend, 0.0f);
    touch_.take(key.gain, key.press, fresh);
    slide_.to(key.place);
    accent_.target = accent;
    if (fresh) {
      slide_.snap(key.place);
      accent_.snap(accent);
    }
    beside_.snap(rng_.uniform() + rng_.uniform() - 1.0f);
    rocking_.begin(false);
    dip_.reset();
    contour_.strike(attack_seconds(key.gain));
    strikes_ = (strikes_ + 1) % 4096;
    fresh_ = fresh;
    rest_ = rest_left_;
    count_ = 0;
  }

  // On from the note that sounds, at a new pitch. By hand the level dips where
  // the fingers change and the envelope is charged again a little.
  void join(const Key& key, float pitch, bool by_hand, float accent) {
    const float far = pitch - path_.value();
    sounding_ = key.id;
    // No hand makes the same way twice: half as long to twice as long.
    const float uneven = by_hand ? std::exp2(rng_.bipolar()) : 1.0f + 0.2f * rng_.bipolar();
    path_.go(pitch, key.bend, param(step_line::kGlide) * uneven);
    touch_.take(key.gain, key.press, false);
    slide_.to(key.place);
    accent_.target = accent;
    beside_.target = rng_.uniform() + rng_.uniform() - 1.0f;
    if (by_hand) {
      stir();
      dip_.begin(far, rng_.uniform(), sample_rate() / kControl);
      rocking_.begin(true);
      contour_.lean(kit::max(0.012f, attack_seconds(key.gain)), 0.25f + 0.5f * key.gain);
    }
    count_ = 0;
  }

  // What the row does on this sample.
  void step() {
    const kit::StepEvent& e = steps_.event();
    if (e.ons == 0) {
      if (e.offs > 0) contour_.let_go();
      return;
    }
    const kit::StepNote& note = e.on[0];
    const int index = find(note.id);
    if (index < 0) return;
    float hz = note.frequency;
    while (hz > 12000.0f) hz *= 0.5f;
    while (hz < 8.0f) hz *= 2.0f;
    if (e.slides() > 0 && contour_.held()) {
      join(keys_[index], to_semitones(hz), false, e.accent);
    } else {
      strike(keys_[index], to_semitones(hz), e.accent);
    }
  }

  // --- the sound --------------------------------------------------------------

  // Every eight samples: where everything stands eight samples on.
  void control() {
    using namespace step_line;
    float k[kNumKnobs];
    for (int i = 0; i < kNumKnobs; ++i) k[i] = knobs_[i].next();

    const float touch = touch_.next();
    const float feed = touch_.feed();
    const float accent = accent_.next();
    const float shake = kit::max(-k[kbWobble], 0.0f);
    const float sweep = kit::max(k[kbWobble], 0.0f);

    // The slow wave: one turn a step. In a row it stands still against it.
    float turn;
    if (steps_.running()) {
      const double at = steps_.steps();
      turn = static_cast<float>(at - std::floor(at));
      wave_phase_ = turn;
    } else {
      turn = wave_phase_;
      wave_phase_ += turns_a_second_ * kControl / sample_rate();
      wave_phase_ -= std::floor(wave_phase_);
    }
    const float swing = turn < 0.25f ? 4.0f * turn : (turn < 0.75f ? 2.0f - 4.0f * turn : 4.0f * turn - 4.0f);
    wave_ = swing;
    const float rocking = rocking_.next(turns_a_second_);
    const float hand = row_wave_ ? swing : rocking;
    const float lean = row_wave_ ? 0.0f : rocking_.lean() * kit::min(1.0f, 7.0f * shake);

    // Pitch, in semitones.
    const float wander = wander_.next(kControl);
    const float off = k[kbOff] * std::sqrt(k[kbOff]) * kOffCents * 0.01f;
    const float key = path_.next();
    const float shaken = shake * std::sqrt(shake) * kShakeSemitones * hand * (0.55f + 0.65f * touch);
    played_ = key + shaken;
    besides_ = off * (0.75f * beside_.next() + 0.35f * wander);
    const float pitch = played_ + besides_;
    const float hz = kit::clamp(std::exp2(pitch * (1.0f / 12.0f)), 4.0f, 0.24f * sample_rate());
    const double step_to = 0.5 * static_cast<double>(hz) / sample_rate();

    // The envelope's times. A quick hand and an accent close it sooner.
    const float sooner = (1.0f - 0.3f * stir_) * (1.0f - 0.4f * accent);
    contour_.set_falls(param(kDecay) * sooner, param(kSustain), param(kRelease));

    // Width: by hand, by the envelope, by the slow wave.
    const float by = width_by_[0].next() + width_by_[1].next() * contour_.level() +
                     width_by_[2].next() * (0.5f + 0.5f * swing);
    const float width_to = 0.5f - 0.465f * k[kbWidth] * by;

    // Level of the four. The more there are, the less each: half of it given back.
    levels_.saw = k[kbSaw] * kSawGain;
    levels_.pulse = k[kbPulse] * kPulseGain;
    for (float& s : levels_.sub) s = 0.0f;
    for (int s = 0; s < 3; ++s) {
      const float share = sub_shape_[s].next() * k[kbSub] * kSubGain;
      for (int c = 0; c < 4; ++c) levels_.sub[c] += share * step_line_parts::SubShapes::kShape[s][c];
    }
    levels_.thin = step_line_parts::SubShapes::kThin * sub_shape_[2].value * k[kbSub] * kSubGain;
    noise_level_ = k[kbNoise] * kNoiseGain * noise_scale_;

    // The filter, in octaves over 1 Hz.
    const float depth = (0.5f + 0.72f * touch) * (1.0f + 0.4f * accent);
    const float octaves = k[kbCutoff] + k[kbFollow] * (key - kPivot) * (1.0f / 12.0f) +
                          k[kbEnv] * kEnvOctaves * depth * contour_.level() + sweep * kWobbleOctaves * swing +
                          2.0f * kPlaceOctaves * (slide_.next() - 0.5f) + (touch - 0.7f) * (1.1f + 1.3f * feed) +
                          0.45f * accent + 0.9f * lean + 0.5f * shake * hand;
    cutoff_now_ = kit::clamp(std::exp2(kit::clamp(octaves, 4.0f, 14.5f)), 16.0f, 20000.0f);
    filter_.set(cutoff_now_, k[kbResonance]);

    // Level.
    const float dip = dip_.next();
    const float amp_to = (0.2f + 0.8f * touch) * (1.0f + 0.4f * accent) * (1.0f + 0.5f * lean) * dip;
    const float hold_to = k[kbHold] + (1.0f - k[kbHold]) * 0.8f * feed * touch;
    const float volume_to = k[kbVolume];

    if (fresh_) {
      fresh_ = false;
      step_ = step_to;
      width_ = width_to;
      amp_ = amp_to;
      hold_ = hold_to;
      volume_ = volume_to;
      // The oscillator runs whether or not a key is down, so the mixer has
      // been loaded all along.
      const float all = levels_.saw + levels_.pulse + k[kbSub] * kSubGain;
      const float over = hz * (1.0f / step_line_parts::kMixerLows);
      if (all > 0.0f) mixer_.reset(0.75f * all / std::sqrt(1.0f + over * over));
    }
    constexpr float kShare = 1.0f / kControl;
    step_by_ = (step_to - step_) * static_cast<double>(kShare);
    width_by_step_ = (width_to - width_) * kShare;
    amp_by_ = (amp_to - amp_) * kShare;
    hold_by_ = (hold_to - hold_) * kShare;
    volume_by_ = (volume_to - volume_) * kShare;
  }

  float sound() {
    if (count_ == 0) control();
    if (++count_ == kControl) count_ = 0;
    step_ += step_by_;
    width_ += width_by_step_;
    amp_ += amp_by_;
    hold_ += hold_by_;
    volume_ += volume_by_;
    contour_.next();
    const float level = (contour_.level() + (contour_.gate() - contour_.level()) * hold_) * amp_;

    float y[2];
    for (float& tick : y) {
      const float x = osc_.next(step_, width_, levels_) + (noise_level_ + kHiss) * noise_.bipolar();
      const float mixed = mixer_.process(couple_in_.process(x)) * step_line_parts::kIntoFilter;
      tick = last_.process(filter_.process(mixed) * level);
    }
    return finish(over_.down(y[0], y[1]));
  }

  // The voice is still; what the last capacitor holds runs out, and then
  // everything is at rest.
  float ring_out() {
    if (rest_ <= 0) return 0.0f;
    const float out = finish(over_.down(0.0f, 0.0f));
    if (--rest_ == 0) clear_circuit();
    return out;
  }
  float finish(float x) { return kit::soft_clip(couple_out_.process(x) * kLoudness * volume_); }

  void clear_circuit() {
    filter_.reset();
    mixer_.reset();
    last_.reset();
    over_.reset();
    couple_in_.reset();
    couple_out_.reset();
    rest_ = 0;
  }

  // --- the controls -------------------------------------------------------------

  void apply(int id) {
    using namespace step_line;
    const float value = param(id);
    switch (id) {
      case kSaw: knobs_[kbSaw].set(value, primed()); break;
      case kPulse: knobs_[kbPulse].set(value, primed()); break;
      case kSub: knobs_[kbSub].set(value, primed()); break;
      case kNoise: knobs_[kbNoise].set(value, primed()); break;
      case kWidth: knobs_[kbWidth].set(value, primed()); break;
      case kCutoff: knobs_[kbCutoff].set(std::log2(value), primed()); break;
      case kResonance: knobs_[kbResonance].set(value, primed()); break;
      case kEnvAmount: knobs_[kbEnv].set(value, primed()); break;
      case kKeyFollow: knobs_[kbFollow].set(value, primed()); break;
      case kWobble: knobs_[kbWobble].set(value, primed()); break;
      case kHold: knobs_[kbHold].set(value, primed()); break;
      case kOffTune: knobs_[kbOff].set(value, primed()); break;
      case kVolume: knobs_[kbVolume].set(kit::db_to_gain(value), primed()); break;
      case kSubShape:
        for (int s = 0; s < 3; ++s) sub_shape_[s].set(choice(value) == s ? 1.0f : 0.0f, primed());
        break;
      case kWidthBy:
        for (int s = 0; s < 3; ++s) width_by_[s].set(choice(value) == s ? 1.0f : 0.0f, primed());
        break;
      case kRate:
        steps_.set_rate(value, 4.0f);
        turns_a_second_ = value * (4.0f / 60.0f);
        break;
      case kGate:
        steps_.set_gate(value);
        break;
      case kRow: {
        const step_line_rows::Row& row =
            step_line_rows::kRows[kit::clamp_int(choice(value), 0, step_line_rows::kNumRows - 1)];
        steps_.set_row(row.steps, row.count);
        steps_.set_swing(row.swing);
        break;
      }
      case kPlay:
        play(choice(value));
        break;
      default:
        break;  // the envelope's times and Glide are read where they are used
    }
  }
  static int choice(float value) { return static_cast<int>(value + 0.5f); }

  void play(int way) {
    static constexpr int kOrders[] = {kit::kLowest, kit::kLowest, kit::kUp, kit::kDown, kit::kUpDown, kit::kByChance};
    way = kit::clamp_int(way, 0, 5);
    steps_.set_order(kOrders[way]);
    steps_.set_octaves(way >= 4 ? 2 : 1);
    const bool by_hand = way == 0;
    if (by_hand == by_hand_) return;
    by_hand_ = by_hand;
    row_wave_ = !by_hand;
    steps_.set_on(!by_hand);
    // No step ends a note the hand began: it is let go here.
    if (!by_hand) contour_.let_go();
    // The row's own first step takes over from a key that is down, and by hand
    // the newest key goes on from what sounds.
    if (by_hand && held_ > 0) {
      if (contour_.held()) {
        join(keys_[held_ - 1], keys_[held_ - 1].pitch, true, 0.0f);
      } else {
        strike(keys_[held_ - 1], keys_[held_ - 1].pitch, 0.0f);
      }
      awake_ = true;
    }
  }

  static constexpr float kSawGain = 0.62f;
  static constexpr float kPulseGain = 0.5f;
  static constexpr float kSubGain = 0.52f;
  static constexpr float kNoiseGain = 0.7f;

  kit::StepPlayer<kMaxHeld> steps_;
  kit::BitingPole filter_;
  kit::Halfband2x over_;
  kit::DcBlocker couple_in_, couple_out_;
  step_line_parts::SplitOsc osc_;
  step_line_parts::SplitOsc::Levels levels_ = {};
  step_line_parts::GentleStage mixer_, last_;
  step_line_parts::Contour contour_;
  step_line_parts::PitchPath path_;
  step_line_parts::Touch touch_;
  step_line_parts::Rocking rocking_;
  step_line_parts::Dip dip_;
  step_line_parts::Soft beside_, accent_;
  step_line_parts::Finger slide_;
  kit::Smoother knobs_[kNumKnobs], sub_shape_[3], width_by_[3];
  kit::Drift wander_;
  kit::Rng rng_, noise_;
  Key keys_[kMaxHeld];
  int64_t now_ = 0, struck_at_ = 0;
  double step_ = 0.0, step_by_ = 0.0;
  int held_ = 0, sounding_ = -1, count_ = 0, rest_ = 0, rest_left_ = 1;
  bool by_hand_ = true, awake_ = false, fresh_ = false, row_wave_ = false;
  float noise_scale_ = 1.0f, noise_level_ = 0.0f, turns_a_second_ = 5.6f;
  // What a display reads of the last tick: the pitch played and how far the
  // oscillator is beside it, in semitones, and how many notes were struck.
  float played_ = 0.0f, besides_ = 0.0f;
  int strikes_ = 0;
  float stir_ = 0.0f, wave_phase_ = 0.0f, wave_ = 0.0f, cutoff_now_ = 0.0f;
  float width_ = 0.5f, width_by_step_ = 0.0f, amp_ = 0.0f, amp_by_ = 0.0f;
  float hold_ = 0.0f, hold_by_ = 0.0f, volume_ = 1.0f, volume_by_ = 0.0f;
};

}  // namespace livemix
