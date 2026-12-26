#pragma once

// One tape machine: a transport, a tape with one record head and several
// playback heads, and all that wears. Both machines are this class; what
// makes them two is in their figures (two_echoes.h).

#include "record.h"
#include "reel.h"

namespace livemix {
namespace two_echoes_parts {

// What each playback head gives: to the ears, on the side it is thrown to,
// and to the loop that records it again.
struct HeadSet {
  float heard[4];
  float again[4];
  float turned[4];  // 1: its two tracks go to each other's side
};

template <int Size, int Tracks, int Heads>
class Machine {
 public:
  static constexpr int kTracks = Tracks;
  static constexpr int kHeads = Heads;

  struct Build {
    Make fresh, worn;
    double at[Heads] = {};        // the heads along the tape, the last at 1
    Transport::Wheels wheels;
    float low_hz = 60.0f;         // the low corner of the playback amplifier
    float loop_low_hz = 110.0f;   // and those of the way back to the record head
    float loop_high_hz = 7000.0f;
    float dark_octaves = 3.0f;    // what Tone at its lowest takes off the highs
    uint32_t seed = 1;
  };

  void init(float rate, const Build& build) {
    build_ = build;
    rate_ = rate;
    transport_.init(rate, build.wheels, build.seed);
    wear_.init(build.seed * 7919u, build.wheels.loop);
    for (int t = 0; t < Tracks; ++t) {
      loop_low_[t].set_cutoff(build.loop_low_hz, rate);
      loop_high_[t].set_cutoff(build.loop_high_hz, rate);
    }
    magnet_.init(rate);
    for (kit::Smoother& gain : heard_) gain.set_time(0.02f, rate);
    for (kit::Smoother& gain : again_) gain.set_time(0.02f, rate);
    for (kit::Smoother& side : turned_) side.set_time(0.02f, rate);
    grain_low_.set_cutoff(300.0f, rate);
    age_.set_time(0.04f, rate / kStep);
    tone_.set_time(0.01f, rate / kStep);
    near_step_ = 1.0f - kit::time_to_coeff(0.01f, rate);
    env_fall_ = kit::time_to_coeff(0.12f, rate);
    lamp_slow_ = kit::time_to_coeff(0.15f, rate);
    noise_scale_ = 1.7320508f * std::sqrt(rate / 48000.0f);
    restart();
  }

  // A tape with nothing on it, from its beginning, and every knob where it is.
  void restart() {
    tape_.restart();
    transport_.restart();
    noise_.seed(build_.seed ^ 0x2545F491u);
    for (int t = 0; t < Tracks; ++t) {
      loop_low_[t].reset();
      loop_high_[t].reset();
    }
    magnet_.reset();
    play_.reset();
    for (int h = 0; h < Heads; ++h) {
      head_[h] = typename Reel::Head();
      heard_[h].snap(heard_[h].target);
      again_[h].snap(again_[h].target);
      turned_[h].snap(turned_[h].target);
      dip_[h] = 1.0f;
      dip_step_[h] = 0.0f;
    }
    erase_ = typename Reel::Head();
    age_.snap(age_.target);
    tone_.snap(tone_.target);
    grain_low_.reset();
    fresh_ = true;
    near_ = 1.0f + kit::max(tone_.target - 0.5f, 0.0f);
    env_ = 0.0f;
    lamp_ = 0.0f;
    leash_ = 1.0f;
    gate_ = 0.0f;
    since_ = 1000.0f;
    knock_ = knock_step_ = 0.0f;
    loud_at_ = -1.0e9;
  }

  // The time to the far head.
  void set_seconds(float seconds) { transport_.set_speed(1.0 / (static_cast<double>(seconds) * rate_)); }
  void set_age(float age, bool primed) { age_.set(age, primed); }
  void set_tone(float tone, bool primed) { tone_.set(tone, primed); }
  void set_heads(const HeadSet& set, bool primed) {
    for (int h = 0; h < Heads; ++h) {
      heard_[h].set(set.heard[h], primed);
      again_[h].set(set.again[h], primed);
      turned_[h].set(set.turned[h], primed);
    }
    moving_ = true;
  }

  // What the heads read now. `heard` has a value for each side (one, for one
  // track), `again` one for each track, both through the playback amplifier.
  void listen(float* heard, float* again) {
    if (tape_.due()) look();
    for (int t = 0; t < Tracks; ++t) heard[t] = again[t] = 0.0f;
    if (moving_) {
      moving_ = false;
      for (int h = 0; h < Heads; ++h) {
        heard_[h].next();
        again_[h].next();
        turned_[h].next();
        moving_ = moving_ || !(heard_[h].settled() && again_[h].settled() && turned_[h].settled());
      }
    }
    lead_ += lead_step_;
    for (int h = 0; h < Heads; ++h) {
      dip_[h] += dip_step_[h];
      const float ears = heard_[h].value, back = again_[h].value;
      if (ears == 0.0f && back == 0.0f) continue;
      const typename Reel::Spot spot = tape_.find(head_[h], build_.at[h] - lead_);
      const float turned = turned_[h].value;
      for (int t = 0; t < Tracks; ++t) {
        const float sound = dip_[h] * tape_.read(spot, t);
        heard[t] += ears * (1.0f - turned) * sound;
        heard[Tracks - 1 - t] += ears * turned * sound;
        again[t] += back * sound;
      }
    }
    // A coating that is not even: the noise is there only with the sound.
    const float white = noise_scale_ * noise_.bipolar();
    const float rough = 1.0f + make_.grain * grain_low_.lowpass(white);
    knock_ += knock_step_;
    float top = 0.0f;
    for (int t = 0; t < Tracks; ++t) {
      const float size = std::fabs(heard[t]);
      if (size > top) top = size;
      heard[t] = heard[t] * rough + gate_ * knock_;
      if (gate_ > 0.0f && make_.hiss > 0.0f) {
        heard[t] += gate_ * make_.hiss * (t == 0 ? white : noise_scale_ * noise_.bipolar());
      }
    }
    Four both = {};
    for (int t = 0; t < Tracks; ++t) {
      both[t] = heard[t];
      both[Tracks + t] = again[t] * rough;
    }
    both = play_.process(both);
    for (int t = 0; t < Tracks; ++t) {
      heard[t] = near_ * both[t];
      again[t] = loop_high_[t].lowpass(loop_low_[t].highpass(both[Tracks + t]));
    }
    near_ += (play_.near() - near_) * near_step_;
    env_ = top > env_ ? top : flush_denormal(env_ * env_fall_);
    float light = 0.0f;
    for (int t = 0; t < Tracks; ++t) light += again[t] * again[t];
    lamp_ = flush_denormal(light + (lamp_ - light) * lamp_slow_);
  }

  // What the way back may still give, 0 to 1: a lamp that the repeats light and
  // a cell that turns them down. It hardly acts on a repeat that will die
  // away. One that grows meets it before the tape is full, and so sings on
  // at one level, and mostly clean.
  float leash() const { return leash_; }

  // Puts a sample on each track.
  void record(const float* in) {
    const bool ghost = make_.left_over > 0.0f;
    typename Reel::Spot old;
    if (ghost) old = tape_.find(erase_, build_.wheels.loop);
    Four field = {};
    for (int t = 0; t < Tracks; ++t) field[t] = in[t];
    field = magnet_.process(field);
    for (int t = 0; t < Tracks; ++t) {
      float laid = field[t];
      if (ghost) laid += make_.left_over * tape_.read(old, t);
      if (laid < kFloor && laid > -kFloor) {
        laid = 0.0f;
      } else {
        loud_at_ = tape_.here();
      }
      tape_.write(t, laid);
    }
    tape_.advance();
  }

  // Nothing on the tape that a head will still come to.
  bool empty() const { return gate_ == 0.0f && tape_.here() - loud_at_ > (make_.left_over > 0.0f ? build_.wheels.loop : 1.0) + 0.2; }

  // For a display: where the loop is, 0 to 1; its speed now over the one the
  // knob asks for; how loud the heads are.
  float place() const {
    const double turns = tape_.here() / build_.wheels.loop;
    return static_cast<float>(turns - std::floor(turns));
  }
  float speed() const {
    return static_cast<float>(transport_.motor() / transport_.aim()) * (1.0f + transport_.deviation());
  }
  float level() const { return env_; }

 private:
  using Reel = Tape<Size, Tracks>;
  static constexpr float kFloor = 1.0e-7f;  // -140 dBFS
  static constexpr float kLeash = 0.3f;     // half as much comes back at this level (RMS)
  static constexpr float kHissFrom = 1.0e-4f, kHissHold = 0.7f, kHissFall = 0.9f, kHissRise = 0.05f;

  // Every kStep samples: the motor, the wheels, what lies under each head.
  void look() {
    const float step_seconds = kStep / rate_;
    const bool moved = fresh_ || !age_.settled();
    if (moved) {
      make_ = aged(build_.fresh, build_.worn, age_.next());
      magnet_.set(make_);
    }
    const Running running{make_.wow, make_.flutter, make_.scrape, make_.wander, make_.jerk};
    const double speed = transport_.next(tape_.passed() + tape_.speed() * kStep, running);
    tape_.run(speed);

    float deepest = 0.0f, knock = 0.0f;
    const bool worn = make_.spots > 0.0f || make_.join > 0.0f;
    for (int h = 0; h < Heads; ++h) {
      float left = 1.0f;
      if (worn && (heard_[h].target != 0.0f || heard_[h].value != 0.0f || again_[h].target != 0.0f)) {
        const double along = tape_.passed() - build_.at[h];
        left = wear_.left(along, make_.spots, make_.join);
        if (heard_[h].value * (1.0f - left) > deepest) deepest = heard_[h].value * (1.0f - left);
        knock += heard_[h].value * wear_.knock(along);
      }
      dip_step_[h] = (left - dip_[h]) * (1.0f / kStep);
    }
    knock_step_ = (make_.knock * knock - knock_) * (1.0f / kStep);

    const float quick = static_cast<float>(transport_.motor() * rate_) * 0.4f;
    const float tone = tone_.next();
    if (moved || deepest != dipped_ || tone != toned_ || quick != quick_) {
      dipped_ = deepest, toned_ = tone, quick_ = quick;
      play_.set(make_, tone, quick, build_.low_hz, build_.dark_octaves, kit::min(deepest, 1.0f), rate_);
    }
    // The playback amplifier holds the sound back; the heads stand nearer by what the tape does in that time.
    const double lead = play_.late() * tape_.speed();
    lead_step_ = fresh_ ? 0.0 : (lead - lead_) * (1.0 / kStep);
    if (fresh_) lead_ = lead;
    fresh_ = false;

    leash_ = 1.0f / (1.0f + lamp_ * (1.0f / (kLeash * kLeash)));

    // The machine's own noise is only there with something to hear: it comes
    // with the sound and goes a second after it.
    since_ = env_ > kHissFrom ? 0.0f : since_ + step_seconds;
    gate_ += since_ < kHissHold ? step_seconds / kHissRise : -step_seconds / kHissFall;
    gate_ = kit::clamp(gate_, 0.0f, 1.0f);
  }

  Build build_;
  float rate_ = 48000.0f;
  Transport transport_;
  Wear wear_;
  Reel tape_;
  typename Reel::Head head_[Heads], erase_;
  Magnet magnet_;
  Playback play_;  // the tracks to the ears, then those back to the tape
  kit::OnePole loop_low_[Tracks], loop_high_[Tracks];
  kit::Smoother heard_[Heads], again_[Heads], turned_[Heads], age_, tone_;
  kit::Rng noise_;
  kit::OnePole grain_low_;
  Make make_;
  double lead_ = 0.0, lead_step_ = 0.0, loud_at_ = -1.0e9;
  float dip_[Heads] = {}, dip_step_[Heads] = {};
  float noise_scale_ = 1.0f;
  float dipped_ = -1.0f, toned_ = -1.0f, quick_ = -1.0f;
  float knock_ = 0.0f, knock_step_ = 0.0f;
  float lamp_ = 0.0f, lamp_slow_ = 0.0f, leash_ = 1.0f;
  float near_ = 1.0f, near_step_ = 0.0f;
  float env_ = 0.0f, env_fall_ = 0.0f, gate_ = 0.0f, since_ = 1000.0f;
  bool fresh_ = true, moving_ = true;
};

}  // namespace two_echoes_parts
}  // namespace livemix
