#pragma once

#include "../kit.h"

namespace livemix {
namespace bowed {

using namespace kit;

// One string under a bow, in the units of the thing itself: metres a second,
// newtons, and kilograms a second for how hard a string is to move.
//
//      finger                  bow                     bridge
//        │◄──── nut line ───────●──── bridge line ──────►│
//        │   (loss, stiffness)  │   (hair on string)     │ (moves: see Bridge)
//        │◄─ twist, nut side ───●─── twist, bridge side ►│
//
// - Two waves run on it. The one that is heard shakes the string sideways. The
//   other twists it, four or five times as fast, because the hair pulls at the
//   string's skin and not at its middle. The twist is lossy and it is what
//   keeps a bowed string steady: it takes up the jolts of the hair.
// - The hair holds the string or lets it slip, and which of the two is decided
//   by the rosin. Rosin is firm while it is cold and soft once it is warm, and
//   it is warmed by the slip itself. So the grip does not follow a curve: it
//   falls a moment after the slip begins and comes back a moment after it ends.
//   At every sample the hair holds unless that takes more than the grip there
//   is, and then it slips with exactly that grip. One answer, no search.
// - Everything else follows: the string travels with the hair and snaps back
//   once a period, too little weight lets it slip twice, too much makes it
//   groan, and a start has to find its way to the first clean period.
class BowedString {
 public:
  static constexpr int kLine = 8192;  // both ways along the string at 192 kHz down to 24 Hz
  static constexpr int kMask = kLine - 1;
  static constexpr int kTwist = 2048;
  static constexpr int kTwistMask = kTwist - 1;

  // What the string is made of; told once.
  struct Make {
    float open_hz;      // as it is tuned
    float impedance;    // sideways, kg/s
    float twist;        // the twisting wave's impedance at the skin, over the sideways one
    float twist_speed;  // how much faster the twist runs
    float stiffness;    // inharmonicity of the open string
    float ring_open;    // pi periods to a fall of 1/e, open
    float ring_stopped;  // and under a finger
    float edge_open;    // where one trip along the string costs 3 dB
    float edge_stopped;
    float tone;         // dB: the foot of the bridge it stands over moves low or high better
    float dull;         // dB of its edge lost for each semitone high up
    float round;        // where its edge begins, in Hz: the thicker, the lower
  };

  void reset(const Make& make, float rate) {
    make_ = make;
    rate_ = rate;
    dt_ = 1.0f / rate;
    for (int i = 0; i < kLine; ++i) nut_[i] = bridge_[i] = 0.0f;
    for (int i = 0; i < kTwist; ++i) twist_nut_[i] = twist_bridge_[i] = 0.0f;
    write_ = 0;
    loss_ = stiff_x1_ = stiff_y1_ = stiff_x2_ = stiff_y2_ = 0.0f;
    heat_ = slides_ = speed_ = 0.0f;
    twist_nut_delay_ = 10;
    twist_bridge_delay_ = 2;
    snap_way_ = 1.0f;
    snap_low_ = -1.0f;
    snaps_ = 0;
    snapping_ = false;
    level_ = 0.0f;
    bridge_loss_ = arriving_ = 0.0f;
    old_nut_ = nut_delay_ = nut_step_ = 100.0f;
    nut_step_ = 0.0f;
    old_bridge_ = bridge_delay_ = 10.0f;
    bridge_step_ = 0.0f;
    fade_ = 0.0f;
    fade_step_ = 0.0f;
    a_ = 1.0f / (2.0f * make.impedance);
    at_ = 1.0f / (2.0f * make.impedance * make.twist);
    inverse_ = 1.0f / (a_ + at_);
  }

  const Make& make() const { return make_; }
  float impedance() const { return make_.impedance; }

  // The rosin: how firm it is cold and warm, and how uneven its grain.
  void set_rosin(float cold, float warm, float grain) {
    warm_ = warm;
    extra_ = cold - warm;
    grain_ = grain;
  }
  // How long it takes to set again. A slip that lasts warms the rosin deeper, and
  // what is warm deep down sets later and softens after a longer way: so the time
  // goes with that of the slip, long on a low string and short on a high one. A
  // rosin that set at once would let a heavy string slip two and three times over
  // before it finds its one slip a period.
  static constexpr float kSoftens = 2.5f;  // seconds to set over metres to soften
  void set_rosin_time(float seconds) {
    heat_rate_ = dt_ * kSoftens / seconds;
    cool_ = std::exp(-dt_ / seconds);
  }

  // The left end of the string: how much one trip keeps and where it loses its
  // edge. A finger's flesh costs far more than the nut.
  void set_end(float keep, float edge_hz) {
    keep_ = keep;
    loss_a_ = std::exp(-kTwoPi * min(edge_hz, 0.4f * rate_) * dt_);
    loss_gain_ = keep * (1.0f - loss_a_);
  }

  // Stiffness for the sounding length: high partials run ahead by it.
  void set_stiffness(float hz) {
    const float period = rate_ / hz;
    const float shorter = hz / make_.open_hz;
    const float b = make_.stiffness * shorter * shorter;
    // Two allpasses, each with a delay d at the bottom that shrinks as
    // d(d² - 1)/12 · w²: the d that bends the partials by B n²/2.
    const float want = 12.0f * period * period * period * b / (16.0f * kPi * kPi);
    float d = max(1.0f, std::cbrt(want));
    for (int i = 0; i < 4; ++i) d -= (d * d * d - d - want) / (3.0f * d * d - 1.0f);
    d = clamp(d, 1.0f, 0.12f * period);
    if (d < 1.0f) d = 1.0f;
    stiff_a_ = (1.0f - d) / (1.0f + d);
    stiff_delay_ = 2.0f * d;
  }

  // Where the string is stopped and where the bow stands, as the lengths of the
  // two lines in samples. `trim` is what the bridge holds a wave back by.
  // `ramp` samples to get there.
  void set_length(float hz, float bow_place, float trim, int ramp) {
    const float period = rate_ / hz;
    const float bridge = clamp(bow_place * period, 2.0f, 0.5f * period);
    const float held = loss_a_ / (1.0f - loss_a_) + stiff_delay_;
    const float nut = clamp(period - bridge - held - trim, 3.0f, static_cast<float>(kLine - 4));
    const float step = 1.0f / static_cast<float>(ramp);
    nut_step_ = (nut - nut_delay_) * step;
    bridge_step_ = (bridge - bridge_delay_) * step;
    const float tn = (period - bridge) / make_.twist_speed, tb = bridge / make_.twist_speed;
    twist_nut_delay_ = clamp_int(static_cast<int>(tn + 0.5f), 1, kTwist - 1);
    twist_bridge_delay_ = clamp_int(static_cast<int>(tb + 0.5f), 1, kTwist - 1);
  }

  // The same at once: under a finger that falls, or on a string that is still.
  void jump_length(float hz, float bow_place, float trim) {
    set_length(hz, bow_place, trim, 1);
    nut_delay_ += nut_step_;
    bridge_delay_ += bridge_step_;
    nut_step_ = bridge_step_ = 0.0f;
  }

  // Stops the lines from moving: after a ramp's last sample.
  void hold_length() { nut_step_ = bridge_step_ = 0.0f; }

  // Under a finger that switches the string goes on in another length at once: what
  // runs on it runs on, drawn together or apart to fit, and the bow need not look
  // for a new period.
  void refit(float hz, float bow_place, float trim) {
    const float nut = nut_delay_, bridge = bridge_delay_;
    jump_length(hz, bow_place, trim);
    draw_out(nut_, nut / nut_delay_, static_cast<int>(nut_delay_) + 4);
    draw_out(bridge_, bridge / bridge_delay_, static_cast<int>(rate_ / hz) + 4);
    fade_ = 0.0f;
  }

  // A string the bow comes over to while it is drawn: it is taken along, and swings
  // the way a bowed string does from its first period on. One corner runs round on
  // it, and under the hair it goes by at `bow_speed`.
  void sets_out(float bow_speed, float hz) {
    const float period = rate_ / hz, step = bow_speed / max(bridge_delay_, 2.0f);
    const float first = period - bridge_delay_ - 2.0f;
    const int count = min_int(static_cast<int>(period) + 8, kLine - 1);
    const auto wave = [=](float back) {
      const float u = back + first;
      return step * (0.5f * period - (u >= period ? u - period * std::floor(u / period) : u));
    };
    for (int k = 1; k <= count; ++k) {
      const float back = static_cast<float>(k);
      bridge_[(write_ - k) & kMask] = wave(back);
      nut_[(write_ - k) & kMask] = -wave(back + bridge_delay_);
    }
    for (int i = 0; i < kTwist; ++i) twist_nut_[i] = twist_bridge_[i] = 0.0f;
    loss_ = stiff_x1_ = stiff_y1_ = stiff_x2_ = stiff_y2_ = -wave(nut_delay_ + bridge_delay_);
    bridge_loss_ = arriving_ = wave(bridge_delay_);
    heat_ = 0.0f;
    fade_ = 0.0f;
  }

  // A finger that falls: the string is as long as before and as long as it will
  // be, and turns from one to the other as the finger presses down.
  void fall(int samples) {
    old_nut_ = nut_delay_;
    old_bridge_ = bridge_delay_;
    fade_ = 1.0f;
    fade_step_ = 1.0f / static_cast<float>(samples < 1 ? 1 : samples);
  }
  bool falling() const { return fade_ > 0.0f; }

  // The wave that reaches the bridge now. Asked for once a sample, of every
  // string, before the bridge moves.
  float arriving() {
    float x = read(bridge_, bridge_delay_);
    if (fade_ > 0.0f) x += (read(bridge_, old_bridge_) - x) * fade_;
    // A little of the edge is lost in the few millimetres over the bridge.
    bridge_loss_ = flush_denormal(x + (bridge_loss_ - x) * bridge_a_);
    arriving_ = bridge_loss_;
    const float size = arriving_ < 0.0f ? -arriving_ : arriving_;
    if (size > level_) level_ = size;
    return arriving_;
  }

  // One sample: the bridge moves at `bridge_speed`; the bow at `bow_speed` with
  // `weight` newtons; `push` is a finger's own force on the string at the same
  // place and `damp` its flesh there (kg/s). `grain` is noise from -1 to 1.
  // `rough` is how unevenly the hair itself goes by, in metres a second.
  void tick(float bridge_speed, float bow_speed, float weight, float push, float damp, float grain, float rough) {
    float x = read(nut_, nut_delay_);
    if (fade_ > 0.0f) {
      x += (read(nut_, old_nut_) - x) * fade_;
      fade_ -= fade_step_;
      if (fade_ < 1.0e-6f) fade_ = 0.0f;
    }
    loss_ = flush_denormal(loss_gain_ * x + loss_ * loss_a_);
    const float s1 = flush_denormal(stiff_a_ * (loss_ - stiff_y1_) + stiff_x1_);
    stiff_x1_ = loss_;
    stiff_y1_ = s1;
    const float s2 = flush_denormal(stiff_a_ * (s1 - stiff_y2_) + stiff_x2_);
    stiff_x2_ = s1;
    stiff_y2_ = s2;
    const float from_nut = -s2;
    const float from_bridge = bridge_speed - arriving_;
    const float still = from_nut + from_bridge;  // how the string goes by if nothing touches it

    float f = push - damp * (still + push * a_) / (1.0f + damp * a_);
    if (weight > 0.0f) {
      const float tn = -kTwistKeep * twist_nut_[(write_ - twist_nut_delay_) & kTwistMask];
      const float tb = -kTwistKeep * twist_bridge_[(write_ - twist_bridge_delay_) & kTwistMask];
      const float skin = still + f * a_ + tn + tb - bow_speed - rough;
      const float hold = -skin * inverse_;
      const float grip = weight * (warm_ + extra_ / (1.0f + heat_ + heat_ * heat_)) * (1.0f + grain_ * grain);
      const float pull = hold > grip ? grip : (hold < -grip ? -grip : hold);
      const float slip = skin + pull * (a_ + at_);
      const float warmed = pull != hold ? heat_rate_ * (slip < 0.0f ? -slip : slip) : 0.0f;
      slides_ = pull != hold ? 1.0f : 0.0f;
      heat_ = flush_denormal((heat_ + warmed) * cool_);
      f += pull;
      const float twist = pull * at_;
      twist_nut_[write_ & kTwistMask] = flush_denormal(tb + twist);
      twist_bridge_[write_ & kTwistMask] = flush_denormal(tn + twist);
    } else {
      slides_ = 0.0f;
      heat_ = flush_denormal(heat_ * cool_);
      twist_nut_[write_ & kTwistMask] = twist_bridge_[write_ & kTwistMask] = 0.0f;
    }
    speed_ = still + f * a_;
    // The snap back, told from the small slips a string makes besides.
    const float back = speed_ * snap_way_;
    if (back < snap_low_) {
      snaps_ += snapping_ ? 0 : 1;
      snapping_ = true;
    } else if (back > 0.3f * snap_low_) {
      snapping_ = false;
    }
    nut_[write_ & kMask] = flush_denormal(from_bridge + f * a_);
    bridge_[write_ & kMask] = flush_denormal(from_nut + f * a_);
    ++write_;
    nut_delay_ += nut_step_;
    bridge_delay_ += bridge_step_;
  }

  // 1 while the string slips under the hair.
  float slides() const { return slides_; }
  float speed() const { return speed_; }  // of the string under the bow

  // How fast a string snaps back that is drawn at `bow_speed`, for counting.
  void expect_snap(float bow_speed, float bow_place) {
    snap_way_ = bow_speed < 0.0f ? -1.0f : 1.0f;
    const float v = bow_speed < 0.0f ? -bow_speed : bow_speed;
    snap_low_ = -0.35f * v * (1.0f - bow_place) / bow_place - 1.0e-6f;
  }
  int take_snaps() {
    const int n = snaps_;
    snaps_ = 0;
    return n;
  }
  // The loudest that came to the bridge since this was last asked.
  float take_level() {
    const float level = level_;
    level_ = 0.0f;
    return level;
  }

  void silence() {
    for (int i = 0; i < kLine; ++i) nut_[i] = bridge_[i] = 0.0f;
    for (int i = 0; i < kTwist; ++i) twist_nut_[i] = twist_bridge_[i] = 0.0f;
    loss_ = stiff_x1_ = stiff_y1_ = stiff_x2_ = stiff_y2_ = bridge_loss_ = 0.0f;
    heat_ = slides_ = speed_ = fade_ = 0.0f;
    level_ = arriving_ = 0.0f;
    snaps_ = 0;
    snapping_ = false;
  }

  void set_bridge_loss(float edge_hz) { bridge_a_ = std::exp(-kTwoPi * min(edge_hz, 0.45f * rate_) * dt_); }
  float bridge_wave() const { return arriving_; }

  // For a picture: the last period of the wave that left the bow for the bridge,
  // cut into `parts`, the oldest first, each the mean of its stretch. The whole
  // movement of the string is in it, for at any place it is this wave on its way
  // out less the same wave on its way back.
  float shape(int part, int parts, float hz) const {
    const float period = min(rate_ / hz, static_cast<float>(kLine - 8));
    const float step = period / static_cast<float>(parts);
    const int from = static_cast<int>(period - step * static_cast<float>(part));
    const int to = static_cast<int>(period - step * static_cast<float>(part + 1));
    float sum = 0.0f;
    for (int back = from; back > to; --back) sum += bridge_[(write_ - back) & kMask];
    return from > to ? sum / static_cast<float>(from - to) : 0.0f;
  }
  float bridge_lag() const { return bridge_a_ / (1.0f - bridge_a_); }

 private:
  static constexpr float kTwistKeep = 0.88f;  // each end takes 12 % of the twist

  float read(const float* line, float delay) const {
    const int whole = static_cast<int>(delay);
    const float t = delay - static_cast<float>(whole);
    const int at = write_ - whole;
    return hermite(line[(at + 1) & kMask], line[at & kMask], line[(at - 1) & kMask], line[(at - 2) & kMask], t);
  }

  static int min_int(int a, int b) { return a < b ? a : b; }

  // Reads a line `faster` than it was written, in place, for `count` samples back.
  void draw_out(float* line, float faster, int count) {
    count = min_int(count, kLine - 8);
    const auto take = [&](int k) {
      const float at = static_cast<float>(k) * faster;
      const int whole = static_cast<int>(at);
      const float t = at - static_cast<float>(whole);
      const float a = line[(write_ - 1 - whole) & kMask], b = line[(write_ - 2 - whole) & kMask];
      line[(write_ - 1 - k) & kMask] = a + (b - a) * t;
    };
    if (faster >= 1.0f) {
      for (int k = 0; k <= count; ++k) take(k);
    } else {
      for (int k = count; k >= 0; --k) take(k);
    }
  }

  Make make_ = {};
  float rate_ = 96000.0f, dt_ = 1.0f / 96000.0f;
  float nut_[kLine] = {}, bridge_[kLine] = {};
  float twist_nut_[kTwist] = {}, twist_bridge_[kTwist] = {};
  int write_ = 0;
  float loss_ = 0.0f, loss_a_ = 0.0f, loss_gain_ = 0.0f, keep_ = 0.0f;
  float stiff_a_ = 0.0f, stiff_delay_ = 2.0f;
  float stiff_x1_ = 0.0f, stiff_y1_ = 0.0f, stiff_x2_ = 0.0f, stiff_y2_ = 0.0f;
  float bridge_loss_ = 0.0f, bridge_a_ = 0.0f, arriving_ = 0.0f;
  float a_ = 1.0f, at_ = 0.2f, inverse_ = 0.8f;
  float warm_ = 0.3f, extra_ = 0.5f, heat_ = 0.0f, heat_rate_ = 1.0f, cool_ = 0.9f, grain_ = 0.0f;
  float nut_delay_ = 100.0f, nut_step_ = 0.0f, bridge_delay_ = 10.0f, bridge_step_ = 0.0f;
  float old_nut_ = 100.0f, old_bridge_ = 10.0f, fade_ = 0.0f, fade_step_ = 0.0f;
  int twist_nut_delay_ = 10, twist_bridge_delay_ = 2;
  float slides_ = 0.0f;
  float speed_ = 0.0f, snap_way_ = 1.0f, snap_low_ = -1.0f, level_ = 0.0f;
  int snaps_ = 0;
  bool snapping_ = false;
};

}  // namespace bowed
}  // namespace livemix
