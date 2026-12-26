#pragma once

// What stands behind the keyboard of the glow organ: the tabs, the amplifier
// with the supply it shares with the oscillators, and the box with a
// loudspeaker in it.
//
//   hands, bass, chords ─► a tab each ─► bent stage ─► swell, tone ─► power stage ─► box
//                                             ▲                            │
//                     oscillators ◄── supply ─┴────────◄── current ────────┘
//                    (every contact that is closed draws on it as well)
//
// - A tab is three passive filters side by side on the bar: one that keeps the
//   lows, one that keeps a band and one that keeps the highs. Turning to
//   another tab moves the three; it does not switch.
// - The first stage has one tube, and one tube bends upward and downward
//   unlike: y = x + k x². Two tones through a square are also their sum and
//   their difference, so every pair of keys adds two notes nobody pressed (Rub).
//   In the lower half of the knob they are felt and hardly heard, and the supply
//   does most of what one hears; loud playing eases the bend.
//   Its iron carries the lows and the middle, so it is those that bend: what
//   the curve adds is made of what lies under 1.4 kHz and has no top.
// - The power stage is two tubes back to back (Drive), which bends both ways
//   alike. It gives way before it bends: loud playing moves its working point,
//   in some hundredths of a second, and with it the gain; the wave itself is
//   only leaned on, along a curve that has no knee and no ceiling. Here too the
//   highs go past the bend and stay clean.
// - The supply is a choke and a capacitor. The louder the organ, the more
//   current is drawn and the lower it sags, at its own pace of six swings a
//   second. Both the level and the pitch of every oscillator hang on it, each
//   oscillator's by another amount: so a new key makes the held ones dip and
//   shake, and the beat between two neighbours shakes all the others. A tube
//   that holds the supply steady brings the pitch back within a second or two.

#include <cmath>
#include <cstdint>

#include "../../kit/filters.h"
#include "../../kit/math.h"
#include "../../kit/oversample.h"
#include "../../kit/smooth.h"
#include "glow_tones.h"

namespace livemix {
namespace glow_organ {

// The five tabs over one pair of filters, all of whose settings glide.
class Tabs {
 public:
  static constexpr int kTabs = 5;      // the hands' own
  static constexpr int kBass = kTabs, kChords = kTabs + 1;  // the one voice of each lower bar

  void init(float sample_rate) {
    rate_ = sample_rate;
    for (kit::Smoother& s : at_) s.set_time(0.025f, sample_rate / kChunk);
    choose(0, false);
    clear();
  }
  void clear() {
    low_.reset();
    round_.reset();
    band_.reset();
    under_ = 0.0f;
    for (kit::Smoother& s : at_) s.snap(s.target);
  }

  void choose(int tab, bool glide) {
    // low: corner, q, level, and the corner of a second coil behind it;
    // band: centre, q, level; high: corner, level; hollow; taper
    static constexpr float kVoice[kTabs + 2][kPlaces] = {
        {444.0f, 1.00f, 2.08f, 450.0f, 500.0f, 1.00f, 0.00f, 4000.0f, 0.00f, 0.00f, 3.00f},  // Soft
        {2100.0f, 0.79f, 0.71f, 3850.0f, 1000.0f, 1.29f, 2.56f, 7700.0f, 0.00f, 1.00f, 0.48f},  // Hollow
        {234.0f, 0.70f, 0.23f, 2720.0f, 1235.0f, 5.00f, 3.88f, 5000.0f, 0.17f, 0.00f, 0.59f},  // Reed
        {400.0f, 0.60f, 0.00f, 9000.0f, 2600.0f, 1.56f, 2.60f, 4400.0f, 0.40f, 0.00f, 0.43f},  // Bright
        {3675.0f, 0.70f, 0.04f, 10100.0f, 121.0f, 1.60f, 5.67f, 8860.0f, 2.72f, 0.00f, 1.40f},  // Full
        {230.0f, 1.00f, 2.60f, 500.0f, 300.0f, 1.00f, 0.00f, 4000.0f, 0.00f, 0.00f, 0.00f},  // the bass
        {700.0f, 0.70f, 1.50f, 3500.0f, 1200.0f, 1.00f, 3.00f, 4000.0f, 0.00f, 0.00f, 0.00f},  // the chords
    };
    const float* voice = kVoice[kit::clamp_int(tab, 0, kChords)];
    for (int p = 0; p < kPlaces; ++p) {
      const bool corner = p == kLowHz || p == kRoundHz || p == kBandHz || p == kHighHz;
      at_[p].set(corner ? std::log2(voice[p]) : voice[p], glide);
    }
    if (!glide) aim(true);
  }

  // Before each chunk; the keyboard reads `hollow` for it.
  void aim(bool always = false) {
    bool moved = always;
    for (kit::Smoother& s : at_) {
      if (s.settled()) continue;
      s.next();
      moved = true;
    }
    if (!moved) return;
    low_.set(std::exp2(at_[kLowHz].value), at_[kLowQ].value, rate_);
    round_.set(kit::min(0.4f * rate_, std::exp2(at_[kRoundHz].value)), 0.65f, rate_);
    band_.set(std::exp2(at_[kBandHz].value), at_[kBandQ].value, rate_);
    const float g = std::tan(kit::kPi * kit::min(0.4f, std::exp2(at_[kHighHz].value) / rate_));
    high_share_ = g / (1.0f + g);
  }
  float hollow() const { return at_[kHollow].value; }
  float taper() const { return at_[kTaper].value; }

  void process(const float* in, float* out) {
    const float low = at_[kLow].value, band = at_[kBand].value, high = at_[kHigh].value;
    for (int i = 0; i < kChunk; ++i) {
      band_.process(in[i]);
      // What is left over a first-order lowpass that keeps its corner at any rate.
      const float half = (in[i] - under_) * high_share_, lows = half + under_;
      under_ = flush_denormal(lows + half);
      out[i] = low * round_.lowpass(low_.lowpass(in[i])) + band * band_.band * band_.k + high * (in[i] - lows);
    }
  }

 private:
  enum Place { kLowHz = 0, kLowQ, kLow, kRoundHz, kBandHz, kBandQ, kBand, kHighHz, kHigh, kHollow, kTaper, kPlaces };
  float rate_ = 48000.0f;
  kit::Smoother at_[kPlaces];
  kit::Svf low_, round_, band_;
  float high_share_ = 0.5f, under_ = 0.0f;
};

// Choke and capacitor: what is left missing at them, 0 at rest and near 1 with
// two hands down.
class Supply {
 public:
  static constexpr float kSwingHz = 6.2f;
  static constexpr float kDamping = 0.32f;

  void init(float sample_rate) {
    step_ = static_cast<float>(kChunk) / sample_rate;
    clear();
  }
  void clear() { sag_ = speed_ = held_ = 0.0f; }
  // `current`: the mean square of what the power stage gave in the last chunk.
  // `load`: what the contacts that are closed draw from the dividers.
  void draw(float current, float load) {
    constexpr float w = kit::kTwoPi * kSwingHz;
    const float asked = 0.65f * current / (0.05f + current) + 0.65f * load / (7.0f + load);
    speed_ += (w * w * (asked - sag_) - 2.0f * kDamping * w * speed_) * step_;
    speed_ = flush_denormal(speed_);
    sag_ = kit::clamp(flush_denormal(sag_ + speed_ * step_), -0.5f, 1.8f);
    held_ = flush_denormal(held_ + (sag_ - held_) * kit::min(1.0f, step_ / kSteadySec));
  }
  float sag() const { return sag_; }
  // What reaches the oscillators: the tube that holds their share of the supply
  // steady makes up for most of the sag, but takes its time over it. So a
  // new key bends the held ones and they come back, nearly to where they were.
  float swing() const { return sag_ - 0.88f * held_; }

 private:
  float step_ = 0.0f;
  static constexpr float kSteadySec = 0.7f;
  float sag_ = 0.0f, speed_ = 0.0f, held_ = 0.0f;
};

struct AmplifierSettings {
  float rub = 0.0f, drive = 0.0f, swell = 1.0f, tone_hz = 5000.0f;
};

class Amplifier {
 public:
  void init(float sample_rate) {
    rate_ = 2.0f * sample_rate;
    around_.init();
    block_.set_cutoff(14.0f, rate_);
    warm_.set(1400.0f, 0.6f, rate_);
    dull_.set(1500.0f, 0.6f, rate_);
    body_.set_cutoff(1500.0f, rate_);
    after_.set_cutoff(2400.0f, rate_);
    const float chunk = static_cast<float>(kChunk) / sample_rate;
    moves_ = 1.0f - std::exp(-chunk / 0.018f);
    returns_ = 1.0f - std::exp(-chunk / 0.20f);
    clear();
  }
  void clear() {
    around_.reset();
    block_.reset();
    warm_.reset();
    body_.reset();
    dull_.reset();
    after_.reset();
    pedal_.reset();
    tone_.reset();
    settled_ = false;
    current_ = 0.0f;
    asked_ = leaned_ = 0.0f;
  }

  // In place. `level` is what the supply leaves of it, gliding over the chunk.
  void process(float* x, const AmplifierSettings& s, float level) {
    // The pedal takes the highs away with the level, as a worn one does.
    pedal_.set_cutoff(850.0f * std::exp2(4.2f * s.swell), rate_);
    tone_.set(s.tone_hz, 0.6f, rate_);
    const float push = kLeastPush + s.drive * (3.0f + 90.0f * s.drive * s.drive);
    float to[kGains];
    to[kLevel] = level * kit::db_to_gain(-23.0f * (1.0f - s.swell));
    // Loud playing moves the working point of this stage too, away from its bend:
    // ten keys then rub hardly more than three do.
    to[kBend] = kMostBend * std::pow(s.rub, 2.5f) / (1.0f + kEase * leaned_);
    to[kPush] = push;
    to[kGive] = give(push, asked_);
    // As loud at every setting as a chord of four is at none.
    constexpr float kPeak = 0.28f, kSquare = 0.020f;
    const float held = give(push, kSquare);
    to[kBack] = kPeak * push / lean(push * held * kPeak);
    if (!settled_) {
      settled_ = true;
      for (int g = 0; g < kGains; ++g) at_[g] = to[g];
    }
    constexpr float kEach = 1.0f / static_cast<float>(kChunk);
    float step[kGains];
    for (int g = 0; g < kGains; ++g) step[g] = (to[g] - at_[g]) * kEach;
    float sum = 0.0f, asked = 0.0f, warmth = 0.0f;
    for (int i = 0; i < kChunk; ++i) {
      for (int g = 0; g < kGains; ++g) at_[g] += step[g];
      const float under = 1.0f / at_[kPush];
      float twice[2];
      around_.up(x[i], &twice[0], &twice[1]);
      for (float& v : twice) {
        const float warm = warm_.lowpass(v);
        const float square = warm * warm;
        warmth += square;
        v += block_.process(dull_.lowpass(at_[kBend] * square / (1.0f + 0.6f * square)));
        v = tone_.lowpass(pedal_.lowpass(v)) * at_[kLevel];
        const float body = body_.lowpass(v);
        asked += body * body;
        const float gave = body * at_[kGive];
        v = (v * at_[kGive] + after_.lowpass(lean(gave * at_[kPush]) * under - gave)) * at_[kBack];
      }
      x[i] = around_.down(twice[0], twice[1]);
      sum += x[i] * x[i];
    }
    current_ = sum * kEach;
    warmth *= 0.5f * kEach;
    leaned_ = flush_denormal(leaned_ + (warmth - leaned_) * (warmth > leaned_ ? moves_ : returns_));
    asked = 0.5f * asked * kEach;
    asked_ = flush_denormal(asked_ + (asked - asked_) * (asked > asked_ ? moves_ : returns_));
  }
  float current() const { return current_; }

  // The curve of the power stage: straight through nothing, then slower and
  // slower, without an end. asinh, by its series where the logarithm would
  // lose the small numbers.
  static float lean(float x) {
    const float size = x < 0.0f ? -x : x;
    if (size < 0.15f) {
      const float square = x * x;
      return x * (1.0f - square * (1.0f / 6.0f - square * (3.0f / 40.0f - square * (15.0f / 336.0f))));
    }
    const float y = std::log(size + std::sqrt(size * size + 1.0f));
    return x < 0.0f ? -y : y;
  }

 private:
  enum Gains { kLevel = 0, kBend, kPush, kGive, kBack, kGains };
  static constexpr float kLeastPush = 0.02f;
  static constexpr float kMostBend = 1.8f;  // of the first stage, at Rub 1
  static constexpr float kEase = 8.0f;      // how far loud playing eases it

  // What the working point leaves of the gain when a mean square is asked for.
  static float give(float push, float square) { return std::pow(1.0f + 6.0f * push * push * square, -0.29f); }

  float rate_ = 96000.0f;
  float moves_ = 0.01f, returns_ = 0.001f;
  kit::Halfband2x around_;
  kit::DcBlocker block_;
  kit::Svf warm_, dull_, tone_;
  kit::OnePole pedal_, body_, after_;
  bool settled_ = false;
  float at_[kGains] = {};
  float current_ = 0.0f, asked_ = 0.0f, leaned_ = 0.0f;
};

// The box: a loudspeaker in thin wood, heard by two ears a little apart, so its
// upper resonances differ from left to right, and with it the first thing the
// room gives back, a dull reflection that reaches one ear before the other.
// Line is a wire and no box.
class Box {
 public:
  enum Kind { kLine = 0, kSmall, kLarge };
  static constexpr int kParts = 7;

  void clear() {
    for (auto& side : part_) {
      for (kit::Biquad& part : side) part.reset();
    }
    for (auto& side : room_) {
      for (float& value : side) value = 0.0f;
    }
    wall_[0].reset();
    wall_[1].reset();
    at_ = 0;
  }

  void make(int kind, float rate) {
    kind_ = kind;
    clear();
    if (kind == kLine) return;
    const float near = kind == kSmall ? 0.0031f : 0.0053f, far = kind == kSmall ? 0.0047f : 0.0089f;
    away_[0] = static_cast<int>(near * rate);
    away_[1] = static_cast<int>(far * rate);
    echo_ = kind == kSmall ? 0.16f : 0.22f;
    wall_[0].set_cutoff(2600.0f, rate);
    wall_[1].set_cutoff(2100.0f, rate);
    for (int c = 0; c < 2; ++c) {
      kit::Biquad* p = part_[c];
      const float ear = c == 0 ? 1.0f : -1.0f;
      if (kind == kSmall) {
        // An oval cone of a hand's width in a box one can carry.
        p[0].set_highpass(290.0f, 1.5f, rate);
        p[1].set_peak(330.0f * (1.0f + 0.02f * ear), 2.6f, 5.0f, rate);
        p[2].set_peak(760.0f * (1.0f - 0.05f * ear), 1.4f, -7.0f, rate);
        p[3].set_peak(1650.0f * (1.0f + 0.07f * ear), 2.4f, 5.0f, rate);
        p[4].set_peak(3000.0f * (1.0f - 0.06f * ear), 2.2f, 5.0f, rate);
        p[5].set_lowpass(4600.0f, 0.75f, rate);
        p[6].set_lowpass(6200.0f, 0.7f, rate);
        gain_ = 0.84f;
      } else {
        // Two wide cones in a piece of furniture that stands on the floor.
        p[0].set_highpass(42.0f, 0.9f, rate);
        p[1].set_peak(92.0f * (1.0f + 0.03f * ear), 1.1f, 7.0f, rate);
        p[2].set_peak(190.0f * (1.0f - 0.06f * ear), 2.2f, 3.0f, rate);
        p[3].set_peak(520.0f * (1.0f + 0.16f * ear), 1.1f, -7.0f, rate);
        p[4].set_peak(1350.0f * (1.0f - 0.14f * ear), 1.8f, 4.5f, rate);
        p[5].set_lowpass(1600.0f * (1.0f + 0.10f * ear), 0.8f, rate);
        p[6].set_lowpass(3300.0f, 0.7f, rate);
        gain_ = 1.0f;
      }
    }
  }

  void process(const float* left, const float* right, float* out_left, float* out_right) {
    const float* in[2] = {left, right};
    float* out[2] = {out_left, out_right};
    for (int c = 0; c < 2; ++c) {
      if (kind_ == kLine) {
        for (int i = 0; i < kChunk; ++i) out[c][i] = in[c][i];
        continue;
      }
      for (int i = 0; i < kChunk; ++i) {
        float v = in[c][i] * gain_;
        for (kit::Biquad& part : part_[c]) v = part.process(v);
        const int now = (at_ + i) & (kRoom - 1);
        room_[c][now] = v;
        out[c][i] = v + echo_ * wall_[c].lowpass(room_[c][(now - away_[c]) & (kRoom - 1)]);
      }
    }
    at_ = (at_ + kChunk) & (kRoom - 1);
  }
  int kind() const { return kind_; }

 private:
  static constexpr int kRoom = 2048;
  kit::Biquad part_[2][kParts];
  kit::OnePole wall_[2];
  float room_[2][kRoom] = {};
  int away_[2] = {1, 1};
  int at_ = 0;
  float echo_ = 0.0f;
  int kind_ = kLine;
  float gain_ = 1.0f;
};

// The box in use, and for a fiftieth of a second the one before it.
class Cabinet {
 public:
  void init(float sample_rate) {
    rate_ = sample_rate;
    fade_step_ = 1.0f / (0.03f * sample_rate);
    wanted_ = Box::kLine;
    box_[0].make(wanted_, rate_);
    now_ = 0;
    fade_ = 1.0f;
  }
  // Empty, on the box that is asked for.
  void clear() {
    fade_ = 1.0f;
    if (box_[now_].kind() == wanted_) {
      box_[now_].clear();
    } else {
      box_[now_].make(wanted_, rate_);
    }
  }
  void choose(int kind) { wanted_ = kit::clamp_int(kind, 0, 2); }

  void process(float* left, float* right) {
    if (fade_ >= 1.0f && box_[now_].kind() != wanted_) {
      now_ ^= 1;
      box_[now_].make(wanted_, rate_);
      fade_ = 0.0f;
    }
    float l[kChunk], r[kChunk];
    box_[now_].process(left, right, l, r);
    if (fade_ < 1.0f) {
      float before_l[kChunk], before_r[kChunk];
      box_[now_ ^ 1].process(left, right, before_l, before_r);
      for (int i = 0; i < kChunk; ++i) {
        fade_ = kit::min(1.0f, fade_ + fade_step_);
        const float share = fade_ * fade_ * (3.0f - 2.0f * fade_);
        l[i] = before_l[i] + (l[i] - before_l[i]) * share;
        r[i] = before_r[i] + (r[i] - before_r[i]) * share;
      }
    }
    for (int i = 0; i < kChunk; ++i) {
      left[i] = l[i];
      right[i] = r[i];
    }
  }

 private:
  float rate_ = 48000.0f;
  Box box_[2];
  int now_ = 0, wanted_ = 0;
  float fade_ = 1.0f, fade_step_ = 0.001f;
};

}  // namespace glow_organ
}  // namespace livemix
