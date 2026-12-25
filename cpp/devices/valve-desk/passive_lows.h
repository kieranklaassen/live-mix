#pragma once

// The low half of a passive equaliser: two resistors that divide the sound,
// a potentiometer with a capacitor across it in each arm, and nothing that
// amplifies. The valve after it makes up for what the divider loses.
//
//   in ──[ rest of the top arm ]──[ cut pot ∥ C ]──┬── out
//                                                  │
//                              [ foot ]──[ boost pot ∥ C ]── ground
//
// The boost pot raises the foot of the divider for the lows alone, because
// its capacitor shorts it for everything over them. The cut pot puts more in
// the lows' way at the top, and its capacitor lets the rest by. The two hang
// in one divider, so they do not undo each other: with both turned up the
// boost wins at the bottom, and the cut, whose capacitor lets go later, still
// holds down what lies over it. That is the tight weight such an equaliser is
// kept for, and it is not written here anywhere: it comes out of the circuit.
//
// The circuit is solved as it stands, by the trapezoidal rule, with what the
// two capacitors hold as its only memory. So a pot can turn at any speed and
// the charge stays where it is, and with both pots at none the output is the
// input bit for bit. Both sides; 9 ns a sample.

#include "../../kit/amount.h"
#include "../../kit/math.h"

namespace livemix {
namespace valve_desk_dsp {

class PassiveLows {
 public:
  // The divider loses 15 dB of everything; what comes out is given back here
  // as the valve after it does, so at rest it is flat at 0 dB.
  static constexpr double kLoss = 5.6;
  // Where each capacitor lets go, in multiples of the marked frequency.
  static constexpr double kBoostReach = 4.5;
  static constexpr double kCutReach = 8.0;

  void init(float rate) {
    rate_ = rate;
    hz_ = 60.0f;
    boost_ = cut_ = kit::two(0.0);
    set(0.0f, 0.0f, 60.0f, 1.0f, 1.0f);
    reset();
  }
  void reset() { boost_held_ = cut_held_ = kit::Two{}; }

  // `boost_db` 0 to 14 and `cut_db` 0 to 14: what each does at the bottom when
  // the other is at rest. `hz` is the marked frequency; `left` and `right` are
  // what the parts of each side make of it.
  void set(float boost_db, float cut_db, float hz, float left, float right) {
    const double up = kit::db_to_gain(kit::clamp(boost_db, 0.0f, 14.0f));
    const double down = kit::db_to_gain(kit::clamp(cut_db, 0.0f, 24.0f));
    // The pots, in units of the divider's foot.
    const double boost_pot = kLoss * (up - 1.0) / (kLoss - up);
    const double cut_pot = kLoss * (down - 1.0);
    // The charge a capacitor holds stays when its size changes.
    const double turned = hz_ / hz;
    boost_held_ *= turned;
    cut_held_ *= turned;
    hz_ = hz;
    const double per = 3.14159265358979323846 * hz / rate_;  // half a step, in turns of the marked frequency
    const kit::Two own = {left, right};
    // How well each capacitor conducts between two samples: 2 C over the step.
    boost_cap_ = 1.0 / (per * kBoostReach * own);
    cut_cap_ = 1.0 / (per * kCutReach * kLoss * own);
    boost_ = boost_pot / (1.0 + boost_pot * boost_cap_);
    cut_ = cut_pot / (1.0 + cut_pot * cut_cap_);
    whole_ = 1.0 / (kLoss + boost_ + cut_);
    at_rest_ = boost_pot == 0.0 && cut_pot == 0.0;
    if (at_rest_) reset();
  }

  bool at_rest() const { return at_rest_; }

  void process(float* left, float* right) {
    const kit::Two x = {*left, *right};
    const kit::Two current = (x - cut_ * cut_held_ - boost_ * boost_held_) * whole_;
    const kit::Two over_boost = boost_ * (current + boost_held_);
    const kit::Two over_cut = cut_ * (current + cut_held_);
    boost_held_ = still(2.0 * boost_cap_ * over_boost - boost_held_);
    cut_held_ = still(2.0 * cut_cap_ * over_cut - cut_held_);
    const kit::Two y = x - over_cut + (kLoss - 1.0) * over_boost;
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

 private:
  static kit::Two still(kit::Two x) { return kit::size_of(x) < 1.0e-15 ? kit::two(0.0) : x; }

  double rate_ = 96000.0;
  float hz_ = 60.0f;
  bool at_rest_ = true;
  kit::Two boost_cap_ = {}, cut_cap_ = {}, boost_ = {}, cut_ = {}, whole_ = {};
  kit::Two boost_held_ = {}, cut_held_ = {};
};

}  // namespace valve_desk_dsp
}  // namespace livemix
