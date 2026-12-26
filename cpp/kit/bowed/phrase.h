#pragma once

#include "instrument.h"

namespace livemix {
namespace bowed {

using namespace kit;

// Where the player is in the line. A player leans into the note a phrase goes to
// and lets go after it, and does so with everything at once: bow, vibrato, place
// and time. Only what has been played so far is known here, never what comes, so
// it is told from what a listener would tell it from as well: a key harder than
// the last few, a note over the middle of the line, a line on its way up, and
// how long the bow has been off the string.
class Phrase {
 public:
  void reset() { *this = Phrase(); }

  // A key of a line has gone down. `note` in semitones, `gap` seconds since the
  // key before it and `rest` how long nothing was held.
  void hear(float note, float strength, float gap, float rest) {
    if (notes_ == 0) {
      middle_ = last_ = note;
      usual_ = min(strength, 0.75f);
    }
    if (rest > 0.22f || notes_ == 0) {
      // A breath: what is behind is let go of, though not forgotten.
      tension_ *= 0.3f;
      since_breath_ = 0;
      middle_ += (note - middle_) * 0.4f;
      last_ = note;
    }
    if (notes_ > 0) before_ = clamp(gap - rest, 0.05f, 6.0f);
    const float loud = clamp((strength - usual_) * 7.0f, -1.2f, 1.6f);
    const float high = clamp((note - middle_) * (1.0f / 7.0f), -1.0f, 1.2f);
    const float way = clamp((note - last_) * 0.25f, -1.0f, 1.0f);
    const float goal = clamp(0.5f * loud + 0.4f * high + 0.25f * way, -1.0f, 1.0f);
    tension_ += (goal - tension_) * 0.7f;
    middle_ += (note - middle_) * 0.18f;
    usual_ += (strength - usual_) * 0.2f;
    last_ = note;
    ++notes_;
    ++since_breath_;
  }

  // 1 on the note the line went to, 0 on its way, -1 where it has let go.
  float tension() const { return tension_; }
  float before() const { return before_; }  // seconds the note before was held
  bool opens() const { return since_breath_ < 2; }  // the first note after a breath

 private:
  float tension_ = 0.0f, middle_ = 50.0f, usual_ = 0.65f, last_ = 50.0f, before_ = 0.7f;
  int notes_ = 0, since_breath_ = 0;
};

// How a finger means to roll on one note.
struct Roll {
  float waits = 0.2f;   // seconds the note lies still
  float grows = 0.25f;  // and until the roll is as wide as it is meant
  float width = 1.0f, rate = 1.0f;  // against what the knobs ask
  bool goes_on = false;  // carried over from the note before

  // `tension` is the phrase's, `pace` the seconds a note has lasted lately and
  // `delay` the knob's. `rolling` says that the hand rolls already.
  static float smooth(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x * x * (3.0f - 2.0f * x)); }
  void draw(float tension, float pace, float delay, float note, bool rolling, float hand, const Instrument& is, Rng& rng) {
    const float loose = min(hand * 3.3333f, 2.0f);  // one at the usual setting
    goes_on = rolling && rng.uniform() < 0.45f - 0.4f * smooth(pace);
    waits = delay * std::exp(0.62f * loose * clamp(rng.gaussian(), -2.0f, 2.0f)) * std::exp2(-0.8f * tension) * clamp(0.12f + 0.72f * pace, 0.25f, 1.0f);
    grows = 0.1f + 0.75f * waits;
    width = std::exp(0.2f * loose * clamp(rng.gaussian(), -2.0f, 2.0f)) * std::exp2((tension > 0.0f ? 0.36f : 0.3f) * tension * min(loose, 1.0f));
    rate = 1.0f + 0.09f * tension * min(loose, 1.0f) + 0.05f * loose * rng.bipolar();
    // The thicker the string and the farther apart its places, the slower and the
    // narrower the hand rolls.
    const float low = clamp((is.roll_low - note) * (1.0f / is.roll_low_span), 0.0f, 1.0f);
    width *= 1.0f - is.roll_narrows * low;
    rate *= 1.0f - is.roll_slows * low;
    // Now and then a note begins pale and warms late, or is left quite straight.
    // Not where the line leans in.
    const float straight = rng.uniform();
    const float seldom = min(loose, 1.0f) * 0.75f * clamp(0.7f - tension, 0.0f, 1.0f);
    if (straight < 0.12f * seldom) {
      waits += 0.45f + 0.6f * rng.uniform();
      grows = 0.7f;
      goes_on = false;
    } else if (straight < 0.17f * seldom) {
      width *= 0.12f;
    }
  }
};

}  // namespace bowed
}  // namespace livemix
