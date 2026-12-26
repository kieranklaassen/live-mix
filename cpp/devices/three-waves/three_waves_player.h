#pragma once

// Who plays Three Waves: the keys that are down, the way from one to the next,
// and the other hand, which leans on a long note.

#include "../../kit/kit.h"

namespace livemix {
namespace three_waves {

// One key, and what the finger on it has said since it came down.
struct Key {
  int id = -1;
  float pitch = 0.0f;  // log2 of its frequency
  float touch = 0.0f;
  float bend = 0.0f;    // octaves
  float press = -1.0f;  // less than none until the finger presses by itself
  float slide = 0.5f;
  bool bent = false;

  float force() const { return press >= 0.0f ? press : touch; }
  // A touch that is hardly one is hardly heard, and none is not.
  float faint() const { return press >= 0.0f ? 1.0f : kit::min(20.0f * touch, 1.0f); }
};

// The keys that are down, in the order they came. The newest plays.
class Keys {
 public:
  static constexpr int kMost = 16;
  void clear() { count_ = 0; }
  int count() const { return count_; }
  const Key& newest() const { return keys_[count_ - 1]; }

  void down(const Key& key) {
    if (count_ == kMost) drop(0);
    keys_[count_++] = key;
  }
  // True if it was down; `*played` says whether it was the one that plays.
  bool up(int id, bool* played) {
    for (int i = 0; i < count_; ++i) {
      if (keys_[i].id != id) continue;
      *played = i == count_ - 1;
      drop(i);
      return true;
    }
    return false;
  }
  Key* find(int id) {
    for (int i = 0; i < count_; ++i) {
      if (keys_[i].id == id) return &keys_[i];
    }
    return nullptr;
  }

 private:
  void drop(int index) {
    for (int i = index; i + 1 < count_; ++i) keys_[i] = keys_[i + 1];
    --count_;
  }
  Key keys_[kMost];
  int count_ = 0;
};

// The voltage of the keys, held in a capacitor behind the glide's resistor. It
// is always the same share of the way that is gone in the same time, so a short
// way and a long one take as long to be nearly there, and the long one longer to
// be in tune. A second, smaller capacitor behind it rounds the start. The
// resistor passes a little better upwards than down, and with `life` it is
// never quite the same twice.
class Glide {
 public:
  void clear() { first_ = away_ = 0.0f; }
  // From `away` octaves off the new key to it, within a hundredth in `seconds` times `unlike`.
  void go(float away, float seconds, float ticks_a_second, float unlike) {
    first_ = away_ = away;
    const float up = away < 0.0f ? 0.88f : 1.14f;
    const float tau = seconds * up * unlike * (1.0f / 5.2f) * ticks_a_second;
    slow_ = std::exp(-1.0f / kit::max(tau, 0.05f));
    quick_ = std::exp(-4.0f / kit::max(tau, 0.05f));
  }
  float next() {
    first_ *= slow_;
    away_ = first_ + (away_ - first_) * quick_;
    if (std::fabs(away_) < 1.0e-7f && std::fabs(first_) < 1.0e-7f) first_ = away_ = 0.0f;
    return away_;
  }
  float now() const { return away_; }

 private:
  float first_ = 0.0f, away_ = 0.0f, slow_ = 0.0f, quick_ = 0.0f;
};

// The other hand. A note that is held for longer than a moment gets a vibrato
// that comes late and is never the same two turns running, and a lean: the hand
// opens the sound a little, stays, and gives way. Each note is another one.
// Where the finger on the key bends or presses by itself, this hand lets go.
class Hand {
 public:
  void init(float ticks_a_second) {
    ticks_ = ticks_a_second;
    lean_ease_ = 1.0f - std::exp(-1.0f / (0.07f * ticks_));
    depth_ease_ = 1.0f - std::exp(-1.0f / (0.05f * ticks_));
    rng_.seed(0x3A7E51D3u);
    turn_ = uneven_ = vibrato_ = 0.0f;
    this_wide_ = next_wide_ = 1.0f;
    gone_ = false;
    clear();
  }

  void clear() {
    age_ = lean_ = depth_ = 0.0f;
    begin();
  }

  // A new note under it: what it leans now eases off, and it begins again.
  void begin() {
    age_ = 0.0f;
    waits_ = 0.32f + 0.30f * rng_.uniform();
    comes_ = 0.45f + 0.35f * rng_.uniform();
    most_ = 1.0f + 0.22f * rng_.bipolar();
    top_ = 0.95f + 0.75f * rng_.uniform();
    speed_ = 5.3f + 0.45f * rng_.bipolar();
    wide_ = 1.0f + 0.2f * rng_.bipolar();
  }

  void let_go() { gone_ = true; }
  void take() { gone_ = false; }

  // One tick. `bends` and `presses`: the finger does it by itself.
  void tick(bool bends, bool presses) {
    age_ += 1.0f / ticks_;
    // The lean: up to its top like half a wave, then slowly down to 0.35 of it.
    float to = 0.0f;
    if (!presses && !gone_ && age_ > 0.12f) {
      const float t = (age_ - 0.12f) / top_;
      to = t < 1.0f ? 0.5f - 0.5f * kit::SineTable::cos_lookup(0.5f * t) : 0.35f + 0.65f * std::exp(-(t - 1.0f) * 0.8f);
      to *= most_;
    }
    lean_ += (to - lean_) * lean_ease_;

    const float late = kit::clamp((age_ - waits_) / comes_, 0.0f, 1.0f);
    const float width = bends || gone_ ? 0.0f : late * late * (3.0f - 2.0f * late) * wide_ * (0.55f + 0.45f * lean_);
    depth_ += (width - depth_) * depth_ease_;
    turn_ += speed_ * (1.0f + 0.1f * uneven_) / ticks_;
    if (turn_ >= 1.0f) {
      // Each turn is another one, in its time and in its width.
      turn_ -= 1.0f;
      uneven_ = 0.5f * uneven_ + 0.7f * rng_.bipolar();
      next_wide_ = 1.0f + 0.22f * rng_.bipolar();
    }
    // Its width changes where the finger passes the middle.
    if (turn_ < 0.02f) this_wide_ = next_wide_;
    // Rounder at the top than at the foot, about its own middle.
    const float wave = kit::SineTable::lookup(turn_) + 0.12f * kit::SineTable::lookup(2.0f * turn_ + 0.2f);
    vibrato_ = wave * depth_ * this_wide_;
  }

  // The wheel a slow wave is let in with: a little at once, all of it once the
  // note has settled.
  float wheel() const {
    const float t = kit::clamp((age_ - 0.14f) * 2.0f, 0.0f, 1.0f);
    return 0.12f + 0.88f * t * t * (3.0f - 2.0f * t);
  }
  float lean() const { return lean_; }
  float vibrato() const { return vibrato_; }

 private:
  kit::Rng rng_;
  float ticks_ = 3000.0f, lean_ease_ = 0.0f, depth_ease_ = 0.0f;
  float age_ = 0.0f, lean_ = 0.0f, depth_ = 0.0f, vibrato_ = 0.0f, turn_ = 0.0f;
  float waits_ = 0.4f, comes_ = 0.6f, most_ = 1.0f, top_ = 1.2f, speed_ = 5.3f, wide_ = 1.0f;
  float uneven_ = 0.0f, this_wide_ = 1.0f, next_wide_ = 1.0f;
  bool gone_ = false;
};

}  // namespace three_waves
}  // namespace livemix
