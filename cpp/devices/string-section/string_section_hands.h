#pragma once

#include "string_section_player.h"

namespace livemix {
namespace string_section {

// The hands of one player. See string_section_player.h.

// Where a note is played. A player stays near where the hand is, keeps off the high
// places of the low strings, and has a leaning of their own towards the dark or the
// clear string: where two would do, two players of a desk choose apart.
inline int Player::choose_string(float note, bool stays) {
  const float leaning = 6.0f * low_string_ + 2.5f * rng_.bipolar();
  const Kind& kind = kKinds[group_];
  int best = 0;
  float least_cost = 1.0e9f;
  for (int s = 0; s < 4; ++s) {
    const float up = note - kind.open[s];
    float cost = 0.0f;
    if (up < -0.3f) {
      cost = s == 0 ? 60.0f : 1000.0f - 10.0f * static_cast<float>(s);
    } else {
      cost = 0.28f * std::fabs(up - at_) + max(0.0f, up - 7.5f) * (s == 3 ? 0.25f : 1.1f);
      if (up < 0.5f && s > 0) cost += 5.0f;  // an open string stands out of a group
      cost += leaning * static_cast<float>(s);
      if (stays && s == string_) cost -= 3.5f;
    }
    if (cost < least_cost) {
      least_cost = cost;
      best = s;
    }
  }
  return best;
}

// A bow for each note: it starts with weight, gives most at once and lets go early.
inline void Player::leans() {
  if (way_kind_ != kEachBow) return;
  plan_.from_db *= 0.3f;
  plan_.opens *= 0.4f;
  plan_.falls_db = 13.0f + 1.6f * plan_.falls_db;
  bite_ += 0.7f;
}

// Another bow is another stroke: it lasts as long as it lasts, lies a little elsewhere
// and has a colour of its own.
inline void Player::new_bow(float loose) {
  lasts_ = std::exp(0.3f * loose * clamp(rng_.gaussian(), -1.5f, 1.5f));
  tint_ = 2.2f * loose * clamp(rng_.gaussian(), -1.6f, 1.6f);
  shifts_ = 0.05f * loose * clamp(rng_.gaussian(), -1.6f, 1.6f);
  falls_ = 1.0f - db_to_gain(-3.0f - 5.0f * rng_.uniform());
}

inline void Player::roll(const Asked& ask, bool goes_on) {
  const float loose = 2.0f * ask.hand;
  roll_waits_ = plan_.roll_waits * std::exp(0.45f * loose * clamp(rng_.gaussian(), -2.0f, 2.0f));
  roll_grows_ = 0.12f + 0.9f * roll_waits_ * (0.7f + 0.6f * rng_.uniform());
  roll_wide_ = plan_.roll_wide * broad_ * std::exp(0.22f * loose * clamp(rng_.gaussian(), -2.0f, 2.0f));
  roll_rate_ = plan_.roll_rate * quick_ * (1.0f + 0.04f * loose * rng_.bipolar());
  rolls_left_ = 0.8f + 2.6f * rng_.uniform();
  rolls_now_ = 1.0f;
  roll_since_ = goes_on ? roll_waits_ + 0.6f * roll_grows_ : 0.0f;
}

// A note of its own, from the string.
inline void Player::begin(const Asked& ask) {
  const bool sounding = on_;
  plan_ = cue_gesture_;
  key = cue_key_;
  way_kind_ = ask.way;
  trembles_ = way_kind_ == kTrembling;
  string_ = choose_string(cue_note_, false);
  to_ = from_ = at_ = cue_note_ - kKinds[group_].open[string_];
  asks_wood_ = true;
  travel_ = 1.0f;
  fall_ = true;
  // The finger falls a little beside the place, each time elsewhere, and the ear
  // draws it in.
  miss_ = 0.01f * (6.0f + 16.0f * ask.tuning) * clamp(rng_.gaussian(), -2.0f, 2.0f) * 2.0f * ask.hand;
  mend_ = way_kind_ == kPlucked ? 0.0f : (trembles_ ? 18.0f : 14.0f);
  rolled_ = 0.0f;
  roll(ask, false);
  if (rng_.uniform() < 0.3f) turn_ = rng_.uniform();
  on_ = true;
  heard_turn_ = false;
  hushed_ = false;
  lifting_ = false;
  turning_ = false;
  way_ = trembles_ && rng_.uniform() < 0.5f ? -plan_.way : plan_.way;
  towards_ = way_;
  since_ = since_turn_ = note_age_ = 0.0f;
  // Nobody has as much hair left as another when a chord begins.
  hair_ = kHair * (0.02f + 1.4f * ask.hand * rng_.uniform());
  new_bow(2.0f * ask.hand);
  behind_ = 0.02f + 0.5f * ask.apart * rng_.uniform();
  takes_ = 1.0f + 2.0f * ask.hand * (0.45f * rng_.uniform() - 0.25f);
  if (!sounding) {
    speed_ = 0.0f;
    down_ = 100.0f;
  }
  bite_ = 1.0f + 0.7f * ask.hand * rng_.bipolar();
  if (way_kind_ == kPlucked) shifts_ *= 2.6f;  // every finger finds its own place
  touch_ = std::exp(0.45f * ask.hand * clamp(rng_.gaussian(), -2.0f, 2.0f));
  lands_ = 1.0f + 0.4f * ask.hand * rng_.bipolar();
  moved_ = slaps_ = thumps_ = 0.0f;
  leans();
  attack_ = ask.attack * std::sqrt(kKinds[group_].slow) * std::exp(0.5f * ask.hand * clamp(rng_.gaussian(), -1.8f, 1.8f)) * clamp(0.35f + 0.9f * plan_.pace, 0.5f, 1.9f) * (way_kind_ == kEachBow ? 0.45f : 1.0f);
  own_from_ = clamp(1.0f + 0.7f * ask.hand * rng_.gaussian(), 0.2f, 2.0f);
  own_opens_ = std::exp(0.6f * ask.hand * clamp(rng_.gaussian(), -1.8f, 1.8f));
  own_falls_ = clamp(1.0f + 0.9f * ask.hand * rng_.gaussian(), 0.0f, 2.5f);
  own_db_ = 1.6f * ask.hand * rng_.gaussian();
  breath_ = plan_.breath + 0.12f * rng_.bipolar();
  own_breath_ = 1.0f + 0.35f * rng_.bipolar();
  odd_ = 1.0f + (way_kind_ == kShort ? 0.6f : (rests() ? 0.3f : 0.24f)) * ask.hand * rng_.bipolar();
  beat_long_ = 0.1f;
  beat_left_ = trembles_ ? 0.06f * rng_.uniform() : 0.0f;
  dip_ = 0.0f;
  dip_left_ = 0.0f;
  changing_ = 0.0f;
  stops_ = 0.0f;
  if (way_kind_ == kShort && (ring_ > 0.0f || sounding)) stops_ = 0.008f + 0.012f * late_;
  ring_ = 0.0f;
  held_ = 1.0f;
  pull_ = way_kind_ == kPlucked ? 1 : 0;
}

// The next note of a line, in the same bow or with a turn of it.
inline void Player::join(const Asked& ask, bool turns) {
  const Kind& kind = kKinds[group_];
  plan_ = cue_gesture_;
  // Within a bow a note goes on from where the one before had got to, and does not
  // begin its swell from below again.
  if (!turns) plan_.from_db = clamp(down_ + own_db_, 0.0f, 1.3f);
  leans();
  key = cue_key_;
  lifting_ = false;
  const float goes = cue_note_ - (kind.open[string_] + at_);
  const float far = std::fabs(goes);
  const float loose = 2.0f * ask.hand;
  const bool slides = !turns && far > 0.4f && rng_.uniform() < plan_.slides;
  const int s = slides && cue_note_ > kind.open[string_] - 0.3f && cue_note_ < kind.open[string_] + 26.0f ? string_ : choose_string(cue_note_, far < 5.5f);
  if (s != string_) {
    // Another string: the finger is there already when the bow gets to it.
    string_ = s;
    at_ = from_ = to_ = cue_note_ - kind.open[s];
    travel_ = 1.0f;
    fall_ = true;
    mend_ = 14.0f;
  } else {
    from_ = at_;
    to_ = cue_note_ - kind.open[s];
    // A slide is heard; a step is only the time a finger takes to fall or to let go,
    // and a jump is a switch.
    const float haste = clamp(1.6f * plan_.pace, 0.45f, 1.0f);
    float seconds = slides ? (0.055f + 0.06f * rng_.uniform() + 0.006f * far) * (0.55f + 1.5f * ask.slide)
                           : 0.02f * std::exp(0.55f * loose * clamp(rng_.gaussian(), -1.8f, 1.6f));
    seconds = clamp(seconds * haste, 0.004f, 0.4f);
    if (seconds < 0.008f || (far > 2.5f && !slides)) {
      at_ = to_;
      travel_ = 1.0f;
      fall_ = true;
    } else {
      travel_ = 0.0f;
      travel_step_ = 1.0f / seconds;
    }
  }
  asks_wood_ = true;
  miss_ = 0.01f * (3.0f + 11.0f * ask.tuning) * clamp(rng_.gaussian(), -2.0f, 2.0f) * loose;
  roll(ask, rolled_ > 0.3f && rng_.uniform() < 0.8f);
  note_age_ = 0.0f;
  own_from_ = clamp(1.0f + 0.7f * ask.hand * rng_.gaussian(), 0.0f, 2.0f) * (turns ? 1.0f : 0.6f);
  own_opens_ = std::exp(0.6f * ask.hand * clamp(rng_.gaussian(), -1.8f, 1.8f));
  own_falls_ = clamp(1.0f + 0.9f * ask.hand * rng_.gaussian(), 0.0f, 2.5f);
  own_db_ = 1.6f * ask.hand * rng_.gaussian();
  // Some give at the join, some do not; in a group nobody's gap is heard alone.
  dip_ = rng_.uniform() < 0.3f ? 0.0f : 1.0f - db_to_gain(-plan_.dip * (0.4f + 1.4f * rng_.uniform()));
  dip_at_ = 0.003f + 0.014f * rng_.uniform();
  dip_back_ = (0.018f + 0.034f * rng_.uniform()) * clamp(1.6f * plan_.pace, 0.5f, 1.0f);
  // With a bow each there is a breath of air between two notes, longer when there is time.
  if (turns && way_kind_ == kEachBow) {
    dip_ = 1.0f - (1.0f - dip_) * db_to_gain(-9.0f - 8.0f * rng_.uniform());
    dip_back_ *= 1.5f;
  }
  changing_ = 1.0f;
  // With a new stroke, or a new note under trembling bows, everybody leans in once.
  if (way_kind_ == kEachBow) accent(4.5f * (0.5f + rng_.uniform()), 0.11f);
  if (trembles_) accent(8.0f * (0.5f + rng_.uniform()), 0.2f);
  // In a run each note has its own small push of the finger or the arm, never two alike.
  const float runs = clamp((0.24f - plan_.pace) * 14.0f, 0.0f, 1.0f);
  if (runs > 0.0f) {
    dip_ = max(dip_, runs * (1.0f - db_to_gain(-1.6f - 3.4f * rng_.uniform())));
    accent(runs * loose * (0.4f + 2.4f * rng_.uniform() * rng_.uniform()), 0.045f);
  }
  if (turns) {
    turned_from_ = towards_;
    way_ = plan_.way == way_ ? -way_ : plan_.way;
    towards_ = -towards_;
    heard_turn_ = false;
    hair_ = kHair * 0.03f;
    new_bow(loose);
    since_turn_ = 0.0f;
    turning_ = true;
    turn_long_ = 0.05f * std::exp(0.5f * loose * clamp(rng_.gaussian(), -1.2f, 1.6f) * 0.5f);
  }
}

inline void Player::step(const Asked& ask, const Felt* felt, float gain, float dt) {
  if (cue_ != kNothing) {
    cue_in_ -= dt;
    if (cue_in_ <= 0.0f) {
      const int which = cue_;
      cue_ = kNothing;
      if (which == kStarts || !on_ || way_kind_ != ask.way) {
        begin(ask);
      } else {
        join(ask, which == kTurnsTo);
      }
    }
  }
  if (stops_in_ >= 0.0f) {
    stops_in_ -= dt;
    if (stops_in_ < 0.0f && on_ && way_kind_ != kThrown) {
      lifting_ = true;
      away_ = 0.0f;
    }
  }
  if (!on_ && ring_ <= 0.0f) return;
  const float follow = min(1.0f, dt * 220.0f);
  const Felt none;
  if (!felt) felt = &none;
  // Nobody follows a leader's finger to the hair: some are a little behind.
  const float own = follow * (1.0f - 0.5f * late_);
  bend_ = std::fabs(felt->bend - bend_) < 1.0e-4f ? felt->bend : bend_ + (felt->bend - bend_) * own;
  slide_ += (felt->slide - slide_) * own;
  // One hand leads the swell and forty follow, some at once and some late, and each
  // makes as much of it as they like.
  followed_ = followed_ < 0.0f || since_ == 0.0f ? ask.swell : followed_ + (ask.swell - followed_) * min(1.0f, dt / behind_);
  const float swell = followed_ < 0.004f ? followed_ : 0.65f * std::pow(followed_ * (1.0f / 0.65f), takes_);
  const float asked = felt->pressed ? felt->press * swell * (1.0f / 0.65f) : swell * (1.0f + 1.4f * ask.touch * (gain - 0.7f));
  const float meant = clamp(asked, ask.swell > 0.0f && !felt->pressed ? 0.02f : 0.0f, 1.0f);
  if (since_ == 0.0f && !turning_) {
    // Out of a much softer note a new one starts with an accent.
    const float up = on_ && way_kind_ != kPlucked && was_ > 0.0f ? loudness(meant) - loudness(was_) : 0.0f;
    if (up > 5.0f) accent(clamp(0.5f * up, 0.0f, 6.0f), 0.09f);
    dynamic_ = colour_ = meant;
    leads_ = 0.0f;
    bend_ = felt->bend;
    slide_ = felt->slide;
  }
  // The hair leans in before the bow goes faster: a swell is dense first and loud then.
  colour_ += (meant - colour_) * min(1.0f, dt * (26.0f - 8.0f * late_));
  dynamic_ += (meant - dynamic_) * min(1.0f, dt * (meant > dynamic_ && since_ > 0.0f ? 13.0f - 5.0f * late_ : 22.0f - 8.0f * late_));
  leads_ += (clamp(50.0f * (colour_ - dynamic_), 0.0f, 1.0f) - leads_) * min(1.0f, dt * 9.0f);
  was_ = dynamic_;
  // Softly the bow goes away from the bridge, strongly it comes nearer.
  leaning_.step(rng_, dt, 0.25f, 1.7f);
  straying_.step(rng_, dt, 0.3f, 2.5f);
  hurrying_.step(rng_, dt, 0.25f, 1.7f);
  const float place = ask.place + stands_ + moved_ + shifts_ + 0.11f * ask.hand * straying_.value + 0.9f * (slide_ - 0.5f) + 0.16f * clamp((colour_ - 0.65f) * (colour_ < 0.65f ? 0.5f : 0.7f), -1.0f, 0.35f);
  knob_ = clamp(place, 0.0f, 1.0f);
  // Quite near the bridge the hair is too light for that place: the string slips more
  // than once in a period, its own note comes and goes and the whistling does too.
  glass_ = smooth_step((knob_ - 0.72f) * 4.2f);
  flicker_left_ -= dt;
  if (flicker_left_ <= 0.0f) {
    flicker_left_ = 0.04f + 0.13f * rng_.uniform();
    flicker_to_ = rng_.uniform();
  }
  flicker_ += (flicker_to_ - flicker_) * min(1.0f, dt * 22.0f);
  if (felt->pressed && way_kind_ == kPlucked) held_ += (0.15f + 1.2f * felt->press - held_) * own;
  hand(ask, dt);
  arm(ask, gain, dt);
  watch_bow(dt);
}

inline void Player::accent(float db, float seconds) {
  accent_ = max(accent_, db);
  accent_long_ = seconds;
}

inline void Player::hand(const Asked& ask, float dt) {
  if (travel_ < 1.0f) {
    travel_ += travel_step_ * dt;
    // It leaves at once and settles slowly.
    at_ = travel_ >= 1.0f ? to_ : from_ + (to_ - from_) * smooth_step(std::sqrt(travel_));
    if (travel_ > 1.0f) travel_ = 1.0f;
  }
  miss_ -= miss_ * min(1.0f, dt * (5.5f - 2.5f * late_));
  // Within a note the pitch wanders by a few cents.
  drift_left_ -= dt;
  if (drift_left_ <= 0.0f) {
    drift_left_ = 0.2f + 0.4f * rng_.uniform();
    drift_to_ = 0.01f * (1.0f + 5.0f * ask.tuning) * rng_.gaussian();
  }
  drift_ += (drift_to_ - drift_) * min(1.0f, dt * 4.0f);
  roll_since_ += dt;
  const Kind& kind = kKinds[group_];
  const float loose = 2.0f * ask.hand;
  const bool rolls = ask.vibrato > 0.0f && !ask.harmonics && way_kind_ != kShort && way_kind_ != kThrown && to_ > 0.4f;
  const float grown = rolls ? smooth_step((roll_since_ - roll_waits_) / roll_grows_) * (travel_ < 1.0f ? 0.6f : 1.0f) : 0.0f;
  // In a long note a hand now and then comes to rest for a moment and takes up again.
  rolls_left_ -= dt;
  if (rolls_left_ <= 0.0f) {
    const bool rests = rolls_now_ == 1.0f;
    rolls_now_ = rests ? 1.0f - min(1.0f, loose * (0.55f + 0.45f * rng_.uniform())) : 1.0f;
    rolls_left_ = rests ? 0.25f + 0.7f * rng_.uniform() : 0.9f + 3.0f * rng_.uniform();
  }
  rolled_ += (grown * rolls_now_ - rolled_) * min(1.0f, dt * (rolls_now_ < 1.0f || roll_since_ > 1.5f ? 6.0f : 14.0f));
  if (rolled_ > 1.0e-3f) {
    const float warm = clamp(1.2f * arch_ - 0.2f, 0.0f, 1.2f);
    turn_ += kind.roll * ask.vibrato_rate * roll_rate_ * (1.0f + rate_drift_) * (0.86f + 0.08f * rolled_ + 0.06f * warm) * dt;
    if (turn_ >= 1.0f) {
      turn_ -= 1.0f;
      rate_drift_ = 0.45f * rate_drift_ + 0.46f * ask.hand * rng_.bipolar();
      wide_drift_ = clamp(0.4f * wide_drift_ + 0.8f * ask.hand * rng_.bipolar(), -0.6f, 0.7f);
    }
    wander_ += (rng_.bipolar() - wander_) * min(1.0f, dt * 30.0f);
    const float s = SineTable::lookup(turn_);
    const float wide = 2.0f * ask.vibrato * kind.wide * rolled_ * roll_wide_ * (1.0f + wide_drift_) * (0.75f + 0.35f * warm) * (0.12f + 1.36f * smooth_step(0.12f + 0.8f * colour_));
    sway_ = wide * (s + 0.12f * SineTable::lookup(2.0f * turn_) - 0.04f + 0.8f * wander_);
  } else {
    sway_ = 0.0f;
  }
}

// Keeps the place along the hair for the readings, and changes nothing that is heard. A
// long bow is counted by its hair, a short one by the way it goes; and a bow in the air
// comes back to its middle.
inline void Player::watch_bow(float dt) {
  if (on_ && trembles_) {
    hair_at_ = hair_ / kHair;
  } else if (on_ && (way_kind_ == kJoined || way_kind_ == kEachBow)) {
    hair_at_ = way_ > 0.0f ? hair_ / kHair : 1.0f - hair_ / kHair;
  } else {
    hair_at_ += on_ ? speed_ * dt / 0.65f : (0.5f - hair_at_) * min(1.0f, 4.0f * dt);
  }
  hair_at_ = clamp(hair_at_, 0.01f, 0.99f);
}

inline void Player::arm(const Asked& ask, float gain, float dt) {
  const Kind& kind = kKinds[group_];
  struck_ = dynamic_;
  if (!on_) {
    speed_ = weight_ = 0.0f;
    ring_ -= dt;
    if (ring_ <= 0.0f && cue_ == kNothing) key = -1;
    return;
  }
  since_ += dt;
  since_turn_ += dt;
  note_age_ += dt;
  const float note_hz = midi_to_hz(kind.open[string_] + to_);
  const float period = 1.0f / note_hz;
  const float loose = 2.0f * ask.hand;

  if (way_kind_ == kPlucked) {
    speed_ = weight_ = 0.0f;
    const float ring = kind.ring * 0.8f / note_hz;
    arch_ = 0.7f;
    // Softly by the thumb far from the bridge, strongly by a finger nearer to it.
    moved_ = 0.65f * (clamp(dynamic_, 0.0f, 1.0f) - 0.65f);
    // Pulled so hard that the string comes back against the board: it knocks there and
    // rattles while it swings that far.
    snaps_ = gain > 0.95f && dynamic_ > 0.75f;
    thumps_ -= thumps_ * min(1.0f, dt / (0.004f + 0.4f * period));
    slaps_ = snaps_ && since_ > 0.012f ? std::exp(-(since_ - 0.012f) / (0.006f + 0.7f * period)) : 0.0f;
    if (slaps_ < 0.02f) slaps_ = 0.0f;
    weight_ = 14.0f * kind.impedance[string_] * slaps_ * slaps_;
    if (lifting_ || since_ > 1.3f * ring + 0.1f) {
      on_ = false;
      lifting_ = false;
      ring_ = min(0.12f + ask.release, 1.3f * ring);
    }
    return;
  }

  // How the note is shaped: with the group, and a little by oneself.
  const float opens = clamp(plan_.opens * own_opens_, 0.07f, 2.5f);
  const float opened = smooth_step(0.1f + 0.9f * note_age_ / opens);
  const float gone = smooth_step((note_age_ - 0.8f * opens) / (0.5f + 1.3f * opens));
  breath_ += plan_.breath_rate * own_breath_ * dt;
  if (breath_ >= 1.0f) breath_ -= 1.0f;
  waver_left_ -= dt;
  if (waver_left_ <= 0.0f) {
    waver_left_ = 0.1f + 0.2f * rng_.uniform();
    waver_to_ = 1.1f * loose * clamp(rng_.gaussian(), -2.0f, 2.0f);
  }
  waver_ += (waver_to_ - waver_) * min(1.0f, dt * 7.0f);
  const float swings = plan_.breath_db * SineTable::lookup(breath_) * smooth_step(note_age_ - 0.3f);
  // While somebody swells the whole group, a note's own rise and fall stands back.
  const float down = 2.0f * ask.breath * (1.0f - 0.8f * leads_) * (plan_.from_db * own_from_ * (1.0f - opened) + plan_.falls_db * own_falls_ * gone + swings) - own_db_;
  down_ = down_ > 60.0f ? down : down_ + (down - down_) * min(1.0f, dt * 15.0f);
  arch_ = db_to_gain(-down_);
  float dip = 0.0f;
  if (dip_ > 0.0f && note_age_ < 0.25f) {
    const float off = (note_age_ - dip_at_) * (note_age_ < dip_at_ ? 1.0f / (dip_at_ + 0.012f) : 1.0f / dip_back_);
    dip = dip_ * (1.0f - smooth_step(std::fabs(off)));
  }
  changing_ -= changing_ * min(1.0f, dt * (note_age_ < 0.008f ? 0.0f : 55.0f));

  // A string wants some speed to sing at all. What is softer than that is not a
  // slower bow but one that floats, farther from the ear.
  if (accent_ > 0.02f) accent_ -= accent_ * min(1.0f, dt / accent_long_);
  const float level = loudness(dynamic_) - down_ + strong_ + accent_ + plan_.lean_db + (waver_ + 2.4f * loose * hurrying_.value) * (1.0f - 0.7f * leads_);
  const float starts = way_kind_ == kJoined || way_kind_ == kEachBow ? 1.0f - smooth_step((since_ - max(0.08f, 7.0f * period)) * 6.0f) : 0.0f;
  const float drawn = max(level, -13.0f + 8.0f * starts);
  fade_ = db_to_gain(level - drawn) * smooth_step(dynamic_ * 40.0f);
  const float full = kind.bow * db_to_gain(drawn);
  float draw = 0.0f, lay = 1.0f, bite = 0.0f, catches = 0.0f, least = 0.3f;
  if (way_kind_ == kShort) {
    // The arm gets going, and on a low string the string takes its time as well.
    const float length = min(0.1f + 6.0f * period + 0.25f * ask.attack, 0.03f + 2.0f * period + 0.3f * plan_.pace) * plan_.length * odd_;
    const float rise = min((0.08f + 2.0f * period + 0.12f * ask.attack) * touch_ , 0.75f * length);
    const float t = max(0.0f, since_ - stops_) / length;
    draw = way_ * 1.5f * smooth_step(max(0.0f, since_ - stops_) / rise) * (1.0f - 0.5f * smooth_step(1.6f * t - 0.6f));
    // One lifts early and lets it ring, another stays to the end.
    const float leaves = clamp(0.7f + 0.3f * (lands_ - 1.0f) / max(0.4f * ask.hand, 0.05f), 0.45f, 0.95f);
    lay = t < leaves ? 1.0f : clamp((1.0f - t) / (1.0f - leaves), 0.0f, 1.0f);
    bite = 0.8f * bite_ * std::exp(-since_ / (0.018f + 1.2f * period));
    least = 0.35f;
    catches = 1.0f;
    if (t >= 1.0f) {
      on_ = false;
      ring_ = min(0.6f + ask.release, 1.3f * kind.ring / note_hz);
      speed_ = weight_ = 0.0f;
      return;
    }
  } else if (way_kind_ == kThrown) {
    // The bow comes down already on its way, lands heavily, builds the note while it
    // gives, and is in the air again: the string and the wood are left to ring.
    const float strong = clamp(dynamic_, 0.05f, 1.0f);
    const float length = clamp((0.085f + 2.0f * period) * (0.75f + 0.4f * strong) * touch_, 0.022f, min(0.12f, 0.02f + 0.55f * plan_.pace));
    const float t = since_ / length;
    moved_ = 0.4f * (strong - 0.65f);
    draw = way_ * 1.4f * (0.12f + 0.88f * smooth_step(1.15f * t)) * odd_;
    lay = lands_ * (0.6f + 0.55f * std::exp(-2.5f * t)) * clamp((1.0f - t) * 2.2f, 0.0f, 1.0f);
    bite = (0.25f + 0.9f * strong * strong) * bite_ * std::exp(-since_ / (0.006f + 0.8f * period));
    least = 0.55f;
    catches = 0.6f + 0.6f * strong;
    if (t >= 1.0f) {
      on_ = false;
      ring_ = 1.3f * kind.ring / note_hz;
      speed_ = weight_ = 0.0f;
      return;
    }
  } else if (way_kind_ == kTrembling) {
    beat_left_ -= dt;
    if (beat_left_ <= 0.0f) {
      // Nobody counts: each arm goes at its own pace, now faster and now slower, and one
      // direction is a little longer than the other.
      beat_long_ = (1.0f + (0.06f + 0.38f * ask.hand) * rng_.bipolar() + 0.16f * loose * way_ * strong_) / (ask.beats * (0.87f + 0.26f * late_) * (1.0f + 0.12f * loose * hurrying_.value));
      beat_left_ += beat_long_;
      if (beat_left_ <= 0.0f) beat_left_ = beat_long_;
      way_ = -way_;
      odd_ = db_to_gain((0.6f + 4.4f * ask.hand) * clamp(rng_.gaussian(), -1.6f, 1.3f));
    }
    const float u = clamp(1.0f - beat_left_ / beat_long_, 0.0f, 1.0f);
    const float s = SineTable::lookup(0.5f * u);
    draw = way_ * s * (1.6f - 0.6f * s) * odd_ * smooth_step(since_ / max(attack_, 0.02f)) * 1.15f;
    lay = 0.95f;
    hair_ = kHair * (0.72f + 0.12f * (way_ > 0.0f ? u : 1.0f - u));
  } else {
    const float seconds = max(attack_, 4.5f * period);
    // The hand is on its way before the weight lets the string go.
    const float moves = min(0.04f / max(full, 1.0e-3f), 0.3f) * clamp(since_ / (1.5f * period), 0.0f, 1.0f);
    const float up = moves + (1.0f - moves) * smooth_step(since_ / seconds);
    float going = towards_;
    if (turning_) {
      const float s = smooth_step(since_turn_ / turn_long_);
      const float there = 1.0f - std::fabs(2.0f * s - 1.0f);
      if (heard_turn_) {
        // A good arm keeps the string singing through a turn, and it only sinks. Which
        // way the hair runs nobody hears, so here it goes on as it did.
        going *= 1.0f - 0.8f * min(1.0f, loose) * falls_ * there;
      } else {
        going = turned_from_ + (towards_ - turned_from_) * s;
        lay *= 1.0f - 0.6f * there;
      }
      if (since_turn_ >= turn_long_) turning_ = false;
    } else if (since_turn_ < since_) {
      lay *= 1.0f + 0.6f * std::exp(-(since_turn_ - turn_long_) / (5.0f * period));
    }
    draw = going * up * (1.0f - dip);
    // A soft bow lasts six seconds and more, a loud one two.
    hair_ += kHair * dt / (lasts_ * 1.7f * std::exp2(1.9f * (1.0f - clamp(dynamic_, 0.0f, 1.0f))));
    if (!turning_ && !lifting_ && hair_ > kHair) {
      // Everybody turns when their own hair is used up, so a held chord never stops.
      way_ = -way_;
      hair_ = 0.0f;
      since_turn_ = 0.0f;
      turning_ = true;
      new_bow(loose);
      turn_long_ = lerp(0.05f, 0.06f + 0.06f * rng_.uniform(), min(1.0f, loose));
      heard_turn_ = true;
    }
    const float quick = clamp(1.0f - (attack_ - 0.02f) / 0.4f, 0.0f, 1.0f);
    const float fresh = 1.0f - smooth_step((since_ - max(0.09f, 6.0f * period)) * 5.0f);
    least = lerp(0.12f, 0.12f + 0.5f * quick * quick, fresh);
    catches = fresh;
    bite = quick * 0.8f * bite_ * std::exp(-since_ / (0.04f + 4.0f * period));
  }

  if (lifting_) {
    away_ += dt;
    const float seconds = clamp(ask.release * (0.75f + 0.5f * late_) * (since_ < 0.25f ? 0.5f : 1.0f), 0.03f, 4.0f);
    const float left = 1.0f - away_ / seconds;
    if (left <= 0.0f) {
      on_ = lifting_ = false;
      ring_ = min(0.15f + ask.release, 1.3f * kind.ring / note_hz);
      speed_ = weight_ = 0.0f;
      return;
    }
    const float ease = smooth_step(left);
    draw *= 0.3f + 0.7f * ease;
    lay *= (0.2f + 0.8f * ease) * min(1.0f, left * 2.5f);
    least *= left;
  }

  speed_ = full * draw;
  // How heavily the bow lies: between the edge under which the string slips twice
  // in a period and the one over which it is not let go in time.
  const float z = kind.impedance[string_];
  const float v = max(std::fabs(speed_), least * full);
  const float warm = 0.5f * (v / place_) * kSoftens;
  const float drop = (kCold - kWarm) * (1.0f - 1.0f / (1.0f + warm + warm * warm));
  const float edge = 2.0f * z * v / (place_ * max(drop, 0.02f));
  const float p = clamp(ask.press + (colour_ < 0.65f ? 0.06f : 0.2f) * (colour_ - 0.65f) + 0.2f * leads_ + 0.1f * loose * leaning_.value + (way_kind_ == kShort ? 0.03f : 0.1f) * bite - 0.08f * height(), 0.0f, 1.05f) * 0.76f - 0.38f;
  const float out = knob_ - 0.4f;
  const float middle = 0.15f * std::exp2((out < 0.0f ? 1.6f : 1.35f) * out);
  const float share = min(middle * std::exp2((p < 0.0f ? 4.0f : 4.2f) * p), 0.95f);
  const float catching = 0.6f * z * catches * clamp(2.0f * ask.press, 0.0f, 1.0f);
  weight_ = max(edge * share, min(catching, 0.5f * edge)) * (1.0f - glass_ * (0.22f + 0.6f * flicker_)) * lay * (1.0f + 0.3f * bite);
  // The string goes on singing while the bow turns, softer, and then the rosin takes hold
  // of it again. A soft beginning is heard to touch it as well.
  if (heard_turn_) {
    const float t = since_turn_ / turn_long_;
    fade_ *= 1.0f - 0.4f * min(1.0f, loose) * falls_ * (t < 0.5f ? smooth_step(2.2f * t) : 1.0f - smooth_step((t - 0.5f) * 1.6f));
    if (t > 4.0f) heard_turn_ = false;
  }
  const float grips = (heard_turn_ && since_turn_ > 0.5f * turn_long_ ? std::exp(-(since_turn_ - 0.5f * turn_long_) / 0.035f) : 0.0f) +
                      (way_kind_ == kJoined && since_ < 0.3f ? 1.3f * std::exp(-since_ / 0.04f) * clamp(1.6f - 1.6f * dynamic_, 0.0f, 1.0f) : 0.0f);
  // Hair and rosin are heard before the string has found its note, and most at the front
  // of a stroke of its own.
  const float front = max(0.0f, since_ - stops_);
  rub_ = way_kind_ == kThrown || way_kind_ == kPlucked ? 0.0f : full * bite_ * kFront[way_kind_] * smooth_step(front / 0.007f) * std::exp(-max(0.0f, front - 0.012f - 1.5f * period) / (0.01f + period));
  scratch_ = 0.5f + 1.6f * min(1.0f, loose) * grips + (way_kind_ == kShort ? 2.6f : 1.5f) * bite + (turning_ ? 0.5f : 0.0f) + (trembles_ ? 0.6f : 0.0f);
}

}  // namespace string_section
}  // namespace livemix
