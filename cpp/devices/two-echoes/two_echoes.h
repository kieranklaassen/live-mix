#pragma once

// Two Echoes: two tape machines that hear the same sound and answer each at
// its own time.
//
//            ┌─► front amp ─►(+)─► old tape: near, middle, far ─┬─► chorus ─► its place ─►
//            │                ▲                                 │
//            │                └── repeats ◄──┐ ┌────────────────┤
//   in (mono)┤                              cross               └─► spring (and the front amp)
//            │                ┌── repeats ◄──┘ └────────────────┐
//            │                ▼                                 │
//            └──────────────►(+)─► new tape: four heads, two tracks ──► thrown ─► its place ─►
//
// - The old one (machine.h, `old_build`) has one track and three heads that
//   stand 1 : 2.1 : 3.4, so its pattern is never quite even. An amplifier of
//   one transistor stands before it and bends one side of the wave. All heads
//   that sound go back to the tape together, so a set of three thickens.
// - The new one has two tracks, four heads at even distances and only its far
//   head goes back, so its rhythm stays. `newThrow` empties the second track,
//   and heads and repeats change sides.
// - The time of a machine is that to its far head: what comes round by
//   Repeats comes round in that time.
// - Repeats run past one. What holds them then is the way back, which a lamp
//   turns down as they grow, and behind it the tape, which fills up. The way
//   back has fewer lows and highs than the way out, so what sings is in the
//   middle.
// - Cross sends what one plays to the other's record head, and takes a little
//   from its own repeats.
// - The old machine's chorus is a bucket line, and its spring a tank that
//   hears the amplifier as well as the heads. With no head chosen those two
//   are all it does. Wide, the bucket line is laid on one side and turned
//   over on the other: both together in one speaker leave the echo alone.
//
// Everything that turns begins again with the first sound after a silence, at
// that very sample, so a render does not depend on the size of its blocks.

#include "../../kit/bucket.h"
#include "../../kit/kit.h"
#include "../../kit/tank.h"
#include "machine.h"
#include "params.gen.h"

namespace livemix {

namespace two_echoes_parts {

constexpr int kTapeSize = 1 << 19;  // 10.9 s at 48 kHz, 5.5 at 96
using OldMachine = Machine<kTapeSize, 1, 3>;
using NewMachine = Machine<kTapeSize, 2, 4>;

inline Make old_fresh() {
  Make make;
  make.gives = 0.42f, make.reach = 2.9f, make.highs = 0.13f;
  make.close_hz = 9500.0f, make.wide_hz = 6200.0f;
  make.bump_db = 1.2f, make.bump_hz = 95.0f;
  return make;
}
inline Make old_worn() {
  Make make;
  make.gives = 0.3f, make.reach = 2.0f, make.highs = 0.06f;
  make.close_hz = 2900.0f, make.wide_hz = 4300.0f;
  make.bump_db = 3.2f, make.bump_hz = 105.0f;
  make.grain = 0.1f, make.hiss = 0.0016f, make.left_over = 0.16f;
  make.spots = 0.75f, make.join = 0.95f, make.knock = 0.012f;
  make.wow = 0.0075f, make.flutter = 0.0021f, make.scrape = 0.0005f, make.wander = 0.006f, make.jerk = 0.02f;
  return make;
}
inline Make new_fresh() {
  Make make;
  make.gives = 0.6f, make.reach = 3.6f, make.highs = 0.3f;
  make.close_hz = 24000.0f, make.wide_hz = 15000.0f;
  make.bump_db = 0.8f, make.bump_hz = 60.0f;
  return make;
}
// A new machine that has run for years is the old one on a good day.
inline Make new_worn() {
  Make make = aged(old_fresh(), old_worn(), 0.8f);
  return make;
}

inline OldMachine::Build old_build() {
  OldMachine::Build build;
  build.fresh = old_fresh(), build.worn = old_worn();
  build.at[0] = 1.0 / 3.4, build.at[1] = 2.1 / 3.4, build.at[2] = 1.0;
  build.wheels = {0.53, 4.37, 0.17f, 0.26f, 4.2};
  build.low_hz = 80.0f, build.loop_low_hz = 105.0f, build.loop_high_hz = 2800.0f;
  build.dark_octaves = 2.6f;
  build.seed = 0x51ED270Bu;
  return build;
}
inline NewMachine::Build new_build() {
  NewMachine::Build build;
  build.fresh = new_fresh(), build.worn = new_worn();
  for (int h = 0; h < 4; ++h) build.at[h] = 0.25 * (h + 1);
  // A smaller, quicker transport with a motor that is told its speed.
  build.wheels = {0.71, 5.39, 0.07f, 0.09f, 5.3};
  build.low_hz = 48.0f, build.loop_low_hz = 60.0f, build.loop_high_hz = 4800.0f;
  build.dark_octaves = 4.0f;
  build.seed = 0x7F4A7C15u;
  return build;
}

// near, middle, far: heard, and recorded again. With two heads the last one
// alone goes round again, so the pair repeats as a pair; with all three each
// does, and the repeats run together. The last set is none: the tape stands by.
constexpr int kOldSets = 7;
constexpr HeadSet kOldHeadSets[kOldSets] = {
    {{1.0f}, {1.0f}, {}},
    {{0.0f, 1.0f}, {0.0f, 1.0f}, {}},
    {{0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {}},
    {{0.8f, 0.0f, 0.74f}, {0.0f, 0.0f, 1.0f}, {}},
    {{0.0f, 0.84f, 0.68f}, {0.0f, 0.0f, 1.0f}, {}},
    {{0.5f, 0.55f, 0.6f}, {0.42f, 0.36f, 0.36f}, {}},
    {{}, {}, {}},
};
// A quarter, a half, three quarters, the whole. The third row is what a head
// that is thrown to the other side has; `kNewCrossed` says of which sets the
// repeats change tracks as well, so that left and right take turns.
constexpr int kNewSets = 4;
constexpr HeadSet kNewHeadSets[kNewSets] = {
    {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {}},
    {{0.0f, 0.9f, 0.0f, 0.75f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
    {{0.0f, 0.0f, 0.9f, 0.75f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
    {{0.75f, 0.62f, 0.55f, 0.5f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}},
};
constexpr float kNewCrossed[kNewSets] = {1.0f, 0.0f, 1.0f, 0.0f};

// Where the two stand: [old, the new one's left throw, its right throw], -1
// to 1, and whether the old one is spread by its bucket line.
struct Room {
  float old_at, left_at, right_at, spread;
};
constexpr int kRooms = 4;
constexpr Room kPlacesOf[kRooms] = {
    {-0.75f, -0.05f, 1.0f, 0.0f},
    {0.75f, -1.0f, 0.05f, 0.0f},
    {0.0f, -0.35f, 0.35f, 0.0f},
    {0.0f, -1.0f, 1.0f, 1.0f},
};

// How long the new one's time is in times of the old one's; 0: its own.
constexpr int kTies = 6;
constexpr float kTied[kTies] = {0.0f, 1.0f, 2.0f / 3.0f, 0.75f, 0.5f, 1.5f};
}  // namespace two_echoes_parts

class TwoEchoes : public kit::DeviceBase<two_echoes::kNumParams> {
 public:
  void init(float sample_rate) {
    using namespace two_echoes;
    using namespace two_echoes_parts;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    old_.init(sr, old_build());
    new_.init(sr, new_build());
    front_.init(sr);
    chorus_.prepare(sr, kChorusStep, 0x3C6EF372u);
    chorus_.set_tone(8500.0f);
    chorus_.set_bend(0.15f);
    tank_.init(sr, 0xA54FF53Au);
    tank_.set_times(31.0f, 43.0f);
    tank_.set_decay(1.7f);
    tank_.set_dark(0.45f);
    tank_.set_tension(0.45f);
    push_.set_time(0.02f, sr / kStep);
    for (kit::Smoother& gain : gain_) gain.set_time(kSmoothingSeconds, sr);
    for (kit::Smoother& place : place_) place.set_time(0.02f, sr);
    rest_ = static_cast<int>(0.1f * sr);
    asleep_ = true;
    for (int id = 0; id < kNumParams; ++id) apply(id);
    restart();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  // For the display (device.json, "meters"): how far each loop has turned
  // (0 to 1) and its speed over the one it is meant to have, how loud its
  // heads are, the new one's time in milliseconds, which Tie may set.
  float meter(int index) const {
    switch (index) {
      case 0:
        return asleep_ ? 0.0f : old_.place();
      case 1:
        return asleep_ ? 0.0f : new_.place();
      case 2:
        return asleep_ ? 1.0f : old_.speed();
      case 3:
        return asleep_ ? 1.0f : new_.speed();
      case 4:
        return asleep_ ? 0.0f : old_.level();
      case 5:
        return asleep_ ? 0.0f : new_.level();
      case 6:
        return new_seconds() * 1000.0f;
      default:
        return 0.0f;
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (asleep_ && !input_present(frames)) {
      silence_output(frames);
      return;
    }
    for (int i = 0; i < frames; ++i) {
      float left, right;
      take_input(i, &left, &right);
      left = sound(left);
      right = sound(right);
      if (asleep_) {
        if (left == 0.0f && right == 0.0f) {
          out_left_[i] = 0.0f;
          out_right_[i] = 0.0f;
          continue;
        }
        asleep_ = false;
        restart();
      }
      tick(left, right, &out_left_[i], &out_right_[i]);
    }
  }

 private:
  static constexpr int kChorusStep = 32;
  static constexpr float kFloor = 1.0e-7f;
  // What the amplifiers in the way back add, so that at Repeats 1 what is
  // lost on the way round is made up in the middle of the band.
  static constexpr float kOldRound = 1.1f, kNewRound = 1.06f;
  enum Gain : int {
    kOldAgain = 0, kNewAgain, kAcross, kThrow, kCrossed, kStandby, kChorusGain, kSpringGain,
    kOldGain, kNewGain, kDry, kWet, kOut, kGains
  };
  enum Place : int { kOldLeft = 0, kOldRight, kLeftLeft, kLeftRight, kRightLeft, kRightRight, kSpread, kPlaces };

  static float sound(float x) { return x > -8.0f ? (x < 8.0f ? x : 8.0f) : (x <= -8.0f ? -8.0f : 0.0f); }

  // Everything as at the first sample of all, with the knobs where they are.
  void restart() {
    old_.restart();
    new_.restart();
    front_.reset();
    chorus_.reset();
    tank_.clear();
    push_.snap(push_.target);
    for (kit::Smoother& gain : gain_) gain.snap(gain.target);
    for (kit::Smoother& place : place_) place.snap(place.target);
    moving_ = true;
    count_ = 0;
    turn_ = 0.0f;
    slow_turn_ = 0.0f;
    quiet_ = 0;
  }

  // The knobs that are on their way, once a sample.
  void move() {
    moving_ = false;
    for (int k = 0; k < kGains; ++k) {
      now_[k] = gain_[k].next();
      moving_ = moving_ || !gain_[k].settled();
    }
    for (int k = 0; k < kPlaces; ++k) {
      here_[k] = place_[k].next();
      moving_ = moving_ || !place_[k].settled();
    }
    const float second = 1.0f - now_[kThrow], swirl = now_[kChorusGain], coil = now_[kSpringGain];
    first_ = std::sqrt(2.0f - second * second);
    both_ = 1.0f / (first_ + second);
    // The two tracks carry the same sound. Where their places overlap it adds
    // up as one and not as two, and would grow as the throw narrows.
    const float* p = here_;
    const float shared = 0.5f * (p[kLeftLeft] * p[kRightLeft] + p[kLeftRight] * p[kRightRight]);
    apart_level_ = 1.0f / std::sqrt(1.0f + first_ * second * shared);
    swirl_level_ = 1.0f / std::sqrt(1.0f + 0.6f * swirl * swirl);
    coil_level_ = 1.0f / std::sqrt(1.0f + 0.67f * coil * coil);
  }

  void control() {
    const float sr = sample_rate();
    if ((count_ & (two_echoes_parts::kStep - 1)) == 0) front_.push(push_.next());
    if ((count_ & (kChorusStep - 1)) == 0) {
      const float amount = gain_[kChorusGain].value;
      const float step = kChorusStep / sr;
      turn_ += (0.42f + 0.38f * amount) * step;
      turn_ -= std::floor(turn_);
      slow_turn_ += 0.117f * step;
      slow_turn_ -= std::floor(slow_turn_);
      const float swing = kit::SineTable::lookup(turn_) + 0.35f * kit::SineTable::lookup(slow_turn_);
      chorus_.set_delay(0.0068f + (0.0005f + 0.0024f * amount) * swing);
    }
    ++count_;
  }

  void tick(float left, float right, float* out_left, float* out_right) {
    control();
    if (moving_) move();
    const float* g = now_;
    const float* p = here_;

    const float in = 0.5f * (left + right);
    float old_heard, old_again, new_heard[2], new_again[2];
    old_.listen(&old_heard, &old_again);
    new_.listen(new_heard, new_again);

    // The way back. What crosses is taken partly from the machine's own.
    const float keep = 1.0f - 0.55f * g[kAcross];
    const float across = 0.82f * g[kAcross];
    const float middle = both_ * (new_again[0] + new_again[1]);
    const float driven = front_.process(in);
    const float to_old = driven + old_.leash() * (keep * g[kOldAgain] * old_again + across * middle);
    old_.record(&to_old);

    // The throw takes the sound off the second track; the first is given
    // what it lost, so the two are as loud together as before.
    const float second = 1.0f - g[kThrow], first = first_;
    const float turned = g[kThrow] * g[kCrossed];
    const float fresh = in + new_.leash() * across * old_again;
    const float own = new_.leash() * keep * g[kNewAgain];
    const float to_new[2] = {
        first * fresh + own * (new_again[0] + turned * (new_again[1] - new_again[0])),
        second * fresh + own * (new_again[1] + turned * (new_again[0] - new_again[1]))};
    new_.record(to_new);

    // Chorus and spring of the old one. With its tape standing by the
    // bucket line hears the amplifier.
    const float bucket = chorus_.process(old_heard + g[kStandby] * driven);
    const float swirl = g[kChorusGain], spread = p[kSpread];
    const float level = swirl_level_;
    const float centre = level * (old_heard + (1.0f - spread) * swirl * bucket);
    const float side = level * spread * (0.55f + 0.45f * swirl) * bucket;
    float near = 0.0f, far = 0.0f;
    tank_.process(g[kSpringGain] * (driven + 0.8f * old_heard), &near, &far);

    const float old_gain = coil_level_ * g[kOldGain];
    float wet_left = old_gain * (p[kOldLeft] * (centre + 0.7f * (near + far)) + side + 0.35f * (near - far));
    float wet_right = old_gain * (p[kOldRight] * (centre + 0.7f * (near + far)) - side - 0.35f * (near - far));
    const float new_gain = 0.62f * apart_level_ * g[kNewGain];  // two places add up
    wet_left += new_gain * (p[kLeftLeft] * new_heard[0] + p[kRightLeft] * new_heard[1]);
    wet_right += new_gain * (p[kLeftRight] * new_heard[0] + p[kRightRight] * new_heard[1]);
    wet_left = hold(wet_left);
    wet_right = hold(wet_right);

    *out_left = g[kOut] * (g[kDry] * left + g[kWet] * wet_left);
    *out_right = g[kOut] * (g[kDry] * right + g[kWet] * wet_right);

    // Asleep once both tapes, the springs and all that sounds are empty.
    const float size = std::fabs(in) + std::fabs(wet_left) + std::fabs(wet_right) + std::fabs(bucket);
    quiet_ = size > kFloor ? 0 : quiet_ + 1;
    if (quiet_ > rest_ && (count_ & 63) == 0 && old_.empty() && new_.empty() && tank_.asleep()) asleep_ = true;
  }

  // Straight to full scale, never over twice that: a guard for two machines
  // that sing at once, which nothing at a sane level comes near.
  static float hold(float x) { return 2.0f * kit::soft_clip(0.5f * x); }

  float new_seconds() const {
    using namespace two_echoes;
    const int tie = kit::clamp_int(static_cast<int>(param(kTie) + 0.5f), 0, two_echoes_parts::kTies - 1);
    const float share = two_echoes_parts::kTied[tie];
    return 0.001f * (share > 0.0f ? share * param(kOldTime) : param(kNewTime));
  }

  void apply(int id) {
    using namespace two_echoes;
    using namespace two_echoes_parts;
    const float value = param(id);
    const int choice = static_cast<int>(value + 0.5f);
    const bool gliding = primed() && !asleep_;
    moving_ = true;
    switch (id) {
      case kOldTime:
        old_.set_seconds(0.001f * value);
        new_.set_seconds(new_seconds());
        break;
      case kNewTime:
      case kTie:
        new_.set_seconds(new_seconds());
        break;
      case kOldHeads: {
        const int set = kit::clamp_int(choice, 0, kOldSets - 1);
        old_.set_heads(kOldHeadSets[set], gliding);
        gain_[kStandby].set(set == kOldSets - 1 ? 1.0f : 0.0f, gliding);
        break;
      }
      case kNewHeads: {
        const int set = kit::clamp_int(choice, 0, kNewSets - 1);
        new_.set_heads(kNewHeadSets[set], gliding);
        gain_[kCrossed].set(kNewCrossed[set], gliding);
        break;
      }
      case kOldRepeats:
        gain_[kOldAgain].set(kOldRound * value, gliding);
        break;
      case kNewRepeats:
        gain_[kNewAgain].set(kNewRound * value, gliding);
        break;
      case kOldInput:
        push_.set(value, gliding);
        break;
      case kOldAge:
        old_.set_age(value, gliding);
        break;
      case kNewAge:
        new_.set_age(value, gliding);
        break;
      case kOldTone:
        old_.set_tone(value, gliding);
        break;
      case kNewTone:
        new_.set_tone(value, gliding);
        break;
      case kNewThrow:
        gain_[kThrow].set(value, gliding);
        break;
      case kCross:
        gain_[kAcross].set(value * (1.4f - 0.4f * value), gliding);
        break;
      case kChorus:
        gain_[kChorusGain].set(value, gliding);
        break;
      case kSpring:
        gain_[kSpringGain].set(1.7f * value * (0.4f + 0.6f * value), gliding);
        break;
      case kBalance: {
        float a, b;
        kit::equal_power(value, &a, &b);
        gain_[kOldGain].set(1.41421356f * a, gliding);
        gain_[kNewGain].set(1.41421356f * b, gliding);
        break;
      }
      case kSides: {
        const Room& room = room_of(choice);
        set_pan(kOldLeft, room.old_at, gliding);
        set_pan(kLeftLeft, room.left_at, gliding);
        set_pan(kRightLeft, room.right_at, gliding);
        place_[kSpread].set(room.spread, gliding);
        break;
      }
      case kMix: {
        float dry, wet;
        kit::equal_power(value, &dry, &wet);
        gain_[kDry].set(value == 1.0f ? 0.0f : dry, gliding);
        gain_[kWet].set(value == 0.0f ? 0.0f : wet, gliding);
        break;
      }
      case kOutput:
        gain_[kOut].set(kit::db_to_gain(value), gliding);
        break;
      default:
        break;
    }
  }

  static const two_echoes_parts::Room& room_of(int choice) {
    return two_echoes_parts::kPlacesOf[kit::clamp_int(choice, 0, two_echoes_parts::kRooms - 1)];
  }
  void set_pan(int first, float at, bool gliding) {
    float left, right;
    kit::pan_gains(at, &left, &right);
    place_[first].set(1.41421356f * left, gliding);
    place_[first + 1].set(1.41421356f * right, gliding);
  }

  two_echoes_parts::OldMachine old_;
  two_echoes_parts::NewMachine new_;
  two_echoes_parts::FrontAmp front_;
  kit::BucketLine<2048> chorus_;
  kit::SpringTank tank_;
  kit::Smoother push_, gain_[kGains], place_[kPlaces];
  uint32_t count_ = 0;
  float turn_ = 0.0f, slow_turn_ = 0.0f;
  int quiet_ = 0, rest_ = 4800;
  bool asleep_ = true, moving_ = true;
  float now_[kGains] = {}, here_[kPlaces] = {};
  float first_ = 1.0f, both_ = 0.5f, apart_level_ = 1.0f, swirl_level_ = 1.0f, coil_level_ = 1.0f;
};

}  // namespace livemix
