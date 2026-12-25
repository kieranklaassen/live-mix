#pragma once

// One band of the punch desk's equaliser: a bell whose width goes with its
// gain, or a shelf, at one of five places. Each side has the corner of its
// own strip.
//
// The width. The band's filter sits in the feedback of the amplifier through
// the gain control, so near the middle of the control the filter is loaded
// and broad, and at its ends it is left to itself and narrow. A cut turns
// the same network round, so it mirrors the boost.

#include "../../kit/desk.h"
#include "../../kit/kit.h"

namespace livemix {
namespace punch_desk {

constexpr int kPlacesOfBand = 5;
constexpr float kLowHz[kPlacesOfBand] = {50.0f, 100.0f, 200.0f, 300.0f, 400.0f};
constexpr float kMiddleHz[kPlacesOfBand] = {400.0f, 800.0f, 1500.0f, 3000.0f, 5000.0f};
constexpr float kHighHz[kPlacesOfBand] = {5000.0f, 7000.0f, 10000.0f, 12500.0f, 20000.0f};

constexpr float kFullDb = 12.0f;
constexpr float kFullQ = 1.7f;  // at 12 dB; a third of it near nothing

enum class Shape { kBell, kLowShelf, kHighShelf };

// The width at a gain, as a q: for the sections and for a display.
inline float band_q(float db) { return kit::bell_q(kFullQ, db, kFullDb, 1.0f); }

class Band {
 public:
  // `clock_rate` is how often move() is called in a second.
  void init(float rate, float clock_rate) {
    for (kit::Curve& curve : curve_) curve.init(rate);
    db_.set_time(0.012f, clock_rate);
    octave_.set_time(0.012f, clock_rate);
    fresh_ = true;
    db_.snap(0.0f);
    octave_.snap(0.0f);
    shape_ = next_ = Shape::kBell;
    rest();
  }

  // Everything lands at once at the next move(): after init, or a sleep.
  void snap() {
    fresh_ = true;
    section_.reset();
  }
  void rest() {
    section_.reset();
    quiet_ = kQuietMoves;
  }

  void set_db(float db) { wanted_db_ = db; }
  void set_hz(float hz) { octave_.set_target(std::log2(hz)); }
  void set_shape(Shape shape) { next_ = shape; }

  // On the control clock. `left` and `right` are the sides' tolerances of a
  // corner; `turned` says that they move.
  void move(float left, float right, bool turned) {
    if (fresh_) {
      db_.snap(wanted_db_);
      octave_.snap(octave_.target);
      shape_ = next_;
      quiet_ = kQuietMoves;
    }
    // A bell becomes a shelf by way of nothing, or the change would click.
    db_.set_target(shape_ == next_ ? wanted_db_ : 0.0f);
    const bool moving = !db_.settled() || !octave_.settled() || shape_ != next_;
    if (!moving && !turned && !fresh_) {
      if (db_.value == 0.0f && quiet_ < kQuietMoves && ++quiet_ == kQuietMoves) section_.reset();
      return;
    }
    db_.next();
    octave_.next();
    if (shape_ != next_ && std::fabs(db_.value) < 0.02f) shape_ = next_;
    if (db_.value == 0.0f && quiet_ == kQuietMoves && !fresh_) return;
    const float hz = std::exp2(octave_.value);
    const float corner[2] = {left, right};
    for (int s = 0; s < 2; ++s) {
      if (fresh_) curve_[s].snap();
      const float at = hz * corner[s];
      if (shape_ == Shape::kBell) curve_[s].bell(at, db_.value, band_q(db_.value));
      if (shape_ == Shape::kLowShelf) curve_[s].low_shelf(at, db_.value);
      if (shape_ == Shape::kHighShelf) curve_[s].high_shelf(at, db_.value);
    }
    fresh_ = false;
    if (db_.value != 0.0f) quiet_ = 0;
  }

  // Each sample, in place. A band at rest costs a compare.
  void process(float* left, float* right) {
    if (quiet_ == kQuietMoves) return;
    curve_[0].tick();
    curve_[1].tick();
    section_.process(left, right, curve_[0], curve_[1]);
  }

 private:
  static constexpr int kQuietMoves = 4;  // the glide of a curve, and one more

  kit::Curve curve_[2];
  kit::Section section_;
  kit::Smoother db_, octave_;
  float wanted_db_ = 0.0f;
  Shape shape_ = Shape::kBell, next_ = Shape::kBell;
  bool fresh_ = true;
  int quiet_ = kQuietMoves;
};

}  // namespace punch_desk
}  // namespace livemix
