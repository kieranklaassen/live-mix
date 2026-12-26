#pragma once

// Three Waves: a lead and bass of one voice and three oscillators.
//
//   osc 1 ─┐          ┌──────────────◄── output, once pushed ──┐
//   osc 2 ─┼─► sum ─► mixer stage ─► round four-pole ─► loudness ─► bend ─► out
//   osc 3 ─┤  noise ─┘                 ▲
//          └─► bends the pitch of 1 and 2, and the cutoff
//
// - The three are never in tune with each other, and that is the sound. `beat`
//   sets their distance as a rate and not as an interval: in the middle of the
//   keys the second is that many hertz over the first and the third six tenths
//   of it under. It goes with the root of the frequency: the fault of a
//   converter is part interval, part current.
// - The mixer (three_waves_stages.h) comes before the filter. Pushed, it gives way
//   first, and its bass comes up as it does: thicker at the same loudness. It
//   bends last. Past the middle of `push` the output of the whole instrument
//   comes back in at a spare input, which is how a player with a cable makes one
//   growl: the loop runs through filter and loudness, so it answers to both, and
//   to the touch. Near singing the loop may find a pitch of its own and howl.
// - The filter is kit::RoundPole. Nothing gives back the bass it loses as it
//   comes near singing. It goes six tenths with the keys, and all the way as it
//   begins to sing, so that it can be played.
// - Two contours, for filter and loudness, each with its release at its decay.
//   A key pressed while another is down slurs: neither starts again. The newest
//   key plays, and the one under it comes back when it is let go.
// - The third oscillator bends at every sample, so it may be as fast as it likes.
//   The middle of what it does to the pitch is taken out again where it is fast:
//   a bell keeps its note.
// - Life: each oscillator has a wander of its own and a converter a little off
//   its octave, a loud start pulls the supply and with it the pitch down for a
//   moment, and a hand leans on what is held (three_waves_player.h).
//
// Everything up to the last stage runs at twice the sample rate. Both sides carry
// the same signal. Once the loudness is at none everything stops at that very
// sample and stands as it is until the next key, whatever the size of a block.

#include "../../kit/four_pole.h"
#include "../../kit/kit.h"
#include "params.gen.h"
#include "three_waves_osc.h"
#include "three_waves_player.h"
#include "three_waves_stages.h"

namespace livemix {

class ThreeWaves : public kit::DeviceBase<three_waves::kNumParams> {
 public:
  static constexpr int kVoices = 1;

  void init(float sample_rate) {
    using namespace three_waves;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    inner_rate_ = 2.0f * sr;
    period_ = kit::clamp_int(static_cast<int>(sr / 3000.0f + 0.5f), 4, 128);
    share_ = 1.0f / static_cast<float>(period_);
    ticks_ = sr / static_cast<float>(period_);
    ease_ = 1.0f - std::exp(-1.0f / (kSmoothingSeconds * ticks_));
    slow_ease_ = 1.0f - std::exp(-1.0f / (0.030f * ticks_));
    round_ = 1.0f - std::exp(-1.0f / (0.0004f * sr));
    sag_keep_ = std::exp(-1.0f / (0.055f * ticks_));
    mean_ease_ = 1.0f - std::exp(-1.0f / (0.040f * inner_rate_));
    clock_.reset(period_);
    for (int i = 0; i < 3; ++i) {
      osc_[i].init(kDrawer[i], inner_rate_);
      wander_[i].init(0x51A7E001u + 0x1F3D5B7u * static_cast<uint32_t>(i), kWanderSeconds[i], ticks_ / kWanderTicks);
    }
    filter_wander_.init(0x6E0C3A95u, 1.7f, ticks_ / kWanderTicks);
    rng_.seed(0x2C1B3C6Du);
    noise_ = kit::Noise();
    noise_.seed(0x7F4A7C15u);
    noise_gain_ = 1.5f * std::sqrt(sr / 48000.0f);
    hand_.init(ticks_);
    mixer_.init(inner_rate_);
    back_.init(kBackOver, inner_rate_);
    last_.init(inner_rate_);
    filter_.prepare(inner_rate_, 2 * period_);
    down_.init();
    rest_.init(7.0f, sr);
    keys_.clear();
    now_ = Key();
    wander_left_ = 0;
    idle_.reset(sr, 0.05f);
    go_dead();
    for (int id = 0; id < kNumParams; ++id) apply(id);
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;
    three_waves::Key key;
    key.id = note_id;
    key.pitch = std::log2(kit::clamp(frequency, 8.0f, 14000.0f));
    key.touch = gain == gain ? kit::clamp(gain, 0.0f, 1.0f) : 0.5f;

    bool played = false;
    keys_.up(note_id, &played);
    const bool slurred = keys_.count() > 0 && alive_;
    keys_.down(key);
    if (!alive_) wake();
    play(key);
    if (slurred) return;
    loudness_.strike();
    opening_.strike();
    hand_.take();
    // The supply gives way under a loud start.
    sag_ += key.touch * key.touch;
    strike_ = rng_.bipolar();
  }

  void note_off(int note_id) {
    bool played = false;
    if (!keys_.up(note_id, &played) || !played) return;
    if (keys_.count() > 0) {
      if (alive_) play(keys_.newest());
      return;
    }
    loudness_.let_go();
    opening_.let_go();
    hand_.let_go();
  }

  // The finger on a key that sounds: it bends the string of the pitch, takes the
  // touch over, and moves the cutoff by up to two octaves about its knob. A key
  // that is held under another keeps what it was told until it plays again.
  void note_finger(int note_id, int axis, float value) {
    if (!(value == value) || axis < 0 || axis > 2 || !alive_) return;
    if (three_waves::Key* key = keys_.find(note_id)) feel(*key, axis, value);
    if (now_.id == note_id) feel(now_, axis, value);
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(alive_)) {
      silence_output(frames);
      return;
    }
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      float y = 0.0f;
      if (alive_) {
        y = sound();
        if (loudness_.over()) go_dead();
      } else {
        y = down_.down(0.0f, 0.0f);
      }
      y = rest_.process(y);
      if (!alive_ && y < 1.0e-7f && y > -1.0e-7f) y = 0.0f, rest_.clear();
      const float out = kit::soft_clip(y);
      out_left_[i] = out;
      out_right_[i] = out;
    }
    idle_.settle(output_peak(frames), frames);
  }

  float meter(int index) const {
    if (!alive_) return 0.0f;
    switch (index) {
      case 0:
        return loudness_.now();
      case 1:
        return opening_.now();
      case 2:
        return corner_;
      case 3:
        return pitch_hz_;
      case 4:
        return third_now_;
      case 5:
        return mixer_.held();
      case 6:
        return apart(1);
      case 7:
        return slow_ ? 0.0f : apart(2);
      default:
        return 0.0f;
    }
  }

 private:
  static constexpr int kWanderTicks = 16;
  static constexpr float kWanderSeconds[3] = {3.1f, 2.3f, 4.2f};
  static constexpr float kOffOctave[3] = {0.0f, 1.0f, -1.3f};  // cents an octave, at full life
  static constexpr float kMiddleC = 8.0313597f;                // log2 of 261.6 Hz
  static constexpr float kMiddleA = 7.7813597f;                // log2 of 220 Hz
  static constexpr float kFollow = 0.6f;
  static constexpr float kContourOctaves = 7.0f;
  static constexpr float kOutput = 1.0f;
  static constexpr float kDriveLow = -8.0f;
  static constexpr float kDriveSpan = 28.0f;
  static constexpr float kAfterTop = 17.0f;
  static constexpr float kBackMost = -24.0f;
  static constexpr float kBackFrom = 0.5f;
  static constexpr float kBackOver = 180.0f;  // the way back lets through what lies between these, and over the note
  static constexpr float kBackUnder = 700.0f;
  static constexpr float kWhistles = 0.75f;  // what is given back of the drive would lift a whistle too, which has none
  static constexpr float kSettles = 0.9f;  // what the oscillators hold the mixer at, of their sizes together
  static constexpr float kReturns = 2.0f;
  static constexpr float kCalm = 0.75f;  // a filter near singing has a peak to feed the loop with: less will do
  static constexpr float kStrikes = 0.10f;       // how unlike two openings of the filter are, at full life
  static constexpr float kVibratoCents = 16.0f;
  static constexpr float kSagCents = 13.0f;
  static constexpr float kWanderCents = 3.2f;

  // How loud a touch is, 12 dB from the softest to the hardest.
  static float level_of(float force) { return 0.25f + 0.75f * force * (0.45f + 0.55f * force); }
  // What a level knob lets through: as much as the first oscillator at six
  // tenths and a little, twice as much right up, so that either of the others can lead.
  static float share_of(float level) { return 2.0f * level * std::sqrt(level); }
  // What is given back of the drive, dB: measured, so that a note that is pushed
  // all the way is some 2 dB louder than one that is not.
  static float after_of(float push) { return kit::db_to_gain(kAfterTop - (25.3f - 5.1f * push) * push); }

  // How many hertz an oscillator is off its interval from the first one, now.
  float apart(int n) const {
    const float tune = param(n == 1 ? three_waves::kTune2 : three_waves::kTune3);
    return osc_hz_[n] - osc_hz_[0] * std::exp2(tune * (1.0f / 12.0f));
  }

  void feel(three_waves::Key& key, int axis, float value) {
    if (axis == 0) {
      key.bend = kit::clamp(value, -48.0f, 48.0f) * (1.0f / 12.0f);
      key.bent = true;
    } else if (axis == 1) {
      key.press = kit::clamp(value, 0.0f, 1.0f);
    } else {
      key.slide = kit::clamp(value, 0.0f, 1.0f);
    }
  }

  // The voice goes to a key: from where it is if it sounds, at once if not.
  void play(const three_waves::Key& key) {
    const float from = now_.pitch + bend_ + glide_.now();
    const bool heard = loudness_.now() > 0.0f;
    now_ = key;
    if (heard) {
      bend_ = key.bend;
      glide_.go(from - key.pitch - bend_, param(three_waves::kGlide), ticks_, std::exp2(1.2f * param(three_waves::kLife) * rng_.bipolar()));
    } else {
      glide_.clear();
      bend_ = key.bend;
      force_ = key.force();
      slide_ = key.slide;
      pressing_ = 0.0f;
    }
    hand_.begin();
  }

  void go_dead() {
    alive_ = false;
    loudness_.clear();
    opening_.clear();
    mixer_.clear();
    back_.clear();
    last_.clear();
    dark_ = 0.0f;
    filter_.reset();
    glide_.clear();
    returned_ = env_ = 0.0f;
    sag_ = 0.0f;
    bend_ = 0.0f;
    third_now_ = 0.0f;
  }

  // From rest: knobs that were turned meanwhile are where they are, and the
  // oscillators have gone on turning in the dark.
  void wake() {
    using namespace three_waves;
    alive_ = true;
    fresh_ = true;
    clock_.reset(period_);
    wander_left_ = 0;
    mean_ = 1.0f;
    for (int i = 0; i < 3; ++i) {
      osc_[i].push_on(rng_.uniform());
      osc_[i].snap_wave(static_cast<int>(param(kWave1 + i) + 0.5f));
    }
    hand_.clear();
  }

  float sound() {
    using namespace three_waves;
    if (clock_.tick()) control();
    const float before = env_;
    env_ = flush_denormal(env_ + round_ * (loudness_.next() - env_));  // a small capacitor rounds its corners
    const float half = 0.5f * (before + env_);
    const float air = noise_.pink() * noise_gain_ * gain_[kGainNoise].next() + 1.0e-6f;
    const float g1 = gain_[kGain1].next(), g2 = gain_[kGain2].next(), g3 = gain_[kGain3].next();
    const float back = gain_[kGainBack].next(), after = gain_[kGainAfter].next(), thump = gain_[kGainThump].next();
    const float bends = gain_[kGainPitch].next(), moves = gain_[kGainFilter].next();
    const float volume = gain_[kGainVolume].next();
    float y[2];
    for (int k = 0; k < 2; ++k) {
      for (int n = 0; n < 3; ++n) turn_[n] += turn_step_[n];
      const float o3 = osc_[2].next(turn_[2]);
      float bent_by = 1.0f;
      third_now_ = osc_[2].bending(o3);
      if (bends != 0.0f) {
        bent_by = two_to(bends * third_now_);
        if (!slow_) {
          mean_ += mean_ease_ * (bent_by - mean_);
          bent_by /= mean_;
        }
      }
      const float o1 = osc_[0].next(kit::min(turn_[0] * bent_by, kFastest));
      const float o2 = osc_[1].next(kit::min(turn_[1] * bent_by, kFastest));
      const float sum = g1 * o1 + g2 * o2 + g3 * o3 + air;
      const float mixed = mixer_.process(sum + back * returned_);
      if (moving_) filter_.jump(kit::clamp(corner_ * two_to(moves * third_now_), 20.0f, 20000.0f), resonance_);
      const float passed = filter_.process(kInto * mixed) * (1.0f / kInto) + kLeak * mixed;
      const float loud = (k == 0 ? half : env_) * after;
      // The gain is a current, and a little of the current itself comes through.
      const float out = last_.process(passed * loud + thump * (k == 0 ? half : env_), 0.08f);
      dark_ = flush_denormal(dark_ + darken_ * (out - dark_));
      returned_ = bent(kReturns * back_.process(dark_));
      y[k] = out;
    }
    return volume * kOutput * down_.down(y[0], y[1]);
  }

  void control();
  void apply(int) {}

  enum Gain : int { kGain1, kGain2, kGain3, kGainNoise, kGainBack, kGainAfter, kGainThump, kGainPitch, kGainFilter, kGainVolume, kGains };
  static constexpr float kFastest = 0.24f;
  static constexpr float kLeak = 0.003f;
  static constexpr float kInto = 0.55f;  // how hard the ladder's input is driven
  static constexpr float kThump = 0.06f;

  three_waves::Oscillator osc_[3];
  three_waves::Wander wander_[3], filter_wander_;
  three_waves::Mixer mixer_;
  three_waves::Coupling back_, rest_;
  three_waves::SoftBend last_;
  float dark_ = 0.0f, darken_ = 0.0f;
  three_waves::Contour loudness_, opening_;
  three_waves::Eased gain_[kGains];
  three_waves::Keys keys_;
  three_waves::Key now_;
  three_waves::Glide glide_;
  three_waves::Hand hand_;
  kit::RoundPole filter_;
  kit::Halfband2x down_;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  kit::Rng rng_;
  kit::Noise noise_;
  int period_ = 16, wander_left_ = 0;
  float inner_rate_ = 96000.0f, ticks_ = 3000.0f, share_ = 0.0625f, ease_ = 0.0f, slow_ease_ = 0.0f;
  float round_ = 1.0f, sag_keep_ = 0.0f, mean_ease_ = 0.0f, noise_gain_ = 1.0f;
  float turn_[3] = {}, turn_step_[3] = {};
  float osc_hz_[3] = {};  // for the display only
  float env_ = 0.0f, returned_ = 0.0f, mean_ = 1.0f, third_now_ = 0.0f;
  float bend_ = 0.0f, force_ = 0.0f, slide_ = 0.5f, pressing_ = 0.0f, sag_ = 0.0f, strike_ = 0.0f, faint_ = 1.0f, cutoff_ = 9.0f, contour_ = 0.0f;
  float corner_ = 1000.0f, resonance_ = 0.0f, push_ = 0.0f, pitch_hz_ = 0.0f;
  bool alive_ = false, fresh_ = true, moving_ = false, slow_ = false;
};

// Every third of a millisecond: where everything is heading.
inline void ThreeWaves::control() {
  using namespace three_waves;
  const float life = param(kLife);
  if (wander_left_ == 0) {
    for (Wander& w : wander_) w.next();
    filter_wander_.next();
    wander_left_ = kWanderTicks;
  }
  --wander_left_;

  // The finger.
  bend_ += ease_ * (now_.bend - bend_);
  slide_ += ease_ * (now_.slide - slide_);
  // The first press takes over slowly from the touch, those after it as they come.
  if (now_.press >= 0.0f) pressing_ += slow_ease_ * (1.0f - pressing_);
  else pressing_ += ease_ * (0.0f - pressing_);
  force_ += (slow_ease_ + (ease_ - slow_ease_) * pressing_ * pressing_) * (now_.force() - force_);
  hand_.tick(now_.bent, now_.press >= 0.0f);

  // Pitch.
  sag_ *= sag_keep_;
  const bool was_slow = slow_;
  slow_ = param(kThird) > 0.5f;
  const float depth = param(kModDepth);
  const int to = static_cast<int>(param(kModTo) + 0.5f);
  const bool to_pitch = to != 1 && depth > 0.0f, to_filter = to != 0 && depth > 0.0f;
  const float own = to_pitch && slow_ ? 0.0f : 1.0f;
  const float cents = life * (kVibratoCents * own * hand_.vibrato() - kSagCents * sag_);
  const float pitch = now_.pitch + bend_ + glide_.next() + cents * (1.0f / 1200.0f);
  pitch_hz_ = std::exp2(pitch);
  const float beat = param(kBeat) * std::exp2(0.5f * (pitch - kMiddleA));
  const float off = life * (pitch - kMiddleA);
  const float tunes[3] = {0.0f, param(kTune2), param(kTune3)};
  static constexpr float kApart[3] = {0.0f, 1.0f, -0.62f};
  for (int n = 0; n < 3; ++n) {
    float hz;
    if (n == 2 && slow_) {
      hz = 5.2f * std::exp2(tunes[2] * (1.0f / 6.0f) + 0.10f * life * wander_[2].now());
    } else {
      const float ratio = std::exp2(tunes[n] * (1.0f / 12.0f) + (life * kWanderCents * wander_[n].now() + off * kOffOctave[n]) * (1.0f / 1200.0f));
      hz = pitch_hz_ * ratio + beat * kApart[n] * kit::min(ratio, 1.0f);
    }
    osc_hz_[n] = hz;
    const float turn = kit::clamp(hz / inner_rate_, 1.0e-6f, kFastest);
    if (fresh_ || (n == 2 && slow_ != was_slow)) turn_[n] = turn;
    turn_step_[n] = (turn - turn_[n]) * 0.5f * share_;
    osc_[n].set_wave(static_cast<int>(param(kWave1 + n) + 0.5f));
  }

  // The filter.
  const float attack = param(kAttack);
  loudness_.set(attack, param(kDecay), param(kSustain), sample_rate());
  opening_.set(attack, param(kFilterDecay), param(kFilterSustain), ticks_);
  const float open = opening_.next();
  resonance_ += (fresh_ ? 1.0f : ease_) * (param(kResonance) - resonance_);
  const float sings = kit::clamp((resonance_ - 0.72f) * 6.0f, 0.0f, 1.0f);
  const float follow = kFollow + (1.0f - kFollow) * sings;
  const float hard = force_ - 0.7f;
  const float ease = fresh_ ? 1.0f : ease_;
  cutoff_ += ease * (std::log2(param(kCutoff)) - cutoff_);
  contour_ += ease * (kContourOctaves * param(kContour) - contour_);
  const float octaves = cutoff_ + follow * (pitch - kMiddleC) + contour_ * open * (1.0f + kStrikes * life * strike_) * (1.0f + 0.75f * hard) +
                        (4.0f * (slide_ - 0.5f)) + 1.3f * hard * (1.0f - sings) + life * (1.1f * hand_.lean() + 0.12f * filter_wander_.now());
  corner_ = kit::clamp(std::exp2(octaves), 20.0f, 20000.0f);
  moving_ = to_filter;
  if (!moving_) filter_.set(corner_, resonance_);

  // The gains.
  // The drive, what is given back of it and the way back all follow from one
  // place of the knob, or a knob that is thrown would be loud on its way.
  push_ += (fresh_ ? 1.0f : slow_ease_) * (param(kPush) - push_);
  const float push = push_;
  const float drive = kit::db_to_gain(kDriveLow + kDriveSpan * push + 5.0f * hard);
  const float over = kit::clamp((push - kBackFrom) / (1.0f - kBackFrom), 0.0f, 1.0f);
  faint_ += ease * (now_.faint() - faint_);
  const float back = kBackMost * over * over * (1.0f - kCalm * resonance_);
  if (over > 0.0f) {
    // A high note growls as a low one does, and keeps its weight.
    const float up = kit::clamp(pitch_hz_ * (1.0f / 110.0f), 1.0f, 12.0f);
    back_.set(kBackOver * up, inner_rate_);
    darken_ = 1.0f - std::exp(-kit::kTwoPi * kBackUnder * up / inner_rate_);
  }
  const float loud = faint_ * level_of(force_) * kit::db_to_gain(life * (8.0f - 2.5f * life) * hand_.lean());
  // A slow wave on the pitch waits for the note.
  const float wheel = !slow_ ? 1.0f : hand_.wheel();
  const float bends = slow_ ? depth * depth * wheel : 3.0f * depth * depth;
  float goals[kGains];
  goals[kGain1] = 0.36f * drive;
  goals[kGain2] = 0.36f * drive * share_of(param(kLevel2));
  goals[kGain3] = slow_ ? 0.0f : 0.36f * drive * share_of(param(kLevel3));
  goals[kGainNoise] = 0.9f * drive * param(kNoise) * (0.3f + 0.7f * param(kNoise));
  goals[kGainBack] = back;
  goals[kGainAfter] = loud * after_of(push) * (1.0f - kWhistles * sings * kit::max(1.0f - 2.0f * push, 0.0f));
  goals[kGainThump] = kThump * loud;
  goals[kGainPitch] = to_pitch ? bends : 0.0f;
  goals[kGainFilter] = to_filter ? 3.2f * depth : 0.0f;
  goals[kGainVolume] = kit::db_to_gain(param(kVolume));
  if (fresh_) {
    const float all = goals[kGain1] * goals[kGain1] + goals[kGain2] * goals[kGain2] + goals[kGain3] * goals[kGain3] + goals[kGainNoise] * goals[kGainNoise];
    mixer_.settle(kSettles * std::sqrt(all));
  }
  for (int n = 0; n < kGains; ++n) {
    if (fresh_) gain_[n].snap(goals[n]);
    else gain_[n].tick(goals[n], ease_, share_);
  }
  fresh_ = false;
}

}  // namespace livemix
