#pragma once

// The equaliser of the glue desk: a low cut, a band at each end that is a
// shelf or a bell, and two swept bells whose width is set by itself and stays
// what it is at every gain. Between them the four reach every pitch from 30
// Hz to 16 kHz with 15 dB either way.

#include "../../kit/desk.h"
#include "../../kit/kit.h"

namespace livemix {
namespace glue_desk {

enum class Shape { kBell, kLowShelf, kHighShelf };

// The q of a bell so many octaves wide between its points of half the gain.
inline float q_of(float octaves) {
  const float root = std::exp2(0.5f * octaves);
  return root / (root * root - 1.0f);
}

class Band {
 public:
  // Of an end that is a bell: a little under an octave and a half.
  static constexpr float kEndOctaves = 1.4f;

  void init(float rate, float clock_rate) {
    curve_.init(rate);
    db_.set_time(0.012f, clock_rate);
    octave_.set_time(0.012f, clock_rate);
    width_.set_time(0.012f, clock_rate);
    db_.snap(0.0f);
    octave_.snap(10.0f);
    width_.snap(std::log2(kEndOctaves));
    wanted_ = 0.0f;
    shape_ = next_ = Shape::kBell;
    snap();
  }
  // All of it lands at the next move().
  void snap() {
    fresh_ = true;
    section_.reset();
  }

  void set_db(float db) { wanted_ = db; }
  void set_hz(float hz) { octave_.set_target(std::log2(hz)); }
  void set_width(float octaves) { width_.set_target(std::log2(octaves)); }
  void set_shape(Shape shape) { next_ = shape; }

  // On the control clock. `corner` is the strip's own tolerance.
  void move(float corner) {
    if (fresh_) {
      db_.snap(wanted_);
      octave_.snap(octave_.target);
      width_.snap(width_.target);
      shape_ = next_;
      still_ = kStill;
    }
    // A shelf becomes a bell by way of nothing, or the change would click.
    db_.set_target(shape_ == next_ ? wanted_ : 0.0f);
    const bool moving = !db_.settled() || !octave_.settled() || !width_.settled() || shape_ != next_ || corner != corner_;
    if (!moving && !fresh_) {
      if (db_.value == 0.0f && still_ < kStill && ++still_ == kStill) section_.reset();
      return;
    }
    db_.next();
    octave_.next();
    width_.next();
    corner_ = corner;
    if (shape_ != next_ && std::fabs(db_.value) < 0.02f) shape_ = next_;
    if (db_.value == 0.0f && still_ == kStill && !fresh_) return;
    if (fresh_) curve_.snap();
    const float at = std::exp2(octave_.value) * corner;
    switch (shape_) {
      case Shape::kBell: curve_.bell(at, db_.value, q_of(std::exp2(width_.value))); break;
      case Shape::kLowShelf: curve_.low_shelf(at, db_.value, 0.75f); break;
      case Shape::kHighShelf: curve_.high_shelf(at, db_.value, 0.75f); break;
    }
    fresh_ = false;
    if (db_.value != 0.0f) still_ = 0;
  }

  // Each sample, in place. A band at rest costs a compare.
  void process(float* left, float* right) {
    if (still_ == kStill) return;
    curve_.tick();
    section_.process(left, right, curve_);
  }

  float db_at(float hz) const { return still_ == kStill ? 0.0f : curve_.db_at(hz); }

 private:
  static constexpr int kStill = 4;  // the glide of a curve, and one more

  kit::Curve curve_;
  kit::Section section_;
  kit::Smoother db_, octave_, width_;
  float wanted_ = 0.0f, corner_ = 1.0f;
  Shape shape_ = Shape::kBell, next_ = Shape::kBell;
  bool fresh_ = true;
  int still_ = kStill;
};

// 18 dB an octave. At the bottom of its travel it is not there at all: the
// first third of an octave brings it in.
class LowCut {
 public:
  static constexpr float kOffHz = 16.0f;

  void init(float rate, float clock_rate) {
    for (kit::Curve& curve : curve_) curve.init(rate);
    octave_.set_time(0.012f, clock_rate);
    octave_.snap(std::log2(kOffHz));
    snap();
  }
  void snap() {
    fresh_ = true;
    for (kit::Section& section : section_) section.reset();
    part_ = part_step_ = 0.0f;
  }
  void set_hz(float hz) { octave_.set_target(std::log2(hz)); }

  void move(float corner, int samples) {
    if (fresh_) octave_.snap(octave_.target);
    if (octave_.settled() && corner == corner_ && !fresh_) {
      part_step_ = 0.0f;
      part_ = aim_;
      if (part_ == 0.0f && !still_) {
        for (kit::Section& section : section_) section.reset();
        still_ = true;
      }
      return;
    }
    octave_.next();
    corner_ = corner;
    const float hz = std::exp2(octave_.value) * corner;
    if (fresh_) for (kit::Curve& curve : curve_) curve.snap();
    curve_[0].one_pole_low_cut(hz);
    curve_[1].low_cut(hz, 1.0f);
    aim_ = kit::clamp(3.0f * (octave_.value - std::log2(kOffHz)), 0.0f, 1.0f);
    if (aim_ < 1.0e-4f) aim_ = 0.0f;
    if (fresh_) part_ = aim_;
    part_step_ = (aim_ - part_) / static_cast<float>(samples);
    fresh_ = still_ = false;
  }

  void process(float* left, float* right) {
    if (part_ == 0.0f && part_step_ == 0.0f) return;
    part_ += part_step_;
    float l = *left, r = *right;
    for (int i = 0; i < 2; ++i) {
      curve_[i].tick();
      section_[i].process(&l, &r, curve_[i]);
    }
    *left += part_ * (l - *left);
    *right += part_ * (r - *right);
  }

  float db_at(float hz) const { return aim_ == 0.0f ? 0.0f : curve_[0].db_at(hz) + curve_[1].db_at(hz); }

 private:
  kit::Curve curve_[2];
  kit::Section section_[2];
  kit::Smoother octave_;
  float part_ = 0.0f, part_step_ = 0.0f, aim_ = 0.0f, corner_ = 1.0f;
  bool fresh_ = true, still_ = true;
};

}  // namespace glue_desk
}  // namespace livemix
