#pragma once

// A string under a bow. Two waves run between the bow and the bridge and
// between the bow and the finger, and dry friction at the bow decides each
// sample whether the hair holds the string or slips on it.
//
// - Back of the surface: a gut string bowed over the board, hollow and soft.
//   Front: a steel one bowed close to the bridge. The place of the bow is a
//   length of string and not a filter, so the harmonics with a node under it
//   go as they do on a real one.
// - The force is kept between the least that makes the string move in one
//   slip a period and the most, and both lie where the place and the speed
//   of the bow put them. Pressing goes from near the one to near the other.
// - The flesh of the finger ends the string and takes the high notes out of it.

#include "parts.h"

namespace livemix {
namespace fingertip {

class Strand {
 public:
  // A corner that lets go of the bow between two samples has to wait for the
  // next, and on a short string that wait is heard as grit. So a short string
  // is worked twice as fast.
  void begin(uint32_t seed, float hz, float sr) {
    steps_ = hz > kShort && sr < 80000.0f ? 2 : 1;
    // The lines keep nothing of what was played on them before.
    bridge_.clear();
    nut_.clear();
    friction_.slipping = false;
    bridge_low_ = nut_low_ = grain_low_ = 0.0f;
    noise_.seed(seed);
  }

  void aim(const Touch& t, float rate) {
    const float sr = rate * static_cast<float>(steps_);
    const float w = kit::kTwoPi * t.hz / sr;
    const float period = sr / t.hz;
    // Who presses harder goes nearer to the bridge as well.
    const float front = kit::clamp(t.front + 0.3f * (t.press - 0.55f), 0.0f, 1.0f);
    // Bow place: from a fifth of the string to a sixteenth.
    const float place = kit::clamp(0.21f * std::exp2(-1.75f * front), kNearest / period, 0.4f);
    // What the string and the finger lose of its high notes.
    // Nor may they take the note itself, or it would not start.
    const float dark = kit::max(2.4f * t.hz, (1500.0f + 0.7f * t.hz) * std::exp2(2.1f * front + 1.5f * (t.tip - 0.4f) + 1.5f * (t.press - 0.55f)) /
                                                 (1.0f + front * t.hz * t.hz * (1.0f / 2.6e6f)));
    const float bridge_pole = pole_of(dark * 1.7f, sr);
    const float nut_pole = pole_of(dark * (2.6f + 2.4f * t.tip), sr);
    const float seconds = t.down ? kit::max(t.ring, 1.2f) : t.ring;
    const float lost = std::exp(-kSixtyDb * period / (seconds * sr));
    const float through = pole_gain(bridge_pole, w) * pole_gain(nut_pole, w);
    const float loss = kit::min(lost / kit::max(through, 0.5f), 0.9995f);
    const float line = kit::clamp(period - pole_delay(bridge_pole, w) - pole_delay(nut_pole, w), 4.2f, kLongest);
    const float near = kit::clamp(place * line, 2.0f, 0.5f * line);
    near_.aim(near, t.first);
    far_.aim(line - near, t.first);
    bridge_pole_ = bridge_pole;
    nut_pole_ = nut_pole;
    loss_.aim(loss, t.first);
    // The bow: its speed is the level, its force a share of the most the
    // string bears at this place and speed.
    const float speed = kSpeed * t.level;
    // Where the force has to lie for one slip a period, found by measurement.
    // It falls when the corner that runs along the string, rounded by what
    // the string loses, is as long as the way from the bow to the bridge.
    const float sharp = kit::max(kit::kTwoPi * dark * near / sr, 1.0f);
    const float middle = kit::min(15.5f + 4.0f * front, 18.0f) - (4.4f - 3.2f * front) * kit::max(std::log2(11.0f / sharp), 0.0f);
    const float back = 1.0f - front;
    const float lean = (t.press < 0.55f ? 0.6f : 0.4f + 2.0f * front + 4.5f * back * back * back) * (t.press - 0.55f);
    const float shifted = 2.0f * back * back - 1.0f + 5.0f * back * kit::clamp(std::log2(t.hz * (1.0f / 600.0f)), 0.0f, 1.3f);
    const float share = 0.03f * std::exp2(0.25f * (middle + lean + shifted));
    speed_.aim(speed, t.first);
    // It bites as a note begins, and lets up once the string has caught.
    if (t.first) caught_ = 0.0f;
    caught_ += (t.reach - caught_) * kit::min(static_cast<float>(kChunk) / (kBite * rate), 1.0f);
    push_.aim((1.7f - 0.7f * caught_) * speed * share / (place * (Friction::kStatic - Friction::kSliding)), t.first);
    edge_ = 1.0e-5f + 0.45f * speed;
    out_.aim(0.575f * std::pow(place, 0.86f) / (kSpeed * static_cast<float>(steps_)), t.first);
    grain_ = 1.5f * t.air * t.air * std::sqrt(sr / 48000.0f);
    grain_pole_ = pole_of(900.0f + 2200.0f * t.tip, sr);
  }

  void render(int n, float* out, float* feed) {
    for (int i = 0; i < n; ++i) {
      const float near = near_.next(), far = far_.next(), loss = loss_.next();
      const float force = push_.next(), speed = speed_.next();
      float heard = 0.0f;
      for (int step = 0; step < steps_; ++step) {
        const float from_bridge = bridge_.read(near);
        const float from_nut = nut_.read(far);
        bridge_low_ = flush_denormal(from_bridge + (bridge_low_ - from_bridge) * bridge_pole_);
        nut_low_ = flush_denormal(from_nut + (nut_low_ - from_nut) * nut_pole_);
        const float a = -bridge_low_ * loss, b = -nut_low_;
        // Rosin gives way unevenly.
        const float white = noise_.bipolar();
        grain_low_ = white + (grain_low_ - white) * grain_pole_;
        const float push = kit::max(force * (1.0f + grain_ * grain_low_), 0.0f);
        const float gained = push > 1.0e-9f ? friction_.solve(speed - a - b, push, edge_) : 0.0f;
        bridge_.write(b + gained);
        nut_.write(a + gained);
        heard += from_bridge - a;
      }
      out[i] = heard * out_.next();
      feed[i] = out[i];
    }
  }

 private:
  static constexpr float kSpeed = 0.35f;
  static constexpr float kBite = 0.02f;     // seconds
  static constexpr float kShort = 200.0f;   // hertz
  static constexpr float kNearest = 6.5f;  // samples from the bow to the bridge at the least
  Wave bridge_, nut_;
  Friction friction_;
  kit::Rng noise_;
  Line near_, far_, loss_, speed_, push_, out_;
  float bridge_pole_ = 0.0f, nut_pole_ = 0.0f, bridge_low_ = 0.0f, nut_low_ = 0.0f;
  int steps_ = 1;
  float caught_ = 0.0f;
  float edge_ = 0.1f, grain_ = 0.0f, grain_pole_ = 0.0f, grain_low_ = 0.0f;
};

}  // namespace fingertip
}  // namespace livemix
