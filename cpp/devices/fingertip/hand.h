#pragma once

// One finger of the hand that plays: where it is, how it gets there and how
// it shakes. Everything is worked out once a chunk.
//
// - A move takes the smoothest path an arm knows, the one of least jerk, leaves
//   quickly and settles slowly, and its time grows with the logarithm of the
//   way. It starts with whatever speed and turn the finger had, so a move that
//   is called off bends into the next one.
// - No two joins of a line are alike. How long one takes depends on the way,
//   on how long the note before was held and on the touch, and then on the hand,
//   which does twice or half of what it did last time. Apart from that, one join
//   is clean, one is light, and one takes a breath: the finger lifts a little,
//   not always at the same moment, and what is left is darker and more air.
// - A finger lands near the place it was sent to, further off after a long
//   way. The ear hears it, and after the time a person needs to answer the
//   finger is moved again by what is wrong.
// - Vibrato is the finger rolled on its tip. It waits until the note stands,
//   grows, and no two turns of it are as wide or as long as each other. A
//   slow roll goes further than a quick one. It takes the pressure and the
//   place on the surface with it, so the tone turns with the pitch.
// - An arm has weight. It speaks lightly, leans into a note that stands, gives
//   way after it has been heard, and takes itself up again on a long one.
// - All of that stands in for a hand that is not there. Where a real finger is
//   felt (Feel), it takes over, axis by axis, from the moment it moves: its
//   place for the made one, with no miss and no made vibrato, its pressure for
//   the key's, its way to the back for the knob's. What a hand sends comes in
//   steps, which are joined to a line and rounded over some milliseconds.

#include "../../kit/kit.h"

namespace livemix {
namespace fingertip {

inline float ease(float x) {
  x = kit::clamp(x, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}
inline float turn_wave(float phase) { return kit::SineTable::lookup(phase); }

// What a real finger last said of itself, for one key.
struct Feel {
  float bend = 0.0f;   // octaves from where it was struck
  float press = 0.0f;  // 0 to 1
  float slide = 0.5f;  // front of the key 0, back 1
  bool bends = false, presses = false, slides = false;
  bool there = false;  // it has told its place on the key: a finger of its own lies there
};

// A value that comes in steps, drawn as the finger went: in a straight line to
// each new one over the time the last one took to come, and that line rounded
// twice by the flesh. Then how far it has taken over from the made one.
struct Sense {
  float asked = 0.0f, line = 0.0f, middle = 0.0f, value = 0.0f, grip = 0.0f;
  float since = 1.0f, gap = kAlone, left = 0.0f;
  void snap(float to, bool real) {
    jump(to);
    grip = real ? 1.0f : 0.0f;
    since = 1.0f;
    gap = kAlone;
  }
  void jump(float to) {
    asked = line = middle = value = to;
    left = 0.0f;
  }
  void step(float to, bool real, float dt, float take_over) {
    since = kit::min(since + dt, 1.0f);
    if (to != asked) {
      // One that comes after a rest is the first of its movement.
      gap = since > 0.05f ? kAlone : gap + (kit::clamp(since, 0.002f, kSlowest) - gap) * 0.4f;
      asked = to;
      left = gap;
      since = 0.0f;
    }
    if (left > dt) {
      line += (asked - line) * dt / left;
      left -= dt;
    } else {
      line = asked;
      left = 0.0f;
    }
    const float k = kit::min(dt / (kFlesh + 0.5f * dt), 1.0f);
    middle += (line - middle) * k;
    value += (middle - value) * k;
    if (std::fabs(value - to) < 1.0e-6f && std::fabs(middle - to) < 1.0e-6f) middle = value = to;
    grip = real ? kit::min(grip + dt / take_over, 1.0f) : kit::max(grip - dt / take_over, 0.0f);
  }
  float made() const { return 1.0f - ease(grip); }  // what is left of the made finger
  static constexpr float kFlesh = 0.0032f;   // seconds, twice
  static constexpr float kAlone = 0.005f;    // seconds for a value with none before it
  static constexpr float kSlowest = 0.018f;  // seconds between two values of the slowest screen
};

class Finger {
 public:
  struct Habits {      // the knobs a finger listens to
    float slide = 0.2f;    // seconds for an octave
    float settle = 0.8f;
    float vibrato = 0.3f;
    float rate = 5.0f;
    float delay = 0.4f;
    float life = 0.3f;
    float swell = 0.5f;
  };

  // A finger that comes down out of the air, `pitch` in octaves.
  void land(float pitch, const Habits& h, uint32_t seed) {
    rng_.seed(seed);
    for (int i = 0; i < 4; ++i) rng_.next_u32();
    wander_.seed(rng_.next_u32());
    lean_.seed(rng_.next_u32());
    off_ = 0.0f;
    const float miss = loose(h) * 0.7f * kit::clamp(rng_.gaussian(), -1.6f, 1.6f) * 6.0f * kCent;
    goal_ = pitch;
    x_ = pitch + miss;
    v_ = a_ = 0.0f;
    at_ = long_ = 0.0f;
    off_ = miss;
    answer_ = 0.09f + 0.06f * rng_.uniform();
    turn_ = 0.0f;
    half_ = 0;
    next_half(h);
    wide_ = next_wide_;
    bending_ = 0.0f;
    last_turn_ = lift_ = lift_to_ = lift_long_ = since_ = 0.0f;
    own_rate_ = 1.0f + 0.12f * h.life * rng_.bipolar();
    own_ = rng_.bipolar();
    bend_.snap(0.0f, false);
    stands_ = 0.0f;
    press_.snap(0.0f, false);
    slide_.snap(0.5f, false);
    waited_ = moving_ = roll_ = tone_ = drift_ = 0.0f;
    weight_ = 1.0f - 0.32f * h.swell;
    heave_ = 0.0f;
    lean_in(h, 0.0f);
    pitch_ = x_;
  }

  // The same finger goes elsewhere, to a key of which `feel` is known. `quick`
  // for one that had not come to rest.
  // `held`: seconds the note before had; `touch`: how hard the new key was struck.
  void go(float pitch, const Feel& feel, const Habits& h, bool quick, float hurry, float held, float touch) {
    // It leaves from where it really is.
    x_ += bend_.value - feel.bend;
    stands_ += feel.bend - bend_.value;
    bend_.jump(feel.bend);
    const float way = std::fabs(pitch - x_);
    // The time to reach a place grows with the log of how far it is, counted
    // in widths of a fingertip.
    const float effort = std::log2(1.0f + 24.0f * way) * (1.0f / 4.644f);
    // Down is let fall and up is climbed, and no two ways take the same time.
    const float climb = pitch > x_ ? 0.9f : 1.12f;
    float turn = kit::min(0.1f + 3.4f * h.life, 1.4f) * kit::clamp(rng_.gaussian(), -1.7f, 1.7f);
    if (turn > 0.7f && last_turn_ > 0.7f) turn = -turn;  // never two long ones in a row
    last_turn_ = turn;
    turn += 0.3f * kit::clamp(std::log2(kit::max(held, 0.05f) * 1.6f), -1.0f, 1.3f) - 0.5f * (touch - 0.6f);
    turn = kit::min(turn, 1.6f - 1.4f * hurry);
    float seconds = quick ? 0.012f : kit::max(h.slide * effort * climb * (1.0f - 0.45f * hurry) * std::exp2(turn), 0.012f);
    // Nor does it sit on the way for long when the notes are short, unless a
    // long way is what was asked for.
    seconds = kit::min(seconds, kit::max(0.33f * kit::max(3.5f * h.slide, 1.0f) * held, 0.03f));
    if (!quick) breathe(h, seconds, effort, hurry);
    const float side = rng_.uniform() < 0.68f ? -1.0f : 1.0f;  // it mostly stops short
    const float miss = quick ? 0.0f : loose(h) * side * (0.5f + 0.5f * rng_.uniform()) * (5.0f + 7.0f * effort) * kCent;
    const float sense = pitch < x_ ? -1.0f : 1.0f;
    goal_ = pitch;
    off_ = feel.bends ? 0.0f : miss * sense;
    move(pitch + off_, seconds);
    answer_ = 0.03f + 0.04f * rng_.uniform();
    lean_in(h, hurry);
  }

  // The same finger comes down on the same key again.
  void again(const Habits& h, float hurry) {
    lean_in(h, hurry);
  }

  // The finger was there before the note was heard: nothing to round.
  void begin_at(const Feel& feel) {
    bend_.snap(feel.bend, feel.bends);
    stands_ = feel.bend;
    press_.snap(feel.press, feel.presses);
    slide_.snap(feel.slide, feel.slides);
  }

  void step(float dt, const Feel& feel, const Habits& h) {
    const float was = bend_.value;
    bend_.step(feel.bend, feel.bends, dt, 0.03f);
    press_.step(feel.press, feel.presses, dt, 0.06f);
    slide_.step(feel.slide, feel.slides, dt, 0.03f);
    // How fast it bends, and for a moment after how fast it did: a hand that
    // shakes stands still twice in every turn.
    bending_ = kit::max(std::fabs(bend_.value - was) / dt, bending_ * (1.0f - kit::min(dt * 5.0f, 1.0f)));
    stands_ += (bend_.value - stands_) * kit::min(dt * 6.0f, 1.0f);
    if (at_ < long_) {
      at_ = kit::min(at_ + dt, long_);
      const float u = at_ / long_, t = at_ * (1.0f + kLeaves * (1.0f - u));
      const float faster = 1.0f + kLeaves * (1.0f - 2.0f * u), slower = -2.0f * kLeaves / long_;
      x_ = ((((c_[5] * t + c_[4]) * t + c_[3]) * t + c_[2]) * t + c_[1]) * t + c_[0];
      v_ = (((5.0f * c_[5] * t + 4.0f * c_[4]) * t + 3.0f * c_[3]) * t + 2.0f * c_[2]) * t + c_[1];
      a_ = ((20.0f * c_[5] * t + 12.0f * c_[4]) * t + 6.0f * c_[3]) * t + 2.0f * c_[2];
      a_ = a_ * faster * faster + v_ * slower;
      v_ *= faster;
      if (at_ >= long_) v_ = a_ = 0.0f;
    } else {
      if (feel.bends && x_ != goal_) {
        // A real finger is where it says it is.
        move(goal_, 0.03f);
        off_ = 0.0f;
      } else if (off_ != 0.0f && !feel.bends) {
        answer_ -= dt;
        if (answer_ <= 0.0f && h.settle > 0.0f) {
          const float left = off_ * (1.0f - h.settle);
          move(goal_ + left, 0.2f - 0.12f * h.settle);
          off_ = 0.0f;
        }
      }
    }
    const float going = kit::min(std::fabs(v_) * 0.6f, 1.0f);  // octaves a second
    moving_ += (going - moving_) * kit::min(dt * 40.0f, 1.0f);

    // The breath of a join.
    if (since_ < lift_long_) {
      since_ += dt;
      const float x = kit::clamp(since_ / lift_long_, 0.0f, 1.0f);
      // Down in a third of the time, and back in the rest.
      const float hump = ease(x < 0.35f ? x * (1.0f / 0.35f) : (1.0f - x) * (1.0f / 0.65f));
      lift_ += (hump * lift_to_ - lift_) * kit::min(dt * 250.0f, 1.0f);
    } else {
      lift_ *= 1.0f - kit::min(dt * 60.0f, 1.0f);
      if (lift_ < 1.0e-4f) lift_ = 0.0f;
    }

    // The arm: a weight on a spring that is let go and taken up again.
    until_ -= dt;
    if (until_ <= 0.0f) {
      giving_ = !giving_;
      if (giving_) {
        to_ = 1.0f - h.swell * (0.44f + 0.2f * rng_.uniform());
        until_ = 1.7f + 1.5f * rng_.uniform();
        stiff_ = 1.0f / (0.55f + 0.35f * rng_.uniform());
      } else {
        to_ = 1.0f + h.swell * (0.02f + 0.24f * rng_.uniform());
        until_ = 1.1f + 1.3f * rng_.uniform();
        stiff_ = 1.0f / (0.42f + 0.3f * rng_.uniform());
      }
    }
    heave_ += ((to_ - weight_) * stiff_ - 2.0f * heave_) * kit::min(stiff_ * dt, 0.5f);
    weight_ += heave_ * kit::min(stiff_ * dt, 0.5f);

    // The roll.
    // A hand that shakes goes on shaking over a join.
    waited_ = kit::min(waited_ + dt * (1.0f - moving_), 60.0f);
    const float grown = ease((waited_ - h.delay * wait_) / (0.35f + 0.5f * h.delay));
    turn_ += h.rate * own_rate_ * pace_ * dt;
    if (turn_ >= 1.0f) turn_ -= 1.0f;
    const int half = turn_ < 0.5f ? 0 : 1;
    if (half != half_) {
      half_ = half;
      next_half(h);
    }
    wide_ += (next_wide_ - wide_) * kit::min(dt * 5.0f * h.rate, 1.0f);
    const float amount = h.vibrato * grown * wide_ * kit::max(0.3f + 0.7f * weight_, 0.2f);
    // Skewed: a finger rolls out faster than it comes back.
    roll_ = amount * turn_wave(turn_ + 0.045f * turn_wave(turn_));
    tone_ = amount * turn_wave(turn_ + 0.09f);
    // As far as a finger gets in the time it has.
    const float reach = kit::min(std::pow(5.0f / h.rate, 0.8f), 2.6f);
    drift_ = h.life * h.life * wander_.next(1) * 14.0f + h.life * lean_.next(1) * 2.0f;
    const float made = bend_.made();
    roll_ *= made;
    tone_ *= made;
    drift_ *= made;
    pitch_ = x_ + bend_.value + (roll_ * reach * 58.0f + drift_) * kCent;
  }
  // The two slow wanderings are told how long a chunk is.
  void pace(float chunk_rate) {
    wander_.set_rate(0.31f * (1.0f + 0.3f * own_), chunk_rate);
    lean_.set_rate(0.83f * (1.0f - 0.3f * own_), chunk_rate);
  }

  float pitch() const { return pitch_; }        // octaves, with everything
  float goal() const { return goal_; }
  float place() const { return x_ + stands_; }  // where it stands, without its shaking
  float where() const { return goal_ + bend_.asked; }  // where it is going, a real one with its bend
  bool straight() const { return std::fabs(bend_.value) < 2.0e-4f; }
  float weight() const { return weight_; }      // of the arm, 1 in the middle
  float lift() const { return lift_; }          // how far a join takes it off, 0 to 1
  float moving() const { return moving_; }      // 0 at rest, 1 in full slide
  float roll() const { return roll_; }          // -1 to 1 at the most
  float tone() const { return tone_; }          // the roll as the tone takes it
  float drift() const { return drift_; }        // cents
  float own() const { return own_; }            // what this finger is like, -1 to 1
  float chance() { return rng_.uniform(); }
  bool resting() const { return at_ >= long_; }
  float bending() const { return bending_; }    // octaves a second, by a real finger
  const Sense& press() const { return press_; }
  const Sense& slide() const { return slide_; }

 private:
  static constexpr float kCent = 1.0f / 1200.0f;
  static constexpr float kLeaves = 0.55f;  // over how much sooner than halfway in time a move is halfway there

  static float loose(const Habits& h) { return kit::min(h.life * 4.0f, 1.0f) * (0.8f + 0.7f * h.life); }

  // A note begins under the arm: how far it leans in and how soon it is there.
  void lean_in(const Habits& h, float hurry) {
    giving_ = false;
    to_ = 1.0f + h.swell * (0.12f + 0.38f * rng_.uniform()) * (1.0f - 0.5f * hurry);
    until_ = 0.35f + 0.8f * rng_.uniform();
    stiff_ = 1.0f / (0.1f + 0.2f * rng_.uniform());
  }

  // How a join is made, whatever time it takes: cleanly, lightly, or with a breath.
  void breathe(const Habits& h, float seconds, float effort, float hurry) {
    const float kind = rng_.uniform(), much = rng_.uniform(), loosely = kit::min(3.3f * h.life, 1.2f);
    float depth = kind < 0.15f ? 0.0f : kind < 0.5f ? 0.05f + 0.15f * much : 0.26f + 0.3f * much;
    depth = kit::lerp(0.14f, depth, kit::min(loosely, 1.0f)) * (0.85f + 0.3f * effort);
    lift_to_ = kit::min(0.92f * depth * (1.0f - 0.6f * hurry), 0.7f);
    lift_long_ = 0.5f * seconds + 0.05f + (0.03f + 0.07f * rng_.uniform()) * kit::max(loosely, 0.3f);
    since_ = 0.0f;
  }

  void next_half(const Habits& h) {
    const float uneven = 0.12f + 0.5f * h.life;
    next_wide_ = 1.0f + uneven * rng_.bipolar();
    pace_ = 1.0f + 0.4f * uneven * rng_.bipolar();
    wait_ = 1.0f;
  }

  // The path of least jerk from where the finger is, as fast as it goes, to a
  // standstill at `to`.
  void move(float to, float seconds) {
    const float t = kit::max(seconds, 0.004f);
    const float d = to - x_;
    // The path is run through quickly at first and slowly at the end.
    const float faster = 1.0f / (1.0f + kLeaves);
    v_ *= faster;
    a_ = (a_ + v_ * 2.0f * kLeaves / t) * faster * faster;
    c_[0] = x_;
    c_[1] = v_;
    c_[2] = 0.5f * a_;
    const float t2 = t * t, t3 = t2 * t;
    c_[3] = (20.0f * d - 12.0f * v_ * t - 3.0f * a_ * t2) / (2.0f * t3);
    c_[4] = (-30.0f * d + 16.0f * v_ * t + 3.0f * a_ * t2) / (2.0f * t3 * t);
    c_[5] = (12.0f * d - 6.0f * v_ * t - a_ * t2) / (2.0f * t3 * t2);
    at_ = 0.0f;
    long_ = t;
  }

  kit::Rng rng_;
  kit::Drift wander_, lean_;
  float goal_ = 0.0f, x_ = 0.0f, v_ = 0.0f, a_ = 0.0f, c_[6] = {}, at_ = 0.0f, long_ = 0.0f;
  float off_ = 0.0f, answer_ = 0.0f, waited_ = 0.0f, wait_ = 1.0f, moving_ = 0.0f, bending_ = 0.0f, stands_ = 0.0f;
  float turn_ = 0.0f, own_rate_ = 1.0f, own_ = 0.0f, pace_ = 1.0f, wide_ = 1.0f, next_wide_ = 1.0f;
  float roll_ = 0.0f, tone_ = 0.0f, drift_ = 0.0f, pitch_ = 0.0f;
  float weight_ = 1.0f, heave_ = 0.0f, to_ = 1.0f, until_ = 0.0f, stiff_ = 4.0f;
  bool giving_ = false;
  float last_turn_ = 0.0f, lift_ = 0.0f, lift_to_ = 0.0f, lift_long_ = 0.0f, since_ = 0.0f;
  Sense bend_, press_, slide_;
  int half_ = 0;
};

// The ear that listens to one voice against the note that was meant. Reeds,
// jets and bows pull a note away from where the pipe or the string is cut; a
// player hears it and gives way by as much. A tone at the note's own pitch
// turns beside the voice, and what the voice turns against it is the error.
class Ear {
 public:
  void begin() {
    re_ = 1.0f;
    im_ = 0.0f;
    a_re_ = a_im_ = b_re_ = b_im_ = last_re_ = last_im_ = 0.0f;
    trim_ = 0.0f;
    heard_ = 0;
  }
  // Octaves to add to what the pipe or the string is cut to.
  float trim() const { return trim_; }

  void listen(const float* x, int n, float hz, float sr) {
    const float w = kit::min(kit::kTwoPi * hz / sr, 1.5f);
    const float t = std::tan(0.5f * w), over = 1.0f / (1.0f + t * t);
    const float c = (1.0f - t * t) * over, s = 2.0f * t * over;
    const float k = 1.0f - std::exp(-0.13f * w);
    float re = re_, im = im_, ar = a_re_, ai = a_im_, br = b_re_, bi = b_im_;
    for (int i = 0; i < n; ++i) {
      const float next = re * c - im * s;
      im = re * s + im * c;
      re = next;
      ar += (x[i] * re - ar) * k;
      ai -= (x[i] * im + ai) * k;
      br += (ar - br) * k;
      bi += (ai - bi) * k;
    }
    re_ = re;
    im_ = im;
    a_re_ = ar;
    a_im_ = ai;
    b_re_ = br;
    b_im_ = bi;
  }

  // Once a chunk. `sure` from 0 to 1: how much of a tone there is to judge.
  void correct(float hz, float dt, float sure) {
    const float size = 1.0f / std::sqrt(kit::max(re_ * re_ + im_ * im_, 1.0e-6f));
    re_ *= size;
    im_ *= size;
    a_re_ = flush_denormal(a_re_);
    a_im_ = flush_denormal(a_im_);
    b_re_ = flush_denormal(b_re_);
    b_im_ = flush_denormal(b_im_);
    const float power = b_re_ * b_re_ + b_im_ * b_im_;
    if (power > 1.0e-9f && sure > 0.0f) {
      ++heard_;
      if (heard_ > 3) {
        const float cross = b_im_ * last_re_ - b_re_ * last_im_, dot = b_re_ * last_re_ + b_im_ * last_im_;
        const float turned = std::atan2(cross, dot) / (kit::kTwoPi * dt);  // hertz
        const float wrong = kit::clamp(turned / hz * 1.4427f, -0.06f, 0.06f);
        const float slow = kit::max(0.055f, 9.0f / hz);
        trim_ = kit::clamp(trim_ - wrong * sure * dt / slow, -0.12f, 0.12f);
      }
    } else {
      heard_ = 0;
    }
    last_re_ = b_re_;
    last_im_ = b_im_;
  }

 private:
  float re_ = 1.0f, im_ = 0.0f, a_re_ = 0.0f, a_im_ = 0.0f, b_re_ = 0.0f, b_im_ = 0.0f, last_re_ = 0.0f, last_im_ = 0.0f;
  float trim_ = 0.0f;
  int heard_ = 0;
};

}  // namespace fingertip
}  // namespace livemix
