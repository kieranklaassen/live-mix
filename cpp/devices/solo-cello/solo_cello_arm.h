#pragma once

#include "solo_cello_player.h"

namespace livemix {
namespace solo_cello {

// The right arm on one string. It says at every control step how fast the bow
// goes and with how many newtons it lies on the string, and it knows how much
// hair is left: a bow is some two feet long, and when it is used up it turns.
class RightArm {
 public:
  static constexpr float kHair = 0.66f;  // metres
  static constexpr float kPush = 8.0f, kListen = 12.0f;  // periods

  void reset() {
    note_ = sunk_ = leans_ = 0.0f;
    dig_ = haste_ = brisk_ = arch_ = 1.0f;
    strength_to_ = 0.7f;
    fed_ = false;
    fed_to_ = fed_now_ = 0.7f;
    fed_share_ = 0.0f;
    on_ = false;
    lifting_ = false;
    speed_ = weight_ = 0.0f;
    from_ = 0.0f;
    since_ = 0.0f;
    since_turn_ = 0.0f;
    hair_ = 0.0f;
    lean_ = lost_ = 0.0f;
    tries_ = 0;
    slips_ = 1.0f;
    waver_speed_ = waver_weight_ = 0.0f;
    waver_to_speed_ = waver_to_weight_ = 0.0f;
    waver_left_ = 0.0f;
    away_ = 0.0f;
    pluck_ = 0.0f;
    stroke_ = kLong;
    share_ = 0.0f;
  }

  // Begins a stroke. `way` is down or up, `strength` the key's, `wait` how long
  // the arm takes to get there, `joined` a string crossed to in the same bow.
  void begin(int stroke, float way, float strength, float wait, bool joined, Rng& rng, float hand) {
    stroke_ = stroke;
    way_ = way;
    strength_ = strength;
    from_ = on_ ? speed_ : 0.0f;
    since_ = since_turn_ = -wait;
    lifting_ = false;
    joined_ = joined;
    on_ = true;
    slips_ = 1.0f;
    lean_ = lost_ = 0.0f;
    tries_ = 0;
    if (!joined) hair_ = 0.03f * hand * (rng.uniform());
    note_ = -wait;
    sunk_ = 0.0f;
    strength_to_ = strength;
    // No two starts are alike: this one a little more from the string, the next
    // a little more out of the air.
    dig_ = 1.0f + 0.9f * hand * rng.bipolar();
    haste_ = 1.0f + 0.5f * hand * rng.bipolar();
    bounce_at_ = 0.0f;
    bounce_ = 0;
    beat_left_ = 0.0f;
    beat_long_ = 1.0f;
    turning_ = false;
    fed_ = false;
    fed_share_ = 0.0f;
    odd_ = 1.0f + 0.12f * hand * rng.bipolar();
    pluck_ready_ = stroke == kPlucked;
  }

  // A finger that lies on the key and presses feeds the stroke from now on, in
  // place of the strength the key was struck with.
  void feed(float press) {
    if (!fed_) fed_now_ = strength_;
    fed_ = true;
    fed_to_ = press;
  }

  // Another note in the same stroke. The bow gives a little where the finger
  // changes and leans into what comes, and when enough hair has gone by it turns
  // there, where it is least heard.
  void next(float strength, float far, Rng& rng, float hand) {
    strength_to_ = strength;
    note_ = 0.0f;
    sunk_ = (0.16f + 0.012f * min(far, 9.0f)) * (1.0f + 1.2f * hand * rng.bipolar());
    dig_ = 1.0f + 0.9f * hand * rng.bipolar();
    if (stroke_ == kLong && !turning_ && !lifting_ && hair_ > kHair * (0.36f + 0.5f * hand * rng.bipolar())) turn(rng, hand);
  }
  // A string crossed to: the hair that is used stays used.
  void carry(const RightArm& other) {
    hair_ = other.hair_;
    sunk_ = 0.22f;
  }

  void let_go() {
    if (!on_ || lifting_) return;
    lifting_ = true;
    away_ = 0.0f;
    // A bow that has hardly begun is thrown off, one that has sung is laid down.
    brisk_ = 1.0f - 0.55f * (1.0f - smooth_step(note_ * 2.2f));
  }
  // The bow is taken off within `seconds`, whatever the release says.
  void leave(float seconds) {
    if (!on_) return;
    lifting_ = true;
    away_ = 0.0f;
    hurry_ = seconds;
  }

  bool on() const { return on_; }
  bool lifting() const { return lifting_; }
  bool waiting() const { return since_ < 0.0f; }
  float speed() const { return speed_; }
  float weight() const { return weight_; }
  float share() const { return share_; }
  float hair() const { return way_ > 0.0f ? hair_ / kHair : 1.0f - hair_ / kHair; }
  float way() const { return way_; }
  float strength() const { return strength_; }
  // How far the note has opened, 0 to 1.
  float opened() const { return arch_; }
  // How much of the rosin's grain is heard: where the bow bites and where it
  // turns, and only a breath of it while the string sings.
  float scratch() const { return scratch_; }
  bool take_pluck() {
    if (!pluck_ready_ || since_ < 0.0f) return false;
    pluck_ready_ = false;
    return true;
  }

  // One control step. `place` is the bow's distance from the bridge as a share
  // of the sounding string, `period` that of the note in seconds, `slips` how
  // often the string has slipped since the last step.
  void step(const Asked& ask, float impedance, float place, float period, int slips, float easing, float dt, Rng& rng) {
    if (!on_) {
      speed_ = weight_ = share_ = 0.0f;
      return;
    }
    since_ += dt;
    since_turn_ += dt;
    note_ += dt;
    strength_ += (strength_to_ - strength_) * min(1.0f, dt * 16.0f);
    if (since_ < 0.0f && from_ == 0.0f) return;
    waver(ask.hand, dt, rng);

    float touch = lerp(0.7f, strength_, ask.touch);
    float loud = 0.95f * (touch - 0.7f);
    if (fed_) {
      // Speed and weight grow together, from a bow that hardly moves.
      const float k = min(1.0f, dt * 150.0f);
      fed_share_ += (1.0f - fed_share_) * k;
      fed_now_ += (fed_to_ - fed_now_) * k;
      touch = lerp(touch, fed_now_, fed_share_);
      loud = lerp(loud, 1.35f * (fed_now_ - 0.7f), fed_share_);
    }
    const float full = ask.speed * ask.among * std::pow(10.0f, loud);
    float draw = 0.0f;    // share of the full speed, with its way
    float lay = 1.0f;     // share of the weight that goes with that speed
    float least = 0.35f;  // the weight never falls under what this share of the speed asks for
    float bite = 0.0f;
    leans_ = 0.0f;
    switch (stroke_) {
      case kLong: long_bow(ask, full, period, dt, rng, &draw, &lay, &least, &bite); break;
      case kShort: short_stroke(ask, period, &draw, &lay, &least, &bite); break;
      case kThrown: thrown(ask, dt, rng, &draw, &lay, &least); break;
      case kTremolo: tremolo(ask, dt, rng, &draw, &lay, &least); break;
      default: draw = 0.0f; lay = 0.0f; break;
    }
    scratch_ = 0.45f + 1.6f * bite + (turning_ ? 0.9f : 0.0f) + (stroke_ == kTremolo ? 0.8f : 0.0f);
    if (!on_) return;
    if (stroke_ == kPlucked) {
      speed_ = weight_ = share_ = 0.0f;
      if (lifting_) on_ = false;
      return;
    }

    // Leaving: the bow slows and is lifted, softly or at once.
    if (lifting_) {
      away_ += dt;
      const float seconds = hurry_ > 0.0f ? hurry_ : clamp(0.55f * ask.release * brisk_, 0.025f, 4.0f);
      const float left = 1.0f - away_ / seconds;
      if (left <= 0.0f) {
        on_ = false;
        lifting_ = false;
        hurry_ = 0.0f;
        speed_ = weight_ = share_ = 0.0f;
        return;
      }
      const float ease = smooth_step(left);
      draw *= ease;
      lay *= 0.25f + 0.75f * ease;
      least *= left;
      if (left < 0.25f) lay *= left * 4.0f;
    }

    // From whatever the bow was doing to what is asked of it now.
    speed_ = full * draw * (1.0f + waver_speed_) * (1.0f - 0.26f * easing);

    // How heavily: between the two edges. Under the lower one the string slips
    // twice in a period, over the upper one it is not let go in time.
    const float going = speed_ < 0.0f ? -speed_ : speed_;
    const float v = max(going, least * full);
    const float slip_speed = v / place;
    const float warm = 0.5f * slip_speed * ask.soften;
    const float drop = ask.grip_drop * (1.0f - 1.0f / (1.0f + warm + warm * warm));
    const float edge = 2.0f * impedance * v / (place * max(drop, 0.02f));
    const float p = clamp(ask.press + 0.22f * (touch - 0.7f) + 0.10f * bite + leans_, -0.05f, 1.05f) - 0.5f;
    // The heavier the string and the nearer the bridge, the higher the lower edge.
    // Over the board a player lets the bow float, at the bridge it has to dig in.
    const float out = ask.stands - 0.4f;
    const float heavy = 0.1f * clamp(impedance - 0.7f, 0.0f, 0.8f) * clamp(1.0f + 5.0f * out, 0.0f, 1.0f);
    const float middle = (0.27f + heavy) * std::exp2((out < 0.0f ? 1.6f : 1.0f) * out);
    share_ = middle * (p < 0.0f ? std::exp2(7.0f * p) : std::exp2(4.2f * p));
    share_ = min(share_, 0.95f);
    // A player who hears the note break up leans in, one who hears it groan lets
    // up; whoever asks for a whisper or a crack gets it.
    const float care = 1.0f - smooth_step((std::fabs(p) - 0.24f) * 6.0f);
    slips_ += static_cast<float>(slips) * (1.0f / 7.0f) - slips_ * min(1.0f, dt / (7.0f * period));
    if (since_turn_ > 4.0f * period && !lifting_) {
      // One firm push of a few periods, and then a moment to hear what it did. A
      // push that lasts would only find another way of slipping twice.
      const float periods = dt / period;
      lost_ -= periods;
      if (lost_ <= 0.0f && slips_ > 1.35f) {
        lost_ = kPush + kListen;
        firm_ = tries_ == 0 ? 0.62f : (tries_ == 1 ? 0.95f : -0.6f);
        tries_ = (tries_ + 1) % 3;
      }
      if (slips_ < 1.1f && lost_ <= 0.0f) tries_ = 0;
      lean_ += ((lost_ > kListen ? firm_ : 0.0f) - lean_) * min(1.0f, 0.7f * periods);
    }
    weight_ = edge * share_ * lay * (1.0f + 0.5f * bite) * (1.0f + waver_weight_) * std::exp2(1.44f * lean_ * care);
  }

 private:
  // The other way with the bow, from the speed it has now.
  void turn(Rng& rng, float hand) {
    turned_from_ = way_ * arch_;
    way_ = -way_;
    hair_ = 0.0f;
    since_turn_ = 0.0f;
    turning_ = true;
    odd_ = 1.0f + 0.5f * hand * rng.bipolar();
  }

  // The breath of a note: it speaks, it opens, it gives way. How long it takes
  // to open goes with the pace of the line. A finger that presses on the glass
  // does this itself, and then the arm keeps out of it.
  float shape(const Asked& ask, float dt) {
    const float open = 0.35f + 0.85f * clamp(ask.pace, 0.1f, 1.3f);
    const float t = max(note_, 0.0f);
    const float spoken = 1.0f - std::exp(-t / (0.12f * open));
    const float opened = smooth_step(t / open);
    const float gone = smooth_step((t - 1.25f * open) / (2.2f * open));
    const float hold = 1.0f - 0.8f * fed_share_;
    const float down = ask.swell * hold * (4.0f * (1.0f - spoken) + 9.0f * (1.0f - opened) + 9.0f * gone);
    sunk_ -= sunk_ * min(1.0f, dt * 7.0f);
    const float arch = db_to_gain(-down) * (1.0f - sunk_ * smooth_step(t * 40.0f));
    leans_ = 0.14f * ask.swell * hold * (2.0f * opened - 1.0f - gone);
    return arch;
  }

  void waver(float hand, float dt, Rng& rng) {
    waver_left_ -= dt;
    if (waver_left_ <= 0.0f) {
      waver_left_ = 0.09f + 0.16f * rng.uniform();
      waver_to_speed_ = 0.11f * hand * rng.bipolar();
      waver_to_weight_ = 0.26f * hand * rng.bipolar();
    }
    const float k = min(1.0f, dt * 9.0f);
    waver_speed_ += (waver_to_speed_ - waver_speed_) * k;
    waver_weight_ += (waver_to_weight_ - waver_weight_) * k;
  }

  // How a note starts from the string: evenly faster, rounded off at the end.
  static float speeding(float u) {
    if (u <= 0.0f) return 0.0f;
    if (u >= 1.0f) return 1.0f;
    return u < 0.7f ? u * 1.17647f : 1.0f - (1.0f - u) * (1.0f - u) * 1.96078f;
  }

  void long_bow(const Asked& ask, float full, float period, float dt, Rng& rng, float* draw, float* lay, float* least, float* bite) {
    // A heavy low string wants a few periods to come round.
    const float hurried = clamp(0.35f + 0.9f * ask.pace, 0.5f, 1.0f);
    const float seconds = max((joined_ ? min(ask.attack, 0.05f) : ask.attack * hurried) * haste_, 4.0f * period);
    const float turn_seconds = 0.09f + 0.05f * odd_;
    const float up = speeding(since_ / seconds);
    const float start = from_ / max(full, 1.0e-4f);
    const float arch = shape(ask, dt);
    arch_ = arch;
    float going = way_ * arch;
    if (turning_) {
      const float t = since_turn_ / turn_seconds;
      const float s = smooth_step(t);
      going = turned_from_ + (way_ * arch - turned_from_) * s;
      *lay = 1.0f - 0.3f * (1.0f - std::fabs(2.0f * s - 1.0f));
      if (t >= 1.0f) turning_ = false;
    }
    *draw = start + (going - start) * up;
    if (since_ >= seconds || start * way_ <= 0.0f) hair_ += (*draw * way_ > 0.0f ? *draw * way_ : 0.0f) * full * dt;
    if (!turning_ && hair_ > kHair * (0.93f + 0.06f * odd_ - 0.06f) && !lifting_) {
      note_ = 0.3f * (0.4f + ask.pace);  // the note goes on, and grows once more
      turn(rng, ask.hand);
    }
    const float quick = clamp(1.0f - (ask.attack - 0.02f) / 0.4f, 0.0f, 1.0f);
    *least = joined_ ? 0.3f : (0.06f + 0.4f * quick) * (1.0f - 0.6f * ask.swell * (1.0f - quick));
    *bite = (joined_ ? 0.2f : quick * (0.75f + 1.2f * strength_) * dig_) * std::exp(-max(since_, 0.0f) / (0.05f + 5.0f * period));
  }

  // The bow bites, runs and is off again, and the string rings.
  void short_stroke(const Asked& ask, float period, float* draw, float* lay, float* least, float* bite) {
    const float rise = clamp(0.25f * ask.attack, 0.006f, 0.06f) + period;
    const float length = 0.075f + 7.0f * period + 0.25f * ask.attack;
    const float t = since_ / length;
    const float start = 0.0f;
    *draw = way_ * 1.5f * speeding(since_ / rise) * (1.0f - 0.55f * smooth_step(t)) + start;
    *lay = t < 0.72f ? 1.0f : clamp((1.0f - t) * 3.5714f, 0.0f, 1.0f);
    *least = 0.5f;
    *bite = (0.7f + 0.6f * strength_) * std::exp(-since_ / (0.02f + 1.5f * period));
    if (t >= 1.0f) rest();
  }

  // The stick is let fall and springs back by itself, lower and sooner each time.
  void thrown(const Asked& ask, float dt, Rng& rng, float* draw, float* lay, float* least) {
    const float gap = (1.0f / ask.stroke_rate) * std::pow(0.9f, static_cast<float>(bounce_)) * odd_;
    const float height = std::pow(0.84f, static_cast<float>(bounce_));
    bounce_at_ += dt;
    const float contact = min(0.4f * gap, 0.05f);
    const float u = bounce_at_ / contact;
    *draw = way_ * 1.35f * (0.35f + 0.65f * height) * min(1.0f, since_ / 0.012f);
    *lay = u < 1.0f ? 1.7f * height * SineTable::lookup(0.5f * u) : 0.0f;
    *least = 0.4f;
    if (bounce_at_ >= gap) {
      bounce_at_ -= gap;
      ++bounce_;
      odd_ = 1.0f + 0.1f * ask.hand * rng.bipolar();
      if (bounce_ >= 9 || gap < 0.034f) rest();
    }
  }

  void tremolo(const Asked& ask, float dt, Rng& rng, float* draw, float* lay, float* least) {
    beat_left_ -= dt;
    if (beat_left_ <= 0.0f) {
      beat_long_ = (1.0f + (0.05f + 0.16f * ask.hand) * rng.bipolar()) / ask.stroke_rate;
      beat_left_ += beat_long_;
      if (beat_left_ <= 0.0f) beat_left_ = beat_long_;
      way_ = -way_;
      odd_ = 1.0f + (0.06f + 0.2f * ask.hand) * rng.bipolar();
    }
    const float u = 1.0f - beat_left_ / beat_long_;
    const float s = SineTable::lookup(0.5f * clamp(u, 0.0f, 1.0f));
    const float shape = s * (1.6f - 0.6f * s);
    *draw = way_ * shape * odd_ * speeding(since_ / max(ask.attack, 0.02f)) * 1.15f;
    *lay = 0.95f;
    *least = 0.3f * min(1.0f, since_ / 0.03f);
    hair_ = kHair * (0.72f + 0.1f * u);
  }

  void rest() {
    on_ = false;
    speed_ = weight_ = share_ = 0.0f;
  }

  float note_ = 0.0f;        // seconds since this note began, in whatever bow
  float strength_to_ = 0.7f, sunk_ = 0.0f, dig_ = 1.0f, haste_ = 1.0f, brisk_ = 1.0f, arch_ = 1.0f, leans_ = 0.0f, scratch_ = 1.0f;
  bool fed_ = false;
  float fed_to_ = 0.7f, fed_now_ = 0.7f, fed_share_ = 0.0f;
  bool on_ = false, lifting_ = false, joined_ = false, turning_ = false, pluck_ready_ = false;
  int stroke_ = kLong, bounce_ = 0, tries_ = 0;
  float way_ = 1.0f, strength_ = 0.7f, speed_ = 0.0f, weight_ = 0.0f, share_ = 0.0f, from_ = 0.0f;
  float since_ = 0.0f, since_turn_ = 0.0f, hair_ = 0.0f, turned_from_ = 0.0f, odd_ = 1.0f;
  float lean_ = 0.0f, firm_ = 0.0f, lost_ = 0.0f, slips_ = 1.0f, away_ = 0.0f, hurry_ = 0.0f, pluck_ = 0.0f;
  float bounce_at_ = 0.0f, beat_left_ = 0.0f, beat_long_ = 1.0f;
  float waver_speed_ = 0.0f, waver_weight_ = 0.0f, waver_to_speed_ = 0.0f, waver_to_weight_ = 0.0f, waver_left_ = 0.0f;
};

}  // namespace solo_cello
}  // namespace livemix
