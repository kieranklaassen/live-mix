#pragma once

// The hand on Step Line: where the pitch is on its way to, how hard the finger
// lies on the key, and what a player does to a note that is held. All of it
// runs on the control clock, one tick every eight samples.

#include "../../kit/lfo.h"
#include "../../kit/math.h"
#include "../../kit/smooth.h"

namespace livemix {
namespace step_line_parts {

// Two poles in a row: what comes in steps goes out with no corner in it.
struct Soft {
  float value = 0.0f, between = 0.0f, target = 0.0f, coeff = 0.0f;
  void set_time(float seconds, float rate) { coeff = kit::time_to_coeff(0.5f * seconds, rate); }
  void snap(float v) { value = between = target = v; }
  float next() {
    between = settle(between, target);
    value = settle(value, between);
    return value;
  }

 private:
  float settle(float from, float to) const {
    const float d = from - to;
    return d < 1.0e-6f && d > -1.0e-6f ? to : to + d * coeff;
  }
};

// Where a finger is. It is told in steps, a hundred or two a second, and goes
// from one to the next in a straight line that takes as long as the last step
// did, so an even hand leaves no stairs behind. One pole rounds the corners.
class Finger {
 public:
  void init(float rate) {
    least_ = static_cast<int>(0.004f * rate);
    most_ = static_cast<int>(0.012f * rate);
    coeff_ = kit::time_to_coeff(0.0015f, rate);
    snap(0.0f);
  }
  void snap(float v) {
    value_ = line_ = target_ = v;
    left_ = 0;
    since_ = most_;
  }
  void to(float v) {
    left_ = kit::clamp_int(since_, least_, most_);
    since_ = 0;
    target_ = v;
    by_ = (v - line_) / static_cast<float>(left_);
  }
  float next() {
    if (since_ < most_) ++since_;
    if (left_ > 0) line_ = --left_ > 0 ? line_ + by_ : target_;
    const float d = value_ - line_;
    value_ = d < 1.0e-6f && d > -1.0e-6f ? line_ : line_ + d * coeff_;
    return value_;
  }
  float value() const { return value_; }

 private:
  int least_ = 1, most_ = 1, left_ = 0, since_ = 0;
  float value_ = 0.0f, line_ = 0.0f, target_ = 0.0f, by_ = 0.0f, coeff_ = 0.0f;
};

// The voltage the pitch stands on. A key puts it on a capacitor through a
// resistor: far shifts take longer than near ones, and it charges a little
// faster than it drains. A bend of the finger is added behind it.
class PitchPath {
 public:
  void init(float rate) {
    rate_ = rate;
    bend_.init(rate);
    held_ = target_ = 0.0f;
    coeff_ = 0.0f;
  }

  // `seconds`: how long an octave takes until it is as good as there. 0 is at once.
  void go(float semitones, float bend, float seconds) {
    if (seconds > 0.0f) {
      held_ += bend_.value() - bend;  // on from where the note is, bent or not
      const float way = semitones > held_ ? 0.88f : 1.15f;
      coeff_ = kit::time_to_coeff(seconds * way * 0.25f, rate_);
    } else {
      held_ = semitones;
    }
    target_ = semitones;
    bend_.snap(bend);
  }
  void bend_to(float semitones) { bend_.to(semitones); }

  float next() {
    const float d = held_ - target_;
    held_ = d < 1.0e-4f && d > -1.0e-4f ? target_ : target_ + d * coeff_;
    return held_ + bend_.next();
  }
  float value() const { return held_ + bend_.value(); }

 private:
  float rate_ = 6000.0f;
  float held_ = 0.0f, target_ = 0.0f, coeff_ = 0.0f;
  Finger bend_;
};

// How hard the key was struck, until the finger says how hard it lies. What is
// between the two when it first does is let go of over a third of a second.
class Touch {
 public:
  void init(float rate) {
    rate_ = rate;
    struck_.set_time(0.012f, rate);
    press_.init(rate);
    owed_coeff_ = kit::time_to_coeff(0.12f, rate);
    feed_coeff_ = kit::time_to_coeff(0.09f, rate);
    struck_.snap(0.7f);
    pressed_ = false;
    owed_ = feed_ = 0.0f;
    value_ = 0.7f;
  }

  // A key: its gain, and its press or -1. `fresh` when nothing sounds yet.
  void take(float gain, float press, bool fresh) {
    pressed_ = press >= 0.0f;
    if (pressed_) {
      press_.snap(press);
      owed_ = fresh ? 0.0f : value_ - press;
      if (fresh) feed_ = 1.0f;
    } else {
      struck_.snap(fresh ? gain : value_);
      struck_.target = gain;
      if (fresh) feed_ = 0.0f;
    }
  }
  void press_to(float press) {
    if (!pressed_) {
      pressed_ = true;
      press_.snap(press);
      owed_ = value_ - press;
    }
    press_.to(press);
  }

  float next() {
    if (pressed_) {
      owed_ = flush_denormal(owed_ * owed_coeff_);
      value_ = kit::clamp(press_.next() + owed_, 0.0f, 1.0f);
      feed_ = 1.0f - (1.0f - feed_) * feed_coeff_;
    } else {
      value_ = struck_.next();
      feed_ = flush_denormal(feed_ * feed_coeff_);
    }
    return value_;
  }
  float value() const { return value_; }
  // How far the finger, and not the stroke, has the note: 0..1.
  float feed() const { return feed_; }

 private:
  float rate_ = 6000.0f;
  Soft struck_;
  Finger press_;
  bool pressed_ = false;
  float owed_ = 0.0f, owed_coeff_ = 0.0f, feed_ = 0.0f, feed_coeff_ = 0.0f, value_ = 0.7f;
};

// What a player's other hand does to a note that lasts: it leaves the start
// alone, then rocks the lever and leans on it, and eases off; and on a note
// that is held for long it leans in and eases off again, never after the same
// time or as far. No two turns of the rocking are of one length or one width.
class Rocking {
 public:
  void init(float rate, uint32_t seed) {
    rate_ = rate;
    rng_.seed(seed);
    lean_coeff_ = kit::time_to_coeff(0.28f, rate);
    phase_ = 0.0f;
    quick_ = wide_ = wide_to_ = 1.0f;
    lean_ = age_ = 0.0f;
    onset_ = 0.0f;
    draw();
  }
  // A new note: joined to the last one, or not.
  void begin(bool joined) {
    age_ = joined ? 0.12f : 0.0f;
    if (!joined) {
      lean_ = 0.0f;
      onset_ = 0.0f;
      phase_ = 0.0f;
    }
    draw();
  }

  // The rocking of this tick, -1 to 1, at about `hz`.
  float next(float hz) {
    age_ += 1.0f / rate_;
    phase_ += hz * quick_ / rate_;
    if (phase_ >= 1.0f) {
      phase_ -= std::floor(phase_);
      quick_ = 1.0f + 0.07f * rng_.bipolar();
      wide_to_ = 1.0f + 0.22f * rng_.bipolar();
    }
    wide_ += (wide_to_ - wide_) * 4.0f / rate_;
    // It comes on over half a second, and a new key takes most of it away.
    const float due = kit::clamp((age_ - starts_) * 1.8f, 0.0f, 1.0f);
    onset_ += (due - onset_) * 14.0f / rate_;
    if (age_ >= turns_) {
      const bool in = leaning_ <= 0.0f;
      leaning_ = in ? (age_ < 1.0f ? 1.0f : 0.35f + 0.5f * rng_.uniform()) : -0.4f - 0.3f * rng_.uniform();
      turns_ += (in ? 0.9f : 1.0f) + 0.9f * rng_.uniform();
      if (in && age_ < 1.0f) turns_ = eases_;
    }
    lean_ = leaning_ + (lean_ - leaning_) * lean_coeff_;
    // The way back is a little quicker than the way there.
    return onset_ * wide_ *
           (kit::SineTable::lookup(phase_) + 0.13f * kit::SineTable::lookup(2.0f * phase_));
  }
  // -0.7..1: leaning into the note, or giving way.
  float lean() const { return lean_; }

 private:
  void draw() {
    starts_ = 0.36f + 0.16f * rng_.uniform();
    eases_ = 1.35f + 0.7f * rng_.uniform();
    leaning_ = 0.0f;
    turns_ = 0.8f * starts_;
  }
  kit::Rng rng_;
  float rate_ = 6000.0f, lean_coeff_ = 0.0f;
  float phase_ = 0.0f, quick_ = 1.0f, wide_ = 1.0f, wide_to_ = 1.0f;
  float age_ = 0.0f, onset_ = 0.0f, lean_ = 0.0f, starts_ = 0.4f, eases_ = 1.6f;
  float leaning_ = 0.0f, turns_ = 0.3f;  // where it leans to now, and until when
};

// Between two joined keys one finger leaves as the other lands: the level dips
// for a moment, more the farther the hand goes.
class Dip {
 public:
  void reset() { left_ = length_ = 0; }
  void begin(float semitones, float random, float rate) {
    const float far = kit::min(semitones < 0.0f ? -semitones : semitones, 14.0f);
    depth_ = 1.0f - kit::db_to_gain(-(0.8f + 0.2f * far) * (0.35f + 1.3f * random));
    length_ = left_ = static_cast<int>((0.045f + 0.003f * far) * rate);
  }
  float next() {
    if (left_ <= 0) return 1.0f;
    const float t = static_cast<float>(left_--) / static_cast<float>(length_);
    return 1.0f - depth_ * (0.5f - 0.5f * kit::SineTable::cos_lookup(t));
  }

 private:
  int left_ = 0, length_ = 0;
  float depth_ = 0.0f;
};

}  // namespace step_line_parts
}  // namespace livemix
