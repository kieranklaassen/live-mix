#pragma once

// The two hands of Ribbon.
//
// One hand slides a finger along the ribbon. An arm that moves by itself from
// one place to another does it along the path with the least jerk: slow, fast,
// slow, a polynomial of the fifth degree. Reach is that path, begun from
// wherever the arm is and however fast it is moving, so a new key in the middle
// of a slide bends the path and does not break it. An arm has weight, so on its
// way up it sets off slowly and makes the time good later; on its way down it
// lets itself fall and lands softly.
//
// A long way takes longer than a short one, but not in proportion: a hand that
// has far to go goes faster. It also goes faster under a hard touch and in the
// middle of quick notes, and never twice alike.
//
// An arm that is quick misses. It lands mostly a little past its note, now and
// then short of it, the ear hears it, and a second, smaller path brings it
// home. Then the finger begins to roll for vibrato: late, wider by and by, with
// the swell of the other hand, no two turns of one size or one speed.
//
// The other hand presses a key that is all the loudness there is. ExpressionKey
// follows it through three equal lags, so that nothing begins or ends with an
// edge, and the level is the square of the pressure, as in a bag of powder that
// conducts the better the harder it is pressed. How hard is the touch of the
// key, each finger's own (Force), until the player's finger presses by itself:
// then it is what that finger does, as fast as it does it. Phrase is what the
// other hand does by itself with a line: it speaks, grows into a long note,
// gives way, and eases off while the finger is on its way.

#include "../../kit/kit.h"

namespace livemix {
namespace ribbon {

// A path of least jerk from where it is now to a place, in a given time.
class Reach {
 public:
  void snap(double place) {
    c_[0] = place;
    for (int i = 1; i < 6; ++i) c_[i] = 0.0;
    place_ = goal_ = place;
    speed_ = push_ = lag_ = 0.0;
    time_ = length_ = 0.0;
  }

  // To `goal` in `seconds`, taking the speed and the push it has along.
  // `weight` sets off slowly and hurries later, up to 10; less than none the
  // other way round.
  void go(double goal, double seconds, double weight = 0.0) {
    const double t = seconds < 1.0e-3 ? 1.0e-3 : seconds;
    const double way = goal - place_;
    const double v = speed_ * t, a = push_ * t * t;
    c_[0] = place_;
    c_[1] = v;
    c_[2] = 0.5 * a;
    c_[3] = 10.0 * way - 6.0 * v - 1.5 * a;
    c_[4] = -15.0 * way + 8.0 * v + 1.5 * a;
    c_[5] = 6.0 * way - 3.0 * v - 0.5 * a;
    // Nothing of this is felt at either end, in place, speed or push.
    lag_ = weight * way;
    goal_ = goal;
    time_ = 0.0;
    length_ = t;
  }

  // The whole path, as far as it is still to go, by so much further on.
  void shift(double by) {
    c_[0] += by;
    place_ += by;
    goal_ += by;
  }

  void advance(double seconds) {
    if (!moving()) return;
    time_ += seconds;
    if (time_ >= length_) {
      snap(goal_);
      return;
    }
    const double u = time_ / length_, rate = 1.0 / length_;
    place_ = c_[0] + u * (c_[1] + u * (c_[2] + u * (c_[3] + u * (c_[4] + u * c_[5]))));
    speed_ = rate * (c_[1] + u * (2.0 * c_[2] + u * (3.0 * c_[3] + u * (4.0 * c_[4] + u * 5.0 * c_[5]))));
    push_ = rate * rate * (2.0 * c_[2] + u * (6.0 * c_[3] + u * (12.0 * c_[4] + u * 20.0 * c_[5])));
    const double w = u * (1.0 - u), turn = 1.0 - 2.0 * u;
    place_ -= lag_ * w * w * w;
    speed_ -= rate * lag_ * 3.0 * w * w * turn;
    push_ -= rate * rate * lag_ * 6.0 * w * (turn * turn - w);
  }

  bool moving() const { return time_ < length_; }
  double place() const { return place_; }
  double speed() const { return speed_; }
  double goal() const { return goal_; }

 private:
  double c_[6] = {};
  double lag_ = 0.0;
  double place_ = 0.0, speed_ = 0.0, push_ = 0.0, goal_ = 0.0;
  double time_ = 0.0, length_ = 0.0;
};

// How long an arm takes for `octaves` when it takes `glide` for one: a semitone
// takes a quarter of that, a fifth three quarters, ten octaves three times.
inline double reach_seconds(double octaves, double glide) {
  const double way = octaves < 0.0 ? -octaves : octaves;
  return glide * std::pow(way, way < 1.0 ? 0.56 : 0.48);
}

// What a player's own finger sends, two short lags behind it: no step of it is
// heard as one.
struct Follow {
  double near = 0.0, value = 0.0, target = 0.0;

  void snap(double to) { near = value = target = to; }
  void advance(double step) {
    near += (target - near) * step;
    value += (near - value) * step;
    const double left = (value > target ? value - target : target - value) + (near > target ? near - target : target - near);
    if (left < 1.0e-7) near = value = target;
  }
};

// One finger on the ribbon. Places are the base-two logarithm of a frequency.
// The hand of this instrument takes it from note to note, and a player's
// finger that moves on its key takes it from there along the ribbon, as far as
// that goes.
class Finger {
 public:
  static constexpr double kHopSeconds = 0.009;

  void reset() {
    reach_.snap(8.0);
    note_ = 8.0;
    error_ = 0.0;
    wait_ = 0.0;
    correcting_ = false;
    rest_ = 0.0;
    bend_.snap(0.0);
    began_ = 0.0;
    pace_ = 0.0;
  }

  // The player's finger is `octaves` from where the key was struck.
  void bend(double octaves) {
    const double to = octaves - began_;
    const double by = to - bend_.target;
    // Whoever moves the finger needs no vibrato of ours.
    if (by > 0.0015 || by < -0.0015) rest_ = 0.0;
    bend_.target = to;
  }
  // A key that is bent already when the finger comes to it.
  void come_bent(double octaves) { began_ = octaves; }
  bool bent() const { return bend_.target > 0.02 || bend_.target < -0.02; }

  // Set down on a note while nothing is heard: a little beside it.
  void place(double note, double settle, kit::Rng& rng) {
    begin(note);
    bend_.snap(0.0);
    error_ = (1.0 - settle) * 15.0 / 1200.0 * rng.bipolar();
    reach_.snap(note + error_);
    after_landing(settle);
    rest_ = 0.0;
  }

  // Over to a note within a few milliseconds: another finger of a chord, or a
  // key struck while the last one is dying away.
  void hop(double note, double settle, kit::Rng& rng) {
    begin(note);
    error_ = (1.0 - settle) * 15.0 / 1200.0 * rng.bipolar();
    reach_.go(note + error_, kHopSeconds);
    pace_ = 0.0;
    after_landing(settle);
    rest_ = 0.0;
  }

  // Along the ribbon, mostly past the note by a hair. `life` is how much one
  // slide differs from the next.
  void slide(double note, double glide, double settle, double life, kit::Rng& rng) {
    begin(note);
    const double way = note - reach_.place();
    const double far = way < 0.0 ? -way : way;
    const double miss = (4.0 + 34.0 * std::sqrt(far > 1.0 ? 1.0 : far)) * (life > 0.0 ? 1.0 - life * (0.85 - 1.5 * rng.uniform()) : 1.0);
    error_ = (way < 0.0 ? -1.0 : 1.0) * (1.0 - settle) * miss / 1200.0;
    double seconds = reach_seconds(way, glide) * (1.0 + 0.2 * life * rng.bipolar());
    if (seconds < kHopSeconds) seconds = kHopSeconds;
    // Up the arm has its own weight to lift, down it falls.
    const double weight = life * ((way > 0.0 ? 6.0 : -3.0) + 2.5 * rng.bipolar());
    reach_.go(note + error_, seconds, reach_.moving() ? 0.3 * weight : weight);
    pace_ = far > 1.0e-4 ? seconds / (1.875 * far) : 0.0;
    after_landing(settle);
    rest_ = 0.0;
  }

  void advance(double seconds, double settle, double follow) {
    bend_.advance(follow);
    reach_.advance(seconds);
    if (reach_.moving() && !correcting_) return;
    pace_ = 0.0;
    rest_ += seconds;
    if (error_ == 0.0 || correcting_) return;
    // The ear takes a moment to hear that it is off. Under a quarter of
    // Settle the hand gives up before it is home, and at none it stays.
    wait_ -= seconds;
    if (wait_ > 0.0) return;
    const double t = settle >= 0.25 ? 1.0 : settle * 4.0;
    const double kept = 1.0 - t * t * (3.0 - 2.0 * t);
    reach_.go(note_ + error_ * kept, 0.62 - 0.5 * settle);
    correcting_ = true;
  }

  double place() const { return reach_.place() + bend_.value; }
  double note() const { return note_; }
  double speed() const { return reach_.speed(); }
  // How much of its fastest it has in a slide, about 0 to 1.
  double haste() const {
    const double part = pace_ * (reach_.speed() < 0.0 ? -reach_.speed() : reach_.speed());
    return part > 1.2 ? 1.2 : part;
  }
  // Seconds since the finger came to its note.
  double rest() const { return rest_; }

 private:
  // What the finger was bent by belongs to the place it leaves.
  void begin(double note) {
    note_ = note;
    reach_.shift(bend_.value);
    bend_.near -= bend_.value;
    bend_.value = bend_.target = 0.0;
    began_ = 0.0;
  }
  void after_landing(double settle) {
    correcting_ = false;
    wait_ = 0.17 - 0.13 * settle;
  }

  Reach reach_;
  Follow bend_;
  double began_ = 0.0;
  double note_ = 8.0, error_ = 0.0, wait_ = 0.0, rest_ = 0.0;
  double pace_ = 0.0;
  bool correcting_ = false;
};

// What the finger does where it stands: it rolls, it trembles, it wanders.
class Restlessness {
 public:
  void reset(float tick_seconds, uint32_t seed) {
    rng_.seed(0x51BB0311u + seed);
    wander_.seed(0x51BB0312u + seed);
    wander_.set_rate(0.21f, 1.0f / tick_seconds);
    tick_ = tick_seconds;
    phase_ = 0.0f;
    size_ = next_size_ = 1.0f;
    speed_ = 1.0f;
    depth_ = 0.0f;
    late_ = 0.0f;
    keen_ = pulse_ = 1.0f;
    // Tremor is noise in a band three hertz wide about eight.
    const float radius = std::exp(-kit::kPi * 3.0f * tick_seconds);
    turn_re_ = radius * std::cos(kit::kTwoPi * 8.2f * tick_seconds);
    turn_im_ = radius * std::sin(kit::kTwoPi * 8.2f * tick_seconds);
    shake_gain_ = std::sqrt(1.0f - radius * radius);
    shake_re_ = shake_im_ = 0.0f;
    // The tremor is there before the first note is.
    for (int i = 0; i < 600; ++i) shake();
  }

  // `rest`: seconds since the finger came to rest, none while it moves. `swell`:
  // how far the other hand has grown into the note, about -1 to 1. `life`: how
  // much one note differs from the next.
  void advance(float rest, float rate, float swell, float life) {
    // First a little, then, if the note goes on, all of it.
    const float t = kit::clamp((rest - 0.24f - late_) * (1.0f / 0.7f), 0.0f, 1.0f);
    const float u = kit::clamp((rest - 0.7f - late_) * (1.0f / 1.5f), 0.0f, 1.0f);
    const float wanted = keen_ * (0.55f * t * t * (3.0f - 2.0f * t) + 0.45f * u * u * (3.0f - 2.0f * u)) * (1.0f + 0.3f * swell);
    // It comes slowly and stops at once when the arm leaves.
    depth_ += (wanted - depth_) * (wanted < depth_ ? kit::min(1.0f, tick_ * 28.0f) : 1.0f);
    if (depth_ < 1.0e-4f) {
      depth_ = 0.0f;
      phase_ = 0.0f;
      size_ = next_size_ = 1.0f;
      if (rest <= 0.0f) {
        // How soon, how wide and how fast it will be on this note.
        late_ = 0.28f * life * rng_.uniform();
        keen_ = 1.0f + 0.22f * life * rng_.bipolar();
        pulse_ = 1.0f + 0.08f * life * rng_.bipolar();
      }
    } else {
      phase_ += rate * speed_ * pulse_ * (0.84f + 0.16f * depth_) * tick_;
      if (phase_ >= 1.0f) {
        phase_ -= 1.0f;
        size_ = next_size_;
        next_size_ = 1.0f + 0.3f * rng_.bipolar();
        speed_ = 1.0f + 0.11f * rng_.bipolar();
      }
    }
    // A fingertip is round, so it rolls a little further one way than the other.
    const float s = kit::SineTable::lookup(phase_);
    const float c = kit::SineTable::cos_lookup(phase_);
    roll_ = depth_ * kit::lerp(size_, next_size_, phase_) * (s + 0.1f * (1.0f - 2.0f * s * s));
    lean_ = depth_ * c;
    shake();
    drift_ = wander_.next();
  }

  float roll() const { return roll_; }      // where the vibrato is, about -1 to 1
  float lean() const { return lean_; }      // how the roll presses, a quarter turn from it
  float tremor() const { return shake_re_; }  // unit variance or so
  float other() const { return shake_im_; }   // the same shake, felt in the other hand
  float drift() const { return drift_; }    // slow, about -1 to 1

 private:
  void shake() {
    const float re = shake_re_ * turn_re_ - shake_im_ * turn_im_ + shake_gain_ * rng_.gaussian();
    shake_im_ = shake_re_ * turn_im_ + shake_im_ * turn_re_;
    shake_re_ = re;
  }

  kit::Rng rng_;
  kit::Drift wander_;
  float tick_ = 1.0f / 3000.0f;
  float phase_ = 0.0f, size_ = 1.0f, next_size_ = 1.0f, speed_ = 1.0f, depth_ = 0.0f;
  float late_ = 0.0f, keen_ = 1.0f, pulse_ = 1.0f;
  float turn_re_ = 0.0f, turn_im_ = 0.0f, shake_re_ = 0.0f, shake_im_ = 0.0f, shake_gain_ = 0.0f;
  float roll_ = 0.0f, lean_ = 0.0f, drift_ = 0.0f;
};

// How hard a finger's note is pressed.
struct Force {
  float lag[3] = {};
  float target = 0.0f, step = 1.0f;
  bool fed = false;  // the player's own finger presses

  void snap(float to) {
    lag[0] = lag[1] = lag[2] = target = to;
    fed = false;
  }
  // `slow` is the pace of the other hand's key, `quick` that of a finger.
  void advance(float slow, float quick) {
    step += ((fed ? quick : slow) - step) * 0.1f;
    lag[0] += (target - lag[0]) * step;
    lag[1] += (lag[0] - lag[1]) * step;
    lag[2] += (lag[1] - lag[2]) * step;
  }
  float value() const { return lag[2]; }

  static float of_touch(float gain) { return 0.28f + 0.72f * gain; }
  // A finger that only just lies on the key is all but unheard.
  static float of_press(float press) { return 0.08f + 0.92f * std::pow(press, 0.85f); }
};

// What the other hand does with a line of its own accord, in dB of level. Every
// note begins below where it will be, grows for about a second, and gives way
// while it is held on. A new note begins between where the last one had got to
// and the bottom, so a line of quick notes stays together and a slow one
// breathes. While the finger is on its way the hand eases off, more for a far
// note than for a near one.
class Phrase {
 public:
  void reset() {
    time_ = 0.0f;
    from_ = kLow;
    top_ = 0.0f;
    grows_ = 1.0f;
    speaks_ = 0.0f;
    depth_ = 0.0f;
    arc_ = kLow;
    near_ = level_ = kLow;
    fed_ = 0.0f;
  }

  // A note begins, `way` octaves from the last, with this touch.
  void begin(bool silent, float touch, float way, kit::Rng& rng) {
    from_ = silent ? kLow + 1.2f * rng.bipolar() : 0.45f * arc_ + 0.55f * kLow + 0.6f * rng.bipolar();
    top_ = 1.8f + 0.9f * rng.bipolar();
    // A soft note takes its time.
    grows_ = (1.35f - 0.6f * touch) * (1.0f + 0.25f * rng.bipolar());
    speaks_ = (silent ? 3.0f : 1.4f) * touch * touch;
    const float far = way < 0.0f ? -way : way;
    depth_ = (1.6f + 4.2f * std::sqrt(kit::min(far, 1.5f))) * (way < 0.0f ? 1.15f : 0.85f) * (1.0f + 0.25f * rng.bipolar());
    time_ = 0.0f;
    if (silent) near_ = level_ = arc_ = from_ + speaks_;
  }

  // Once a tick. `fed`: the player's own finger presses, and no hand of ours.
  void advance(float seconds, float haste, bool fed) {
    time_ += seconds;
    const float t = kit::min(time_ / grows_, 1.0f);
    float arc = from_ + (top_ - from_) * t * t * (3.0f - 2.0f * t);
    const float held = time_ - 1.25f * grows_;
    if (held > 0.0f) arc -= (top_ - kGivesTo) * (held * held / (held * held + 1.7f));
    arc_ = arc;
    fed_ += ((fed ? 1.0f : 0.0f) - fed_) * kit::min(1.0f, seconds * 30.0f);
    const float wanted = arc + speaks_ * std::exp(-time_ * 9.0f) - depth_ * haste;
    const float step = kit::min(1.0f, seconds * 70.0f);
    near_ += (wanted - near_) * step;
    level_ += (near_ - level_) * step;
  }

  float level() const { return level_ * (1.0f - fed_); }
  // How far it has grown into the note, about -1 to 1.
  float swell() const { return (1.0f - fed_) * kit::clamp((arc_ + 1.0f) * 0.38f, -1.0f, 1.0f); }

 private:
  static constexpr float kLow = -4.6f;      // where a note begins
  static constexpr float kGivesTo = -3.6f;  // where a long one goes

  float time_ = 0.0f, from_ = kLow, top_ = 0.0f, grows_ = 1.0f, speaks_ = 0.0f, depth_ = 0.0f;
  float arc_ = kLow, near_ = kLow, level_ = kLow, fed_ = 0.0f;
};

// The key under the other hand: how far it is down, 0 to 1.
class ExpressionKey {
 public:
  void reset(float sample_rate) {
    sample_rate_ = sample_rate;
    for (float& lag : lag_) lag = 0.0f;
    target_ = 0.0f;
    pace_ = kit::time_to_coeff(0.004f, sample_rate);
    rise_ = fall_ = step_ = 0.01f;
    dip_left_ = 0;
    dip_length_ = 1;
    dip_depth_ = 0.0f;
    pressing_ = false;
  }

  // Rise is the time to nine tenths of the way down, fall the time to 60 dB down.
  void set_times(float rise, float fall) {
    rise_ = 1.0f - std::exp(-5.32f / (rise * sample_rate_));
    fall_ = 1.0f - std::exp(-6.9f / (fall * sample_rate_));
  }

  void press() {
    if (lag_[2] <= 0.0f) step_ = rise_;
    target_ = 1.0f;
    pressing_ = true;
  }
  void lift() {
    target_ = 0.0f;
    pressing_ = false;
  }

  // A key pressed again while it still sounds: the hand comes up for it.
  void dip(float depth) {
    if (dip_left_ > 0) return;
    dip_length_ = static_cast<int>(0.075f * sample_rate_);
    dip_left_ = dip_length_;
    dip_depth_ = depth;
  }

  // One sample.
  float next() {
    const float wanted = pressing_ ? rise_ : fall_;
    step_ = wanted + (step_ - wanted) * pace_;
    lag_[0] += (target_ - lag_[0]) * step_;
    lag_[1] += (lag_[0] - lag_[1]) * step_;
    lag_[2] += (lag_[1] - lag_[2]) * step_;
    if (!pressing_ && lag_[2] < kNothing) {
      lag_[0] = lag_[1] = lag_[2] = 0.0f;
      dip_left_ = 0;
      return 0.0f;
    }
    if (dip_left_ == 0) return lag_[2];
    const float at = 1.0f - static_cast<float>(--dip_left_) / static_cast<float>(dip_length_);
    return lag_[2] * (1.0f - dip_depth_ * (0.5f - 0.5f * kit::SineTable::cos_lookup(at)));
  }

  float now() const { return lag_[2]; }
  bool sounding() const { return pressing_ || lag_[2] > 0.0f; }

 private:
  static constexpr float kNothing = 2.0e-4f;  // its square is 148 dB down

  float sample_rate_ = 48000.0f;
  float lag_[3] = {};
  float target_ = 0.0f, rise_ = 0.01f, fall_ = 0.01f, step_ = 0.01f, pace_ = 0.0f;
  float dip_depth_ = 0.0f;
  int dip_left_ = 0, dip_length_ = 1;
  bool pressing_ = false;
};

}  // namespace ribbon
}  // namespace livemix
