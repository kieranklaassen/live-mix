#pragma once

#include "solo_cello_body.h"
#include "solo_cello_string.h"

namespace livemix {
namespace solo_cello {

enum Stroke { kLong = 0, kShort, kThrown, kTremolo, kPlucked };

inline float smooth_step(float x) {
  x = clamp(x, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}

// What the knobs ask of both hands, worked out once a control step.
struct Asked {
  float press = 0.5f, place = 0.4f, touch = 0.6f, attack = 0.09f, release = 0.4f, swell = 0.35f;
  float speed = 0.14f;         // metres a second at a middling touch
  float among = 1.0f;          // what is left of it when more strings lie under the bow
  float stands = 0.4f;         // `place` with what a finger on the key adds to it
  float stroke_rate = 8.5f;
  float vibrato = 0.45f, vibrato_rate = 5.3f, vibrato_delay = 0.32f, slide = 0.14f;
  float hand = 0.3f;
  float pace = 1.0f;           // seconds from note to note, as the line has gone lately
  // The rosin, for the law of the two edges.
  float grip_drop = 0.6f, soften = 3.0f;
};

// The player's ear for one string. It listens to the wave the string sends to
// the bridge against the pitch that is meant and tells the finger which way to
// lean. A bow that leans in flattens a string, and so does a body that gives
// way; nobody works that out beforehand, one hears it.
class Ear {
 public:
  void reset() {
    re_ = im_ = 0.0f;
    last_re_ = last_im_ = 0.0f;
    phase_re_ = 1.0f;
    phase_im_ = 0.0f;
    heard_ = 0;
  }
  void listen(float hz, float rate) {
    const float w = kTwoPi * hz / rate;
    turn_re_ = std::cos(w);
    turn_im_ = -std::sin(w);
    fade_ = std::exp(-hz / (3.0f * rate));  // about three periods
    const float size = phase_re_ * phase_re_ + phase_im_ * phase_im_;
    const float mend = 1.5f - 0.5f * size;
    phase_re_ *= mend;
    phase_im_ *= mend;
  }
  void take(float x) {
    const float r = phase_re_ * turn_re_ - phase_im_ * turn_im_;
    phase_im_ = phase_re_ * turn_im_ + phase_im_ * turn_re_;
    phase_re_ = r;
    re_ = x * phase_re_ + re_ * fade_;
    im_ = x * phase_im_ + im_ * fade_;
  }
  // Cents the string is over what is meant, over the last `seconds`; false when
  // there is nothing yet to compare with.
  bool judge(float hz, float seconds, float* cents) {
    const float cross = last_re_ * im_ - last_im_ * re_;
    const float dot = last_re_ * re_ + last_im_ * im_;
    const float size = re_ * re_ + im_ * im_;
    const float before = last_re_ * last_re_ + last_im_ * last_im_;
    last_re_ = re_;
    last_im_ = im_;
    ++heard_;
    if (heard_ < 3 || size < 1.0e-12f || before < 0.2f * size || size < 0.2f * before) return false;
    const float turned = std::atan2(cross, dot);
    *cents = 1731.2f * turned / (kTwoPi * seconds * hz);
    return true;
  }
  void settle() {
    re_ = settle_to_zero(re_);
    im_ = settle_to_zero(im_);
  }

 private:
  static float settle_to_zero(float x) { return x < 1.0e-18f && x > -1.0e-18f ? 0.0f : x; }
  float re_ = 0.0f, im_ = 0.0f, last_re_ = 0.0f, last_im_ = 0.0f;
  float phase_re_ = 1.0f, phase_im_ = 0.0f, turn_re_ = 1.0f, turn_im_ = 0.0f, fade_ = 0.99f;
  int heard_ = 0;
};

// The left hand on one string: where the finger is, where it is going, how it
// rolls and what the ear makes it mend. All of it in semitones over the open
// string's own pitch.
class LeftHand {
 public:
  void reset() {
    at_ = from_ = to_ = 0.0f;
    travel_ = 1.0f;
    travel_step_ = 0.0f;
    miss_ = mend_ = 0.0f;
    since_ = 0.0f;
    turn_ = 0.0f;
    rolled_ = 0.0f;
    rate_drift_ = depth_drift_ = 0.0f;
    fall_ = false;
    falls_in_ = 0.009f;
    far_ = wander_ = 0.0f;
    rises_ = true;
    open_ = true;
    bend_ = 0.0f;
  }

  // Puts a finger down for a note of its own.
  void place(float semitones, bool open, float miss) {
    at_ = from_ = to_ = semitones;
    travel_ = 1.0f;
    travel_step_ = 0.0f;
    fall_ = true;
    falls_in_ = 0.009f;
    far_ = 0.0f;
    open_ = open;
    miss_ = open ? 0.0f : miss;
    since_ = 0.0f;
    turn_ = 0.0f;
    rolled_ = 0.0f;
  }

  // Moves the sounding finger. Inside a position the fingers lie ready and one
  // of them just falls; over a longer way the hand travels with the finger still
  // down, and the finger that is meant falls when it is nearly there.
  void move(float semitones, bool open, float miss, float seconds, bool slides, float hand, Rng& rng) {
    const float way = semitones - at_;
    const float far = way < 0.0f ? -way : way;
    const bool inside = far < 4.6f, up = way > 0.0f;
    const float odd = 1.0f + hand * rng.bipolar();
    from_ = at_;
    to_ = semitones;
    open_ = open;
    miss_ = open ? 0.0f : miss;
    // A finger that falls is on the string sooner than one that lifts is off it.
    falls_in_ = (up ? 0.026f : 0.036f) * odd;
    // Inside a position the finger rolls over to the next one; a shift takes the
    // longer the farther it goes, and the hand comes down quicker than it went up.
    const float share = !slides ? 0.0f
                        : inside ? clamp(0.3f + 1.4f * seconds * odd, 0.0f, 1.0f)
                                 : clamp(0.7f + 1.2f * seconds, 0.0f, 1.0f);
    const float takes = inside ? (up ? 0.052f : 0.066f) * (0.5f + 3.6f * seconds) * (0.7f + 0.15f * far)
                               : seconds * (0.7f + 0.11f * min(far, 30.0f)) * (up ? 1.0f : 0.84f);
    if (share * far < 0.2f) {
      at_ = semitones;
      travel_ = 1.0f;
      travel_step_ = 0.0f;
      fall_ = true;
    } else {
      travel_ = 0.0f;
      share_ = share;
      rises_ = up;
      travel_step_ = 1.0f / max(takes * odd, 0.012f);
    }
    far_ = far;
    // The roll dies away on the way and comes back sooner than after a rest.
    since_ = min(since_, 0.12f);
  }

  // One control step of `dt` seconds; `hurry` is how fast the hand is being
  // dragged along, semitones a second, and a hand that travels does not roll. Says where the finger is, in semitones.
  float step(const Asked& ask, float strength, float opened, float hurry, float dt, Rng& rng) {
    since_ += dt;
    if (travel_ < 1.0f) {
      travel_ += travel_step_ * dt;
      if (travel_ >= 1.0f) {
        travel_ = 1.0f;
        at_ = to_;
        if (share_ < 0.985f) fall_ = true;
      } else {
        // Up it gathers speed towards the note, down it leaves at once and settles.
        const float u = rises_ ? travel_ * (0.72f + 0.28f * travel_) : travel_ * (1.32f - 0.32f * travel_);
        at_ = from_ + (to_ - from_) * share_ * smooth_step(u);
      }
    }
    miss_ *= 1.0f - dt / (0.11f + 0.1f * ask.hand);
    // The roll: slow to begin, each turn a little unlike the last.
    const float delay = ask.vibrato_delay * clamp(0.25f + 0.85f * ask.pace, 0.4f, 1.0f);
    const float grown = open_ ? 0.0f : smooth_step((since_ - delay) / (0.22f + 1.3f * delay));
    const float still = 1.0f / (1.0f + 0.12f * hurry * hurry);
    rolled_ += (grown * still - rolled_) * min(1.0f, dt * (still < 0.5f ? 40.0f : 14.0f));
    if (rolled_ > 1.0e-4f && ask.vibrato > 0.0f) {
      const float rate = ask.vibrato_rate * (1.0f + rate_drift_ + 0.08f * (strength - 0.7f)) * (0.86f + 0.14f * rolled_);
      turn_ += rate * dt;
      if (turn_ >= 1.0f) {
        turn_ -= 1.0f;
        rate_drift_ = 0.6f * rate_drift_ + 0.045f * rng.bipolar();
        depth_drift_ = 0.5f * depth_drift_ + 0.16f * rng.bipolar();
      }
      // A hand is never quite where a clean wave would have it.
      wander_ += (rng.bipolar() - wander_) * min(1.0f, dt * 30.0f);
      const float width = 0.66f * ask.vibrato * rolled_ * (1.0f + depth_drift_) * (0.55f + 0.36f * strength) * (0.55f + 0.7f * opened);
      const float sway = SineTable::lookup(turn_);
      // Quicker up than down, and a little more of it under the note than over.
      const float roll = sway + 0.12f * SineTable::lookup(2.0f * turn_);
      bend_ = width * (0.5f * roll - 0.06f + 0.9f * wander_);
    } else {
      bend_ = 0.0f;
      turn_ = 0.0f;
    }
    return at_ + bend_ + miss_;
  }

  // What the ear heard, in cents over the note; `patience` is the share of it
  // that is mended at once.
  void mend(float cents, float patience) { mend_ = clamp(mend_ - cents * patience, -60.0f, 140.0f); }
  float mended() const { return mend_; }
  void expect(float cents) { mend_ = cents; }

  bool take_fall() {
    const bool fall = fall_;
    fall_ = false;
    return fall;
  }
  bool open() const { return open_; }
  bool travelling() const { return travel_ < 1.0f; }
  float travel() const { return travel_; }
  float at() const { return at_; }
  float far() const { return far_; }
  float falls_in() const { return falls_in_; }  // seconds

 private:
  float at_ = 0.0f, from_ = 0.0f, to_ = 0.0f, travel_ = 1.0f, travel_step_ = 0.0f, share_ = 1.0f;
  float miss_ = 0.0f, mend_ = 0.0f, since_ = 0.0f, turn_ = 0.0f, rolled_ = 0.0f, bend_ = 0.0f;
  float rate_drift_ = 0.0f, depth_drift_ = 0.0f;
  float falls_in_ = 0.01f, far_ = 0.0f, wander_ = 0.0f;
  bool fall_ = false, open_ = true, rises_ = true;
};

}  // namespace solo_cello
}  // namespace livemix
