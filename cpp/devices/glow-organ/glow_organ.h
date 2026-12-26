#pragma once

// Glow Organ: a small organ for the home, with twelve oscillators, a glow tube
// for every octave under each of them, and an amplifier that all keys share.
//
//   vibrato ─┐            glow_tones.h        glow_keys.h
//   supply ──┴► 12 oscillators ─► dividers ─► contacts of the keys ─► three bars
//      ▲                                                                 │
//      │                         glow_case.h                             ▼
//      └──── current ◄── power stage ◄─ tone, swell ◄─ bent stage ◄─── tabs
//                             │                                     hum ─┘
//                             └─► + spring ─► box ─► volume ─► soft clip
//
// - Every key of the board can be down at once and none is ever taken from
//   another. The oscillators run by themselves; a key only connects them. One
//   oscillator serves all octaves of its note, so octaves are locked and a
//   fifth beats as its tuning says.
// - A frequency is taken as it is given. A key joins an oscillator that runs
//   when it is within 3 cents of a whole number of octaves from it, and is
//   otherwise given one of its own, so a tuning of nineteen or thirty-one
//   steps has nineteen or thirty-one oscillators. The chords of the lower keys
//   take a note of the hands' tuning where one within 35 cents sounds, and
//   the third, fifth and seventh of twelve equal steps where none does.
// - All that makes keys rub against each other is in the amplifier: see the
//   head of glow_case.h.
// - A finger that bends its key takes the key off the shared oscillator, onto
//   one that starts from the very same place in the wave. Press leans on the
//   contacts of the higher stops; slide goes from a hollow tone at the front
//   of the key to a bright one at the back.
//
// Everything is worked out in chunks of 16 samples on the organ's own clock,
// which starts with the first key after silence: the output is the same
// whatever the size of the host's blocks. With no key down, the spring at rest
// and the output under -140 dBFS for a while it sleeps, on exact zeros, and
// forgets all but the draw of the contacts.

#include "../../kit/kit.h"
#include "../../kit/tank.h"
#include "glow_case.h"
#include "glow_keys.h"
#include "glow_tones.h"
#include "params.gen.h"

namespace livemix {

class GlowOrgan : public kit::DeviceBase<glow_organ::kNumParams> {
 public:
  // Every key of a board: what may be held at once.
  static constexpr int kMaxKeys = glow_organ::Keyboard::kMaxKeys;
  static constexpr float kVibratoCents = 32.0f;  // each way at Vibrato 1
  static constexpr float kRubCents = 90.0f;      // of the most willing oscillator at Rub 1, as the supply falls
  static constexpr float kHumHz = 100.0f;        // twice the mains
  static constexpr float kLowestKeyHz = 16.0f, kHighestKeyHz = 8400.0f;

  void init(float sample_rate) {
    using namespace glow_organ;
    kit::SineTable::init();
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    waves_.init(sr);
    years_.init();
    keys_.init(sr, &waves_, &years_);
    for (Tabs& tabs : tabs_) tabs.init(sr);
    tabs_[1].choose(glow_organ::Tabs::kBass, false);
    tabs_[2].choose(glow_organ::Tabs::kChords, false);
    for (int i = 0; i <= kHumSize; ++i) {
      const float p = static_cast<float>(i) / kHumSize;
      hum_wave_[i] = kHumLevel * (kit::SineTable::lookup(p) + 0.45f * kit::SineTable::lookup(2.0f * p + 0.13f) +
                                  0.28f * kit::SineTable::lookup(3.0f * p + 0.41f) + 0.12f * kit::SineTable::lookup(6.0f * p));
    }
    amplifier_.init(sr);
    supply_.init(sr);
    cabinet_.init(sr);
    tank_.init(sr, 0x5B1D3A77u);
    tank_.set_times(31.0f, 39.5f);
    tank_.set_decay(2.3f);
    tank_.set_dark(0.42f);
    for (int s = 0; s < kGliding; ++s) glide_[s].set_time(s == kGlideSwell ? 0.02f : kSmoothingSeconds, sr / kChunk);
    asleep_ = true;
    wake();
    asleep_ = true;
    for (int id = 0; id < kNumParams; ++id) apply(id);
  }

  void set_param(int id, float value) {
    if (id >= 0 && id < glow_organ::kNumParams && store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency >= kLowestKeyHz * 0.5f)) return;  // NaN, nothing and less than nothing too
    if (!(gain == gain)) gain = 0.5f;
    if (asleep_) wake();
    keys_.strike(note_id, kit::clamp(frequency, kLowestKeyHz, kHighestKeyHz), kit::clamp(gain, 0.0f, 1.0f));
  }

  void note_off(int note_id) { keys_.release(note_id); }

  void note_finger(int note_id, int axis, float value) {
    if (asleep_ || !(value == value)) return;
    keys_.finger(note_id, axis, value);
  }

  void process(int frames) {
    frames = begin_block(frames);
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      if (asleep_) {
        out_left_[i] = 0.0f;
        out_right_[i] = 0.0f;
        continue;
      }
      if (at_ >= glow_organ::kChunk) {
        render();
        at_ = 0;
      }
      out_left_[i] = left_[at_];
      out_right_[i] = right_[at_];
      ++at_;
    }
  }

  // Supply sag, then the light of the twelve from C to B: a fifth of what the
  // contacts pass on, so that a key pressed further still shows in a full chord.
  float meter(int index) const {
    if (asleep_) return 0.0f;
    if (index == 0) return kit::clamp(supply_.sag(), 0.0f, 1.0f);
    if (index < 1 || index > 12) return 0.0f;
    return kit::min(1.0f, keys_.glow(index - 1) * 0.2f);
  }

 private:
  static constexpr int kChunk = glow_organ::kChunk;
  enum Gliding {
    kGlideEight = 0, kGlideFour, kGlideTwo, kGlideLower, kGlideVibrato, kGlideClick, kGlideRub, kGlideDrive,
    kGlideTone, kGlideSpring, kGlideHum, kGlideSwell, kGlideAge, kGlideVolume, kGliding
  };

  // The first key after silence: everything that runs by itself starts here.
  void wake() {
    asleep_ = false;
    at_ = kChunk;
    quiet_ = 0;
    keys_.clear();
    for (glow_organ::Tabs& tabs : tabs_) {
      tabs.clear();
      tabs.aim(true);
    }
    amplifier_.clear();
    supply_.clear();
    cabinet_.clear();
    tank_.clear();
    for (kit::Smoother& glide : glide_) glide.snap(glide.target);
    vibrato_phase_ = 0.0f;
    hum_phase_ = 0.0f;
    hum_on_ = 0.0f;
    for (int& rings : rings_) rings = 0;
    tremble_ = 0.0f;
    for (float& level : bar_level_) level = kBarGain;
    wander_phase_ = 0.0f;
    volume_ = glide_[kGlideVolume].value;
    spring_ = glide_[kGlideSpring].value;
  }

  void render() {
    using namespace glow_organ;
    for (kit::Smoother& glide : glide_) glide.next();
    for (Tabs& tabs : tabs_) tabs.aim();
    keys_.set_age(glide_[kGlideAge].value);
    pitch();

    Registration r;
    for (int s = 0; s < 3; ++s) r.stop[s] = glide_[kGlideEight + s].value;
    r.hollow = tabs_[0].hollow();
    r.taper = tabs_[0].taper();
    r.bass = 1.1f * glide_[kGlideLower].value;
    r.chord = 0.9f * glide_[kGlideLower].value;
    r.click = glide_[kGlideClick].value;
    r.attack = fill_;
    r.release = empty_;
    float bar[Keyboard::kBars][kChunk] = {};
    keys_.render(r, bar);

    // The keys on a bar load it: v = sum of tones / (1 + what is connected).
    float mono[kChunk];
    for (int b = 0; b < Keyboard::kBars; ++b) {
      const float to = kBarGain / (1.0f + kLoading * keys_.load(b));
      // It gives way at once and recovers over some milliseconds.
      const float next = bar_level_[b] + (to - bar_level_[b]) * (to < bar_level_[b] ? bar_falls_ : bar_rises_);
      const float step = (next - bar_level_[b]) * (1.0f / kChunk);
      for (int i = 0; i < kChunk; ++i) bar[b][i] *= bar_level_[b] + step * static_cast<float>(i + 1);
      bar_level_[b] = next;
    }
    tabs_[0].process(bar[0], mono);
    lower(1, bar[1], mono);
    lower(2, bar[2], mono);
    const float hum = hum_amount();

    const float rub = glide_[kGlideRub].value;
    AmplifierSettings settings;
    settings.rub = rub;
    settings.drive = glide_[kGlideDrive].value;
    settings.swell = glide_[kGlideSwell].value;
    settings.tone_hz = std::exp2(glide_[kGlideTone].value);
    const float ripple = hum > 0.0f ? hum * 0.05f * kit::SineTable::lookup(hum_phase_) : 0.0f;
    amplifier_.process(mono, settings, 1.0f - 0.34f * std::pow(rub, 0.75f) * supply_.sag() + ripple + tremble_);
    supply_.draw(amplifier_.current(), keys_.load(0) + keys_.load(1) + keys_.load(2));

    if (hum > 0.0f) add_hum(hum, mono);
    float l[kChunk], r_[kChunk];
    for (int i = 0; i < kChunk; ++i) l[i] = r_[i] = mono[i];
    if (spring_ > 0.0f || glide_[kGlideSpring].value > 0.0f || !tank_.asleep()) spring(mono, l, r_);
    cabinet_.process(l, r_);

    const float volume = glide_[kGlideVolume].value;
    const float step = (volume - volume_) * (1.0f / kChunk);
    float peak = 0.0f;
    for (int i = 0; i < kChunk; ++i) {
      volume_ += step;
      left_[i] = kit::soft_clip(l[i] * volume_);
      right_[i] = kit::soft_clip(r_[i] * volume_);
      peak = kit::max(peak, kit::max(std::fabs(left_[i]), std::fabs(right_[i])));
    }
    volume_ = volume;
    if (peak > kit::IdleGate::kFloor || keys_.any() || !tank_.asleep() || hum_on_ > 0.0f) {
      quiet_ = 0;
    } else if ((quiet_ += kChunk) > static_cast<int>(0.08f * sample_rate())) {
      asleep_ = true;
    }
  }

  // The bass and the chords have one voice each. It rests while they do.
  void lower(int b, const float* in, float* mono) {
    bool heard = false;
    for (int i = 0; i < kChunk; ++i) heard = heard || in[i] != 0.0f;
    if (heard) rings_[b] = static_cast<int>(0.15f * sample_rate());
    if (rings_[b] <= 0) return;
    rings_[b] -= kChunk;
    float out[kChunk];
    tabs_[b].process(in, out);
    for (int i = 0; i < kChunk; ++i) mono[i] += out[i];
    if (rings_[b] <= 0) tabs_[b].clear();
  }

  // What every oscillator does in this chunk: its own frequency, crept by its
  // years, bent by its finger, shaken by the vibrato and the supply.
  void pitch() {
    using namespace glow_organ;
    const float sr = sample_rate();
    // Three phase-shifting stages make almost a sine, a little fuller on top.
    const float swing = kit::SineTable::lookup(vibrato_phase_) + 0.08f * kit::SineTable::lookup(2.0f * vibrato_phase_ + 0.2f);
    vibrato_phase_ += param(kVibratoRate) * static_cast<float>(kChunk) / sr;
    vibrato_phase_ -= std::floor(vibrato_phase_);
    wander_phase_ += 0.043f * static_cast<float>(kChunk) / sr;
    wander_phase_ -= std::floor(wander_phase_);
    const float vibrato = glide_[kGlideVibrato].value * kVibratoCents * swing;
    // A swinging oscillator is also a little louder where it swings high.
    tremble_ = glide_[kGlideVibrato].value * 0.10f * swing;
    const float age = glide_[kGlideAge].value;
    const float rub = glide_[kGlideRub].value;
    const float shake = kRubCents * rub * std::sqrt(rub) * supply_.swing();
    float cents[12];
    for (int key = 0; key < 12; ++key) {
      // Warm parts wander about where they have crept to, each in its own time.
      const float wander = kit::SineTable::lookup(wander_phase_ * static_cast<float>(1 + (key * 5) % 4) + 0.083f * static_cast<float>(key));
      cents[key] = vibrato + age * (Years::kCreepCents * years_.creep[key] + 1.6f * wander) + shake * years_.supply[key];
    }
    float ratio[12];
    for (int key = 0; key < 12; ++key) ratio[key] = kit::cents_to_ratio(cents[key]);
    Chains& chains = keys_.chains();
    const double each = 4294967296.0 / static_cast<double>(sr);
    for (int c = 0; c < chains.top(); ++c) {
      Chains::Chain& chain = chains[c];
      if (chain.users == 0) continue;
      const double hz = static_cast<double>(chain.hz) * chain.ratio * ratio[chain.key];
      chain.increment = static_cast<uint32_t>(hz * each + 0.5);
    }
  }

  // The supply hums while keys draw on it, and dies away behind the last one.
  float hum_amount() {
    const float to = keys_.any_held() ? 1.0f : 0.0f;
    hum_on_ += (to - hum_on_) * (to > hum_on_ ? hum_rise_ : hum_fall_);
    if (to == 0.0f && hum_on_ < 1.0e-5f) hum_on_ = 0.0f;
    const float amount = glide_[kGlideHum].value;
    return amount * hum_on_ * (0.15f + 1.05f * kit::clamp(supply_.sag(), 0.0f, 1.0f));
  }

  void add_hum(float amount, float* x) {
    const float step = kHumHz / sample_rate();
    for (int i = 0; i < kChunk; ++i) {
      const float place = hum_phase_ * kHumSize;
      const int k = static_cast<int>(place);
      x[i] += amount * (hum_wave_[k] + (hum_wave_[k + 1] - hum_wave_[k]) * (place - static_cast<float>(k)));
      hum_phase_ += step;
      if (hum_phase_ >= 1.0f) hum_phase_ -= 1.0f;
    }
  }

  void spring(const float* in, float* left, float* right) {
    const float to = glide_[kGlideSpring].value;
    const float step = (to - spring_) * (1.0f / kChunk);
    for (int i = 0; i < kChunk; ++i) {
      spring_ += step;
      float a, b;
      tank_.process(in[i], &a, &b);
      const float amount = kSpringLevel * spring_;
      left[i] += amount * (0.85f * a + 0.25f * b);
      right[i] += amount * (0.25f * a + 0.85f * b);
    }
    spring_ = to;
  }

  // A stop is heard to grow evenly as it is drawn.
  static float drawn(float value) { return value * std::sqrt(value); }

  void apply(int id) {
    using namespace glow_organ;
    const float value = param(id);
    const bool sounds = !asleep_ && primed();
    const float chunk = static_cast<float>(kChunk) / sample_rate();
    switch (id) {
      case kEight: glide_[kGlideEight].set(drawn(value), sounds); break;
      case kFour: glide_[kGlideFour].set(1.25f * drawn(value), sounds); break;
      case kTwo: glide_[kGlideTwo].set(1.4f * drawn(value), sounds); break;
      case kTab: tabs_[0].choose(static_cast<int>(value + 0.5f), sounds); break;
      case kLower:
      case kChord:
        keys_.set_lower(static_cast<int>(param(kLower) + 0.5f), static_cast<int>(param(kChord) + 0.5f));
        break;
      case kLowerLevel: glide_[kGlideLower].set(value, sounds); break;
      case kVibrato: glide_[kGlideVibrato].set(value * (0.35f + 0.65f * value), sounds); break;
      case kAttack:
        // Aimed a quarter over the top, so that it is there in the time it says.
        fill_ = 1.0f - std::exp(-1.6094379f * chunk / value);
        break;
      case kRelease: empty_ = std::exp(-6.9077553f * chunk / value); break;
      case kClick: glide_[kGlideClick].set(value * value * 0.9f + 0.1f * value, sounds); break;
      case kAge: glide_[kGlideAge].set(value, sounds); break;
      case kRub: glide_[kGlideRub].set(value, sounds); break;
      case kDrive: glide_[kGlideDrive].set(value, sounds); break;
      case kTone: glide_[kGlideTone].set(std::log2(value), sounds); break;
      case kSpring: glide_[kGlideSpring].set(value * value, sounds); break;
      case kCabinet: cabinet_.choose(static_cast<int>(value + 0.5f)); break;
      case kHum: glide_[kGlideHum].set(value * (0.3f + 0.7f * value), sounds); break;
      case kSwell: glide_[kGlideSwell].set(value, sounds); break;
      case kVolume: glide_[kGlideVolume].set(kit::db_to_gain(value), sounds); break;
      default: break;  // the rate of the vibrato is read as it runs
    }
    bar_falls_ = 1.0f - std::exp(-chunk / 0.0004f);
    bar_rises_ = 1.0f - std::exp(-chunk / 0.008f);
    hum_rise_ = 1.0f - std::exp(-chunk / 0.12f);
    hum_fall_ = 1.0f - std::exp(-chunk / 0.35f);
  }

  static constexpr float kBarGain = 0.36f;
  static constexpr float kLoading = 0.25f;
  static constexpr float kHumLevel = 0.07f;
  static constexpr int kHumSize = 512;
  static constexpr float kSpringLevel = 1.5f;

  glow_organ::GlowWaves waves_;
  glow_organ::Years years_;
  glow_organ::Keyboard keys_;
  glow_organ::Tabs tabs_[glow_organ::Keyboard::kBars];
  glow_organ::Amplifier amplifier_;
  glow_organ::Supply supply_;
  glow_organ::Cabinet cabinet_;
  kit::SpringTank tank_;
  kit::Smoother glide_[kGliding];
  float left_[kChunk] = {}, right_[kChunk] = {};
  float bar_level_[glow_organ::Keyboard::kBars] = {};
  float fill_ = 0.1f, empty_ = 0.9f, bar_falls_ = 0.3f, bar_rises_ = 0.04f;
  float hum_on_ = 0.0f, hum_rise_ = 0.01f, hum_fall_ = 0.01f, hum_phase_ = 0.0f;
  float vibrato_phase_ = 0.0f, wander_phase_ = 0.0f;
  float tremble_ = 0.0f;
  float volume_ = 0.3f, spring_ = 0.0f;
  float hum_wave_[kHumSize + 1] = {};
  int rings_[glow_organ::Keyboard::kBars] = {};
  int at_ = kChunk;
  int quiet_ = 0;
  bool asleep_ = true;
};

}  // namespace livemix
