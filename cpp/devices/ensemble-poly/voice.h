#pragma once

// What makes one of the six voices: how far its parts are off, its envelope,
// what the finger on its key is doing, and how its pitch gets from one note to
// the next. The sound itself is made four voices at a time in waves.h.

#include "../../kit/kit.h"

namespace livemix {
namespace ensemble_poly_detail {

constexpr int kVoices = 6;  // the keys that sound at once

// No two resistors and capacitors are alike. What each voice is off by, as a
// share of the most that Drift allows: the same six voices every time.
struct Parts {
  float pitch;   // of its oscillator
  float corner;  // of its filter
  float time;    // of its envelope
  float slide;   // of its glide
  float spread;  // where it stands when all six play one key
};
constexpr Parts kParts[kVoices] = {
    {0.25f, -0.35f, 0.30f, 0.10f, -0.22f},  {-0.80f, 0.55f, -0.60f, -0.65f, 0.63f},
    {0.70f, 0.90f, 0.75f, 0.45f, -1.00f},   {-0.35f, -0.85f, -0.20f, 0.85f, 0.24f},
    {1.00f, 0.20f, -0.95f, -0.30f, 1.00f},  {-0.60f, -0.45f, 0.70f, -0.90f, -0.65f}};

// A finger on a key, as the player's own hand moves it.
struct Finger {
  float bend = 0.0f;    // semitones from where the note was struck
  float press = -1.0f;  // under none: none was sent, and the touch of the key holds
  float slide = 0.5f;
};

// A capacitor that is filled while a key is struck, falls to what Sustain says
// while it is held and runs out when it is let go. It is never set to a value:
// a key struck again fills it on from what is still in it.
class Contour {
 public:
  enum Stage : int { kRest = 0, kFilling, kFalling, kStaying, kEmptying };

  void reset() {
    stage_ = kRest;
    level_ = 0.0f;
  }
  // Seconds, the time constants worked out by the caller's clock (coeff).
  void set(float fill, float fall, float stay, float empty, float follow) {
    fill_ = fill;
    fall_ = fall;
    stay_ = stay;
    empty_ = empty;
    follow_ = follow;
  }
  void strike() { stage_ = kFilling; }
  void let_go() {
    if (stage_ != kRest) stage_ = kEmptying;
  }

  float next() {
    switch (stage_) {
      case kRest:
        return 0.0f;
      case kFilling:
        // The supply stands above where the filling is stopped, so the rise
        // is bent and still has an end.
        level_ += fill_ * (kSupply - level_);
        if (level_ >= 1.0f) {
          level_ = 1.0f;
          stage_ = kFalling;
        }
        break;
      case kFalling: {
        level_ += fall_ * (stay_ - level_);
        const float away = level_ - stay_;
        if (away < 0.002f && away > -0.002f) stage_ = kStaying;
        break;
      }
      case kStaying:  // the knob is followed at the pace of a hand
        level_ += follow_ * (stay_ - level_);
        break;
      default:
        level_ -= empty_ * level_;
        if (level_ < kNothing) reset();
        break;
    }
    return level_;
  }

  float level() const { return level_; }
  int stage() const { return stage_; }

  static constexpr float kSupply = 1.3f;
  static constexpr float kNothing = 1.0e-5f;
  // Time constants in one set time: to rise from none to full, and to fall by
  // 60 dB of the way.
  static constexpr float kFillSpans = 1.4663371f;  // ln(1.3 / 0.3)
  static constexpr float kFallSpans = 6.9077553f;

 private:
  int stage_ = kRest;
  float level_ = 0.0f;
  float fill_ = 0.01f, fall_ = 0.001f, stay_ = 1.0f, empty_ = 0.001f, follow_ = 0.001f;
};

// Where the six voices meet. It gives way before it bends: the supply sinks
// under a loud chord within some 60 ms and comes back in half a second,
// 1 dB for five keys and 4 for all that six voices can give. What is left of
// the bend is spread over 20 dB and is for the lows and the middle alone, so
// the top of the sound goes by untouched.
class Meeting {
 public:
  void prepare(float sample_rate, int control_samples) {
    const float seconds = static_cast<float>(control_samples) / sample_rate;
    samples_ = control_samples;
    even_ = 1.0f - std::exp(-seconds / 0.03f);
    sinks_ = 1.0f - std::exp(-seconds / 0.03f);
    comes_back_ = 1.0f - std::exp(-seconds / 0.4f);
    low_.set_cutoff(1100.0f, sample_rate);
    gain_.length = control_samples;
    reset();
  }
  void reset() {
    low_.reset();
    power_ = mean_ = sag_ = 0.0f;
    gain_.snap(1.0f);
  }
  void control() {
    mean_ = flush_denormal(mean_ + even_ * (power_ / static_cast<float>(samples_) - mean_));
    power_ = 0.0f;
    sag_ = flush_denormal(sag_ + (mean_ > sag_ ? sinks_ : comes_back_) * (mean_ - sag_));
    gain_.set_target(1.0f / std::sqrt(1.0f + kSinks * sag_));
  }
  float process(float x) {
    power_ += x * x;
    const float y = x * gain_.next();
    const float low = low_.lowpass(y);
    return y - low + low / std::sqrt(1.0f + kBends * low * low);
  }

 private:
  static constexpr float kSinks = 5.0f;
  static constexpr float kBends = 0.03f;
  int samples_ = 16;
  float even_ = 0.0f, sinks_ = 0.0f, comes_back_ = 0.0f;
  float power_ = 0.0f, mean_ = 0.0f, sag_ = 0.0f;
  kit::OnePole low_;
  kit::LinearRamp gain_;
};

struct Voice {
  int id = -1;
  bool held = false;     // a key or a step holds it
  bool sounding = false;
  uint32_t stamp = 0;    // when it was struck: higher is later
  float age = 0.0f;      // seconds since then
  float touch = 0.5f;    // how the key was struck, 0 to 1
  float feel = 0.5f;     // what level and tone go by: the touch, then the press
  float feel_pace = 1.0f;
  float weight = 1.0f;   // its share where several voices play one key
  float share = 1.0f;    // the same, on its way
  float struck = 0.0f;   // octaves, log2 of hertz: the pitch it was given
  float aim = 0.0f;      // that, with what holds while the note lasts
  float pitch = 0.0f;    // on its way there
  float slide_pace = 1.0f;
  float bend = 0.0f;     // octaves
  float place = 0.0f;    // of the finger, -0.5 front to 0.5 back
  float low = 0.0f;      // octaves the lowered key is down by
  bool lowered = false;  // it is the key that is
  float gate = 0.0f;     // open while the key is down
  float vibrato = 0.0f;  // how far the hand has got into it
  float amp = 0.0f;
  Finger finger;
  Contour contour;
  kit::Drift wander;
  kit::Drift corner_wander;
};

// The keys that are down, in the order they were pressed.
struct Key {
  int id = -1;
  float hz = 0.0f;
  float gain = 0.0f;
  Finger finger;
};

class Keys {
 public:
  static constexpr int kMost = 16;

  void reset() { count_ = 0; }
  int count() const { return count_; }
  Key& at(int i) { return keys_[i]; }
  Key& newest() { return keys_[count_ - 1]; }

  Key* find(int id) {
    for (int i = count_ - 1; i >= 0; --i) {
      if (keys_[i].id == id) return &keys_[i];
    }
    return nullptr;
  }
  Key& press(int id, float hz, float gain) {
    lift(id);
    if (count_ == kMost) remove(0);
    Key& key = keys_[count_++];
    key.id = id;
    key.hz = hz;
    key.gain = gain;
    key.finger = Finger();
    return key;
  }
  bool lift(int id) {
    for (int i = count_ - 1; i >= 0; --i) {
      if (keys_[i].id == id) {
        remove(i);
        return true;
      }
    }
    return false;
  }
  bool full() const { return count_ == kMost; }

 private:
  void remove(int i) {
    for (int k = i + 1; k < count_; ++k) keys_[k - 1] = keys_[k];
    --count_;
  }
  Key keys_[kMost];
  int count_ = 0;
};

}  // namespace ensemble_poly_detail
}  // namespace livemix
