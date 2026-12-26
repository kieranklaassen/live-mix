#pragma once

// The keyboard of the glow organ: what lies between a key and the tones.
//
// A key makes no sound. It closes contacts, one for each footage, and each
// connects one tone of the running dividers to a bar that all keys share:
//
//   key ──► contact 8' ──► tone k     ┐
//       ──► contact 4' ──► tone k+1   ├──► bar of the hands ──► tabs
//       ──► contact 2' ──► tone k+2   ┘
//
//   a low key, where Lower asks for it:
//       ──► bass: tone k and k-1      ───► bar of the bass
//       ──► chord: three or four      ───► bar of the chords
//           tones on its root
//
// - The three contacts do not close together: the key passes them one after the
//   other, faster when it is struck. Each closes, springs open again a time or
//   two for a part of a millisecond, and stays. The jump into the middle of a
//   running wave is the click; drawn anew for every contact, it is never the
//   same twice.
// - Behind the contact a capacitor fills through a resistor (Attack) and
//   empties through another (Release).
// - A key pressed further presses its later contacts harder, so a hard touch is
//   brighter and not only louder. That is also what a finger's press does.
// - The keys are tapered: a resistor of its own at every contact makes up for
//   what a dull tab takes from the high notes.
// - A tone exists once. Two keys that want the same one share it, and their
//   contacts add up; so what is summed here is a gain for each tone.
// - The keys are resistors side by side on one bar: every one that is down
//   takes a little from the others. That is what keeps a forearm of keys from
//   being thirty times as loud as a finger.
//
// Every key has a slot of its own and none is ever taken from another.

#include <cmath>
#include <cstdint>

#include "glow_tones.h"

namespace livemix {
namespace glow_organ {

// What the knobs ask of the keyboard in this chunk, already smoothed.
struct Registration {
  float stop[3] = {0.0f, 0.0f, 0.0f};  // eight, four, two
  float hollow = 0.0f;                 // how much of the even harmonics is taken away
  float taper = 0.0f;                  // how much stronger a tone is than the one an octave under it, as a power of 2
  float bass = 0.0f, chord = 0.0f;
  float click = 0.0f;
  float age = 0.0f;
  float attack = 0.1f;   // share of the way a contact's capacitor fills in one chunk
  float release = 0.9f;  // what is left of it after one
};

class Keyboard {
 public:
  static constexpr int kMaxKeys = 128;             // held at once: every key of the board
  static constexpr int kSlots = kMaxKeys + 64;     // with those that still ring
  static constexpr int kBars = 3;                  // hands, bass, chords
  static constexpr int kNotes = 5;                 // of a low key: root, and a chord of up to four
  static constexpr float kSplitHz = 127.1f;        // between B and C: under it the lower keys
  static constexpr float kFoldHz = 7500.0f;        // above it a stop repeats its last octave
  static constexpr float kChordFromHz = 155.0f;    // the octave the chords are folded into
  static constexpr float kChordSlack = 35.0f;      // cents: a chord takes the tuning of the hands

  enum Lower { kOff = 0, kBassOnly, kBassAndChord };
  enum Axis { kBend = 0, kPress, kSlide };

  void init(float sample_rate, const GlowWaves* waves, const Years* years) {
    rate_ = sample_rate;
    waves_ = waves;
    years_ = years;
    fast_ = 1.0f - std::exp(-1.0f / (0.00010f * sample_rate));
    slow_ = 1.0f - std::exp(-1.0f / (0.0022f * sample_rate));
    follow_ = 1.0f - std::exp(-static_cast<float>(kChunk) / (0.004f * sample_rate));
    takeover_ = static_cast<float>(kChunk) / (0.08f * sample_rate);
    rng_.seed(0x3C6EF372u);
    lower_ = kOff;
    kind_ = 0;
    stamp_ = 0;
    clear();
  }

  // Every key up and every oscillator free. The draw of the contacts goes on.
  void clear() {
    for (Key& key : key_) key = Key();
    chains_.clear();
    key_top_ = held_ = 0;
    clear_gains(0, Chains::kMost);
  }

  bool any() const { return key_top_ > 0; }
  bool any_held() const { return held_ > 0; }
  Chains& chains() { return chains_; }

  // The routing of the low keys. Those that are down are struck anew under it,
  // so that the old sound lets go as the new one comes.
  void set_lower(int lower, int kind) {
    if (lower == lower_ && kind == kind_) return;
    lower_ = lower;
    kind_ = kind;
    const int top = key_top_;
    for (int k = 0; k < top; ++k) {
      if (!key_[k].used || !key_[k].held || key_[k].hz >= kSplitHz) continue;
      const Key was = key_[k];
      let_go(key_[k]);
      if (Key* key = lay(was.id, was.hz, was.strike)) {
        key->hand = was.hand;
        key->bend_to = was.bend_to;
        key->bend = was.bend;
        key->press_to = was.press_to;
        key->taken_over = was.taken_over;
        key->pressed = was.pressed;
        key->slide = was.slide;
        key->slide_to = was.slide_to;
        if (was.fingered) part(*key);
      }
    }
  }

  void strike(int id, float hz, float touch) {
    Key* again = nullptr;
    for (int k = 0; k < key_top_; ++k) {
      Key& key = key_[k];
      if (!key.used || key.id != id) continue;
      // The same key again closes the same contacts again. Under another pitch,
      // or bent away from its own, it is another key and this one is let go.
      const bool same = key.hz == hz && !key.fingered && key.lower == lower_of(hz);
      if (same && !again) {
        again = &key;
      } else if (key.held) {
        let_go(key);
      }
    }
    if (!again) {
      lay(id, hz, touch);
      return;
    }
    if (!again->held) ++held_;
    again->held = true;
    again->done = false;
    // What the finger did before belongs to the strike before.
    again->pressed = false;
    again->taken_over = 0.0f;
    again->slide_to = 0.5f;
    again->strike = touch;
    again->stamp = ++stamp_;
    for (int c = 0; c < contacts(*again); ++c) close(again->contact[c], c, touch);
  }

  void release(int id) {
    for (int k = 0; k < key_top_; ++k) {
      if (key_[k].used && key_[k].held && key_[k].id == id) let_go(key_[k]);
    }
  }

  void finger(int id, int axis, float value) {
    Key* found = nullptr;
    for (int k = 0; k < key_top_; ++k) {
      Key& key = key_[k];
      if (key.used && key.id == id && (!found || key.stamp > found->stamp)) found = &key;
    }
    if (!found) return;
    Key& key = *found;
    if (axis == kBend) {
      key.bend_to = kit::clamp(value, -48.0f, 48.0f);
      if (!key.fingered && key.bend_to != 0.0f) part(key);
    } else if (axis == kPress) {
      key.press_to = kit::clamp(value, 0.0f, 1.0f);
      key.pressed = true;
    } else if (axis == kSlide) {
      key.slide_to = kit::clamp(value, 0.0f, 1.0f);
    }
  }

  // One chunk of both bars, added into `bar`. The chains have their increments
  // for it already and are moved on by it.
  void render(const Registration& r, float bar[kBars][kChunk]) {
    const int top = chains_.top();
    for (int b = 0; b < kBars; ++b) load_[b] = 0.0f;
    rise_ = std::exp2(0.65f * r.taper);
    for (int c = 0; c < top; ++c) {
      for (uint32_t bits = marks_[c]; bits != 0; bits &= bits - 1) {
        const int octave = lowest_bit(bits);
        for (float& to : gain_[c][octave].to) to = 0.0f;
      }
    }
    while (key_top_ > 0 && !key_[key_top_ - 1].used) --key_top_;
    for (int k = 0; k < key_top_; ++k) {
      Key& key = key_[k];
      if (!key.used) continue;
      if (key.done) {
        // Its last ramp to nothing has been heard: the oscillators are free.
        for (int n = 0; n < kNotes; ++n) chains_.leave(key.note[n].chain);
        key = Key();
        continue;
      }
      play(key, r, bar);
    }
    tones(top, bar);
  }

  // How much is asked of a bar: the sum of what its contacts pass on.
  float load(int b) const { return load_[b]; }

  // The brightness of one of the twelve: all its tones together.
  float glow(int key) const {
    float sum = 0.0f;
    for (int c = 0; c < chains_.top(); ++c) {
      if (chains_[c].users == 0 || chains_[c].key != key) continue;
      for (uint32_t bits = marks_[c]; bits != 0; bits &= bits - 1) {
        const Gain& gain = gain_[c][lowest_bit(bits)];
        for (float now : gain.now) sum += std::fabs(now);
      }
    }
    return sum;
  }

 private:
  struct Note {
    int chain = -1;
    int octave = 0;
    bool own = false;  // its chain follows the finger
  };

  struct Contact {
    static constexpr int kEdges = 8;
    bool closed = false;   // where it rests in the end
    bool touches = false;  // at this sample
    bool snaps = false;    // the jump is still dying away
    int edges = 0, edge = 0, clock = 0;
    int at[kEdges] = {};   // samples from the moment it was asked for
    float fast = 0.0f, slow = 0.0f;
    float offset = 0.0f;   // the voltage that leaks across it, another each time
    float fill = 0.0f;     // of the capacitor behind it
  };

  struct Key {
    bool used = false, held = false, done = false, lower = false;
    bool fingered = false, pressed = false;
    int id = -1;
    uint32_t stamp = 0;
    float hz = 0.0f;
    float strike = 0.0f, hand = 0.0f;
    float height = 0.0f;                  // octaves over middle C
    float taper = 0.0f, tapered = 1.0f;   // the power of the taper last seen, and what it gives this key
    float bend = 0.0f, bend_to = 0.0f;
    float press_to = 0.0f, taken_over = 0.0f;
    float slide = 0.5f, slide_to = 0.5f;
    Note note[kNotes];
    Contact contact[3];
  };

  struct Gain {
    float now[kBars] = {};
    float to[kBars] = {};
  };

  static int lowest_bit(uint32_t bits) {
    int n = 0;
    while ((bits & 1u) == 0) {
      bits >>= 1;
      ++n;
    }
    return n;
  }

  bool lower_of(float hz) const { return lower_ != kOff && hz < kSplitHz; }
  static int contacts(const Key& key) { return key.lower ? 2 : 3; }

  Key* lay(int id, float hz, float touch) {
    int slot = -1;
    for (int k = 0; k < kSlots && slot < 0; ++k) {
      if (!key_[k].used) slot = k;
    }
    if (slot < 0 || held_ >= kMaxKeys) return nullptr;
    Key& key = key_[slot];
    key = Key();
    key.id = id;
    key.hz = hz;
    key.height = std::log2(hz * (1.0f / 261.63f));
    key.lower = lower_of(hz);
    key.strike = key.hand = touch;
    key.note[0].chain = chains_.join(hz, Chains::kSameCents, rng_.uniform(), &key.note[0].octave);
    if (key.note[0].chain < 0) return nullptr;
    if (key.lower && lower_ == kBassAndChord) {
      static constexpr int kSteps[3][4] = {{0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}};
      for (int n = 0; n < 4; ++n) {
        const int step = kSteps[kit::clamp_int(kind_, 0, 2)][n];
        if (step < 0) continue;
        float tone = hz * std::exp2(static_cast<float>(step) * (1.0f / 12.0f));
        while (tone < kChordFromHz) tone *= 2.0f;
        while (tone >= 2.0f * kChordFromHz) tone *= 0.5f;
        Note& note = key.note[1 + n];
        note.chain = chains_.join(tone, step == 0 ? Chains::kSameCents : kChordSlack, rng_.uniform(), &note.octave);
      }
    }
    key.used = key.held = true;
    key.stamp = ++stamp_;
    ++held_;
    if (slot >= key_top_) key_top_ = slot + 1;
    for (int c = 0; c < contacts(key); ++c) close(key.contact[c], c, touch);
    return &key;
  }

  // The finger leaves: its contacts open, nearly at once.
  void let_go(Key& key) {
    if (key.held) --held_;
    key.held = false;
    for (int c = 0; c < contacts(key); ++c) {
      Contact& contact = key.contact[c];
      contact.closed = false;
      contact.edges = contact.edge = contact.clock = 0;
      contact.snaps = true;
      if (contact.touches) contact.at[contact.edges++] = 1 + static_cast<int>(0.0012f * rate_ * rng_.uniform());
    }
  }

  // The key goes down past contact `c`: it closes, bounces and stays.
  void close(Contact& contact, int c, float touch) {
    const float ms = 0.001f * rate_;
    contact.edges = contact.edge = contact.clock = 0;
    contact.closed = true;
    contact.snaps = true;
    contact.offset = rng_.bipolar();
    float at = 1.0f;
    if (contact.touches) {  // struck again while down: it opens first
      contact.at[contact.edges++] = 1;
      at += 0.8f * ms;
    }
    // A slow finger takes about 3 ms from one contact to the next.
    at += ms * (3.0f - 2.6f * touch) * (static_cast<float>(c) * 0.5f + 0.7f * rng_.uniform());
    contact.at[contact.edges++] = static_cast<int>(at);
    const int bounces = 1 + static_cast<int>(rng_.uniform() * 2.99f);
    float gap = ms * (0.2f + 0.8f * rng_.uniform());
    for (int b = 0; b < bounces; ++b) {
      at += gap;
      contact.at[contact.edges++] = static_cast<int>(at);  // springs open
      at += gap * (0.3f + 0.6f * rng_.uniform());
      contact.at[contact.edges++] = static_cast<int>(at);  // and closes
      gap *= 0.45f + 0.35f * rng_.uniform();
    }
  }

  // The key's tones go to oscillators nobody shares, which its finger bends.
  void part(Key& key) {
    key.fingered = true;
    for (Note& note : key.note) {
      if (note.chain < 0 || note.own) continue;
      const int before = note.chain;
      const int own = chains_.part(before);
      if (own < 0) continue;  // none left: this tone stays where it is
      note.chain = own;
      note.own = true;
    }
  }

  // Where the finger is in this chunk.
  void follow(Key& key) {
    if (key.bend != key.bend_to) {
      key.bend += (key.bend_to - key.bend) * follow_;
      if (std::fabs(key.bend_to - key.bend) < 1.0e-4f) key.bend = key.bend_to;
      const float hz = kit::clamp(key.hz * std::exp2(key.bend * (1.0f / 12.0f)), 12.0f, 9000.0f);
      const float ratio = key.bend == 0.0f ? 1.0f : hz / key.hz;
      for (const Note& note : key.note) {
        if (!note.own) continue;
        Chains::Chain& chain = chains_[note.chain];
        chain.ratio = ratio;
        chain.lift = static_cast<int>(std::floor(std::log2(chain.hz * ratio * (1.0f / kLowestHz))));
      }
    }
    float to = key.strike;
    if (key.pressed) {
      key.taken_over = kit::min(1.0f, key.taken_over + takeover_);
      to += (key.press_to - key.strike) * key.taken_over;
    }
    if (key.hand != to) {
      key.hand += (to - key.hand) * follow_;
      if (std::fabs(to - key.hand) < 1.0e-5f) key.hand = to;
    }
    if (key.slide != key.slide_to) {
      key.slide += (key.slide_to - key.slide) * follow_;
      if (std::fabs(key.slide_to - key.slide) < 1.0e-5f) key.slide = key.slide_to;
    }
  }

  void play(Key& key, const Registration& r, float bar[kBars][kChunk]) {
    follow(key);
    const float touch = key.hand;
    const float level = 0.45f + 0.55f * touch;
    bool sounds = key.held;
    const float rise[3] = {1.0f, 1.1f * rise_, 1.2f * rise_ * rise_};
    if (key.taper != r.taper) {
      key.taper = r.taper;
      key.tapered = std::exp2(key.taper * kit::clamp(key.height > 0.0f ? key.height : 0.4f * key.height, -1.0f, 2.5f));
    }
    for (int c = 0; c < contacts(key); ++c) {
      Contact& contact = key.contact[c];
      float jump[kChunk];
      const bool jumps = contact.snaps && snap(contact, jump);
      if (contact.touches) {
        contact.fill = kit::min(1.0f, contact.fill + (1.25f - contact.fill) * r.attack);
      } else if (!contact.closed && contact.fill > 0.0f) {
        contact.fill *= r.release;
        if (contact.fill < 1.0e-5f) contact.fill = 0.0f;
      }
      if (contact.fill > 0.0f || contact.snaps) sounds = true;
      const Note& root = key.note[0];
      const int b = !key.lower ? 0 : c == 0 ? 1 : 2;
      if (key.lower) {
        const float amount = level * (c == 0 ? r.bass : r.chord);
        if (c == 0) {
          add(b, root, 0, amount * contact.fill);
          add(b, root, -1, 0.9f * amount * contact.fill);
          load_[b] += 1.9f * amount * contact.fill;
        } else {
          for (int n = 1; n < kNotes; ++n) {
            if (key.note[n].chain < 0) continue;
            add(b, key.note[n], 0, 1.3f * amount * contact.fill);
            load_[b] += 0.5f * amount * contact.fill;
          }
        }
        if (jumps && amount > 0.0f) {
          load_[b] += amount * r.click;
          click(root, 0, amount * r.click, amount * r.click * contact.offset, jump, bar[b]);
        }
        continue;
      }
      // A key only half way down hardly presses its later contacts.
      static constexpr float kFrom[3] = {1.0f, 0.05f, 0.0f};
      static constexpr float kMore[3] = {0.0f, 1.36f, 1.43f};
      const float back = kit::max(0.0f, 2.0f * key.slide - 1.0f), front = kit::max(0.0f, 1.0f - 2.0f * key.slide);
      const float amount = (c == 0 ? 1.0f : 1.0f - 0.7f * front) * level * key.tapered * rise[c] * r.stop[c] * (kFrom[c] + kMore[c] * touch);
      if (amount <= 0.0f) continue;
      // The contact of the stop above it leaks a little of its tone in, more
      // under a hard or a high finger; Hollow takes that tone away instead.
      float above = -0.5f * r.hollow + 1.3f * (touch - 0.7f) * (1.0f - 0.7f * r.hollow);
      above += 1.4f * back - 0.6f * front * (1.0f - r.hollow);
      above = kit::clamp(above, -0.6f, 1.8f);
      int up = c;
      while (up > 0 && std::ldexp(key.hz, up) > kFoldHz) --up;
      add(b, root, up, amount * contact.fill);
      add(b, root, up + 1, amount * contact.fill * above);
      if (back > 0.0f) add(b, root, up + 2, amount * contact.fill * 1.8f * back);
      load_[b] += level * r.stop[c] * contact.fill * (1.0f + 0.25f * back);
      if (jumps) {
        // A click draws on the bar like a tone, so ten at once are no bang. The
        // leak across the contact has no taper: it is the same for every key.
        const float leak = level * r.stop[c] * r.click;
        load_[b] += amount * r.click;
        click(root, up, amount * r.click, leak * contact.offset, jump, bar[b]);
      }
    }
    key.done = !sounds;
  }

  // The contact's own track of the chunk: 1 for a moment as it closes, below
  // nothing as it opens. False when it has come to rest.
  bool snap(Contact& contact, float* jump) {
    for (int i = 0; i < kChunk; ++i) {
      ++contact.clock;
      while (contact.edge < contact.edges && contact.clock >= contact.at[contact.edge]) {
        contact.touches = !contact.touches;
        ++contact.edge;
      }
      contact.fast += ((contact.touches ? 1.0f : 0.0f) - contact.fast) * fast_;
      contact.slow += (contact.fast - contact.slow) * slow_;
      jump[i] = contact.fast - contact.slow;
    }
    const float rest = contact.touches ? 1.0f : 0.0f;
    if (contact.edge == contact.edges && std::fabs(contact.fast - rest) < 1.0e-4f &&
        std::fabs(contact.slow - rest) < 1.0e-4f) {
      contact.fast = contact.slow = rest;
      contact.snaps = false;
    }
    return true;
  }

  void click(const Note& note, int up, float amount, float leak, const float* jump, float* out) {
    if (amount <= 0.0f) return;
    const Chains::Chain& chain = chains_[note.chain];
    const int octave = note.octave + up;
    float wave[kChunk] = {};
    if (waves_->sounds(octave + chain.lift)) {
      waves_->read(octave + chain.lift, chain.phase << octave, chain.increment << octave, wave);
    }
    for (int i = 0; i < kChunk; ++i) out[i] += jump[i] * (0.65f * amount * wave[i] + 0.4f * leak);
  }

  void add(int b, const Note& note, int up, float amount) {
    if (amount == 0.0f) return;
    const int octave = note.octave + up;
    if (octave < 0 || octave >= kOctaves - 1) return;
    const Chains::Chain& chain = chains_[note.chain];
    const float through = age_ * Years::kTired * years_->tired[chain.key][octave];
    amount *= weight_[chain.key][octave];
    put(b, note.chain, octave, amount * (1.0f - 0.6f * through));
    if (through > 0.0f) put(b, note.chain, octave + 1, amount * through);
  }

  void put(int b, int chain, int octave, float amount) {
    marks_[chain] |= 1u << octave;
    gain_[chain][octave].to[b] += amount;
  }

  // Every tone that is asked for, once, into the bars that ask for it.
  void tones(int top, float bar[kBars][kChunk]) {
    constexpr float kEach = 1.0f / static_cast<float>(kChunk);
    for (int c = 0; c < top; ++c) {
      Chains::Chain& chain = chains_[c];
      for (uint32_t bits = marks_[c]; bits != 0; bits &= bits - 1) {
        const int octave = lowest_bit(bits);
        Gain& gain = gain_[c][octave];
        const int table = octave + chain.lift, before = octave + chain.lift_before;
        if (waves_->sounds(table)) {
          float wave[kChunk];
          const uint32_t phase = chain.phase << octave, increment = chain.increment << octave;
          waves_->read(table, phase, increment, wave);
          if (before != table) {
            float old[kChunk] = {};
            if (waves_->sounds(before)) waves_->read(before, phase, increment, old);
            for (int i = 0; i < kChunk; ++i) {
              wave[i] = old[i] + (wave[i] - old[i]) * static_cast<float>(i + 1) * kEach;
            }
          }
          for (int b = 0; b < kBars; ++b) {
            if (gain.now[b] == 0.0f && gain.to[b] == 0.0f) continue;
            const float from = gain.now[b], step = (gain.to[b] - from) * kEach;
            float* out = bar[b];
            for (int i = 0; i < kChunk; ++i) out[i] += wave[i] * (from + step * static_cast<float>(i + 1));
          }
        }
        bool wanted = false;
        for (int b = 0; b < kBars; ++b) {
          gain.now[b] = gain.to[b];
          wanted = wanted || gain.to[b] != 0.0f;
        }
        if (!wanted) marks_[c] &= ~(1u << octave);
      }
      chain.phase += chain.increment * static_cast<uint32_t>(kChunk);
      chain.lift_before = chain.lift;
    }
  }

  void clear_gains(int from, int to) {
    for (int c = from; c < to; ++c) {
      marks_[c] = 0;
      for (Gain& gain : gain_[c]) gain = Gain();
    }
  }

  float rate_ = 48000.0f;
  float fast_ = 0.1f, slow_ = 0.01f, follow_ = 0.1f, takeover_ = 0.01f;
  const GlowWaves* waves_ = nullptr;
  const Years* years_ = nullptr;
  Chains chains_;
  Key key_[kSlots];
  Gain gain_[Chains::kMost][kOctaves];
  uint32_t marks_[Chains::kMost] = {};
  float weight_[12][kOctaves] = {};
  float load_[kBars] = {};
  float age_ = -1.0f;
  float rise_ = 1.0f;  // of the taper, from one stop to the next
  kit::Rng rng_;
  uint32_t stamp_ = 0;
  int key_top_ = 0, held_ = 0;
  int lower_ = kOff, kind_ = 0;

 public:
  // What Age does to the level of each divider.
  void set_age(float age) {
    if (age == age_) return;
    age_ = age;
    for (int key = 0; key < 12; ++key) {
      for (int octave = 0; octave < kOctaves; ++octave) {
        weight_[key][octave] = age == 0.0f ? 1.0f : kit::db_to_gain(age * Years::kWeightDb * years_->weight[key][octave]);
      }
    }
  }
};

}  // namespace glow_organ
}  // namespace livemix
