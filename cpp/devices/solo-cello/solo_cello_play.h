#pragma once

// Solo Cello, keys and strings: which finger goes where. See solo_cello.h.

#include "solo_cello.h"

namespace livemix {

inline void SoloCello::note_on(int note_id, float frequency, float gain) {
  if (!(frequency > 0.0f) || note_id < 0) return;
  if (!(gain >= 0.0f)) gain = 0.7f;
  frequency = kit::clamp(frequency, lowest_hz_, 3600.0f);
  gain = kit::clamp(gain, 0.02f, 1.0f);
  note_off(note_id);  // a key that comes twice has been up between
  if (!live_) {
    ++order_;
    wake();
    live_ = true;
  }
  // The oldest key makes room when more are down than there are places.
  Key* place = &keys_[0];
  for (Key& key : keys_) {
    if (key.id < 0) {
      place = &key;
      break;
    }
    if (key.order < place->order) place = &key;
  }
  if (place->id >= 0) note_off(place->id);
  // How the line goes: keys of one chord do not count.
  const float gap = static_cast<float>(now_ - last_on_) / sample_rate();
  if (gap > kChordSeconds) {
    ask_.pace += 0.6f * (kit::clamp(gap, 0.08f, 1.6f) - ask_.pace);
    last_on_ = now_;
    bool held = false;
    for (const Key& key : keys_) held = held || key.id >= 0;
    const float rest = held ? 0.0f : static_cast<float>(now_ - last_up_) / sample_rate();
    line_.hear(note_of(frequency), gain, gap, rest);
    ask_.tension = line_.tension();
  }
  *place = Key();
  place->id = note_id;
  place->hz = frequency;
  place->gain = gain;
  place->waiting = true;
  place->born = now_;
  place->order = ++order_;
}

inline void SoloCello::note_off(int note_id) {
  if (note_id < 0) return;
  Key* key = find(note_id);
  if (!key) return;
  const int v = key->string;
  last_up_ = now_;
  key->id = -1;
  key->waiting = false;
  if (v < 0 || voices_[v].key != note_id) return;
  // Another key still held under this finger: the hand goes back to it.
  Key* back = nullptr;
  for (Key& other : keys_) {
    if (other.id >= 0 && other.string == v && (!back || other.order > back->order)) back = &other;
  }
  if (back && sustains()) {
    move(v, *back);
    return;
  }
  for (Key& other : keys_) {
    if (other.string == v) other.string = -1;
  }
  voices_[v].key = -1;
  voices_[v].arm.let_go();
}

inline void SoloCello::note_finger(int note_id, int axis, float value) {
  if (!live_ || note_id < 0 || axis < 0 || axis > 2 || std::isnan(value)) return;
  Key* key = find(note_id);
  auto take = [axis, value](Felt& felt) {
    if (axis == 0) felt.bend = kit::clamp(value, -48.0f, 48.0f);
    if (axis == 1) {
      felt.press = kit::clamp(value, 0.0f, 1.0f);
      felt.pressed = true;
    }
    if (axis == 2) felt.slide = kit::clamp(value, 0.0f, 1.0f);
  };
  if (key) take(key->felt);
  for (Voice& voice : voices_) {
    if (voice.rings != note_id) continue;
    take(voice.felt);
    if (voice.felt.pressed) voice.arm.feed(voice.felt.press);
  }
}

// A voice under a new key: what the glass has said about that one holds.
inline void SoloCello::feel(Voice& voice, const Key& key) {
  voice.key = voice.rings = key.id;
  voice.felt = key.felt;
}

inline float SoloCello::cost(int v, float hz, bool can_take_held) const {
  const Voice& voice = voices_[v];
  const float up = semitones(v, hz);
  const int chosen = static_cast<int>(param(solo_cello::kString) + 0.5f) - 1;
  float sum = 0.0f;
  if (up < -0.35f) {
    sum += 26.0f - 2.0f * up;  // the string would have to be tuned down for it
  } else if (up < 0.35f) {
    // An open string cannot be rolled: it does for a quick note, not for a slow one.
    if (v > 0 && sustains()) sum += 32.0f * ask_.vibrato * kit::clamp(ask_.pace * 1.6f - 0.25f, 0.15f, 1.0f);
  } else {
    const float away = up < hand_at_ ? hand_at_ - up : (up > hand_at_ + 5.0f ? up - hand_at_ - 5.0f : 0.0f);
    sum += 0.7f * away + kit::max(0.0f, up - 8.0f) * (v == 3 ? 0.1f : 1.1f) + kit::max(0.0f, up - 31.0f) * 4.0f;
  }
  // A string that is asked for gets the note, let down when the note lies under it.
  if (v == chosen && up > -15.0f) sum -= 90.0f;
  if (voice.key >= 0) {
    sum += can_take_held ? 70.0f : 1000.0f;
  } else if (voice.arm.on()) {
    sum += 2.0f;
  }
  return sum;
}

// Gives every key that has gone down since the last step its string. Keys of one
// chord are laid over the strings together, as a hand would, and not one by one.
inline void SoloCello::give_strings() {
  using namespace solo_cello;
  Key* waiting[kVoices];
  int count = 0;
  for (Key& key : keys_) {
    if (key.id < 0 || !key.waiting) continue;
    key.waiting = false;
    if (count < kVoices) {
      waiting[count++] = &key;
      continue;
    }
    // Four strings: of more keys the softest stay silent.
    int softest = 0;
    for (int i = 1; i < kVoices; ++i) {
      if (waiting[i]->gain < waiting[softest]->gain) softest = i;
    }
    if (waiting[softest]->gain < key.gain) waiting[softest] = &key;
  }
  if (count == 0) return;

  if (static_cast<int>(param(kLeftHand) + 0.5f) != kFreshBow) {
    // A key that comes while another has been held takes the nearest finger.
    int key = -1, from = -1;
    float nearest = 1.0e9f;
    for (int i = 0; i < count; ++i) {
      for (int v = 0; v < kVoices; ++v) {
        const Key* held = voices_[v].key >= 0 ? find(voices_[v].key) : nullptr;
        if (!held || static_cast<float>(now_ - held->born) < kChordSeconds * sample_rate()) continue;
        const float way = std::fabs(std::log2(waiting[i]->hz / held->hz));
        if (way < nearest) {
          nearest = way;
          key = i;
          from = v;
        }
      }
    }
    if (key >= 0) {
      move(from, *waiting[key]);
      waiting[key] = waiting[--count];
    }
  }
  if (count == 0) return;

  // Every way to lay the keys on the strings, and the cheapest of them.
  int best[kVoices] = {0, 1, 2, 3}, tried[kVoices];
  float least = 1.0e30f, price[kVoices][kVoices];
  int ways = 1;
  for (int i = 0; i < count; ++i) {
    ways *= kVoices;
    for (int v = 0; v < kVoices; ++v) price[i][v] = cost(v, waiting[i]->hz, true);
  }
  for (int way = 0; way < ways; ++way) {
    int rest = way, used = 0;
    float sum = 0.0f;
    bool fits = true;
    for (int i = 0; i < count && fits; ++i) {
      const int v = rest % kVoices;
      rest /= kVoices;
      fits = !(used & (1 << v));
      used |= 1 << v;
      tried[i] = v;
      sum += price[i][v];
    }
    if (fits && sum < least) {
      least = sum;
      for (int i = 0; i < count; ++i) best[i] = tried[i];
    }
  }

  // One bow for all of them, the other way than the last. Two strings lie under
  // the hair together; for a third the bow has to roll over, low to high.
  way_ = -way_;
  bool idle = true;
  for (const Voice& voice : voices_) idle = idle && !voice.arm.on();
  if (idle || stroke() == kPlucked) ask_.among = share_of(count);
  // There is one bow: where it goes to other strings it leaves the last ones, and
  // they ring on without it.
  if (stroke() != kPlucked) {
    for (int v = 0; v < kVoices; ++v) {
      if (voices_[v].key < 0 && voices_[v].arm.lifting()) voices_[v].arm.leave(0.03f);
    }
  }
  for (int i = 0; i < count; ++i) {
    int under = 0;
    for (int j = 0; j < count; ++j) under += best[j] < best[i] ? 1 : 0;
    float wait = stroke() == kPlucked ? 0.016f * static_cast<float>(under) : (count > 2 && under > 1 ? 0.05f : 0.0f);
    wait += 0.014f * ask_.hand * hands_.uniform();
    start(best[i], *waiting[i], wait, false, way_, false);
  }
}

// How many cents a trembling bow takes off the pitch, as measured: more on the
// heavy strings, under a heavy bow and when it turns quickly. The wave is thrown
// about at every turn, so there is no hearing it there; the player knows it.
inline float SoloCello::trembles_flat(float hz) const {
  const float low = kit::max(0.0f, 50.0f - note_of(hz)), high = kit::max(0.0f, hz - 350.0f);
  // On the thickest string and high up it is the weight that does it.
  const float heavy = kit::clamp(2.0f * ask_.press - 0.5f, 0.0f, 1.5f);
  return (16.5f + heavy * (1.0f * low + 0.035f * high)) * (0.6f + 0.75f * ask_.press) * (0.75f + 0.03f * ask_.stroke_rate);
}

// Where on the string the key lies, in semitones; the hand goes there.
inline float SoloCello::reach(int v, float hz) {
  const float up = semitones(v, hz);
  const bool open = up < 0.35f;
  voices_[v].open_hz = open ? hz : makes_[v].open_hz;
  if (open) return 0.0f;
  if (up < hand_at_) hand_at_ = kit::max(up, 1.0f);
  if (up > hand_at_ + 5.0f) hand_at_ = up - 4.0f;
  return up;
}

// A key of its own on a string of its own.
// `rolling` says that the hand comes from a note it rolled on.
inline void SoloCello::start(int v, Key& key, float wait, bool joined, float way, bool rolling) {
  using namespace solo_cello;
  Voice& voice = voices_[v];
  if (voice.key >= 0) {
    for (Key& old : keys_) {
      if (old.string == v) old.string = -1;
    }
  }
  key.string = v;
  feel(voice, key);
  voice.bend = voice.felt.bend;
  voice.slide = voice.felt.slide;
  voice.held = 1.0f;
  voice.left = false;
  const float up = reach(v, key.hz);
  voice.free = false;
  solo_cello::Roll roll;
  roll.draw(ask_.tension, ask_.pace, ask_.vibrato_delay, note_of(key.hz), rolling, ask_.hand, hands_);
  voice.hand.place(up, up == 0.0f, 0.13f * ask_.hand * hands_.gaussian(), roll);
  // What a bow usually takes off the pitch is in the finger already.
  float flat = 10.0f + 0.023f * key.hz - 0.2f * kit::clamp(52.0f - note_of(key.hz), 0.0f, 16.0f);
  if (stroke() == kPlucked) flat = 0.0f;
  if (stroke() == kTremolo) flat = trembles_flat(key.hz);
  voice.hand.expect(flat);
  voice.ear.reset();
  voice.ear_time = 0.0f;
  voice.arm.begin(ask_, stroke(), way, key.gain, wait, joined, hands_);
  if (voice.felt.pressed) voice.arm.feed(voice.felt.press);
  newest_ = v;
}

// The finger that sounds goes to another key, on its string or, where that has
// no such note, over to another one in the same bow.
inline void SoloCello::move(int v, Key& key) {
  using namespace solo_cello;
  Voice& voice = voices_[v];
  const bool sings = static_cast<int>(param(kLeftHand) + 0.5f) == kSings;
  const float up = semitones(v, key.hz);
  const float goes = 12.0f * std::log2(key.hz / kit::max(voice.meant, 1.0f));
  Join join;
  if (sings) {
    join.draw(ask_.slide, goes, last_far_ > 5.5f || key.gain > voice.arm.strength() + 0.04f, slid_, ask_.hand, hands_);
  } else {
    join.far = std::fabs(goes);
    join.seconds = 0.016f;
    join.plain = true;
  }
  slid_ = join.sings;
  last_far_ = join.far;
  int to = v;
  if (!join.sings || up < -0.3f || up > 36.0f) {
    // Over more than a fourth another string is nearer, and the old one rings on.
    float least = cost(v, key.hz, true) - 70.0f + (sings && join.far > 5.5f ? 9.0f : 0.0f);
    if (up >= -0.3f && sings && join.far <= 5.5f) least -= 6.0f;
    for (int other = 0; other < kVoices; ++other) {
      if (other == v || voices_[other].key >= 0) continue;
      const float price = cost(other, key.hz, false);
      if (price < least) {
        least = price;
        to = other;
      }
    }
  }
  if (to != v) {
    // The keys under the old finger come along, or there would be no way back.
    const float way = voice.arm.way();
    voice.key = -1;
    voice.arm.leave(0.02f, 0.04f);
    voice.left = true;
    start(to, key, 0.0f, true, way, voice.hand.rolling());
    voices_[to].arm.carry(voice.arm);
    voices_[to].hand.carry(voice.hand, join);
    voices_[to].arm.take(ask_, join, hands_);
    for (Key& other : keys_) {
      if (other.id >= 0 && other.string == v) other.string = to;
    }
    return;
  }
  key.string = v;
  feel(voice, key);
  const float there = reach(v, key.hz);
  Roll roll;
  roll.draw(ask_.tension, ask_.pace, ask_.vibrato_delay, note_of(key.hz), voice.hand.rolling(), ask_.hand, hands_);
  voice.hand.move(there, there == 0.0f, 0.1f * ask_.hand * hands_.gaussian(), join, roll);
  voice.arm.next(ask_, key.gain, join, hands_);
  newest_ = v;
  if (!sustains()) {
    way_ = -way_;
    voice.arm.begin(ask_, stroke(), way_, key.gain, 0.0f, false, hands_);
  }
  if (voice.felt.pressed) {
    voice.arm.feed(voice.felt.press);
  } else {
    voice.arm.unfeed();
  }
}

}  // namespace livemix
