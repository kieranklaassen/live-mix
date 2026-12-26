#pragma once

// Ribbon: a ribbon under one finger, a key for the loudness under the other
// hand, and a pedal that shifts the pitch.
//
//   keys, bend ─► arm ─► finger (roll, tremor, wander) ─► pitch
//                                                     │
//   touch, press ─► expression key ───────┐    osc 1 ◄┴► osc 2  (they bend each other)
//                    │                    │       └──┬───┘
//                    └─► opens the filter ┼────► round low-pass
//                                         └────────► × ─► warm input ─┬─────────► + ─► + ─► out
//                                                     foot ─► shift pedal ────┴► speaker ┤
//                                                                      speaker strings ─┘
//
// - There is no voice for a key. There is one finger, and a key says where it
//   should go: ribbon_hand.h has the arm, the finger and the other hand. With
//   `second` at Second finger there are two, and each has its oscillator.
// - A key pressed while the finger has been down for longer than kChordSeconds
//   is the finger moving. A key within that time belongs to the same chord, and
//   the finger is there at once. A key let go sends the finger back to the
//   newest that is still down, after the moment a hand needs to notice.
// - Nothing has an envelope. The loudness is the pressure of the other hand,
//   and all that follows from it: how far the filter opens and how much the
//   input of the pedal warms. That hand speaks a note, grows into it, gives way
//   when it is long, and eases off in a slide, as much as `hand` has life.
// - A player's finger can move a note it lies on. Bend is its place on the
//   ribbon, without steps and as far as the ribbon goes; the roll of ours stops
//   for as long as it moves. Press takes the other hand's key over from the
//   touch. Slide is where across the ribbon it lies: to the front the wave
//   goes to a triangle, to the back to a saw.
// - Oscillators, filter and input run at four times the sample rate, twice from
//   60 kHz up (ribbon_tone.h). Pedal and strings are in ribbon_pedal.h.
//
// Everything slow is worked out on ticks a third of a millisecond apart and
// joined by straight lines. The first note after silence starts from a state
// that is told by the notes alone, so the output does not depend on the block size.

#include "../../kit/kit.h"
#include "params.gen.h"
#include "ribbon_hand.h"
#include "ribbon_pedal.h"
#include "ribbon_tone.h"

namespace livemix {

class Ribbon : public kit::DeviceBase<ribbon::kNumParams> {
 public:
  static constexpr int kVoices = 2;               // fingers
  static constexpr int kMaxHeld = 16;             // keys it remembers
  static constexpr float kChordSeconds = 0.06f;   // keys closer than this are one chord
  static constexpr float kReturnSeconds = 0.03f;  // before a finger goes back to a key still down
  static constexpr float kStaysSeconds = 0.03f;   // a finger just let go is still on the ribbon

  enum Second : int { kUnison = 0, kOctaveBelow, kFifthAbove, kFixedHertz, kSecondFinger };
  enum Move : int { kStill = 0, kDown, kUp, kRocking };
  enum Meter : int { kMeterFinger = 0, kMeterOther, kMeterPressure, kMeterFoot, kMeterRoll };

  void init(float sample_rate) {
    using namespace ribbon;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    factor_ = sr < 60000.0f ? 4 : 2;
    inner_rate_ = sr * static_cast<float>(factor_);
    for (kit::Halfband2x& stage : down_) stage.init();
    period_ = static_cast<int>(sr * (1.0f / 3000.0f));
    if (period_ < 1) period_ = 1;
    tick_seconds_ = static_cast<float>(period_) / sr;
    const float tick_rate = 1.0f / tick_seconds_;
    for (kit::Smoother& knob : knobs_) knob.set_time(0.012f, tick_rate);
    knobs_[kWarmthKnob].set_time(0.02f, tick_rate);
    for (kit::Smoother& level : finger_level_) level.set_time(0.012f, tick_rate);
    offset_.set_time(0.02f, tick_rate);
    hertz_.set_time(0.02f, tick_rate);
    apart_fingers_.set_time(0.02f, tick_rate);
    track_.set_time(0.02f, tick_rate);
    volume_.set_time(0.01f, sr);
    dc_.set_cutoff(5.0f, sr);
    warm_.set_rate(inner_rate_);
    held_ = 0;
    idle_.reset(sr, 0.05f);
    breaths_ = 0;
    restart();
    active_ = false;
  }

  void set_param(int id, float value) {
    if (!store_param(id, value)) return;
    if (!primed() || !active_) {
      snap_knobs();
      return;
    }
    if (id == ribbon::kVolume) volume_.set_target(kit::db_to_gain(param(id)));
    aim_knobs();
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;  // NaN
    const double pitch = std::log2(static_cast<double>(kit::clamp(frequency, kMinHz, kMaxHz)));
    if (!(gain == gain)) gain = 0.5f;
    gain = kit::clamp(gain, 0.0f, 1.0f);
    if (!active_) restart();
    active_ = true;

    // The key may be down already: then it is the same finger, on a new place.
    int own = -1;
    for (int i = held_ - 1; i >= 0; --i) {
      if (keys_[i].id != note_id) continue;
      if (keys_[i].finger >= 0) own = keys_[i].finger;
      drop(i);
    }
    if (held_ == kMaxHeld) drop_oldest();
    const int f = own >= 0 ? own : choose(pitch);
    for (int i = 0; i < held_; ++i) {
      if (keys_[i].finger == f) keys_[i].finger = -1;
    }
    Key& key = keys_[held_++];
    key.id = note_id;
    key.pitch = pitch;
    key.gain = gain;
    key.finger = f;
    key.bend = 0.0;
    key.press = -1.0f;
    key.slide = 0.5f;
    move(f, key);
    strings_.tune(pitch);
    start_foot();
  }

  void note_off(int note_id) {
    for (int i = held_ - 1; i >= 0; --i) {
      if (keys_[i].id != note_id) continue;
      const int f = keys_[i].finger;
      drop(i);
      if (f < 0) continue;
      if (free_key() >= 0) {
        fingers_[f].back_at = now_ + static_cast<int64_t>(kReturnSeconds * sample_rate());
      } else {
        lift(f);
      }
    }
    if (held_ == 0) {
      for (int f = 0; f < kVoices; ++f) lift(f);
      expression_.lift();
    }
  }

  // The player's own finger on a note: see the notes above.
  void note_finger(int note_id, int axis, float value) {
    if (!active_ || !(value == value) || axis < 0 || axis > 2) return;
    if (axis == 0) value = kit::clamp(value, -48.0f, 48.0f);
    else value = kit::clamp(value, 0.0f, 1.0f);
    for (int i = 0; i < held_; ++i) {
      if (keys_[i].id != note_id) continue;
      if (axis == 0) keys_[i].bend = static_cast<double>(value) * (1.0 / 12.0);
      if (axis == 1) keys_[i].press = value;
      if (axis == 2) keys_[i].slide = value;
    }
    // Held or ringing on, a note is where its finger is.
    for (Hand& hand : fingers_) {
      if (!hand.named || hand.id != note_id) continue;
      if (axis == 0) hand.finger.bend(static_cast<double>(value) * (1.0 / 12.0));
      if (axis == 1) hand.force.feed(ribbon::Force::of_press(value));
      if (axis == 2) hand.across.row.aim(value);
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(active_)) {
      silence_output(frames);
      return;
    }
    clear_input(frames);
    const int inner = factor_;
    const float share = 1.0f / static_cast<float>(inner);
    for (int i = 0; i < frames; ++i) {
      if (!active_) {
        out_left_[i] = out_right_[i] = 0.0f;
        continue;
      }
      if (tick_left_ == 0) {
        tick();
        tick_left_ = period_;
      }
      --tick_left_;
      ++now_;

      force_ += force_ramp_;
      const float pressure = expression_.next() * force_ * shake_;
      const float level = pressure * pressure;
      const float level_step = (level - level_) * share;
      float y[4];
      for (int k = 0; k < inner; ++k) {
        step_[0] += step_ramp_[0];
        step_[1] += step_ramp_[1];
        push_ += push_ramp_;
        turn_[0] += turn_ramp_[0];
        turn_[1] += turn_ramp_[1];
        corner_ += corner_ramp_;
        level_ += level_step;
        osc_[0].advance(step_[0]);
        osc_[1].advance(step_[1]);
        // Each bends the other with a smooth wave of its own, so both keep their pitch.
        const double a = osc_[0].phase(), b = osc_[1].phase();
        const double push_a = push_ * kit::SineTable::lookup(static_cast<float>(b));
        const double push_b = push_ * kit::SineTable::lookup(static_cast<float>(a));
        const float both = gain_[0] * osc_[0].wave(push_a, turn_[0]) + gain_[1] * osc_[1].wave(push_b, turn_[1]);
        y[k] = warm_.process(filter_.process(both, corner_, damping_) * level_);
      }
      gain_[0] += gain_ramp_[0];
      gain_[1] += gain_ramp_[1];
      level_ = level;
      float x;
      if (inner == 4) {
        const float first = down_[0].down(y[0], y[1]);
        const float second = down_[0].down(y[2], y[3]);
        x = down_[1].down(first, second);
      } else {
        x = down_[1].down(y[0], y[1]);
      }
      x = dc_.process(x);

      dry_ += dry_ramp_;
      wet_ += wet_ramp_;
      strung_ += strung_ramp_;
      float wet_left, wet_right, left = x * dry_, right = left;
      pedal_.process(x, &wet_left, &wet_right);
      left += wet_left * wet_;
      right += wet_right * wet_;
      left = speaker_.process(0, left);
      right = speaker_.process(1, right);
      if (strung_ > 0.0f || strings_.alive()) {
        float ring_left, ring_right;
        strings_.process(0.5f * (left + right), &ring_left, &ring_right);
        left += ring_left * strung_;
        right += ring_right * strung_;
      }
      const float volume = volume_.next() * kOutGain;
      out_left_[i] = kit::soft_clip(left * volume);
      out_right_[i] = kit::soft_clip(right * volume);
    }
    idle_.settle(output_peak(frames), frames);
  }

  float meter(int index) const {
    if (!active_) return 0.0f;
    switch (index) {
      case kMeterFinger:
        return heard_hz_[0];
      case kMeterOther:
        return heard_hz_[1];
      case kMeterPressure:
        return expression_.now() * force_;
      case kMeterFoot:
        return static_cast<float>(foot_.place());
      case kMeterRoll:
        return rest_.roll() * param(ribbon::kVibrato);
      default:
        return 0.0f;
    }
  }

 private:
  static constexpr float kMinHz = 16.0f;
  static constexpr float kMaxHz = 16800.0f;
  static constexpr float kOutGain = 0.24f;
  static constexpr float kFollowSeconds = 0.0022f;  // twice or three times over, behind a player's finger
  static constexpr double kLandSeconds = 0.013;     // a lifted finger to where it comes down
  static constexpr double kFifth = 0.58496250072115618;  // log2(3/2)

  enum Knob : int {
    kShapeKnob = 0, kSecondLevelKnob, kApartKnob, kBendKnob, kCutoffKnob, kResonanceKnob, kOpenKnob, kSettleKnob,
    kVibratoKnob, kRateKnob, kHandKnob, kFootKnob, kMixKnob, kGrainKnob, kWarmthKnob, kStringsKnob, kNumKnobs
  };

  struct Key {
    int id = -1;
    double pitch = 0.0;
    float gain = 0.0f;
    int finger = -1;  // which finger is on it, none for one that waits under another
    double bend = 0.0;     // octaves the player's finger has gone from it
    float press = -1.0f;   // how hard it presses, less than none until it says so
    float slide = 0.5f;    // where across the ribbon it lies
  };

  struct Hand {
    ribbon::Finger finger;
    ribbon::Force force;
    ribbon::Follow across;  // front to back, 0.5 is the setting of Shape
    int id = 0;             // the note it plays or played last
    bool named = false;     // has played one
    float gain = 0.5f;      // the touch of that note
    bool down = false;
    bool later = false;     // came down after the other
    int64_t landed = 0;     // when its last key was pressed
    int64_t lifted = -1000000;  // when it was last let go
    int64_t back_at = -1;   // when it goes back to a key still down
  };

  // --- keys -------------------------------------------------------------------

  void drop(int index) {
    for (int i = index; i + 1 < held_; ++i) keys_[i] = keys_[i + 1];
    --held_;
  }
  void drop_oldest() {
    for (int i = 0; i < held_; ++i) {
      if (keys_[i].finger < 0) {
        drop(i);
        return;
      }
    }
    drop(0);
  }
  // The newest key that is down with no finger on it.
  int free_key() const {
    for (int i = held_ - 1; i >= 0; --i) {
      if (keys_[i].finger < 0) return i;
    }
    return -1;
  }

  int second() const { return static_cast<int>(param(ribbon::kSecond) + 0.5f); }

  // Which finger takes a new key: one that is up, or the nearer of two.
  int choose(double pitch) const {
    if (second() != kSecondFinger || !fingers_[0].down) return 0;
    if (!fingers_[1].down) return 1;
    const double a = std::fabs(fingers_[0].finger.note() - pitch);
    const double b = std::fabs(fingers_[1].finger.note() - pitch);
    return b <= a ? 1 : 0;
  }

  void move(int f, const Key& key) {
    Hand& hand = fingers_[f];
    const double pitch = key.pitch;
    const double settle = param(ribbon::kSettle);
    const bool was_down = hand.down;
    const bool late = static_cast<float>(now_ - hand.landed) > kChordSeconds * sample_rate();
    const float life = param(ribbon::kHand) * 2.0f;
    const bool near = life > 0.0f && static_cast<float>(now_ - hand.lifted) < kStaysSeconds * sample_rate();
    // In the middle of quick notes and under a hard touch the arm is quicker,
    // and from a note it lay on for long it leaves slowly.
    const float since = static_cast<float>(now_ - hand.landed) / (0.5f * sample_rate());
    const float calm = since < 1.0f ? std::pow(since, 0.8f) : 1.0f + 0.06f * kit::min(since - 1.0f, 5.0f);
    const double hurry = 1.0 + static_cast<double>(kit::min(life, 1.0f)) * (static_cast<double>(calm) - 1.0 + 0.3 * calm * (0.6 - static_cast<double>(key.gain)));
    const double glide = param(ribbon::kGlide) * hurry;
    const double way = pitch - hand.finger.place();
    const bool same = std::fabs(hand.finger.note() - pitch) < 0.02 && !hand.finger.bent();
    const bool silent = expression_.now() < 0.004f || (second() == kSecondFinger && finger_level_[f].value < 0.004f);
    hand.back_at = -1;
    hand.landed = now_;
    const float ease = kit::min(life, 1.0f);
    double half = -1.0;  // seconds until the finger is half way
    if (!was_down) {
      hand.down = true;
      hand.later = fingers_[1 - f].down;
      if (silent) {
        hand.finger.place(pitch, settle, rng_);
      } else if (!same && near) {
        half = hand.finger.slide(pitch, 0.6 * glide, settle, ease, rng_);
      } else {
        // The key was let go: the finger was lifted, and comes down anew.
        if (!same) hand.finger.hop(pitch, settle, rng_, kLandSeconds);
        if (!hand.later) expression_.dip(0.5f + 0.15f * ease * rng_.bipolar(), 0.007f, (0.075f - 0.04f * key.gain) * (1.0f + 0.35f * ease * rng_.bipolar()));
      }
    } else if (same) {
      if (late) expression_.dip(0.5f + 0.12f * ease * rng_.bipolar(), 0.016f, 0.05f * (1.0f + 0.3f * ease * rng_.bipolar()));
    } else if (late) {
      half = hand.finger.slide(pitch, glide, settle, ease, rng_);
    } else {
      hand.finger.hop(pitch, settle, rng_);
    }
    if (silent || late || !was_down)
      phrase_.begin(expression_.now() < 0.004f, key.gain, static_cast<float>(way), kit::min(calm, 1.0f), static_cast<float>(half), rng_);
    take(hand, key, silent);
  }

  // The finger is on this key: its touch, and what the player's finger does on it.
  void take(Hand& hand, const Key& key, bool silent) {
    hand.id = key.id;
    hand.named = true;
    hand.gain = key.gain;
    if (silent) {
      hand.force.snap(ribbon::Force::of_touch(key.gain));
      hand.across.snap(key.slide);
    }
    hand.force.strike(ribbon::Force::of_touch(key.gain));
    if (key.press >= 0.0f) hand.force.feed(ribbon::Force::of_press(key.press));
    hand.across.row.aim(key.slide);
    expression_.set_times(rise_of(key.gain), param(ribbon::kRelease));
    touch_ = key.gain;
    expression_.press();
  }

  // A light touch is also a slower one.
  float rise_of(float gain) const { return param(ribbon::kSwell) * (1.45f - 0.65f * gain); }

  void lift(int f) {
    if (fingers_[f].down) fingers_[f].lifted = now_;
    fingers_[f].down = false;
    fingers_[f].back_at = -1;
    if (fingers_[1 - f].down) fingers_[1 - f].later = false;
  }

  // A finger whose key was let go moves to the newest one still down.
  void go_back() {
    for (int f = 0; f < kVoices; ++f) {
      Hand& hand = fingers_[f];
      if (!hand.down || hand.back_at < 0 || now_ < hand.back_at) continue;
      hand.back_at = -1;
      const int k = free_key();
      if (k < 0) {
        lift(f);
        continue;
      }
      keys_[k].finger = f;
      hand.landed = now_;
      const double place = keys_[k].pitch + keys_[k].bend;
      if (std::fabs(hand.finger.place() - place) >= 0.02)
        slide_back(hand, place, keys_[k].gain);
      hand.finger.come_bent(keys_[k].bend);
      take(hand, keys_[k], false);
      strings_.tune(keys_[k].pitch);
    }
  }

  void slide_back(Hand& hand, double place, float touch) {
    const float life = kit::min(1.0f, param(ribbon::kHand) * 2.0f);
    const float way = static_cast<float>(place - hand.finger.place());
    const double half = hand.finger.slide(place, param(ribbon::kGlide), param(ribbon::kSettle), life, rng_);
    phrase_.begin(false, touch, way, 1.0f, static_cast<float>(half), rng_);
  }

  // The second oscillator was taken from the second finger: the first has all keys now.
  void one_finger() {
    for (int i = 0; i < held_; ++i) {
      if (keys_[i].finger == 1) keys_[i].finger = -1;
    }
    lift(1);
    fingers_[1].named = false;
    if (!fingers_[0].down) {
      fingers_[0].down = true;
      fingers_[0].back_at = now_;
    }
  }

  // --- the foot ----------------------------------------------------------------

  int foot_move() const { return static_cast<int>(param(ribbon::kPedalMove) + 0.5f); }

  // A new note, for a foot that moves with the notes: it is back where it
  // begins before the note is loud, and goes from there.
  void start_foot() {
    const int how = foot_move();
    if (how != kDown && how != kUp) return;
    const double begin = how == kDown ? 0.0 : 1.0;
    if (expression_.now() < 0.004f) {
      foot_.snap(begin);
    } else {
      foot_.go(begin, 0.03);
    }
    foot_leaves_ = true;
  }

  // How far the treadle is down, from heel to where Foot has its end.
  void tread() {
    foot_.advance(tick_seconds_);
    const int how = foot_move();
    if (how == kStill) {
      if (foot_.goal() != 1.0) foot_.go(1.0, 0.05);
    } else if (how == kRocking) {
      if (!foot_.moving()) foot_.go(foot_.goal() > 0.5 ? 0.0 : 1.0, param(ribbon::kFootTime));
    } else if (foot_leaves_ && !foot_.moving()) {
      foot_leaves_ = false;
      foot_.go(how == kDown ? 1.0 : 0.0, param(ribbon::kFootTime));
    }
  }

  static double octaves_of(int pedal) {
    static const double kOctaves[] = {1.0, 2.0, kFifth, -2.0 / 12.0, -5.0 / 12.0, -1.0, -3.0};
    return kOctaves[kit::clamp_int(pedal, 0, 6)];
  }

  // --- knobs --------------------------------------------------------------------

  static int knob_param(int knob) {
    using namespace ribbon;
    static const int kIds[kNumKnobs] = {kShape, kSecondLevel, kApart, kBend, kCutoff, kResonance, kOpen, kSettle,
                                        kVibrato, kVibratoRate, kHand, kPedalFoot, kPedalMix, kGrain, kWarmth, kStrings};
    return kIds[knob];
  }
  float knob_target(int knob) const {
    const float value = param(knob_param(knob));
    return knob == kCutoffKnob ? std::log2(value) : value;
  }
  void aim_knobs() {
    for (int k = 0; k < kNumKnobs; ++k) knobs_[k].set_target(knob_target(k));
    aim_second();
    expression_.set_times(rise_of(touch_), param(ribbon::kRelease));
  }
  void snap_knobs() {
    aim_knobs();
    for (kit::Smoother& knob : knobs_) knob.snap(knob.target);
    offset_.snap(offset_.target);
    hertz_.snap(hertz_.target);
    apart_fingers_.snap(apart_fingers_.target);
    volume_.snap(kit::db_to_gain(param(ribbon::kVolume)));
  }

  // Where the second oscillator stands from the first.
  void aim_second() {
    const float apart = param(ribbon::kApart);
    const int how = second();
    offset_.set_target(how == kOctaveBelow ? -1.0f : (how == kFifthAbove ? static_cast<float>(kFifth) : 0.0f));
    hertz_.set_target(how == kFixedHertz ? 8.0f * std::exp2(8.0f * apart) : 6.0f * apart * apart);
    apart_fingers_.set_target(how == kSecondFinger ? 1.0f : 0.0f);
  }

  // The ends of the ribbon: a finger that goes past one stays there.
  static double on_ribbon(double place) { return place < 4.0 ? 4.0 : (place > 14.036 ? 14.036 : place); }

  // --- the state ------------------------------------------------------------------

  // Before the first note of a silence everything is as it was before the first
  // of all, but for what the hands will do: no two lines begin alike.
  void restart() {
    using namespace ribbon;
    for (kit::Halfband2x& stage : down_) stage.reset();
    filter_.reset();
    warm_.reset();
    dc_.reset();
    osc_[0].reset(0.0);
    osc_[1].reset(0.93);
    for (Hand& hand : fingers_) hand = Hand();
    for (Hand& hand : fingers_) {
      hand.finger.reset();
      hand.across.snap(0.5);
    }
    rest_.reset(tick_seconds_, 0x9E37u * breaths_);
    phrase_.reset();
    expression_.reset(sample_rate());
    pedal_.reset(sample_rate());
    speaker_.reset(sample_rate());
    strings_.reset(sample_rate());
    rng_.seed(0x51BB0301u + 0x9E37u * breaths_);
    ++breaths_;
    snap_knobs();
    foot_.snap(foot_move() == kStill || foot_move() == kUp ? 1.0 : 0.0);
    foot_leaves_ = false;
    now_ = static_cast<int64_t>(sample_rate());  // a key long ago is no chord with the first
    tick_left_ = 0;
    fresh_ = true;
    level_ = 0.0f;
    force_ = 0.0f;
    shake_ = 1.0f;
    tail_ = 0;
    for (int f = 0; f < kVoices; ++f) finger_level_[f].snap(0.0f);
    heard_hz_[0] = heard_hz_[1] = 0.0f;
  }

  void tick() {
    using namespace ribbon;
    if (!expression_.sounding()) {
      // What is left is in the pedal and in the strings.
      tail_ += period_;
      if (static_cast<float>(tail_) > ShiftPedal::kHoldSeconds * sample_rate() && !strings_.alive()) {
        active_ = false;
        return;
      }
    } else {
      tail_ = 0;
    }
    go_back();
    for (kit::Smoother& knob : knobs_) knob.next();
    const float dt = tick_seconds_;
    const double settle = knobs_[kSettleKnob].value;
    const float follow = 1.0f - std::exp(-dt / kFollowSeconds);
    for (Hand& hand : fingers_) {
      hand.finger.advance(dt, settle, follow);
      hand.across.advance(follow);
      hand.force.advance(1.0f - std::exp(-5.32f * dt / rise_of(hand.gain)), follow);
    }
    const bool two = second() == kSecondFinger;
    if (!two && fingers_[1].down) one_finger();
    const Hand& lead = two && fingers_[1].down && (fingers_[1].later || !fingers_[0].down) ? fingers_[1] : fingers_[0];
    const float hand = knobs_[kHandKnob].value;
    const float life = 2.0f * hand;
    phrase_.advance(dt, static_cast<float>(lead.finger.haste()), lead.force.fed);
    rest_.advance(static_cast<float>(lead.finger.rest()), knobs_[kRateKnob].value, phrase_.swell() * kit::min(life, 1.0f), kit::min(life, 1.0f));
    tread();
    strings_.tick(period_);

    // Where the finger is, in octaves.
    const float tremor = 0.7f * hand * hand;
    const float cents = knobs_[kVibratoKnob].value * rest_.roll() + tremor * (8.0f * rest_.tremor() + 18.0f * rest_.drift());
    const double unrest = static_cast<double>(cents) * (1.0 / 1200.0);
    const double first = on_ribbon(fingers_[0].finger.place()) + unrest;
    const double apart = apart_fingers_.next();
    const double other = first + (on_ribbon(fingers_[1].finger.place()) + unrest - first) * apart + offset_.next();
    const float hertz = hertz_.next();
    const float inner = static_cast<float>(period_ * factor_);
    const double wanted[2] = {std::exp2(first), std::exp2(other) + hertz};
    heard_hz_[0] = static_cast<float>(wanted[0]);
    heard_hz_[1] = static_cast<float>(wanted[1]);
    for (int f = 0; f < 2; ++f) {
      double step = wanted[f] / inner_rate_;
      if (!(step > 0.0)) step = 1.0e-5;
      if (step > 0.24) step = 0.24;
      if (fresh_) step_[f] = step;
      step_ramp_[f] = (step - step_[f]) / inner;
    }

    // How loud each oscillator is.
    aim_levels(two);
    const float l0 = finger_level_[0].next(), l1 = finger_level_[1].next();
    const float room = 1.0f / (kit::max(kit::max(l0, l1), 0.2f) + 0.5f * kit::min(l0, l1));
    // Filter and input are pressed as hard as the harder finger presses, and
    // each oscillator is as loud as its own.
    const float f0 = fingers_[0].force.value(), f1 = two ? fingers_[1].force.value() : f0;
    const float leans = std::exp2(phrase_.level() * life * (1.0f / 12.041f));  // half the decibels: the level is its square
    const float force = leans * kit::max(kit::max(f0 * kit::min(1.0f, 3.0f * l0), f1 * kit::min(1.0f, 3.0f * l1)), 0.05f);
    const float samples = static_cast<float>(period_);
    ramp(&force_, &force_ramp_, force, samples);
    ramp(&gain_[0], &gain_ramp_[0], l0 * room * (f0 * leans / force) * (f0 * leans / force), samples);
    ramp(&gain_[1], &gain_ramp_[1], l1 * room * (f1 * leans / force) * (f1 * leans / force), samples);

    // The wave and the filter.
    for (int f = 0; f < 2; ++f) {
      const float across = static_cast<float>(fingers_[two ? f : 0].across.value) * 2.0f - 1.0f;
      const float set = knobs_[kShapeKnob].value;
      const float laid = across < 0.0f ? set + set * across : set + (1.0f - set) * across;
      // A finger pressed hard has the wave turn over later as well.
      const float hard = expression_.now() * leans * (f == 0 ? f0 : f1);
      const float shape = laid + (1.0f - laid) * 0.8f * knobs_[kOpenKnob].value * kit::max(0.0f, hard - 0.3f);
      const float round = kit::clamp(1.0f - shape, 0.0f, 1.0f);
      const double turn = 0.5 + 0.492 * (1.0 - round * std::sqrt(round));
      if (fresh_) turn_[f] = turn;
      turn_ramp_[f] = (turn - turn_[f]) / inner;
    }
    const float bend = knobs_[kBendKnob].value;
    const double push = 0.34 * bend * std::sqrt(bend);
    if (fresh_) push_ = push;
    push_ramp_ = (push - push_) / inner;
    const float pressure = expression_.now() * force;
    track_.set(static_cast<float>(on_ribbon(lead.finger.place())), !fresh_);
    const float octaves = knobs_[kCutoffKnob].value + 0.45f * (track_.next() - 7.7814f) +
                          6.0f * knobs_[kOpenKnob].value * pressure * (0.6f + 0.4f * pressure);
    const float hz = kit::clamp(std::exp2(octaves), 30.0f, 19000.0f);
    ramp(&corner_, &corner_ramp_, kit::tan_prewarp(kit::kPi * hz / inner_rate_), inner);
    const float resonance = knobs_[kResonanceKnob].value;
    damping_ = 1.5f * std::exp2(-4.9f * resonance);
    warm_.set(knobs_[kWarmthKnob].value, fresh_ ? 0.0f : inner);

    // The hand shakes on its key as well, and presses with the roll.
    shake_ = 1.0f + tremor * (0.05f * rest_.other() + 0.1f * rest_.drift()) +
             0.0009f * knobs_[kVibratoKnob].value * rest_.lean();

    // The pedal.
    const double interval = octaves_of(static_cast<int>(param(kPedal) + 0.5f));
    ratio_ += (interval - ratio_) * (fresh_ ? 1.0 : 1.0 - std::exp(-dt / 0.02));
    const float ratio = static_cast<float>(std::exp2(ratio_ * foot_.place() * knobs_[kFootKnob].value));
    pedal_.set(ratio, knobs_[kGrainKnob].value, sample_rate() / kit::max(heard_hz_[l0 >= l1 ? 0 : 1], 1.0f));
    float dry, wet;
    kit::equal_power(knobs_[kMixKnob].value, &dry, &wet);
    ramp(&dry_, &dry_ramp_, dry, static_cast<float>(period_));
    ramp(&wet_, &wet_ramp_, wet, static_cast<float>(period_));
    ramp(&strung_, &strung_ramp_, knobs_[kStringsKnob].value, static_cast<float>(period_));
    fresh_ = false;
  }

  void ramp(float* value, float* step, float to, float samples) {
    if (fresh_) *value = to;
    *step = (to - *value) / samples;
  }

  void aim_levels(bool two) {
    const float beside = knobs_[kSecondLevelKnob].value;
    float wanted[2] = {1.0f, beside};
    if (two) {
      if (held_ == 0) return;  // the last keys ring out as they stood
      for (int f = 0; f < 2; ++f)
        wanted[f] = !fingers_[f].down ? 0.0f : (fingers_[f].later && fingers_[1 - f].down ? beside : 1.0f);
    }
    for (int f = 0; f < 2; ++f) {
      // A finger set down on the ribbon comes in, and does not switch on.
      finger_level_[f].set_time(two ? kit::clamp(0.4f * param(ribbon::kSwell), 0.015f, 0.6f) : 0.02f, 1.0f / tick_seconds_);
      finger_level_[f].set(wanted[f], !fresh_);
    }
  }

  kit::Halfband2x down_[2];
  kit::DcBlocker dc_;
  kit::Smoother knobs_[kNumKnobs];
  kit::Smoother finger_level_[kVoices];
  kit::Smoother offset_, hertz_, apart_fingers_, track_, volume_;
  kit::IdleGate idle_;
  kit::Rng rng_;
  ribbon::RampOsc osc_[2];
  ribbon::RoundFilter filter_;
  ribbon::WarmStage warm_;
  ribbon::ExpressionKey expression_;
  ribbon::Restlessness rest_;
  ribbon::Phrase phrase_;
  ribbon::Reach foot_;
  ribbon::ShiftPedal pedal_;
  ribbon::Speaker speaker_;
  ribbon::SpeakerStrings strings_;
  Hand fingers_[kVoices];
  Key keys_[kMaxHeld];
  int64_t now_ = 0;
  uint32_t breaths_ = 0;  // silences so far
  double step_[2] = {}, step_ramp_[2] = {};
  double push_ = 0.0, push_ramp_ = 0.0, turn_[2] = {0.5, 0.5}, turn_ramp_[2] = {}, ratio_ = 0.0;
  float gain_[2] = {}, gain_ramp_[2] = {};
  float corner_ = 0.01f, corner_ramp_ = 0.0f, damping_ = 1.4f;
  float dry_ = 1.0f, dry_ramp_ = 0.0f, wet_ = 0.0f, wet_ramp_ = 0.0f, strung_ = 0.0f, strung_ramp_ = 0.0f;
  float force_ = 0.0f, force_ramp_ = 0.0f;
  float level_ = 0.0f, shake_ = 1.0f, touch_ = 0.5f;
  float heard_hz_[2] = {};
  float inner_rate_ = 192000.0f, tick_seconds_ = 1.0f / 3000.0f;
  int held_ = 0, factor_ = 4, period_ = 16, tick_left_ = 0, tail_ = 0;
  bool active_ = false, fresh_ = true, foot_leaves_ = false;
};

}  // namespace livemix
