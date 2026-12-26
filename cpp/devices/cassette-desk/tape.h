#pragma once

// What is put on a cassette and what comes off it: the noise reduction round
// the tape, the tape filling up, and the highs that rub themselves out.

#include "../../kit/amount.h"
#include "../../kit/math.h"
#include "deck.h"

namespace livemix {
namespace cassette_desk_dsp {

// The peak of a sound over the last 20 ms, for each side. A tone holds it
// still, so whatever follows it does not shake with the wave: a gain made
// from it bends nothing.
class Peaks {
 public:
  void init(float rate) {
    count_ = kit::clamp_int(static_cast<int>(0.02f * rate / kTick) + 1, 1, kMost);
    reset();
  }
  void reset() {
    for (kit::Two& v : kept_) v = kit::Two{};
    now_ = held_ = kit::Two{};
    at_ = 0;
  }
  // Every kTick samples.
  void tick() {
    kept_[at_] = now_;
    if (++at_ >= count_) at_ = 0;
    now_ = held_ = kit::Two{};
    for (int i = 0; i < count_; ++i) held_ = kit::over(held_, kept_[i]);
  }
  kit::Two take(kit::Two size) {
    now_ = kit::over(now_, size);
    return kit::over(held_, now_);
  }

 private:
  static constexpr int kMost = 72;  // 20 ms at 96 kHz
  kit::Two kept_[kMost] = {};
  kit::Two now_ = {}, held_ = {};
  int at_ = 0, count_ = 31;
};

// A level that goes up in one time and comes down in another, and lands. It
// stands where it is while its goal is within `kNear` of it: the peak of a
// steady high shakes by less, as its samples fall beside its crests.
class Follower {
 public:
  void set_times(float up, float down, float rate) {
    up_ = 1.0 / (1.0 + up * rate);
    down_ = 1.0 / (1.0 + down * rate);
  }
  void reset(double rest) { value_ = kit::two(rest); }
  kit::Two take(kit::Two goal) {
    const kit::Two way = goal - value_;
    const kit::Two next = value_ + way * (way > 0.0 ? kit::two(up_) : kit::two(down_));
    const auto there = kit::size_of(way) < 1.0e-7;
    const auto near = kit::size_of(way) < kNear * goal;
    value_ = there ? goal : (near ? value_ : next);
    return value_;
  }
  kit::Two value() const { return value_; }

 private:
  static constexpr double kNear = 0.01;
  double up_ = 1.0, down_ = 1.0;
  kit::Two value_ = {};
};

// A cassette has some 50 dB between its hiss and where it is full, so the
// desk squeezes what goes onto it 2 : 1 and opens it again by as much when it
// comes off. In a perfect world the two cancel. Four things keep them from
// it, and `breathing` is how far off they are:
//
//   - the squeezing is late on a stroke, so its front goes onto the tape hot
//     and stands out;
//   - the opening is late in closing, so what follows a stroke is lifted, hiss
//     and all, and sinks back;
//   - it opens too far: what is quiet gets quieter;
//   - and it has a second opening for the highs alone, that listens to them
//     alone. Where they are faint it shuts too far, so a sound goes dull
//     between two strokes of a cymbal and clears with each.
//
// The tape is a slow thing before it is a bent one. As it fills, less stays on
// it, and the opening takes away as much again: a loud passage is held down
// as a whole (`hold`), over some milliseconds and back over tenths of a
// second. The wave itself bends late and little, lows and low middle only.
class Tape {
 public:
  // -18 dBFS, the peak of a sine at home.
  static constexpr double kHome = 0.12589254;
  // The most the squeezing lifts: 18 dB, at 36 dB under home and below.
  static constexpr double kQuietest = kHome / 64.0;

  void init(float rate) {
    rate_ = rate;
    peaks_.init(rate);
    high_peaks_.init(rate);
    air_peaks_.init(rate);
    load_ = 1.0 - std::exp(-kit::kTwoPi * 1500.0f / (2.0f * rate));
    const double turn = std::tan(kit::kPi * 5000.0 / (2.0 * rate));
    split_ = turn / (1.0 + turn);
    level_.set_times(0.003f, 0.08f, rate);
    fill_.set_times(0.012f, 0.24f, rate);
    rub_.set_times(0.0015f, 0.05f, rate);
    air_.set_times(0.002f, 0.045f, rate);
    set_breathing(0.0f);
    reset();
  }

  void reset() {
    peaks_.reset();
    high_peaks_.reset();
    air_peaks_.reset();
    level_.reset(0.0);
    fill_.reset(0.0);
    rub_.reset(0.0);
    air_.reset(0.0);
    squeeze_.reset(1.0 / 8.0);
    open_.reset(1.0 / 8.0);
    held_ = low_ = under_ = kit::Two{};
    lift_ = kit::two(8.0), given_ = kit::two(1.0), total_ = kit::two(1.0);
    dull_ = kit::Two{};
    opened_ = kit::two(1.0 / 8.0);
  }

  void set_breathing(float amount) {
    breathing_ = amount;
    squeeze_.set_times(0.007f * amount, 0.0f, rate_);
    open_.set_times(0.0f, 0.32f * amount * amount, rate_);
  }
  // How far a full tape holds a sound at 0 dBFS down (0.5: 2.9 dB).
  void set_hold(float amount) { hold_ = amount; }

  // Every kTick samples.
  void tick() {
    peaks_.tick();
    high_peaks_.tick();
    air_peaks_.tick();
  }

  // Once a sample, what goes onto the tape times the drive: `before` is half
  // a sample earlier, so that a high peak between two samples is not missed.
  void listen(kit::Two before, kit::Two driven) {
    // Nothing the desk in front hands on is over this.
    const kit::Two size = kit::under(kit::over(kit::size_of(before), kit::size_of(driven)), kit::two(4.0));
    const kit::Two level = level_.take(peaks_.take(size));

    // How far the opening has to open: 1 at home, an eighth in silence.
    const kit::Two part = kit::over(level, kit::two(kQuietest)) * (1.0 / kHome);
    const kit::Two need = kit::root_of(part);
    const kit::Two squeezed = squeeze_.take(need);
    opened_ = open_.take(need);
    lift_ = 1.0 / squeezed;

    const kit::Two early = need * lift_ - 1.0;  // how late the squeezing is, over 0
    const kit::Two front = early > 0.0 ? 1.0 + early / (1.0 + 2.5 * early) : kit::two(1.0);
    const kit::Two shut = 1.0 - kit::under(opened_, kit::two(1.0));
    const double b = breathing_;

    const kit::Two full = fill_.take(level);
    given_ = 1.0 / (1.0 + hold_ * full * full / (full + 0.25));
    total_ = given_ * front * (opened_ / need) * (1.0 - 0.45 * b * shut);

    // The highs of what is on the tape rub each other out as it fills.
    const kit::Two first = over_the_split(before, &low_), then = over_the_split(driven, &low_);
    const kit::Two high = kit::over(kit::size_of(first), kit::size_of(then));
    low_ = kit::size_of(low_) < 1.0e-15 ? kit::two(0.0) : low_;
    const kit::Two rubbed = rub_.take(kit::under(high_peaks_.take(high) * lift_, kit::two(1.5)));
    // Split once more, so that a bass does not hold the highs' opening up.
    const kit::Two top = kit::over(kit::size_of(over_the_split(first, &under_)), kit::size_of(over_the_split(then, &under_)));
    under_ = kit::size_of(under_) < 1.0e-15 ? kit::two(0.0) : under_;
    const kit::Two air = kit::root_of(kit::under(air_.take(air_peaks_.take(top)) * (1.0 / kAir), kit::two(1.0)));
    dull_ = kRub * rubbed * rubbed * rubbed + (kShut + kShutsMore * b) * b * (1.0 - air);
  }

  // Twice a sample, in place: onto the tape and off it. `share` fades it all.
  void process(float* left, float* right, const kit::Heat& heat, double share) {
    const kit::Two x = {*left, *right};
    held_ += load_ * (x - held_);
    held_ = kit::size_of(held_) < 1.0e-15 ? kit::two(0.0) : held_;
    // One smooth curve, whose orders fall by 30 dB and more each.
    const kit::Two on_tape = held_ * lift_ * static_cast<double>(heat.in * kFlux);
    const kit::Two bent = 1.0 / kit::root_of(1.0 + on_tape * on_tape) - 1.0;
    const kit::Two y = (x + share * bent * held_) * (1.0 + share * (total_ - 1.0));
    *left = static_cast<float>(y[0]);
    *right = static_cast<float>(y[1]);
  }

  // Goes on by itself while the desk sleeps, until nothing is left. True when
  // it is at rest.
  bool rest() {
    if (fill_.value()[0] + fill_.value()[1] + air_.value()[0] + air_.value()[1] == 0.0 && opened_[0] + opened_[1] == 0.25) return true;
    listen(kit::Two{}, kit::Two{});
    return false;
  }

  // How far the highs are gone, 0 none: hand it to Contact.
  kit::Two dull() const { return dull_; }
  // How far it stands open, 1 at home: what it does to the tape's hiss.
  kit::Two opened() const { return opened_ * (1.0 - 0.45 * breathing_ * (1.0 - kit::under(opened_, kit::two(1.0)))); }
  // What the tape and its noise reduction make of the level now, together.
  kit::Two turned(double share) const { return 1.0 + share * (total_ - 1.0); }
  // The gain a loud passage is held at.
  float held(int side) const { return static_cast<float>(given_[side]); }

 private:
  kit::Two over_the_split(kit::Two x, kit::Two* low) const {
    const kit::Two way = split_ * (x - *low), under = *low + way;
    *low = under + way;
    return x - under;
  }

  static constexpr float kFlux = 0.36f;
  static constexpr double kRub = 14.0;
  static constexpr double kAir = 0.03;   // the highs over which their own opening stands open
  static constexpr double kShut = 0.75, kShutsMore = 0.85;  // how far off the head it feels where there are none

  float rate_ = 48000.0f, breathing_ = 0.0f;
  double load_ = 0.1, split_ = 0.5, hold_ = 0.5;
  Peaks peaks_, high_peaks_, air_peaks_;
  Follower level_, fill_, rub_, air_, squeeze_, open_;
  kit::Two held_ = {}, low_ = {}, under_ = {}, dull_ = {};
  kit::Two lift_ = {8.0, 8.0}, given_ = {1.0, 1.0}, total_ = {1.0, 1.0}, opened_ = {0.125, 0.125};
};

// Between the tape and the head. A layer of rubbed-off oxide, a crease or a
// high that erased itself all do one thing: they take a wave away by how short
// it is against the gap, 55 dB for each wavelength of distance. So a distance
// is a loss that begins at the top and works its way down. Two poles in a row
// follow that law from 0 to 20 dB. At no distance the sound passes bit for
// bit.
class Contact {
 public:
  void init(float rate) {
    // Set so that 8 kHz loses at every rate what the two poles take of it.
    const double swing = 1.0 - std::cos(kit::kTwoPi * 8000.0f / rate), far = 8000.0 / 6500.0;
    unit_ = 2.0 * far * far / swing;
    reset();
  }
  void reset() { one_ = two_ = kit::Two{}; }
  // `distance` 1 is 3 dB down at 4 kHz and 10 at 10.
  void process(float* left, float* right, kit::Two distance) {
    const kit::Two d = kit::under(distance, kit::two(14.0));
    const kit::Two z = 0.5 * (kit::root_of(1.0 + unit_ * d * d) - 1.0);
    const kit::Two part = 1.0 / (1.0 + z), rest = z * part;
    const kit::Two x = {*left, *right};
    one_ = x * part + one_ * rest;
    two_ = one_ * part + two_ * rest;
    one_ = kit::size_of(one_) < 1.0e-15 ? kit::two(0.0) : one_;
    two_ = kit::size_of(two_) < 1.0e-15 ? kit::two(0.0) : two_;
    *left = static_cast<float>(two_[0]);
    *right = static_cast<float>(two_[1]);
  }

 private:
  double unit_ = 1.0;
  kit::Two one_ = {}, two_ = {};
};

}  // namespace cassette_desk_dsp
}  // namespace livemix
