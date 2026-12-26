#pragma once

// String Section, from the players to the sound. See string_section.h.

#include "string_section.h"

namespace livemix {

inline void StringSection::init(float sample_rate) {
  using namespace string_section;
  init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
  kit::SineTable::init();
  const float rate = this->sample_rate();
  // A whole number of the ears' samples, and never more than a row works out at once.
  clock_.reset(kit::clamp_int(4 * static_cast<int>(rate / 1500.0f + 0.5f), 16, Row::kStretch));
  dt_ = static_cast<float>(clock_.period) / rate;
  for (int r = 0; r < kRowsInAll; ++r) rows_[r].init(r / kRowsOfGroup, r % kRowsOfGroup, rate);
  stage_.init(rate);
  room_.init(rate);
  kit::Smoother* smoothers[] = {&volume_, &room_mix_, &mute_};
  for (kit::Smoother* s : smoothers) s->set_time(kSmoothingSeconds, rate);
  for (Key& key : keys_) key = Key();
  now_ = last_on_ = 0;
  count_ = 0;
  live_ = false;
  dealt_ = true;
  again_ = false;
  returns_in_ = 0.0f;
  slept_ = true;
  muted_ = -1.0f;
  idle_.reset(rate, 0.3f);
  for (int id = 0; id < kNumParams; ++id) apply(id);
  wake();
}

inline void StringSection::set_param(int id, float value) {
  if (store_param(id, value)) apply(id);
}

inline void StringSection::apply(int id) {
  using namespace string_section;
  const float x = param(id);
  const bool ramp = primed() && live_;
  switch (id) {
    case kPart: seat(); break;
    case kSeats:
      seat();
      volume_.set(kit::db_to_gain(param(kVolume)) * seats_gain_, ramp);
      break;
    case kWay: {
      const int way = static_cast<int>(x + 0.5f);
      again_ = again_ || (live_ && way != ask_.way);
      ask_.way = way;
      break;
    }
    case kFingers: ask_.harmonics = x > 0.5f; break;
    case kSwell: ask_.swell = x; break;
    case kBreath: ask_.breath = x; break;
    case kAttack: ask_.attack = x; break;
    case kRelease: ask_.release = x; break;
    case kPress: ask_.press = x; break;
    case kPlace: ask_.place = x; break;
    case kMute: mute_.set(x, ramp); break;
    case kVibrato: ask_.vibrato = x; break;
    case kVibratoRate: ask_.vibrato_rate = x; break;
    case kSlide: ask_.slide = x; break;
    case kApart: ask_.apart = x; break;
    case kTuning: ask_.tuning = x; break;
    case kHand: ask_.hand = x; break;
    case kStrokes: ask_.beats = x; break;
    case kTouch: ask_.touch = x; break;
    case kWidth: stage_.go_to(x, !ramp); break;
    case kRoom:
      room_.set_size(x);
      room_mix_.set(x * (0.7f + 0.5f * x), ramp);
      break;
    case kVolume: volume_.set(kit::db_to_gain(x) * seats_gain_, ramp); break;
    default: break;
  }
}

// Everything that runs by itself starts from the same place, whenever it is that
// the first key after a silence comes.
inline void StringSection::wake() {
  using namespace string_section;
  kit::Smoother* smoothers[] = {&volume_, &room_mix_, &mute_};
  for (kit::Smoother* s : smoothers) s->snap(s->target);
  clock_.counter = 0;
  hands_.seed(0x57A6Eu + 7919u * count_);
  pace_ = 1.0f;
  usual_ = 0.0f;
  last_on_ = now_ - static_cast<long>(sample_rate());
  again_ = false;
  returns_in_ = 0.0f;
  for (int g = 0; g < kGroups; ++g) {
    middle_[g] = 0.0f;
    ways_[g] = -1.0f;
    strokes_[g] = 0;
    tides_[g] = lags_[g] = string_section::Wander();
    swells_[g] = ask_.swell;
  }
  if (slept_) {
    stage_.silence();
    room_.silence();
    slept_ = false;
  }
}

inline void StringSection::control() {
  using namespace string_section;
  if (returns_in_ > 0.0f) {
    returns_in_ -= dt_;
    if (returns_in_ <= 0.0f) dealt_ = false;
  }
  deal();
  stage_.step();
  if (again_) begin_again();
  if (mute_.value != muted_) {
    muted_ = mute_.value;
    for (Row& row : rows_) row.set_mute(muted_);
  }
  bool alive = false, cleared = false;
  for (Key& key : keys_) key.players = 0;
  // One hand is on the swell, and five groups follow it, each in its own time.
  Asked asked[kGroups];
  const bool alone = static_cast<int>(param(kPart) + 0.5f) != 0;
  for (int g = 0; g < kGroups; ++g) {
    tides_[g].step(hands_, dt_, 0.7f, 3.5f);
    lags_[g].step(hands_, dt_, 0.5f, 2.0f);
    const float behind = 0.02f + ask_.apart * 0.1f * (1.0f + 0.7f * clamp(lags_[g].value, -1.0f, 1.6f));
    swells_[g] += (ask_.swell - swells_[g]) * min(1.0f, dt_ / behind);
    const float moves = clamp(150.0f * std::fabs(ask_.swell - swells_[g]), 0.0f, 1.0f);
    asked[g] = ask_;
    asked[g].swell = swells_[g] * (1.0f + (alone ? 0.5f : 1.0f) * ask_.breath * 0.36f * tides_[g].value * (1.0f - 0.95f * moves));
  }
  for (Row& row : rows_) {
    row.control(asked[(&row - rows_) / kRowsOfGroup], keys_, clock_.period, dt_);
    alive = alive || row.awake();
    if (!cleared && row.needs_clearing()) {
      row.clear();
      cleared = true;
    }
    for (const Player& one : row.players) {
      alive = alive || one.waits();
      const int k = one.wanted_key();
      if (k >= 0) ++keys_[k].players;
      if (one.key >= 0 && one.key != k) ++keys_[one.key].players;
    }
  }
  if (alive) return;
  for (const Key& key : keys_) alive = alive || key.id >= 0 || key.deals;
  live_ = alive;
}

inline void StringSection::process(int frames) {
  using namespace string_section;
  frames = begin_block(frames);
  if (!idle_.wake(live_)) {
    silence_output(frames);
    slept_ = true;
    return;
  }
  clear_input(frames);
  int done = 0;
  while (done < frames) {
    const int at = clock_.counter;
    if (at == 0 && live_) control();
    const int n = kit::clamp_int(frames - done, 1, clock_.period - at);
    clock_.counter = at + n >= clock_.period ? 0 : at + n;
    if (live_) {
      now_ += n;
      for (int r = 0; r < kRowsInAll; ++r) {
        if (rows_[r].awake()) stage_.place(r, n, rows_[r].run(n, at));
      }
    }
    for (int i = done; i < done + n; ++i) {
      float left, right, far_left, far_right, room_left, room_right;
      stage_.take(&left, &right, &far_left, &far_right);
      mute_.next();
      room_.process(far_left, far_right, &room_left, &room_right);
      const float wet = room_mix_.next(), volume = volume_.next() * kOutput;
      out_left_[i] = kit::soft_clip((left + wet * room_left) * volume);
      out_right_[i] = kit::soft_clip((right + wet * room_right) * volume);
    }
    done += n;
  }
  idle_.settle(output_peak(frames), frames);
}

// What the eye may want, from the basses at the back to the first violins in front: of
// each four who sit together the note of the first and how loud they are, and then of
// each of the forty the place of the bow.
inline float StringSection::meter(int index) const {
  using namespace string_section;
  if (index < 0 || !live_) return 0.0f;
  if (index >= 2 * kRowsInAll) {
    const int chair = index - 2 * kRowsInAll;
    return chair < 4 * kRowsInAll ? rows_[chair / 4].players[chair % 4].bow_at() : 0.0f;
  }
  const Row& row = rows_[index / 2];
  if (index % 2 == 1) return row.awake() ? row.level() : 0.0f;
  return row.awake() && row.players[0].sounds() ? row.players[0].note() : 0.0f;
}

}  // namespace livemix
