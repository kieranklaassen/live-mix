#pragma once

#include "body.h"
#include "phrase.h"
#include "string.h"

namespace livemix {
namespace bowed {

enum Stroke { kLong = 0, kShort, kThrown, kTremolo, kPlucked };

inline float smooth_step(float x) {
  x = clamp(x, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}

// What the knobs ask of both hands, worked out once a control step.
struct Asked {
  const Instrument* is = nullptr;
  float press = 0.5f, place = 0.4f, touch = 0.6f, attack = 0.09f, release = 0.4f, swell = 0.35f;
  float speed = 0.14f;         // metres a second at a middling touch
  float among = 1.0f;          // what is left of it when more strings lie under the bow
  float stands = 0.4f;         // `place` with what a finger on the key adds to it
  float stroke_rate = 8.5f;
  float vibrato = 0.45f, vibrato_rate = 5.3f, vibrato_delay = 0.32f, slide = 0.35f;
  float hand = 0.3f;
  float pace = 1.0f;           // seconds from note to note, as the line has gone lately
  float tension = 0.0f;        // where the line is: 1 at its goal, -1 where it has let go
  // The rosin, for the law of the two edges.
  float grip_drop = 0.6f, soften = 3.0f, patchy = 0.07f;  // patchy: how unevenly it lies on the hair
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

// How one note goes over into the next. No player does it twice the same way, so
// each time the kind, the time, the breath of the bow and the weight of the new
// note are drawn anew, apart from one another. The figures are those of players:
// a finger's way takes some 17 thousandths in the middle and a slide one hears
// comes at one step in five; one join in six is clean, half of them breathe.
struct Join {
  float seconds = 0.045f;  // the finger's whole way
  float wait = 0.01f;      // before it sets out; the edge of the sound goes first
  bool sings = false;      // a slide that is meant to be heard
  bool falls = false;      // no way at all: the next finger is there already
  float dip = 0.0f;        // dB the bow gives, and where that is deepest
  float dip_at = 0.03f;
  float heals = 0.03f;     // seconds from there until the bow is itself again
  float noise = 0.0f;      // dB the hair is louder at the change
  float level = 0.0f;      // dB the new note finds for itself
  float far = 0.0f;
  bool plain = false;      // one bow and one breath over all the notes in it

  // `slide` is the knob, `eager` whether this note asks for a slide: a louder
  // key, or one after a leap. `just` says that the last join was a slide, and `pace`
  // how many seconds a note lasts.
  void draw(float slide, float semitones, bool eager, bool just, float hand, float pace, const Instrument& is, Rng& rng) {
    // In a quick line all of it is shorter.
    const float quick = 0.45f + 0.55f * smooth_step((pace - 0.12f) * 4.0f);
    far = semitones < 0.0f ? -semitones : semitones;
    const float loose = min(hand * 3.3333f, 2.0f);  // one at the usual setting
    const bool leap = far > 2.6f;
    // Over a step now and then; over more only for one who asks for it.
    const float asked = max(slide - 0.4f, 0.0f) * 1.6667f;
    const float chance = (leap ? asked * std::sqrt(asked) : slide * std::sqrt(slide)) * (eager ? 1.1f : 0.55f);
    sings = rng.uniform() < max(chance, (slide - 0.9f) * 10.0f) && (!just || slide > 0.85f);
    if (sings) {
      seconds = (is.slide_least + is.slide_more * rng.uniform() + is.slide_far * far) * (0.55f + 1.3f * slide * slide * (1.0f + 0.08f * far));
    } else {
      const float usual = far < 1.5f ? is.way_near : (far < 2.6f ? is.way_step : is.way_leap);
      seconds = clamp(usual * (0.55f + 1.3f * slide) * std::exp(0.75f * loose * clamp(rng.gaussian(), -2.0f, 1.5f)), 0.004f, 0.09f) * quick;
      falls = leap || seconds < 0.012f;
    }
    wait = 0.003f * rng.uniform() * min(loose, 1.0f);
    // Clean, light, or with a breath.
    const float kind = rng.uniform();
    const float clean = leap ? 0.25f : 0.12f, light = leap ? 0.55f : 0.35f;
    dip = noise = 0.0f;
    if (kind > light) {
      dip = leap ? 0.8f + 2.2f * rng.uniform() : 1.5f + 4.0f * rng.uniform();
      noise = 0.5f + 1.8f * rng.uniform() + 0.4f * dip;
    } else if (kind > clean) {
      if (rng.uniform() < 0.5f) {
        dip = 0.5f + 1.5f * rng.uniform();
      } else {
        noise = 0.5f + 1.8f * rng.uniform();
      }
    }
    dip *= min(loose, 1.0f);
    noise *= 0.4f * min(loose, 1.0f);
    dip_at = clamp(0.4f * seconds + 0.006f + 0.008f * loose * rng.gaussian(), 0.002f, 0.03f) * quick;
    heals = clamp(0.025f + 0.01f * loose * rng.gaussian(), 0.012f, 0.05f) * quick;
    level = clamp(-0.4f + 1.5f * loose * rng.gaussian(), -4.0f, 3.0f);
  }
};

// The left hand on one string: where the finger is, where it is going, how it
// rolls and what the ear makes it mend. All of it in semitones over the open
// string's own pitch.
class LeftHand {
 public:
  void reset() { *this = LeftHand(); }

  // Puts a finger down for a note of its own.
  void place(float semitones, bool open, float miss, const Roll& roll) {
    at_ = from_ = to_ = semitones;
    travel_ = 1.0f;
    travel_step_ = 0.0f;
    fall_ = true;
    fits_ = false;
    far_ = wait_ = 0.0f;
    falls_ = false;
    open_ = open;
    miss_ = open ? 0.0f : miss;
    since_ = 0.0f;
    turn_ = 0.0f;
    rolled_ = 0.0f;
    plan_ = roll;
    width_ = roll.width;
    rate_ = roll.rate;
  }

  // Moves the sounding finger along the string, or lets the next one fall.
  void move(float semitones, bool open, float miss, const Join& join, const Roll& roll) {
    from_ = at_;
    to_ = semitones;
    open_ = open;
    miss_ = open ? 0.0f : miss;
    travel_ = 0.0f;
    wait_ = join.wait;
    // A finger that has no way to go still needs a moment to press the string.
    falls_ = join.falls;
    travel_step_ = 1.0f / max(join.seconds, 0.012f);
    far_ = join.far;
    take(roll, join);
  }

  // The place is told from another end of the string, so many semitones lower.
  void count_from(float lower) {
    at_ += lower;
    from_ += lower;
    to_ += lower;
  }

  // The same hand on another string: the roll goes on.
  void carry(const LeftHand& other, const Join& join) {
    const Roll roll = plan_;
    turn_ = other.turn_;
    rolled_ = open_ ? 0.0f : other.rolled_;
    width_ = other.width_;
    rate_ = other.rate_;
    rate_drift_ = other.rate_drift_;
    depth_drift_ = other.depth_drift_;
    take(roll, join);
  }

  // One control step of `dt` seconds; `leant` is how much harder than usual the bow
  // leans in, `hurry` is how fast the hand is being
  // dragged along, semitones a second, and a hand that travels does not roll.
  // Says where the finger is, in semitones.
  float step(const Asked& ask, float strength, float leant, float opened, float hurry, float dt, Rng& rng) {
    since_ += dt;
    wait_ -= dt;
    if (travel_ < 1.0f && wait_ <= 0.0f) {
      travel_ += travel_step_ * dt;
      if (falls_ || travel_ >= 1.0f) {
        travel_ = 1.0f;
        at_ = to_;
        fall_ = fits_ = falls_;
        falls_ = false;
      } else {
        // It leaves at once and settles slowly, up or down.
        at_ = from_ + (to_ - from_) * smooth_step(std::exp2(0.63f * std::log2(travel_)));
      }
    }
    miss_ *= 1.0f - dt / (0.11f + 0.1f * ask.hand);
    // The roll: narrow at first, and each turn a little unlike the last.
    const float grown = open_ ? 0.0f : smooth_step((since_ - plan_.waits) / plan_.grows);
    // A hand on its way rolls less, and one that is dragged does not.
    const float still = (1.0f - 0.45f * (travel_ < 1.0f ? 1.0f : 0.0f)) / (1.0f + 0.12f * hurry * hurry);
    rolled_ += (grown * still - rolled_) * min(1.0f, dt * (still < 0.5f ? 40.0f : 14.0f));
    width_ += (plan_.width - width_) * min(1.0f, dt * 6.0f);
    rate_ += (plan_.rate - rate_) * min(1.0f, dt * 6.0f);
    if (rolled_ > 1.0e-4f && ask.vibrato > 0.0f) {
      // It widens and quickens as the bow opens the note, and rests as that sinks.
      const float warm = clamp(1.25f * opened - 0.25f, 0.0f, 1.2f);
      const float rate = ask.vibrato_rate * rate_ * (1.0f + rate_drift_ + 0.06f * (strength - 0.7f)) * (0.84f + 0.1f * rolled_ + 0.07f * warm);
      turn_ += rate * dt;
      if (turn_ >= 1.0f) {
        turn_ -= 1.0f;
        rate_drift_ = 0.4f * rate_drift_ + 0.6f * ask.is->roll_floats * ask.hand * rng.bipolar();
        depth_drift_ = clamp(0.4f * depth_drift_ + 1.5f * ask.hand * rng.bipolar(), -0.7f, 0.8f);
      }
      // A hand is never quite where a clean wave would have it.
      wander_ += (rng.bipolar() - wander_) * min(1.0f, dt * 30.0f);
      const float width = ask.is->roll * ask.vibrato * rolled_ * width_ * (1.0f + depth_drift_) * (0.62f + 0.3f * strength) * (0.76f + 0.4f * warm) * clamp(1.0f + ask.is->leans_roll * leant, 0.12f, 1.6f);
      const float sway = SineTable::lookup(turn_);
      // Quicker up than down, and a little more of it under the note than over.
      const float roll = sway + 0.12f * SineTable::lookup(2.0f * turn_);
      bend_ = width * (0.5f * roll - 0.03f + 0.9f * wander_);
    } else {
      bend_ = 0.0f;
      turn_ = 0.0f;
    }
    return at_ + bend_ + miss_;
  }
  bool rolling() const { return rolled_ > 0.35f; }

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
  float goal() const { return to_; }  // where it is or will be, in semitones
  // Whether it is the string of the note before that is stopped anew, and sounds on.
  bool fits() const { return fits_; }

 private:
  // The roll goes on over the change, or rests and comes again.
  void take(const Roll& roll, const Join& join) {
    plan_ = roll;
    since_ = roll.goes_on && !join.sings ? roll.waits + 0.7f * roll.grows : 0.0f;
  }

  Roll plan_;
  float width_ = 1.0f, rate_ = 1.0f;
  float at_ = 0.0f, from_ = 0.0f, to_ = 0.0f, travel_ = 1.0f, travel_step_ = 0.0f, wait_ = 0.0f;
  float miss_ = 0.0f, mend_ = 0.0f, since_ = 0.0f, turn_ = 0.0f, rolled_ = 0.0f, bend_ = 0.0f;
  float rate_drift_ = 0.0f, depth_drift_ = 0.0f;
  float far_ = 0.0f, wander_ = 0.0f;
  bool fall_ = false, falls_ = false, fits_ = false, open_ = true;
};

}  // namespace bowed
}  // namespace livemix
