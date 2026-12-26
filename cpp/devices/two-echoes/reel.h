#pragma once

// The tape of one machine and the motor that pulls it.
//
// A tape is a place, not a time. What the record head lays down stays on the
// tape and is carried to the playback heads, which stand at fixed distances,
// at whatever speed the tape has on the way. So the delay is nowhere set: it
// is the time in which the tape has moved from one head to the other, and
// what is peculiar to tape follows by itself:
//
// - A motor that changes speed bends the pitch of all that is on the tape,
//   and only until that has gone by: a sound is heard at the speed of now
//   over the speed at which it was recorded.
// - A wheel that is not round (wow, flutter) bends the pitch by what its turn
//   is at the playback head less what it was at the record head. A head that
//   is a whole turn away hears none of it.
// - The wheels turn with the tape, so a slow tape wavers slowly.
// - A join and worn spots are at fixed places of the loop and come round with
//   every turn, at every head after the other.
//
// The unit of length is the way from the record head to the far head: 1. The
// speed is in that unit a sample, so 1 / speed is the time to the far head.

#include "../../kit/kit.h"

namespace livemix {
namespace two_echoes_parts {

constexpr int kStep = 8;  // samples between two looks at the motor and the wheels

// `Tracks` recordings side by side on one tape. Size in samples.
template <int Size, int Tracks>
class Tape {
 public:
  static constexpr int kChunks = Size / kStep;
  static constexpr int kMask = Size - 1;

  // Where a head stands, and what it reads there.
  struct Head {
    int64_t chunk = 0;
    double pace = 0.0;  // samples for a unit of tape, in that chunk
    int64_t known = -1;
  };
  struct Spot {
    int at = 0;
    float weight[4] = {};
    bool blank = true;
    float part = 0.0f;   // of the way from sample `at` to the next
    float reach = 1.0f;  // samples of the recording that pass in one sample now
    int before = 0;      // samples there are on the tape before `at`
  };

  // A new tape. What lies in memory is older than its beginning, and no head
  // reads anything from before that: nothing has to be cleared.
  void restart() {
    chunk_ = -1;
    inside_ = kStep;
    passed_ = 0.0;
    speed_ = 0.0;
  }

  // True when the next kStep samples need a speed: call `run` then.
  bool due() const { return inside_ == kStep; }
  void run(double speed) {
    passed_ += speed_ * kStep;
    ++chunk_;
    inside_ = 0;
    clock_[chunk_ & (kChunks - 1)] = passed_;
    speed_ = speed;
    here_ = passed_;
  }

  // The length of tape that has gone by at this sample, and at this chunk.
  double here() const { return here_; }
  double passed() const { return passed_; }
  double speed() const { return speed_; }

  // The spot under a head `distance` after the record head.
  Spot find(Head& head, double distance) const {
    Spot spot;
    const double then = here_ - distance;
    if (then < 0.0) return spot;
    const int64_t oldest = chunk_ - kChunks + 2;
    if (head.chunk < oldest) head.chunk = oldest > 0 ? oldest : 0;
    while (head.chunk + 1 < chunk_ && clock_[(head.chunk + 1) & (kChunks - 1)] <= then) ++head.chunk;
    // The head came nearer to where it was: with a brighter Tone the sound is held back less.
    const int64_t first = oldest > 0 ? oldest : 0;
    while (head.chunk > first && then < clock_[head.chunk & (kChunks - 1)]) --head.chunk;
    const double from = clock_[head.chunk & (kChunks - 1)];
    if (then < from) return spot;  // slid off the end of what is remembered
    if (head.known != head.chunk) {
      head.known = head.chunk;
      head.pace = kStep / (clock_[(head.chunk + 1) & (kChunks - 1)] - from);
    }
    const double place = (then - from) * head.pace;
    const int whole = static_cast<int>(place);
    const float t = static_cast<float>(place - whole), t2 = t * t, t3 = t2 * t;
    spot.at = static_cast<int>(head.chunk & (kChunks - 1)) * kStep + whole;
    spot.weight[0] = -0.5f * t + t2 - 0.5f * t3;
    spot.weight[1] = 1.0f - 2.5f * t2 + 1.5f * t3;
    spot.weight[2] = 0.5f * t + 2.0f * t2 - 1.5f * t3;
    spot.weight[3] = 0.5f * (t3 - t2);
    // The first samples of a new tape have old memory just before them.
    spot.blank = head.chunk == 0 && whole == 0;
    spot.part = t;
    spot.reach = static_cast<float>(speed_ * head.pace);
    spot.before = head.chunk < kMostReach ? static_cast<int>(head.chunk) * kStep + whole : kMostReach * kStep;
    return spot;
  }
  float read(const Spot& spot, int track) const {
    if (spot.blank) return 0.0f;
    const float* sound = sound_[track];
    if (spot.reach > kWide) return read_wide(spot, sound);
    return spot.weight[0] * sound[(spot.at - 1) & kMask] + spot.weight[1] * sound[spot.at & kMask] +
           spot.weight[2] * sound[(spot.at + 1) & kMask] + spot.weight[3] * sound[(spot.at + 2) & kMask];
  }

  void write(int track, float x) {
    sound_[track][static_cast<int>(chunk_ & (kChunks - 1)) * kStep + inside_] = x;
  }
  void advance() {
    ++inside_;
    here_ += speed_;
  }

 private:
  static constexpr int kMostReach = 16;
  static constexpr float kWide = 1.15f;

  // A tape that is pulled much faster than it was recorded brings the head
  // pitches no ear has and no sample rate holds. A head hears the mean of what
  // lies across its gap, so they are gone, and here as well: a mean over the
  // tape that passes in two samples, which would else fold them back.
  float read_wide(const Spot& spot, const float* sound) const {
    const float reach = spot.reach < kMostReach ? spot.reach : static_cast<float>(kMostReach);
    const int size = static_cast<int>(reach) + 1;
    float sum = 0.0f, whole = 0.0f;
    for (int j = 1 - size > -spot.before ? 1 - size : -spot.before; j <= size; ++j) {
      const float far = std::fabs(static_cast<float>(j) - spot.part);
      const float share = far < reach ? reach - far : 0.0f;
      sum += share * sound[(spot.at + j) & kMask];
      whole += share;
    }
    // Faded in from where a plain reading ends.
    const float in = reach < 1.6f ? (reach - kWide) / (1.6f - kWide) : 1.0f;
    const float plain = spot.weight[0] * sound[(spot.at - 1) & kMask] + spot.weight[1] * sound[spot.at & kMask] +
                        spot.weight[2] * sound[(spot.at + 1) & kMask] + spot.weight[3] * sound[(spot.at + 2) & kMask];
    return plain + in * (sum / whole - plain);
  }

  int64_t chunk_ = -1;
  int inside_ = kStep;
  double passed_ = 0.0, here_ = 0.0, speed_ = 0.0;
  double clock_[kChunks] = {};
  float sound_[Tracks][Size] = {};
};

// How a transport runs: how quickly its motor finds a new speed, and how far
// from round its wheels are, as shares of the speed.
struct Running {
  float wow = 0.0f;      // the pressure roller, once in about two lengths of tape
  float flutter = 0.0f;  // the capstan, some four times in one length
  float scrape = 0.0f;   // the tape sticking and slipping on the heads: rough, no pitch
  float wander = 0.0f;   // the pull of the reels: slow, never the same twice
  float jerk = 0.0f;     // the join passing under the roller
};

// Turns the wheels and the motor; gives the speed for the next kStep samples.
class Transport {
 public:
  // Turns of the roller and of the capstan in one length of tape. Neither is
  // near a whole number at any head, or that head would stand still.
  struct Wheels {
    double roller = 0.53;
    double capstan = 4.37;
    float seconds_up = 0.17f;  // the motor pulls harder than the tape brakes
    float seconds_down = 0.26f;
    double loop = 4.2;         // the length of the loop
  };

  void init(float sample_rate, const Wheels& wheels, uint32_t seed) {
    rate_ = sample_rate / kStep;
    wheels_ = wheels;
    seed_ = seed;
    up_ = kit::time_to_coeff(wheels.seconds_up, rate_);
    down_ = kit::time_to_coeff(wheels.seconds_down, rate_);
    rough_.set_cutoff(kScrapeHz, rate_);
    // Uniform noise through that filter, brought to an RMS of one.
    rough_gain_ = 1.7320508f * std::sqrt((1.0f + rough_.a) / (1.0f - rough_.a));
    wander_.set_rate(kWanderHz, rate_);
    restart();
  }
  void restart() {
    rng_.seed(seed_);
    wander_.seed(seed_ ^ 0x5bd1e995u);
    rough_.reset();
    speed_ = target_;
  }
  void set_speed(double speed) { target_ = speed; }

  // The motor's own speed, without the wheels.
  double motor() const { return speed_; }
  double aim() const { return target_; }
  float deviation() const { return deviation_; }

  double next(double passed, const Running& running) {
    const double away = speed_ - target_;
    if (away != 0.0) {
      speed_ = target_ + away * (away < 0.0 ? up_ : down_);
      if (std::fabs(speed_ - target_) < 1.0e-7 * target_) speed_ = target_;
    }
    const float roller = turn(passed * wheels_.roller), capstan = turn(passed * wheels_.capstan);
    float off = running.wander * wander_.next();
    // An eccentric wheel with a flat side: its second turn is heard too.
    off += running.wow * (kit::SineTable::lookup(roller) + 0.3f * kit::SineTable::lookup(2.0f * roller + 0.2f));
    off += running.flutter * (kit::SineTable::lookup(capstan) + 0.4f * kit::SineTable::lookup(3.0f * capstan + 0.4f));
    const float rough = rough_.lowpass(rng_.bipolar());
    off += running.scrape * rough_gain_ * rough;
    if (running.jerk > 0.0f) {
      // The join is thicker than the tape: the roller loses it for a moment.
      const double along = passed / wheels_.loop + 0.06;
      const float at = static_cast<float>((along - std::floor(along)) * wheels_.loop) * (1.0f / kJerkLength);
      if (at < 1.0f) off -= running.jerk * (1.0f - at) * kit::SineTable::lookup(0.5f * at);
    }
    deviation_ = off;
    return speed_ * (1.0 + kit::clamp(off, -0.2f, 0.2f));
  }

 private:
  static constexpr float kScrapeHz = 90.0f;
  static constexpr float kWanderHz = 0.31f;
  static constexpr float kJerkLength = 0.09f;

  static float turn(double turns) { return static_cast<float>(turns - std::floor(turns)); }

  Wheels wheels_;
  float rate_ = 6000.0f;
  uint32_t seed_ = 1;
  float up_ = 0.0f, down_ = 0.0f, rough_gain_ = 1.0f, deviation_ = 0.0f;
  double speed_ = 1.0e-4, target_ = 1.0e-4;
  kit::Rng rng_;
  kit::OnePole rough_;
  kit::Drift wander_;
};

// The places of a loop where the tape is worn, and its join. Each is met by
// the heads one after the other, and again at every turn.
class Wear {
 public:
  static constexpr int kSpots = 6;

  void init(uint32_t seed, double loop) {
    loop_ = loop;
    kit::Rng rng;
    rng.seed(seed);
    for (int i = 0; i < kSpots; ++i) {
      // One in each sixth of the loop, clear of the join.
      place_[i] = static_cast<float>(loop) * (0.06f + (static_cast<float>(i) + 0.75f * rng.uniform()) / kSpots * 0.92f);
      half_[i] = 0.02f + 0.06f * rng.uniform();
      depth_[i] = 0.35f + 0.65f * rng.uniform();
    }
  }

  // What is left of the sound, 0 to 1, where `along` of the tape lies under a
  // head: `worn` the depth of the spots, `join` that of the join.
  float left(double along, float worn, float join) const {
    const float at = place(along);
    float keep = 1.0f;
    for (int i = 0; i < kSpots; ++i) {
      const float far = std::fabs(at - place_[i]);
      if (far < half_[i]) keep *= 1.0f - worn * depth_[i] * hump(far / half_[i]);
    }
    if (at < kJoin) keep *= 1.0f - join * hump(2.0f * at / kJoin - 1.0f);
    return keep;
  }
  // The knock of the join on a head, -1 to 1: one swing.
  float knock(double along) const {
    const float at = place(along) * (1.0f / kKnock);
    if (at >= 1.0f) return 0.0f;
    const float window = kit::SineTable::lookup(0.5f * at);
    return kit::SineTable::lookup(at) * window * window;
  }

 private:
  static constexpr float kJoin = 0.024f;
  static constexpr float kKnock = 0.04f;

  float place(double along) const {
    along /= loop_;
    return static_cast<float>((along - std::floor(along)) * loop_);
  }
  static float hump(float x) {
    const float y = 1.0f - x * x;
    return y > 0.0f ? y * y : 0.0f;
  }

  double loop_ = 4.2;
  float place_[kSpots] = {}, half_[kSpots] = {}, depth_[kSpots] = {};
};

}  // namespace two_echoes_parts
}  // namespace livemix
