#pragma once

#include "player.h"

namespace livemix {
namespace bowed {

// The right arm on one string. It says at every control step how fast the bow
// goes and with how many newtons it lies on the string, and it knows how much
// hair is left: a bow is some two feet long, and when it is used up it turns.
class RightArm {
 public:
  static constexpr float kFlutter = 0.8f;
  static constexpr float kInSpeed = 0.6f;                // how much of soft and loud is in the speed
  static constexpr float kPush = 8.0f, kListen = 12.0f;  // periods
  static constexpr float kCatch = 0.022f;                // metres a second
  static constexpr float kSlowest = 0.012f;
  static constexpr float kCatchWeight = 0.6f;            // newtons for each kilogram a second of string

  void reset() { *this = RightArm(); }

  // Begins a stroke. `way` is down or up, `strength` the key's, `wait` how long
  // the arm takes to get there, `joined` a string crossed to in the same bow.
  void begin(const Asked& ask, int stroke, float way, float strength, float wait, bool joined, Rng& rng) {
    const float hand = ask.hand;
    hair_long_ = ask.is->hair;
    turns_least_ = ask.is->turns_in;
    slows_ = ask.is->turn_eases;
    stroke_ = stroke;
    way_ = way;
    strength_ = strength;
    from_ = on_ ? speed_ : 0.0f;
    since_ = since_turn_ = -wait;
    lifting_ = false;
    hurry_ = 0.0f;
    joined_ = joined;
    on_ = true;
    slips_ = 1.0f;
    lean_ = lost_ = 0.0f;
    tries_ = 0;
    if (!joined) hair_ = 0.03f * hand * (rng.uniform());
    note_ = -wait;
    sunk_ = 0.0f;
    strength_to_ = strength;
    noise_ = changing_ = own_ = own_to_ = 0.0f;
    plan(ask, rng, false);
    fresh_ = !joined && from_ == 0.0f;
    walk_left_[0] = walk_left_[1] = 0.3f;
    // No two starts are alike: this one a little more from the string, the next
    // a little more out of the air.
    dig_ = 1.0f + 0.9f * hand * rng.bipolar();
    haste_ = 1.0f + 0.5f * hand * rng.bipolar();
    bounce_at_ = damps_ = 0.0f;
    bounce_ = 0;
    beat_left_ = 0.0f;
    beat_long_ = 1.0f;
    turning_ = false;
    fed_ = false;
    slurred_ = false;
    fed_share_ = 0.0f;
    odd_ = 1.0f + 0.12f * hand * rng.bipolar();
    turns_at_ = 1.0f + 0.5f * hand * rng.bipolar();
    caught_ = 0.0f;
    lasts_ = 1.0f + min(0.8f * hand, 0.5f) * rng.bipolar();
    pluck_ready_ = stroke == kPlucked;
    springs_ = ask.is->springs;
    runs_ = false;
    sprung_ = stopped_ = false;
    alike_ = 1.0f;
    if (springs_ && stroke != kLong && stroke != kTremolo) {
      // No stroke is like the last: not in how loud it is nor in where it falls.
      const float loose = min(3.3333f * hand, 2.0f);
      alike_ = db_to_gain(1.5f * loose * clamp(rng.gaussian(), -2.0f, 2.0f));
      waver_place_ = waver_to_place_ = clamp(0.34f * loose * rng.gaussian(), -0.7f, 0.7f);
      waver_weight_ = 0.2f * loose * rng.bipolar();
      if (stroke != kPlucked) since_ = since_turn_ = note_ = min(since_, -0.006f * min(loose, 1.0f) * rng.uniform());
    }
  }

  // A finger that lies on the key and presses feeds the stroke from now on, in
  // place of the strength the key was struck with.
  void feed(float press) {
    if (!fed_ && fed_share_ == 0.0f) fed_now_ = strength_;
    fed_ = true;
    fed_to_ = press;
  }
  // The next key has no finger that presses: the stroke goes back to the
  // strength it was struck with.
  void unfeed() { fed_ = false; }

  // Another note in the same stroke, joined to the last as `join` has it. When
  // enough hair has gone by the bow turns there, where it is least heard.
  void next(const Asked& ask, float strength, const Join& join, Rng& rng) {
    const float hand = ask.hand;
    strength_to_ = strength;
    note_ = 0.0f;
    dig_ = 1.0f + 0.9f * hand * rng.bipolar();
    take(ask, join, rng);
    if (stroke_ == kLong && !turning_ && !lifting_ && hair_ > hair_long_ * (0.36f + 0.5f * hand * rng.bipolar())) {
      turn(rng, hand);
      turns_in_ *= 0.75f;
      caught_ = 0.1f;
      sunk_ *= 0.3f;  // the turn is breath enough
      noise_ = max(noise_, 0.5f);
    }
  }
  // What a join does to the bow.
  void take(const Asked& ask, const Join& join, Rng& rng) {
    slurred_ = true;
    heals_ = join.heals;
    sunk_ = 1.0f - db_to_gain(-join.dip);
    sinks_at_ = join.dip_at;
    noise_ = db_to_gain(join.noise) - 1.0f;
    own_to_ = 0.65f * join.level;
    changing_ = 1.0f;
    // A note that has just come keeps what it came with for a moment.
    if (ask.is->moves > 0.0f) {
      for (int k = 0; k < 2; ++k) {
        walk_[k] *= 0.6f;
        walk_to_[k] = walk_mid_[k] = walk_[k];
        walk_left_[k] = 0.25f + 0.3f * rng.uniform();
      }
    }
    plan(ask, rng, true);
    // However the line falls, the bow does not drop a joined note into a hole.
    const float deep = ask.swell > 0.01f ? 0.5f * down_ / ask.swell + 3.0f * ask.tension * min(3.3333f * ask.hand, 1.0f) + 5.5f : 30.0f;
    from_db_ = clamp(from_db_, 0.0f, max(deep, 0.0f));
    if (join.plain) from_db_ = falls_db_ = dies_ = breath_db_ = 0.0f;
  }
  // One of many quick notes with a bow each: the hair never stands still for long, and
  // the string only turns round with it.
  void runs() {
    runs_ = true;
    from_ = 0.0f;
  }
  // A string crossed to: the hair that is used stays used.
  void carry(const RightArm& other) {
    for (int k = 0; k < 3; ++k) {
      walk_[k] = other.walk_[k];
      walk_mid_[k] = other.walk_mid_[k];
      walk_to_[k] = other.walk_to_[k];
    }
    hair_ = other.hair_;
    strength_ = other.strength_;
    own_ = other.own_;
    from_ = speed_ = other.speed_;
    down_ = other.down_;
    fresh_ = false;
  }

  void let_go() {
    if (!on_ || lifting_) return;
    // A stick that is in the air already comes down and is off by itself.
    if (stroke_ == kThrown && springs_) {
      sprung_ = true;
      return;
    }
    lifting_ = true;
    away_ = 0.0f;
    // A bow that has hardly begun is thrown off, one that has sung is laid down.
    brisk_ = 1.0f - 0.55f * (1.0f - smooth_step(note_ * 2.2f));
  }
  // The bow is taken off within `seconds`, whatever the release says.
  // `late` seconds from now, which is what it still lies on both strings.
  void leave(float seconds, float late = 0.0f) {
    if (!on_) return;
    lifting_ = true;
    away_ = -late;
    hurry_ = seconds;
  }

  bool on() const { return on_; }
  // How often the string has lately slipped in one period: once, when it sings.
  float slips() const { return on_ ? slips_ : 0.0f; }
  bool lifting() const { return lifting_; }
  bool waiting() const { return since_ < 0.0f; }
  // How far from its place the bow stands: it is never led quite straight.
  float astray() const { return waver_place_; }
  // And how far it has gone over from there, to the bridge or to the board, as a share of the knob.
  float strays() const { return 0.13f * walk_[2]; }
  float speed() const { return speed_; }
  float weight() const { return weight_; }
  // While a joined note takes its place: all of it is there at once.
  // How far the string still is from running smoothly after another note of the same bow.
  float settling() const { return settling_; }
  bool slurred() const { return slurred_ && note_ < 0.08f; }
  // A joined note takes on its own colour little by little.
  bool blends() const { return slurred_ && note_ < 0.2f; }
  float share() const { return share_; }
  // Where the string lies on the hair, from 0 to 1. A stroke that the arm lets run on for
  // longer goes the same way more slowly.
  float hair() const {
    const float gone = clamp(hair_ / (hair_long_ * max(turns_at_, 1.0f)), 0.0f, 1.0f);
    return way_ > 0.0f ? gone : 1.0f - gone;
  }
  float way() const { return way_; }
  float strength() const { return strength_; }
  // How much harder than usual the key or the finger on it leans in, from -0.7 to 0.3.
  float leant(float touch) const { return lerp(touch * (strength_ - 0.7f), fed_now_ - 0.7f, fed_share_); }
  // How loud a touch is, in powers of ten: evenly round the usual one, and ever farther
  // towards both ends. `off` is how far from the usual it is.
  static float reaches(const Instrument& is, float off) {
    const float soft = max(-0.12f - off, 0.0f) * 3.3333f, hard = max(off - 0.1f, 0.0f) * 9.0f;
    const float under = soft < 1.0f ? soft * std::sqrt(soft) : 1.0f + 0.4f * (soft - 1.0f);
    return 0.95f * off + 0.05f * (is.loud_far * min(hard, 1.5f) - is.soft_far * under);
  }
  // The rest of it, that is not in the speed: how lightly it lies on the string.
  float quiet() const { return quiet_; }
  // 1 while a stroke has just begun and the hand still looks for its place.
  float fresh() const { return joined_ ? 0.0f : 1.0f - smooth_step((since_ - 0.35f) * 5.0f); }
  // How far the note has opened, 0 to 1.
  float opened() const { return clamp(arch_, 0.0f, 1.3f); }
  // How much of the rosin's grain is heard: where the bow bites and where it
  // turns, and only a breath of it while the string sings.
  float scratch() const { return scratch_; }
  // 1 where a note goes over into the next and its edge is gone for a moment.
  float changing() const { return changing_; }
  // Between two bounces the stick trembles over a string that is choked by the
  // landing: it rings on for less than it would by itself.
  bool chokes() const { return on_ && damps_ > 0.0f && stroke_ == kThrown; }
  // Hair that comes down on a string that still swings takes most of that first.
  bool lands() const { return on_ && springs_ && stroke_ == kThrown && bounce_at_ < 0.013f; }
  // A short stroke ends with the hair lying still on the string.
  bool stopped() const { return stopped_; }
  // How much louder or softer than meant this one stroke comes out.
  float alike() const { return alike_; }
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
    strength_ += (strength_to_ - strength_) * min(1.0f, dt * (slurred() ? 90.0f : 16.0f));
    if (since_ < 0.0f && from_ == 0.0f) return;
    waver(ask.hand, dt, rng);
    if (ask.is->moves > 0.0f) walk(ask.is->moves * min(3.3333f * ask.hand, 2.0f), dt, rng);

    float touch = lerp(0.7f, strength_, ask.touch);
    float loud = 0.95f * (touch - 0.7f);
    if (ask.is->soft_far > 0.0f) loud = kInSpeed * reaches(*ask.is, touch - 0.7f);
    if (fed_ || fed_share_ > 0.0f) {
      // Speed and weight grow together, from a bow that hardly moves.
      const float k = min(1.0f, dt * 150.0f);
      fed_share_ += ((fed_ ? 1.0f : 0.0f) - fed_share_) * k;
      if (!fed_ && fed_share_ < 1.0e-4f) fed_share_ = 0.0f;
      fed_now_ += (fed_to_ - fed_now_) * k;
      touch = lerp(touch, fed_now_, fed_share_);
      loud = lerp(loud, 1.35f * (fed_now_ - 0.7f), fed_share_);
      if (ask.is->soft_far > 0.0f) loud = kInSpeed * reaches(*ask.is, touch - 0.7f);
    }
    if (ask.is->soft_far > 0.0f) quiet_ = std::pow(10.0f, loud * (1.0f - kInSpeed) / kInSpeed);
    const float full = ask.speed * ask.among * std::pow(10.0f, loud);
    float draw = 0.0f;    // share of the full speed, with its way
    float lay = 1.0f;     // share of the weight that goes with that speed
    float least = 0.35f;  // the weight never falls under what this share of the speed asks for
    float bite = 0.0f;
    leans_ = catches_ = 0.0f;
    switch (stroke_) {
      case kLong: long_bow(ask, full, period, dt, rng, &draw, &lay, &least, &bite); break;
      case kShort: short_stroke(ask, period, &draw, &lay, &least, &bite); break;
      case kThrown: thrown(ask, period, dt, rng, &draw, &lay, &least, &bite); break;
      case kTremolo: tremolo(ask, dt, rng, &draw, &lay, &least); break;
      default: draw = 0.0f; lay = 0.0f; break;
    }
    const float t = max(note_, 0.0f);
    scratch_ = (0.45f + 1.6f * bite + (turning_ ? 0.6f : 0.0f) + 2.2f * caught_ + (stroke_ == kTremolo ? 0.8f : 0.0f)) *
               (1.0f + noise_ * smooth_step(t * 120.0f) * (1.0f - smooth_step((t - 0.02f) * 16.0f)));
    // The hair is heard to take hold, however softly.
    if (ask.is->rustles > 0.0f && stroke_ == kLong && !joined_) scratch_ += ask.is->rustles * dig_ * (0.6f + strength_) * std::exp(-max(since_ - 0.02f, 0.0f) * 14.0f);
    // On a string that has just been given another length it takes a while to run smoothly again.
    settling_ = 0.0f;
    if (ask.is->settles > 0.0f && stroke_ == kLong && (joined_ || slurred_)) {
      settling_ = ask.is->settles * smooth_step(t * 12.0f) * std::exp(-t * 4.0f);
      scratch_ += 0.12f * settling_;
    }
    if (!turning_) caught_ -= caught_ * min(1.0f, dt * 22.0f);
    changing_ -= changing_ * min(1.0f, dt * (t < 0.008f ? 0.0f : 55.0f));
    own_ += (own_to_ - own_) * min(1.0f, dt * (slurred() ? 90.0f : 12.0f));
    if (!on_) return;
    if (stroke_ == kPlucked) {
      speed_ = weight_ = share_ = 0.0f;
      if (lifting_) on_ = false;
      return;
    }

    // Leaving: the bow slows and is lifted, softly or at once.
    if (lifting_) {
      away_ += dt;
      const float seconds = hurry_ > 0.0f ? hurry_ : clamp((springs_ ? 0.1f + 0.65f * min(ask.pace, 1.0f) + 0.35f * clamp(ask.pace - 1.0f, 0.0f, 0.4f) : 0.4f + 0.35f * min(ask.pace, 1.4f)) * ask.release * brisk_, 0.025f, 4.0f);
      const float left = min(1.0f, 1.0f - away_ / seconds);
      if (left <= 0.0f) {
        on_ = false;
        lifting_ = false;
        hurry_ = 0.0f;
        speed_ = weight_ = share_ = 0.0f;
        return;
      }
      // The weight goes first and the hand is still on its way when the hair
      // comes off, so the string is let go of and not held up.
      const float ease = smooth_step(left);
      draw *= 0.3f + 0.7f * ease;
      lay *= 0.2f + 0.8f * ease;
      least *= left;
      if (left < 0.4f) lay *= left * 2.5f;
    }

    // From whatever the bow was doing to what is asked of it now.
    speed_ = full * draw * (1.0f + waver_speed_ + (walk_[0] > 0.0f && springs_ ? 0.1f : 0.2f) * walk_[0] + kFlutter * ask.patchy * patch_) * (1.0f - 0.08f * easing);

    // Rosin lies on the hair in patches of a few millimetres, and they go by as
    // fast as the bow does: no two periods are quite alike.
    const float by = std::fabs(speed_) * dt * 330.0f;
    patch_ += (patch_to_ - patch_) * min(1.0f, 2.0f * by);
    patch_left_ -= by;
    if (patch_left_ <= 0.0f) {
      patch_left_ += 1.0f;
      patch_to_ = rng.bipolar();
    }

    // How heavily: between the two edges. Under the lower one the string slips
    // twice in a period, over the upper one it is not let go in time.
    const float going = speed_ < 0.0f ? -speed_ : speed_;
    const float v = max(going, least * full);
    const float slip_speed = v / place;
    const float warm = 0.5f * slip_speed * ask.soften;
    const float drop = ask.grip_drop * (1.0f - 1.0f / (1.0f + warm + warm * warm));
    const float edge = 2.0f * impedance * v / (place * max(drop, 0.02f));
    float p = clamp(ask.press + (0.22f + ask.is->leans_press) * (touch - 0.7f) + 0.10f * bite + leans_, -0.05f, 1.05f) - 0.5f;
    // A stick that falls has its own weight, however lightly the hand holds it.
    if (p < 0.0f && stroke_ == kThrown) p *= 0.4f;
    // The heavier the string and the nearer the bridge, the higher the lower edge.
    // Over the board a player lets the bow float, at the bridge it has to dig in,
    // and softly on a heavy string it is the slow bow that is soft, not the light one.
    const float out = ask.stands - 0.4f;
    const float heavy = 0.045f * clamp(impedance - ask.is->heavy_from, 0.0f, 0.8f) * clamp(1.0f + 5.0f * out, 0.0f, 1.0f) * (1.0f + 2.5f * max(0.7f - touch, 0.0f));
    const float middle = (ask.is->full_bow + heavy) * std::exp2((out < 0.0f ? 1.6f : (ask.is->thins > 0.0f ? 2.0f : 1.0f)) * out);
    share_ = middle * (p < 0.0f ? std::exp2(5.0f * p) : std::exp2(4.2f * p));
    // Hard at the bridge nobody holds the string to one slip: it is glass that is wanted.
    const float glass = ask.is->thins > 0.0f ? smooth_step((ask.stands - 0.76f) * 5.0f) : 0.0f;
    share_ = min(share_, 0.95f);
    if (ask.is->thins > 0.0f) share_ *= std::exp2((2.0f * ask.hand * patch_ * 3.3333f - 1.9f) * glass);
    // A player who hears the note break up leans in, one who hears it groan lets
    // up; whoever asks for a whisper or a crack gets it.
    const float care = (1.0f - smooth_step((std::fabs(p) - 0.24f) * 6.0f)) * (1.0f - glass);
    slips_ += static_cast<float>(slips) * (1.0f / 7.0f) - slips_ * min(1.0f, dt / (7.0f * period));
    if (since_turn_ > 4.0f * period && !lifting_) {
      // One firm push of a few periods, and then a moment to hear what it did. A
      // push that lasts would only find another way of slipping twice.
      const float periods = dt / period;
      lost_ -= periods;
      if (lost_ <= 0.0f && slips_ > 1.35f) {
        lost_ = kPush + kListen;
        firm_ = tries_ == 0 ? 0.3f : (tries_ == 1 ? 0.5f : -0.4f);
        tries_ = (tries_ + 1) % 3;
      }
      if (slips_ < 1.1f && lost_ <= 0.0f) tries_ = 0;
      lean_ += ((lost_ > kListen ? firm_ : 0.0f) - lean_) * min(1.0f, 0.7f * periods);
    }
    // Under some half a newton, more on a heavier string, hair does not catch.
    const float catching = kCatchWeight * impedance * catches_ * clamp(2.0f * ask.press, 0.0f, 1.0f);
    weight_ = max(edge * share_, catching) * lay * (1.0f + 0.3f * bite) * (1.0f + waver_weight_ + 0.22f * walk_[1] + ask.patchy * patch_) * std::exp2(1.44f * lean_ * care);
  }

 private:
  // Metres of hair that are used in this step. A soft bow is turned long before its end
  // and a loud one is held back a little; where the touch lets go it turns more gladly.
  float goes_by(const Asked& ask, float v, float dt) const {
    if (ask.is->turns_soft <= 0.0f) return v * dt;
    const float touch = lerp(strength_, fed_now_, fed_share_);
    const float lasts = ask.is->turns_loud * std::exp2(std::log2(ask.is->turns_soft / ask.is->turns_loud) * clamp(1.2f - 1.2f * touch, 0.0f, 1.0f));
    const float eases = fed_ && fed_to_ < fed_now_ - 0.01f && hair_ > 0.5f * hair_long_ ? 2.5f : 1.0f;
    return hair_long_ * eases * dt / clamp(hair_long_ / max(v, 1.0e-3f), 0.85f * lasts, 1.15f * lasts);
  }

  // The other way with the bow, from the speed it has now.
  void turn(Rng& rng, float hand) {
    turned_from_ = way_ * arch_;
    way_ = -way_;
    hair_ = 0.0f;
    since_turn_ = 0.0f;
    turning_ = true;
    // One change of bow is hardly heard, and at the next the hand lets it be heard.
    turns_in_ = turns_least_ * std::exp(min(3.3333f * hand, 2.0f) * 0.4f * clamp(rng.gaussian(), -1.1f, 1.7f));
    odd_ = 1.0f + 0.5f * hand * rng.bipolar();
    turns_at_ = 1.0f + 0.9f * hand * rng.bipolar();
    eased_ = slows_ * (0.1f + 0.22f * rng.uniform());
    // It never comes back quite as it went: a little nearer or farther, and rosin bites.
    walk_to_[2] = walk_mid_[2] = clamp(rng.gaussian(), -1.6f, 1.6f) * min(3.3333f * hand, 1.5f);
    caught_ = 1.0f;
  }

  // What becomes of a note: how far under its best it begins, when it is at its
  // best, how far it falls and whether it sinks away for good. Every note has a
  // way of its own, and that comes from where it stands in the line, from which
  // way the bow goes and from what happens to come out.
  void plan(const Asked& ask, Rng& rng, bool joined) {
    const float loose = min(ask.hand * 3.3333f, 2.0f);
    const float lean = ask.tension * min(loose, 1.0f);
    // However loose the hand, a note is not left without its best.
    const float free = min(loose, 1.3f);
    // A down bow has its weight at the beginning, an up bow gains it on its way.
    const float up = way_ < 0.0f ? 1.0f : -1.0f;
    // Quick notes are parts of one gesture and are not opened one by one.
    const float slow = smooth_step((ask.pace - 0.12f) * 1.6f);
    from_db_ = (joined ? 8.0f : 11.0f) * (0.3f + 0.7f * slow) * clamp(1.0f + 0.12f * loose * up + 0.42f * free * clamp(rng.gaussian(), -1.6f, 1.2f), 0.05f, 1.6f);
    // A line is not a row of swells: under a joined note the bow goes on, and what
    // the note still gains is little and comes late.
    if (joined && slurred_) from_db_ = slow * free * (rng.uniform() < 0.15f ? 0.4f + 1.0f * rng.uniform() : 0.4f * rng.uniform());
    // On its way up a note is still growing where it would otherwise be over its best.
    peak_at_ = std::exp2(0.7f * lean + 0.25f * loose * up + 0.55f * free * clamp(rng.gaussian(), -1.7f, 1.4f));
    falls_db_ = 3.7f * clamp(1.0f - 0.45f * lean - 0.2f * loose * up + 0.45f * loose * clamp(rng.gaussian(), -1.6f, 2.0f), 0.0f, 2.6f);
    // Behind the goal of a line the bow is let run out: some notes die under it.
    dies_ = rng.uniform() < 0.14f * min(loose, 1.0f) * (1.0f - 1.6f * lean) ? 1.2f + 2.6f * rng.uniform() : 0.3f * loose * rng.uniform();
    // And under it all the arm breathes once or twice over a long note.
    breath_db_ = 1.5f * loose * (0.4f + 0.6f * rng.uniform());
    breath_ = rng.uniform();
    breath_step_ = 0.32f + 0.4f * rng.uniform();
  }

  // How loud the arm draws at this moment of the note, and the breath between two
  // notes. How long a note takes to open goes with the pace of the line. A finger
  // that presses on the glass does this itself, and then the arm keeps out of it.
  float shape(const Asked& ask, float dt) {
    const float open = clamp((0.12f + 0.48f * clamp(ask.pace, 0.1f, 1.7f)) * peak_at_, 0.09f, 2.4f);
    const float t = max(note_, 0.0f);
    const float opened = smooth_step(0.1f + 0.9f * t / open);
    const float gone = smooth_step((t - 1.05f * open) / (0.7f + 1.2f * open));
    const float hold = 1.0f - 0.8f * fed_share_;
    breath_ += breath_step_ * dt;
    if (breath_ >= 1.0f) breath_ -= 1.0f;
    const float dying = min(dies_ * max(0.0f, t - 1.3f * open), 15.0f);
    const float swings = breath_db_ * (0.4f + 0.8f * SineTable::lookup(breath_)) * smooth_step(t * 0.8f - (slurred_ ? 0.4f : 0.2f));
    const float down = 2.0f * ask.swell * hold * (from_db_ * (1.0f - opened) + falls_db_ * gone + dying + swings - 3.0f * ask.tension * min(3.3333f * ask.hand, 1.0f));
    // The arm has weight: it goes from where the last note left it.
    down_ += (down - down_) * (fresh_ ? 1.0f : min(1.0f, dt * (slurred() ? 90.0f : 17.0f)));
    fresh_ = false;
    // The breath of a join: deepest at its own moment, healed some 70 ms later.
    const float off = (t - sinks_at_) * (t < sinks_at_ ? 1.0f / (sinks_at_ + 0.012f) : 1.0f / heals_);
    const float dip = t > 0.0f || changing_ > 0.0f ? sunk_ * (1.0f - smooth_step(std::fabs(off))) : 0.0f;
    leans_ = 0.14f * ask.swell * hold * (1.5f * (slurred_ ? 0.8f + 0.2f * opened : opened) - 0.4f - gone);
    // It leans a little farther in, and nearer to the bridge, where the line does.
    return db_to_gain(own_ * hold - down_) * (1.0f - dip);
  }

  void waver(float hand, float dt, Rng& rng) {
    waver_left_ -= dt;
    if (waver_left_ <= 0.0f) {
      waver_left_ = 0.09f + 0.16f * rng.uniform();
      if (rng.uniform() < 0.3f) waver_to_place_ = clamp(1.1f * hand * rng.gaussian(), -0.7f, 0.7f);
      waver_to_speed_ = 0.4f * hand * rng.bipolar();
      waver_to_weight_ = 0.15f * hand * rng.bipolar();
    }
    waver_place_ += (waver_to_place_ - waver_place_) * min(1.0f, dt * 2.5f);
    const float k = min(1.0f, dt * 9.0f);
    waver_speed_ += (waver_to_speed_ - waver_speed_) * k;
    waver_weight_ += (waver_to_weight_ - waver_weight_) * k;
  }

  // The arm is alive under a held note: now a quick lean, now a long one, and the speed,
  // the weight and the place know nothing of one another.
  void walk(float far, float dt, Rng& rng) {
    for (int k = 0; k < 3; ++k) {
      walk_left_[k] -= dt;
      if (walk_left_[k] <= 0.0f) {
        const float u = rng.uniform();
        walk_left_[k] = 0.16f + 1.1f * u * u;
        walk_to_[k] = far * clamp(rng.gaussian(), -1.7f, 1.7f);
        walk_step_[k] = 2.6f / walk_left_[k];
      }
      walk_mid_[k] += (walk_to_[k] - walk_mid_[k]) * min(1.0f, dt * walk_step_[k]);
      walk_[k] += (walk_mid_[k] - walk_[k]) * min(1.0f, dt * 14.0f);
    }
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
    float seconds = max((slurred_ && joined_ ? 0.012f : joined_ ? min(ask.attack, 0.05f) : ask.attack * hurried) * haste_, slurred_ && joined_ ? 0.0f : 4.0f * period);
    // Out of the air a slow note comes in its own time, a quick or a hard one at once.
    if (ask.is->opens > 0.0f && !joined_ && from_ == 0.0f) seconds *= 1.0f + ask.is->opens * clamp(1.6f - 1.2f * strength_, 0.0f, 1.0f) * smooth_step((ask.pace - 0.35f) * 2.0f);
    // From one bow straight into the next it is a turn like any other.
    if (from_ * way_ < 0.0f) seconds = min(seconds, max(0.035f, 4.0f * period));
    if (runs_) seconds = 0.014f;
    const float turn_seconds = turns_in_;
    const float start = runs_ ? 0.5f * way_ * arch_ : from_ / max(full, 1.0e-4f);
    float arch = shape(ask, dt);
    arch_ = arch;
    // However softly it is meant, a bow that all but stands lets no string speak.
    const float slowest = lerp(kSlowest, kCatch, 1.0f - smooth_step((since_ - 0.12f) * 4.0f)) / max(full, 0.01f);
    arch = min(std::sqrt(arch * arch + slowest * slowest), max(arch, 1.0f));
    // The hand moves before the weight lets the string go, so the hair is on its
    // way when it catches: a string pulled from full rest keeps one waiting for
    // twice as many periods.
    const float moves = from_ != 0.0f ? 0.0f : min(0.045f / max(full * arch, 1.0e-3f), clamp(0.2f + 20.0f * period, 0.25f, 0.45f)) * clamp(since_ / period, 0.0f, 1.0f);
    const float up = (runs_ ? 0.0f : moves) + (1.0f - (runs_ ? 0.0f : moves)) * speeding(since_ / seconds);
    float going = way_ * arch, turns = 0.0f;
    if (turning_) {
      const float t = since_turn_ / turn_seconds;
      const float s = smooth_step(t);
      going = turned_from_ + (way_ * arch - turned_from_) * s;
      // Where it stands still it all but floats, or it would choke the string.
      turns = min(1.0f, 2.0f * (1.0f - std::fabs(2.0f * s - 1.0f)));
      *lay *= 1.0f - ask.is->turn_floats * turns;
      if (t >= 1.0f) turning_ = false;
    } else if (since_turn_ < since_) {
      // The hand leans in behind the turn until the hair has hold again.
      *lay *= 1.0f + 0.5f * std::exp(-(since_turn_ - turn_seconds) / (5.0f * period));
    }
    *draw = start + (going - start) * up;
    if (since_ >= seconds || start * way_ <= 0.0f) {
      const float used = goes_by(ask, *draw * way_ > 0.0f ? *draw * way_ * full : 0.0f, dt);
      hair_ += used;
      if (ask.is->turns_soft > 0.0f) {
        // The arm slows into a turn and is some hundredths of a second getting under way again.
        const float left = (hair_long_ * turns_at_ - hair_) * dt / max(used, 1.0e-7f);
        // A soft bow is quicker about it, or the string would be gone before it is back.
        const float loud = smooth_step(1.6f * lerp(strength_, fed_now_, fed_share_) - 0.1f);
        if (since_turn_ < since_) *draw *= 1.0f + 0.4f * (1.0f - loud) * (1.0f - smooth_step(since_turn_ * 10.0f));
        *draw *= 1.0f - loud * eased_ * (turning_ ? 1.0f : max(1.0f - smooth_step(left * 11.0f), (since_turn_ < since_ ? 1.0f - smooth_step((since_turn_ - turn_seconds) * 9.0f) : 0.0f)));
      }
    }
    if (!turning_ && hair_ > hair_long_ * (ask.is->turns_soft > 0.0f ? turns_at_ : 0.93f + 0.06f * odd_ - 0.06f) && !lifting_) {
      note_ = 0.15f * (0.4f + ask.pace);  // the note goes on, and grows once more
      noise_ = 0.0f;
      sunk_ = 0.0f;
      turn(rng, ask.hand);
      slurred_ = false;
      plan(ask, rng, true);
    }
    const float quick = clamp(1.0f - (ask.attack - 0.02f) / 0.4f, 0.0f, 1.0f);
    // The weight is there before the speed is: that is what a start holds on to.
    const float held = joined_ ? 0.85f : (0.06f + min(quick * quick, 0.75f)) * (1.0f - 0.6f * ask.swell * (1.0f - quick));
    const float fresh = 1.0f - smooth_step((since_ - max(0.1f, 7.0f * period)) * 5.0f);
    catches_ = fresh;
    *least = lerp(min(held, 0.3f), held, fresh) * (1.0f - 0.8f * turns);
    *bite = (joined_ ? 0.2f : quick * (0.75f + 1.2f * strength_) * dig_) * std::exp(-max(since_, 0.0f) / (0.05f + 5.0f * period));
  }

  // The bow bites, runs and is off again, and the string rings.
  void short_stroke(const Asked& ask, float period, float* draw, float* lay, float* least, float* bite) {
    const float rise = clamp((springs_ ? 0.45f * lasts_ : 0.25f) * ask.attack, 0.006f, 0.06f) + period;
    const float length = springs_ ? lasts_ * min(0.055f + 5.0f * period + 0.25f * ask.attack, max(0.6f * ask.pace, 0.035f + period))
                                  : 0.075f + 7.0f * period + 0.25f * ask.attack;
    const float t = since_ / length;
    const float start = 0.0f;
    *draw = way_ * 1.5f * speeding(since_ / rise) * (1.0f - 0.55f * smooth_step(t)) + start;
    *lay = t < 0.72f ? 1.0f : clamp((1.0f - t) * 3.5714f, 0.0f, 1.0f);
    *least = 0.5f;
    if (springs_) {
      // It begins from the string and ends on it: the bow stands, and lies there still.
      const float over = (since_ - length) / 0.045f;
      stopped_ = over > -0.15f;
      *draw *= alike_ * (1.0f - smooth_step(3.0f * t - 2.0f));
      *lay = over < 0.0f ? 1.0f : 1.0f - smooth_step(over);
      if (over < 1.0f) return bites(period, bite);
    }
    bites(period, bite);
    if (t >= 1.0f) rest();
  }
  void bites(float period, float* bite) const { *bite = (0.7f + 0.6f * strength_) * std::exp(-since_ / (0.02f + 1.5f * period)); }

  // The stick is let fall and springs back by itself, lower and sooner each time.
  void thrown(const Asked& ask, float period, float dt, Rng& rng, float* draw, float* lay, float* least, float* bite) {
    const float gap = (1.0f / ask.stroke_rate) * std::pow(0.9f, static_cast<float>(bounce_)) * odd_;
    const float height = std::pow(0.84f, static_cast<float>(bounce_));
    bounce_at_ += dt;
    if (springs_) {
      // One touch: it lands, is heaviest soon, and is off again while the string rings.
      const float stays = min(ask.is->touches + ask.is->touches_more * period, 0.62f * min(gap, max(ask.pace, 0.06f))) * lasts_;
      const float w = bounce_at_ / stays;
      *draw = way_ * 1.5f * alike_ * (0.35f + 0.65f * height) * (0.2f + 0.8f * smooth_step(1.3f * w));
      *lay = w < 1.0f ? 1.9f * height * SineTable::lookup(0.5f * std::sqrt(w)) : 0.0f;
      *least = 0.6f;
      // The hair is heard before the string has come round to it.
      *bite = 1.3f * std::exp(-bounce_at_ / 0.018f);
      if (w >= 1.0f && (sprung_ || bounce_ >= 9)) return rest();
      if (bounce_at_ >= gap) {
        bounce_at_ -= gap;
        ++bounce_;
        odd_ = 1.0f + 0.2f * ask.hand * rng.bipolar();
        lasts_ = 1.0f + min(0.8f * ask.hand, 0.5f) * rng.bipolar();
        alike_ = db_to_gain(5.0f * ask.hand * clamp(rng.gaussian(), -2.0f, 2.0f));
        if (gap < 0.034f) rest();
      }
      return;
    }
    const float contact = min(0.36f * gap, 0.05f);
    const float u = bounce_at_ / contact;
    *draw = way_ * 1.35f * (0.35f + 0.65f * height) * min(1.0f, since_ / 0.012f);
    *lay = u < 1.0f ? 2.2f * height * SineTable::lookup(0.5f * u) : 0.0f;
    damps_ = u >= 1.0f ? 1.0f : 0.0f;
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
    hair_ = hair_long_ * (0.72f + 0.1f * u);
  }

  void rest() {
    on_ = false;
    speed_ = weight_ = share_ = 0.0f;
  }

  float hair_long_ = 0.66f;  // metres, some two feet
  float quiet_ = 1.0f, alike_ = 1.0f;
  bool runs_ = false;
  float turns_at_ = 1.0f, eased_ = 0.3f, caught_ = 0.0f, lasts_ = 1.0f;  // when it turns next, the bite of that, and how long a stroke is against the usual
  bool springs_ = false, sprung_ = false, stopped_ = false;
  float slows_ = 1.0f, turns_least_ = 0.027f, heals_ = 0.03f;
  float settling_ = 0.0f;
  bool slurred_ = false;     // it goes on from the note before
  float note_ = 0.0f;        // seconds since this note began, in whatever bow
  float strength_to_ = 0.7f, sunk_ = 0.0f, dig_ = 1.0f, haste_ = 1.0f, brisk_ = 1.0f, arch_ = 1.0f, leans_ = 0.0f, scratch_ = 1.0f;
  float waver_place_ = 0.0f, waver_to_place_ = 0.0f;
  float walk_[3] = {}, walk_mid_[3] = {}, walk_to_[3] = {}, walk_left_[3] = {}, walk_step_[3] = {};
  float sinks_at_ = 0.03f, noise_ = 0.0f, changing_ = 0.0f, own_ = 0.0f, own_to_ = 0.0f;
  float from_db_ = 8.0f, peak_at_ = 1.0f, falls_db_ = 10.0f, dies_ = 0.0f, down_ = 0.0f;
  float turns_in_ = 0.05f;
  float breath_db_ = 0.0f, breath_ = 0.0f, breath_step_ = 0.4f;
  bool fresh_ = true;
  bool fed_ = false;
  float fed_to_ = 0.7f, fed_now_ = 0.7f, fed_share_ = 0.0f;
  bool on_ = false, lifting_ = false, joined_ = false, turning_ = false, pluck_ready_ = false;
  int stroke_ = kLong, bounce_ = 0, tries_ = 0;
  float way_ = 1.0f, strength_ = 0.7f, speed_ = 0.0f, weight_ = 0.0f, share_ = 0.0f, from_ = 0.0f;
  float since_ = 0.0f, since_turn_ = 0.0f, hair_ = 0.0f, turned_from_ = 0.0f, odd_ = 1.0f;
  float lean_ = 0.0f, firm_ = 0.0f, lost_ = 0.0f, slips_ = 1.0f, away_ = 0.0f, hurry_ = 0.0f, pluck_ = 0.0f;
  float patch_ = 0.0f, patch_to_ = 0.0f, patch_left_ = 0.0f;
  float damps_ = 0.0f, catches_ = 0.0f;
  float bounce_at_ = 0.0f, beat_left_ = 0.0f, beat_long_ = 1.0f;
  float waver_speed_ = 0.0f, waver_weight_ = 0.0f, waver_to_speed_ = 0.0f, waver_to_weight_ = 0.0f, waver_left_ = 0.0f;
};

}  // namespace bowed
}  // namespace livemix
