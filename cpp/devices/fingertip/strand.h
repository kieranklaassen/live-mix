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
    bridge_low_ = nut_low_ = grain_low_ = soft_ = under_ = under_under_ = 0.0f;
    for (float& x : late_) x = 0.0f;
    since_ = 0.0f;
    noise_.seed(seed);
  }

  void aim(const Touch& t, float rate) {
    const float sr = rate * static_cast<float>(steps_);
    const float w = kit::kTwoPi * t.hz / sr;
    const float period = sr / t.hz;
    per_turn_ = 1.0f / period;
    // Who presses harder goes nearer to the bridge as well.
    const float front = kit::clamp(t.front + 0.3f * (t.press - 0.55f), 0.0f, 1.0f);
    // Bow place: from a fifth of the string to a sixteenth.
    const float place = kit::clamp(0.21f * std::exp2(-1.75f * front), kNearest / period, 0.4f);
    // What the string and the finger lose of its high notes.
    // Nor may they take the note itself, or it would not start.
    float dark = kit::max(2.4f * t.hz, (1100.0f + 0.6f * t.hz) * std::exp2(2.6f * front + 2.4f * (t.tip - 0.36f) + 2.2f * (t.press - 0.55f)) /
                                                 (1.0f + front * t.hz * t.hz * (1.0f / 2.6e6f)));
    // Nor has any string more than some thirty of them that it can keep in step.
    dark /= std::sqrt(1.0f + dark * dark / (900.0f * t.hz * t.hz));
    const float bridge_pole = pole_of(dark * 1.7f, sr);
    const float nut_pole = pole_of(dark * (2.6f + 2.4f * t.tip), sr);
    const float seconds = t.down ? kit::max(t.ring, 1.2f) : t.ring / (1.0f + 0.15f * t.ring) * std::exp2(2.6f * front - 1.0f);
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
    const float share = 0.03f * std::exp2(0.25f * (middle + lean + shifted) - 0.75f * kit::clamp(0.25f + 2.0f * t.press, 0.0f, 1.0f) - 0.5f * kit::max(t.press - 0.55f, 0.0f));
    speed_.aim(speed, t.first);
    // It bites as a note begins, and lets up once the string has caught.
    if (t.first) caught_ = 0.0f;
    caught_ += (t.reach - caught_) * kit::min(static_cast<float>(kChunk) / (kit::max(kBite, 6.0f / t.hz) * rate), 1.0f);
    const float bite = 1.2f + kit::clamp(std::log2(t.hz * (1.0f / 140.0f)), -1.0f, 1.0f);  // a long string has a big enough corner
    push_.aim((1.0f + bite * (1.0f - caught_)) * speed * share / (place * (Friction::kStatic - Friction::kSliding)), t.first);
    edge_ = 1.0e-5f + 0.45f * speed;
    // It carries further the harder it is pressed; some of that is taken back.
    out_.aim(0.575f / ((1.0f + 1.7f * kit::max(front - 0.42f, 0.0f)) * (1.0f + 0.9f * kit::max(t.press - 0.55f, 0.0f))) * std::pow(place, 0.86f) / (kSpeed * static_cast<float>(steps_)), t.first);
    mute_ = 1.0f - pole_of((380.0f + 0.8f * t.hz) * std::exp2(1.8f * (front - 0.42f)), rate);
    // The scrape before the string has caught stays under the mute.
    bare_.aim((0.45f + 0.55f * caught_) * 0.017f * std::exp2(8.6f * std::sqrt(front) + (9.0f - 4.8f * kit::min(t.press, 1.2f)) * front * (1.0f - front) + 2.0f * (t.press - 0.55f)), t.first);
    low_cut_ = kit::min(kit::kTwoPi * 0.42f * t.hz / rate, 0.5f);
    static const float kStand[kPlates] = {330.0f, 610.0f, 1050.0f, 1900.0f};
    for (int k = 0; k < kPlates; ++k) plate_[k] = -pole_of(kStand[k] * 1.6f, rate);
    grain_ = 1.5f * t.air * t.air * std::sqrt(sr / 48000.0f);
    // The hair itself is heard, as a breath over the string.
    hiss_ = 0.22f * t.air * t.air * std::sqrt(rate / 48000.0f);
    grain_pole_ = pole_of(900.0f + 2200.0f * t.tip, sr);
  }

  void render(int n, float* out, float* feed) {
    for (int i = 0; i < n; ++i) {
      const Wave::Tap near = Wave::tap(near_.next()), far = Wave::tap(far_.next());
      const float loss = loss_.next();
      const float force = push_.next(), speed = speed_.next();
      float heard = 0.0f, white = 0.0f;
      for (int step = 0; step < steps_; ++step) {
        const float from_bridge = bridge_.read(near);
        const float from_nut = nut_.read(far);
        bridge_low_ = flush_denormal(from_bridge + (bridge_low_ - from_bridge) * bridge_pole_);
        nut_low_ = flush_denormal(from_nut + (nut_low_ - from_nut) * nut_pole_);
        const float a = -bridge_low_ * loss, b = -nut_low_;
        // Rosin gives way unevenly.
        white = noise_.bipolar();
        grain_low_ = white + (grain_low_ - white) * grain_pole_;
        const float push = kit::max(force * (1.0f + grain_ * grain_low_), 0.0f);
        const bool held = !friction_.slipping;
        const float gained = push > 1.0e-9f ? friction_.solve(speed - a - b, push, edge_, held ? grip() : 1.0f) : 0.0f;
        since_ += 1.0f;
        if (held && friction_.slipping) since_ = 0.0f;
        bridge_.write(b + gained);
        nut_.write(a + gained);
        heard += from_bridge - a;
      }
      // Under its own note a string has nothing to say; what moves there is
      // the bow that gives.
      const float bowed = heard * out_.next();
      // A mute at the back, bare steel at the front.
      soft_ = flush_denormal(soft_ + (bowed - soft_) * mute_);
      const float x = soft_ + (bowed - soft_) * bare_.next() + hiss_ * (white - grain_low_) * speed;
      under_ += (x - under_) * low_cut_;
      under_under_ += (x - under_ - under_under_) * low_cut_;
      under_ = flush_denormal(under_);
      under_under_ = flush_denormal(under_under_);
      // The plates of the box do not answer all at once, so the kick of each
      // slip is spread out a little on its way.
      float y = x - under_ - under_under_;
      for (int k = 0; k < kPlates; ++k) {
        const float z = flush_denormal(y - late_[k] * plate_[k]);
        y = late_[k] + plate_[k] * z;
        late_[k] = z;
      }
      out[i] = y;
      feed[i] = out[i];
    }
  }

 private:
  // How firmly the hair holds, over what its weight gives, by how much of a turn
  // has gone since the string last slipped. A string that is bowed well slips
  // once a turn: held too lightly it slips twice, too firmly the corner that
  // comes round no longer tears it loose. A player feels for the weight between
  // the two; here the hair holds a little more in between and lets go more
  // easily as the corner comes, which makes that band of weights a wide one.
  float grip() const {
    const float r = since_ * per_turn_;
    if (r < 0.87f) return kFirm;
    if (r < 0.97f) return kFirm + (kLoose - kFirm) * (r - 0.87f) * 10.0f;
    return r < 1.1f ? kLoose : kit::max(kLoose * (2.1f - r), 0.1f);
  }
  static constexpr float kFirm = 1.4f, kLoose = 0.6f;

  static constexpr float kSpeed = 0.35f;
  static constexpr float kBite = 0.036f;    // seconds, and six turns at the least
  static constexpr float kShort = 200.0f;   // hertz
  static constexpr float kNearest = 6.5f;  // samples from the bow to the bridge at the least
  Wave bridge_, nut_;
  Friction friction_;
  kit::Rng noise_;
  Line near_, far_, loss_, speed_, push_, out_, bare_;
  float bridge_pole_ = 0.0f, nut_pole_ = 0.0f, bridge_low_ = 0.0f, nut_low_ = 0.0f;
  float soft_ = 0.0f, mute_ = 0.1f, under_ = 0.0f, under_under_ = 0.0f, low_cut_ = 0.01f;
  int steps_ = 1;
  float caught_ = 0.0f;
  float since_ = 0.0f, per_turn_ = 0.01f;
  static constexpr int kPlates = 4;
  float plate_[kPlates] = {}, late_[kPlates] = {};
  float edge_ = 0.1f, hiss_ = 0.0f, grain_ = 0.0f, grain_pole_ = 0.0f, grain_low_ = 0.0f;
};

}  // namespace fingertip
}  // namespace livemix
