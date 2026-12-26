#pragma once

// What makes a valve desk lean back before it bends: a valve whose bias
// follows what it carries, a supply that gives way when all of them draw at
// once, and what of a sound a valve has to work for at all.

#include "../../kit/amount.h"
#include "../../kit/math.h"

namespace livemix {
namespace valve_desk_dsp {

// How a place's sliding valves are built. A desk has other valves where one
// voice goes through than where all of them do.
struct Lean {
  double charge;     // seconds the grid's capacitor takes to fill
  double smooth;     // seconds of the filter between it and the grid
  double front;      // how much of a stroke's first instant is caught
  double come_back;  // times the recovery time
  double slide;      // times how fast the gain falls with the bias
  double feedback;   // how far the cathode's resistor holds the lows back at rest
  double edge;       // how much of the highs goes with the gain
  double shared;     // how much of the other valve's bias each feels
  double turn;       // 0: a valve for left and one for right; 1: one for what
                     // both have in common and one for what tells them apart

  static Lean between(const Lean& a, const Lean& b, double t) {
    const auto mix = [t](double from, double to) { return from + (to - from) * t; };
    return {mix(a.charge, b.charge),       mix(a.smooth, b.smooth), mix(a.front, b.front),
            mix(a.come_back, b.come_back), mix(a.slide, b.slide),   mix(a.feedback, b.feedback),
            mix(a.edge, b.edge),           mix(a.shared, b.shared), mix(a.turn, b.turn)};
  }
};

// A pair of valves whose grids are wound wide in the middle and close at the
// ends. Such a valve has no one gain: the further its grid is driven below
// the cathode, the fewer of its windings still let current through, and the
// less it amplifies. Nothing bends in that; it is a gain that slides.
//
// What drives the grid down is the sound itself. A peak over `kConduct` makes
// the grid conduct, which charges its capacitor in some milliseconds, and
// the resistor beside it lets the charge go in the recovery time. Another
// resistor and capacitor stand between that charge and the grid and keep the
// ripple of low notes off it, or the gain would dance with each wave of a
// bass and roughen it. A larger capacitor at the cathode follows slowly, so a
// sound that was loud for a while comes back later than one stroke does.
//
// All that takes ten milliseconds, and a stroke is at its top in one. So the
// grid is tied to the output of the valve too, by a small capacitor that
// only what is still far too loud there can charge. It catches the front, and
// is out of it again as soon as the slow part has come: a stroke loses its
// point and a held note is not touched.
//
// Why it is warm. The cathode stands on a resistor, and its capacitor shorts
// that for everything but the lows: they are held back by a feedback of their
// own, which the drawing makes good so that at rest it is flat. That feedback
// is as strong as the valve's gain. When the valve slides down the feedback
// goes with it, and so the lows lose less than the rest: the louder it is,
// the fuller. A valve driven down has a higher resistance too, and with the
// capacitance of what hangs on it that takes the edge off the highs. At rest
// nothing of all this is there and the output is the input.
//
// At the sum the pair is wired across: one valve has what left and right have
// in common, the other what tells them apart. The common part is the louder
// one and is held further, so the picture opens as the mix leans back, and
// what is in the middle only stays there.
class SlidingValve {
 public:
  // The grid conducts from here, 4 dB over the peak of a sine at home level
  // (-18 dBFS): a tone at home leaves it still, a played phrase moves it.
  static constexpr double kConduct = 0.2;
  // What is over this at the output, -4 dBFS, is a front that got by.
  static constexpr double kFront = 0.65;
  // Never less than this share of the gain: 16 dB down, with every winding shut.
  static constexpr double kLeast = 0.16;
  // What drives the grid can give no more current than this, however wild
  // the sound is.
  static constexpr double kMostPast = 6.0;

  void init(float rate) {
    rate_ = rate;
    round_ = 1.0 - std::exp(-kit::kTwoPi * 5000.0f / rate);
    deep_ = 1.0 - std::exp(-kit::kTwoPi * kDeepHz / rate);
    set({0.002, 0.008, 1.0, 1.0, 1.0, 1.0, 1.0, 0.35, 0.0}, 0.18f);
    reset();
  }
  void reset() {
    grid_ = even_ = cathode_ = front_ = was_ = low_ = lows_ = kit::Two{};
    gain_ = deep_gain_ = kit::two(1.0);
  }

  void set(const Lean& lean, float recovery) {
    // The bias is worked out once for each two samples of the audio.
    const double pair = 2.0 / rate_, back = recovery * lean.come_back;
    charge_ = pair / lean.charge;
    leak_ = pair / back;
    smooth_ = 1.0 - std::exp(-pair / lean.smooth);
    slow_ = pair / (kSlower * back);
    catch_ = lean.front * pair / 0.0008;
    let_go_ = pair / 0.03;
    slide_ = lean.slide;
    feedback_ = lean.feedback;
    edge_ = lean.edge;
    shared_ = lean.shared;
    const double angle = 0.25 * 3.14159265358979323846 * lean.turn;
    cos_ = std::cos(angle), sin_ = std::sin(angle);
    turned_ = lean.turn > 0.0;
  }

  // `slide` is how fast the gain falls with the bias (0: an evenly wound
  // grid, which never slides). `first` is true on every other call.
  void process(float* left, float* right, const kit::Heat& heat, double slide, bool first) {
    kit::Two x = {*left, *right};
    if (turned_) x = kit::Two{cos_ * x[0] + sin_ * x[1], cos_ * x[1] - sin_ * x[0]};
    // Between two samples of the audio a high tone may be at its top: the
    // larger of the two counts.
    const kit::Two size = kit::size_of(x);
    if (first) {
      lean(kit::over(size, was_), heat.in * cos_, slide * slide_);
      lows_ = kit::size_of(lows_) < 1.0e-15 ? kit::two(0.0) : lows_;
      low_ = kit::size_of(low_) < 1.0e-15 ? kit::two(0.0) : low_;
    }
    was_ = size;
    lows_ += deep_ * (x - lows_);
    kit::Two y = x * gain_ + (deep_gain_ - gain_) * lows_;
    low_ += round_ * (y - low_);
    y -= shut_ * (y - low_);
    if (turned_) y = kit::Two{cos_ * y[0] - sin_ * y[1], cos_ * y[1] + sin_ * y[0]};
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  // Goes on letting go of the charge while the device sleeps, for so many
  // samples of the audio.
  void rest(int samples) {
    for (int i = 0; i < samples && grid_[0] + grid_[1] + even_[0] + even_[1] + cathode_[0] + cathode_[1] > 0.0; ++i)
      move(kit::Two{});
    low_ = lows_ = front_ = was_ = kit::Two{};
    gain_ = deep_gain_ = kit::two(1.0);
    shut_ = kit::Two{};
  }

  float gain(int side) const { return static_cast<float>(gain_[side]); }

 private:
  static constexpr double kFast = 0.65;
  static constexpr double kSlower = 3.0;
  static constexpr float kDeepHz = 170.0f;

  void lean(kit::Two size, double in, double slide) {
    kit::Two past = kit::over(size * in - kConduct - grid_, kit::two(0.0));
    past = past < kMostPast ? past : kit::two(kMostPast);
    move(past);
    const kit::Two still = kit::over(size * gain_ * in - kFront, kit::two(0.0));
    front_ += (still < kFront ? still : kit::two(kFront)) * catch_ - front_ * let_go_;
    front_ = front_ > 1.0e-5 ? front_ : kit::two(0.0);
    const kit::Two own = kFast * even_ + (1.0 - kFast) * cathode_ + front_;
    const kit::Two bias = slide * ((1.0 - shared_) * own + shared_ * kit::Two{own[1], own[0]});
    gain_ = (1.0 + kLeast * bias) / (1.0 + bias);
    deep_gain_ = gain_ * (1.0 + feedback_) / (1.0 + feedback_ * gain_);
    shut_ = edge_ * (1.0 - gain_);
  }
  void move(kit::Two past) {
    grid_ += past * charge_ - grid_ * leak_;
    even_ += (grid_ - even_) * smooth_;
    cathode_ += (even_ - cathode_) * slow_;
    // A ten-thousandth of a bias is no bias.
    grid_ = grid_ > 1.0e-5 ? grid_ : kit::two(0.0);
    even_ = even_ + grid_ > 1.0e-5 ? even_ : kit::two(0.0);
    cathode_ = cathode_ + even_ > 1.0e-5 ? cathode_ : kit::two(0.0);
  }

  double rate_ = 96000.0, charge_ = 0.0, leak_ = 0.0, slow_ = 0.0, smooth_ = 0.0, catch_ = 0.0, let_go_ = 0.0, round_ = 0.0, deep_ = 0.0;
  double slide_ = 1.0, feedback_ = 1.0, edge_ = 1.0, shared_ = 0.35, cos_ = 1.0, sin_ = 0.0;
  bool turned_ = false;
  kit::Two grid_ = {}, even_ = {}, cathode_ = {}, front_ = {}, was_ = {}, low_ = {}, lows_ = {};
  kit::Two gain_ = {1.0, 1.0}, deep_gain_ = {1.0, 1.0}, shut_ = {};
};

// The supply behind every valve of a place. Up to home level the valves draw
// what they draw at rest, one half of each wave giving back what the other
// took; over it they cut off for a part of the wave and draw more. What both
// sides draw together pulls the supply down within 15 ms, and the rectifier
// fills it again in a third of a second, through a choke that keeps the waves
// of low notes off it. A valve's output and the rail it
// stops at both go with the supply, so the whole of what comes after is lower
// by the same amount and nothing bends sooner for it: the mix breathes as one.
// Once a sample of the device.
class Supply {
 public:
  void init(float rate) {
    go_ = 1.0f / (0.015f * rate);
    come_ = 1.0f / (0.33f * rate);
    smooth_ = 1.0f / (0.006f * rate);
    reset();
  }
  void reset() {
    load_ = even_ = 0.0f;
    gain_ = 1.0f;
  }
  // `give` is what the supply loses with both sides at full scale: 0.19 is
  // 1.5 dB. It never gives more.
  float process(float left, float right, float drive, float give) {
    const float l = left < 0.0f ? -left : left, r = right < 0.0f ? -right : right;
    move(kit::clamp(0.75f * (drive * (l + r) - 2.0f * kFree), 0.0f, 1.0f));
    gain_ = 1.0f / (1.0f + give * even_);
    return gain_;
  }
  void rest(int samples) {
    for (int i = 0; i < samples && load_ + even_ > 0.0f; ++i) move(0.0f);
    gain_ = 1.0f;
  }
  float gain() const { return gain_; }

 private:
  static constexpr float kFree = 0.12f;  // a sine at home level

  void move(float drawn) {
    load_ += (drawn - load_) * (drawn > load_ ? go_ : come_);
    if (load_ < 1.0e-5f) load_ = 0.0f;
    even_ += (load_ - even_) * smooth_;
    if (even_ + load_ < 1.0e-5f) even_ = 0.0f;
  }
  float go_ = 0.0f, come_ = 0.0f, smooth_ = 0.0f, load_ = 0.0f, even_ = 0.0f, gain_ = 1.0f;
};

// What bends in a valve is the current it has to give, and what hangs on it
// here is a winding: its impedance rises with the frequency, so the lows and
// the low middle draw their current and the highs next to none. This parts
// the two. The stages work on what `take` hands them; what they changed is
// added to the whole by `give`, and the top of the sound is never bent at all.
class Load {
 public:
  void init(float rate) {
    rate_ = rate;
    set(1600.0f);
    reset();
  }
  void reset() { held_ = was_ = kit::Two{}; }
  // Over `hz` the current falls by 6 dB an octave.
  void set(float hz) { pole_ = 1.0 - std::exp(-kit::kTwoPi * hz / rate_); }

  void take(const float* left, const float* right, float* low_left, float* low_right) {
    held_ += pole_ * (kit::Two{*left, *right} - held_);
    held_ = kit::size_of(held_) < 1.0e-15 ? kit::two(0.0) : held_;
    *low_left = static_cast<float>(held_[0]);
    *low_right = static_cast<float>(held_[1]);
    was_ = kit::Two{*low_left, *low_right};
  }
  void give(float low_left, float low_right, float* left, float* right) const {
    *left += low_left - static_cast<float>(was_[0]);
    *right += low_right - static_cast<float>(was_[1]);
  }

 private:
  double rate_ = 96000.0, pole_ = 0.1;
  kit::Two held_ = {}, was_ = {};
};

}  // namespace valve_desk_dsp
}  // namespace livemix
