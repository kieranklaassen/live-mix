#pragma once

// The two compressors of the glue desk. Both say how far a gain cell is to be
// turned down, in dB; the cell itself stands in cell.h. One gain for both
// sides, by the louder, so nothing in the picture moves.
//
// The bus, which holds a mix together:
//
//   sound > [replica of the cell] > louder peak > over the threshold > times (ratio - 1)
//                  ^                                                        |
//                  +--------------- the store of the gain <--- attack ------+
//                                          |
//                                          +--> the cell the sound goes through
//
// A small copy of the gain cell stands in the detector's own path and is
// turned by what the detector says. So the detector closes a loop round itself
// and only its verdict is fed forward to the sound. The rest comes from there:
//
//   - The rectifier works in volts and the cell in dB. What the store is
//     charged with is a voltage over a voltage, so the ratio the knob names is
//     the one just over the threshold, and it grows the further a mix goes
//     over: it leans on a mix first, and stops it in the end.
//   - The loop is quicker the more gain it has: a high ratio takes hold
//     sooner, a front far over the threshold is met sooner than one just over.
//   - A front passes while the store is still filling.
//
// The channel, which grabs one sound:
//
//   sound > mean square > in dB > over the threshold, by a wide knee > the store
//
// It hears power and not peaks, works in dB throughout, takes hold the
// quicker the further it has to go, and lets go in a straight line, so many
// dB in a second. A small overshoot is therefore let go in a moment and a
// large one takes its time: the release follows what is played. Its ear is
// slow, so that two notes that beat do not shake the gain, but a front far
// over what it knows is heard at once.
//
// The second store. A long passage fills it, a stroke does not. What it holds
// is what the first store runs out to; it runs out itself, slowly. `auto` is
// how much of that there is.
//
// The hang. Neither lets go at once: a store waits until a turn of a low note,
// or one beat between the notes of a chord, has passed since it was last
// filled, and then begins slowly and is at its full speed some time later.
// Without that it would let go and take hold again within each turn, and that
// is a bend, not a hold.
//
// The last smoothing. Between the store and the cell stands a filter that is
// slow for a trembling of some tenths of a dB and quick for a jump of a few
// dB. A front goes through it at once, what is left of the ripple does not.
//
// What is only a little over what is held already fills a store slowly, for the
// same reason.
//
// Both are worked out every kStep samples, from all the samples since the last
// time, by implicit steps that are stable at every setting.

#include <cmath>

#include "../../kit/math.h"

namespace livemix {
namespace glue_desk {

constexpr int kStep = 8;

struct HoldSettings {
  float threshold = -6.0f;  // dB, the peak of a sine
  float ratio = 3.0f;
  float attack = 0.01f;     // seconds
  float release = 0.3f;     // seconds
  float self = 0.5f;        // 0 to 1: how far the release goes by itself
};

// The slow store beside the one that holds the gain.
class LongStore {
 public:
  static constexpr float kFill = 0.45f;      // seconds a passage takes to fill it
  static constexpr float kOwn = 1.5f;        // seconds, its own way out,
  static constexpr float kSlower = 5.0f;     // and so many releases more
  static constexpr float kShare = 0.95f;     // the most of a hold that it keeps
  static constexpr float kLeakDb = 0.1f;     // in a second, so that it is empty in the end

  void set(float release, float self, float step_seconds) {
    fill_ = 1.0f - std::exp(-step_seconds / kFill);
    spill_ = 1.0f - std::exp(-step_seconds / (kOwn + kSlower * release));
    // By the root: the middle of the knob is heard as much as its end.
    share_ = kShare * std::sqrt(self);
    leak_ = kLeakDb * step_seconds;
  }
  void reset() { held_ = 0.0f; }
  // After the first store has moved to `held`.
  void step(float held) {
    if (held > held_) {
      held_ += (held - held_) * fill_;
    } else {
      held_ = kit::max(held_ + (held - held_) * spill_ - leak_, held);
    }
  }
  // What the first store runs out to.
  float floor() const { return share_ * held_; }
  bool empty() const { return held_ == 0.0f; }

 private:
  float fill_ = 0.0f, spill_ = 0.0f, share_ = 0.0f, leak_ = 0.0f, held_ = 0.0f;
};

// Slow for what trembles, quick for what jumps.
class Calm {
 public:
  static constexpr float kSlow = 0.2f;    // seconds
  static constexpr float kJumpDb = 3.0f;    // where it is as quick as it gets

  void set(float quick, float step_seconds) {
    slow_ = step_seconds / kSlow;
    quick_ = step_seconds / quick;
  }
  void reset() { value_ = 0.0f; }
  float step(float to) {
    const float gap = to - value_, far = kit::min(std::fabs(gap) * (1.0f / kJumpDb), 1.0f);
    const float pull = kit::lerp(slow_, quick_, far * far);
    value_ += gap * pull / (1.0f + pull);
    if (to == 0.0f && value_ < 1.0e-3f) value_ = 0.0f;
    return value_;
  }
  float value() const { return value_; }

 private:
  float slow_ = 0.0f, quick_ = 0.0f, value_ = 0.0f;
};

// What a store is filled with, as a share of the attack: all of it for a front
// some dB over what is held, little for what is only a beat above it.
struct Creep {
  static float share(float gap, float front_db, float least) {
    const float far = kit::min(gap / front_db, 1.0f);
    return kit::lerp(least, 1.0f, far * far);
  }
};

// The hang, and the slow beginning after it.
class Hang {
 public:
  static constexpr float kHang = 0.022f;    // seconds: a turn of 45 Hz, half a turn of 23
  static constexpr float kBegin = 0.4f;     // releases from there to the full speed

  void init(float step_seconds) { hang_ = static_cast<int>(kHang / step_seconds); }
  void set(float release, float step_seconds) { begin_ = kBegin * release / step_seconds; }
  void filled() { waited_ = 0; }
  // The share of its full speed at which a store lets go now.
  float share() {
    const float past = static_cast<float>(waited_ - hang_) / begin_;
    if (past >= 1.0f) return 1.0f;
    ++waited_;
    return past > 0.0f ? past : 0.0f;
  }

 private:
  int hang_ = 0, waited_ = 0;
  float begin_ = 1.0f;
};

class BusHold {
 public:
  static constexpr float kMostOver = 4.0f;  // times the threshold: where the rectifier stops, 12 dB over
  // The store fills this much more slowly than the loop closes, so that at a
  // ratio of four Attack is about the time that is heard.
  static constexpr float kLoop = 2.2f;
  static constexpr float kFrontDb = 3.0f;
  static constexpr float kLeast = 0.08f;

  void init(float rate) {
    step_seconds_ = kStep / rate;
    hang_.init(step_seconds_);
    set(HoldSettings());
    reset();
  }
  void reset() {
    held_ = 0.0f;
    hang_.filled();
    replica_ = 1.0f;
    long_.reset();
    calm_.reset();
  }

  void set(const HoldSettings& to) {
    under_ = kit::db_to_gain(-to.threshold);
    slope_ = 8.6859f * (to.ratio - 1.0f);  // dB for each threshold over the threshold
    // The rectifier's diode opens gradually; the more gain follows it, the
    // less of that is left.
    knee_ = 0.5f / (0.5f + 0.5f * to.ratio);
    attack_ = step_seconds_ / (to.attack * kLoop);
    // By itself, a stroke is let go up to four times as fast as the knob says.
    const float release = to.release * (1.0f - 0.75f * to.self);
    release_ = 1.0f - std::exp(-step_seconds_ / release);
    calm_.set(kit::clamp(0.15f * to.attack, 0.00005f, 0.002f), step_seconds_);
    long_.set(to.release, to.self, step_seconds_);
    hang_.set(0.5f * (release + to.release), step_seconds_);
  }

  // `peak` is the largest of the louder side since the last step, as it is in
  // the desk.
  void step(float peak) {
    const float heard = kit::min(peak * replica_ * under_, kMostOver);
    float over = 0.0f, steep = 0.0f;
    const float in = heard - 1.0f + knee_;
    if (in >= 2.0f * knee_) {
      over = heard - 1.0f, steep = 1.0f;
    } else if (in > 0.0f) {
      over = in * in / (4.0f * knee_), steep = in / (2.0f * knee_);
    }
    const float wanted = slope_ * over;
    if (wanted > held_) {
      hang_.filled();
      const float loop = 0.115129f * slope_ * heard * steep;
      const float attack = attack_ * Creep::share((wanted - held_) / (1.0f + loop), kFrontDb, kLeast);
      held_ += attack * (wanted - held_) / (1.0f + attack * (1.0f + loop));
    } else {
      const float floor = kit::max(wanted, kit::min(long_.floor(), held_));
      held_ += (floor - held_) * release_ * hang_.share();
    }
    long_.step(held_);
    if (held_ < 1.0e-4f && wanted == 0.0f) held_ = 0.0f;
    replica_ = held_ == 0.0f ? 1.0f : kit::db_to_gain(-held_);
    calm_.step(held_);
  }

  float held() const { return calm_.value(); }
  // The part of it that the passage has left there, which goes only slowly.
  float kept() const { return kit::min(long_.floor(), calm_.value()); }
  bool rested() const { return held_ == 0.0f && calm_.value() == 0.0f && long_.empty(); }

 private:
  LongStore long_;
  Calm calm_;
  Hang hang_;
  float step_seconds_ = 0.0f, under_ = 1.0f, slope_ = 0.0f, knee_ = 0.2f, attack_ = 0.0f, release_ = 0.0f;
  float held_ = 0.0f, replica_ = 1.0f;
};

class ChannelHold {
 public:
  static constexpr float kKneeDb = 10.5f;
  static constexpr float kFrontDb = 3.0f;
  static constexpr float kLeast = 0.08f;
  // The ear is slow, but a front that stands far over what it knows is heard
  // at once: this share of it, and more of it the shorter the attack, so that
  // the shortest flattens a stroke.
  static constexpr float kLongEar = 0.7f;  // attacks
  static constexpr float kFrontPart = 0.4f, kFrontAttack = 0.008f;
  static constexpr float kQuicker = 0.13f;   // times the bus's attack
  static constexpr float kLetGoDb = 7.0f;    // in one release time

  void init(float rate) {
    step_seconds_ = kStep / rate;
    hang_.init(step_seconds_);
    set(HoldSettings());
    reset();
  }
  void reset() {
    front_ = power_ = held_ = 0.0f;
    hang_.filled();
    long_.reset();
    calm_.reset();
  }

  void set(const HoldSettings& to) {
    threshold_ = to.threshold;
    begins_ = 0.5f * std::pow(10.0f, 0.1f * (threshold_ - 0.5f * kKneeDb));
    slope_ = 1.0f - 1.0f / to.ratio;
    const float attack = kQuicker * to.attack;
    attack_ = step_seconds_ / attack;
    mean_ = 1.0f - std::exp(-step_seconds_ / kit::clamp(0.7f * attack, 0.0003f, 0.008f));
    long_mean_ = 1.0f - std::exp(-step_seconds_ / kit::clamp(kLongEar * to.attack, 0.003f, 0.025f));
    front_part_ = kit::clamp(kFrontPart * std::pow(kFrontAttack / to.attack, 0.25f), kFrontPart, 1.0f);
    let_go_ = kLetGoDb * step_seconds_ / to.release;
    self_ = to.self;
    long_.set(to.release, to.self, step_seconds_);
    hang_.set(to.release, step_seconds_);
    calm_.set(kit::clamp(0.4f * attack, 0.00005f, 0.003f), step_seconds_);
  }

  // `power` is the mean square of the louder side since the last step.
  void step(float power) {
    front_ += (power - front_) * mean_;
    if (front_ < 1.0e-12f) front_ = 0.0f;
    power_ += (front_ - power_) * long_mean_;
    if (power_ < 1.0e-12f) power_ = 0.0f;
    const float heard = kit::max(power_, front_part_ * front_);
    float wanted = 0.0f;
    if (heard > begins_) {
      const float over = 10.0f * std::log10(2.0f * heard) - threshold_;
      wanted = slope_ * (over >= 0.5f * kKneeDb ? over : (over + 0.5f * kKneeDb) * (over + 0.5f * kKneeDb) / (2.0f * kKneeDb));
    }
    if (wanted > held_) {
      hang_.filled();
      // Twice as quick for each 8 dB it still has to go.
      const float pull = attack_ * Creep::share(wanted - held_, kFrontDb, kLeast) * (1.0f + 0.125f * (wanted - held_));
      held_ += (wanted - held_) * pull / (1.0f + pull);
    } else {
      // By itself it lets a small hold go sooner and stops at what the passage left.
      const float floor = kit::max(wanted, kit::min(long_.floor(), held_));
      held_ = kit::max(floor, held_ - let_go_ * (1.0f + 2.5f * self_) * hang_.share());
    }
    if (held_ < 1.0e-4f && wanted == 0.0f) held_ = 0.0f;
    long_.step(held_);
    calm_.step(held_);
  }

  float held() const { return calm_.value(); }
  // The part of it that the passage has left there, which goes only slowly.
  float kept() const { return kit::min(long_.floor(), calm_.value()); }
  bool rested() const { return calm_.value() == 0.0f && held_ == 0.0f && power_ == 0.0f && long_.empty(); }

 private:
  LongStore long_;
  Calm calm_;
  Hang hang_;
  float step_seconds_ = 0.0f, threshold_ = 0.0f, begins_ = 1.0f, slope_ = 0.0f;
  float attack_ = 0.0f, mean_ = 0.0f, long_mean_ = 0.0f, front_part_ = kFrontPart, let_go_ = 0.0f, self_ = 0.0f;
  float front_ = 0.0f, power_ = 0.0f, held_ = 0.0f;
};

}  // namespace glue_desk
}  // namespace livemix
