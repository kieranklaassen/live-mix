#pragma once

// The keys that are down, what each finger does on its own, and which of the
// two oscillators a key is given to.
//
// Together: the newest key has both, and when it is let go the newest of those
// still down has them again.
//
// Apart: one key has both. With two down the lower has the first oscillator
// and the higher the second. A third key takes the one whose note lies nearer
// to it, so a tune moves over a bass that is held and the bass stays; when it
// is let go, the nearest key that waits takes its place. The lower of the two
// always has the first.

#include <cmath>

#include "../../kit/math.h"

namespace livemix {
namespace two_gates {

// What a finger does to its note after it has struck it. Nothing, until told.
struct Finger {
  float bend = 0.0f;    // semitones
  float press = -1.0f;  // under 0: none sent, the note is as it was struck
  float slide = 0.5f;
};

struct Key {
  int id = 0;
  float hz = 0.0f;
  float gain = 0.0f;
  Finger finger;
};

class Hand {
 public:
  static constexpr int kMaxKeys = 16;

  void reset() {
    count_ = 0;
    of_[0] = of_[1] = Key();
    has_[0] = has_[1] = false;
  }

  int held() const { return count_; }
  // The key an oscillator has, or null when no finger is on it.
  const Key* of(int oscillator) const { return has_[oscillator] ? &of_[oscillator] : nullptr; }
  bool shared() const { return has_[0] && has_[1] && of_[0].id == of_[1].id; }
  const Key* find(int id) const {
    const int i = index_of(id);
    return i < 0 ? nullptr : &keys_[i];
  }

  void press(int id, float hz, float gain, bool apart) {
    release(id, apart);  // struck twice with no key up between: it is a new key
    if (count_ == kMaxKeys) {
      const int oldest = keys_[0].id;
      release(oldest, apart);
    }
    Key key;
    key.id = id;
    key.hz = hz;
    key.gain = gain;
    keys_[count_++] = key;
    if (!apart || count_ == 1) {
      give(&key, &key);
      return;
    }
    if (count_ == 2) {
      in_order(keys_[0], key);
      return;
    }
    const Key low = has_[0] ? of_[0] : keys_[count_ - 2];
    const Key high = has_[1] ? of_[1] : keys_[count_ - 2];
    in_order(apart_by(key, low) <= apart_by(key, high) ? high : low, key);
  }

  void release(int id, bool apart) {
    const int i = index_of(id);
    if (i < 0) return;
    const Key gone = keys_[i];
    remove(id);
    const bool first = has_[0] && of_[0].id == id, second = has_[1] && of_[1].id == id;
    if (!first && !second) return;
    if (count_ == 0) {
      has_[0] = has_[1] = false;
      return;
    }
    if (!apart) {
      give(&keys_[count_ - 1], &keys_[count_ - 1]);
      return;
    }
    if (count_ == 1) {
      // The other one goes on with its key; this one keeps its note while its gate falls.
      if (first) has_[0] = false;
      if (second) has_[1] = false;
      if (first && second) give(&keys_[0], &keys_[0]);
      return;
    }
    const Key other = first && second ? keys_[count_ - 1] : (first ? of_[1] : of_[0]);
    int nearest = -1;
    for (int k = 0; k < count_; ++k) {
      if (keys_[k].id == other.id) continue;
      if (nearest < 0 || apart_by(keys_[k], gone) < apart_by(keys_[nearest], gone)) nearest = k;
    }
    in_order(other, keys_[nearest]);
  }

  // The way the oscillators are shared has changed: the keys that are down are given out anew.
  void share(bool apart) {
    if (count_ == 0) return;
    const Key newest = keys_[count_ - 1];
    if (!apart || count_ == 1) {
      give(&newest, &newest);
      return;
    }
    in_order(keys_[count_ - 2], newest);
  }

  void move(int id, int axis, float value) {
    const int i = index_of(id);
    if (i < 0) return;
    set(keys_[i].finger, axis, value);
    for (int o = 0; o < 2; ++o) {
      if (of_[o].id == id) of_[o].finger = keys_[i].finger;
    }
  }

  static void set(Finger& finger, int axis, float value) {
    if (axis == 0) finger.bend = kit::clamp(value, -48.0f, 48.0f);
    if (axis == 1) finger.press = kit::clamp(value, 0.0f, 1.0f);
    if (axis == 2) finger.slide = kit::clamp(value, 0.0f, 1.0f);
  }

 private:
  static float apart_by(const Key& a, const Key& b) {
    const float ratio = a.hz / b.hz;
    return ratio < 1.0f ? 1.0f / ratio : ratio;
  }
  int index_of(int id) const {
    for (int i = 0; i < count_; ++i) {
      if (keys_[i].id == id) return i;
    }
    return -1;
  }
  void remove(int id) {
    const int i = index_of(id);
    if (i < 0) return;
    for (int k = i + 1; k < count_; ++k) keys_[k - 1] = keys_[k];
    --count_;
  }
  void give(const Key* first, const Key* second) {
    of_[0] = *first;
    of_[1] = *second;
    has_[0] = has_[1] = true;
  }
  // At one pitch the key that was there first has the first oscillator.
  void in_order(const Key& there, const Key& come) {
    if (come.hz < there.hz) {
      give(&come, &there);
    } else {
      give(&there, &come);
    }
  }

  Key keys_[kMaxKeys];  // in the order they went down
  Key of_[2];
  bool has_[2] = {false, false};
  int count_ = 0;
};

}  // namespace two_gates
}  // namespace livemix
