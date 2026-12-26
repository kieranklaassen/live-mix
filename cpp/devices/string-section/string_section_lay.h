#pragma once

#include "string_section_hands.h"

namespace livemix {
namespace string_section {

// What a player's hands come to on the string: lengths, losses, speed and weight
// for the next stretch of `n` samples. `still` says that the row is silent, so that
// nothing need be led over from what was there.
inline void Player::lay(const Asked& ask, Strings& strings, int lane, int n, Four* gains, Four* sharps, Four* rasps, bool still) {
  const Kind& kind = kKinds[group_];
  const float per = 1.0f / static_cast<float>(n);
  const bool plucked = way_kind_ == kPlucked;
  if (!on_ && ring_ <= 0.0f) {
    strings.speed_step[lane] = -strings.speed[lane] * per;
    strings.weight_step[lane] = -strings.weight[lane] * per;
    strings.nut_step[lane] = strings.bridge_step[lane] = strings.push_step[lane] = 0.0f;
    if (strings.fade[lane] <= 0.0f) strings.fade_step[lane] = 0.0f;
    // Hands off: what is left dies.
    strings.loss_gain[lane] = 0.9f * (1.0f - strings.loss_a[lane]);
    told_hz_ = 0.0f;
    return;
  }
  const float z = kind.impedance[string_];
  const float up = at_ + bend_ + miss_ + sway_ + drift_ + 0.01f * own_cents_ * 2.5f * ask.tuning;
  hz = clamp(midi_to_hz(kind.open[string_] + up), 22.0f, 4200.0f);
  const bool bows = weight_ > 0.0f;
  const float sounding = hz * cents_to_ratio(bows || lifting_ ? mend_ : 0.0f);
  const float period = rate_ / sounding;
  // A bow as many millimetres from the bridge is over a larger share of a shorter string.
  const float short_by = max(hz / midi_to_hz(kind.open[string_]), 1.0f);
  const float shorter = std::pow(short_by, 0.7f);
  const float knob = knob_;
  float place = plucked ? 0.4f * std::pow(0.16f, knob) : 0.21f * std::pow(0.17f, knob);
  if (ask.harmonics) place *= 1.25f;
  place = min(place * shorter, plucked ? 0.46f : 0.3f);
  place_ += (place - place_) * (still || since_ == 0.0f ? 1.0f : 0.07f);

  float ring = kind.ring / hz;
  if (plucked) ring *= (group_ == 1 ? 0.52f : (group_ == 2 ? 0.65f : 0.8f)) * held_;
  // A thrown bow leaves the finger where it is: the string rings on until the key is up.
  if (!on_ && way_kind_ == kThrown && hushed_) ring = min(ring, 0.8f + 2.0f * ask.release);  // and the next stroke stops it
  if (!on_ && way_kind_ != kThrown) ring = min(ring, 0.15f + ask.release + (way_kind_ == kShort ? 0.6f : 0.0f));
  // After a short stroke the bow stays where it stopped, on the string.
  if (!on_ && way_kind_ == kShort) ring = min(ring, (0.14f + 75.0f / hz) * (0.7f + 0.6f * late_));
  if (on_ && since_ < stops_) ring = min(ring, 0.05f);
  float edge = kind.edge[string_] * (bows ? std::exp2(1.3f * (knob - 0.4f)) : 1.0f);
  // And the soft pad of the finger, as wide as ever, takes the top of it.
  edge /= rests() || way_kind_ == kShort ? std::pow(short_by, 1.6f) * std::exp2(0.05f * max(0.0f, kind.open[string_] - 68.0f)) : std::pow(short_by, 0.2f);
  // The hair that has stopped on the string, or come off it, leaves the bottom and the
  // wood to ring and takes the top at once.
  if (!on_ && way_kind_ == kShort) edge *= 0.5f;
  if (plucked) edge *= 2.6f;
  if (!on_ && way_kind_ == kThrown) edge *= 1.4f;
  edge = max(edge, 1.1f * hz);
  if (ask.harmonics) edge = max(0.3f * edge, 0.9f * hz);
  if (std::fabs(sounding - told_hz_) > 0.004f * sounding || std::fabs(ring - told_ring_) > 0.03f * ring || std::fabs(edge - told_edge_) > 0.03f * edge ||
      string_ != told_string_) {
    told_hz_ = sounding;
    told_ring_ = ring;
    told_edge_ = edge;
    told_string_ = string_;
    const float a = std::exp(-kTwoPi * min(edge, 0.4f * rate_) / rate_);
    strings.loss_a[lane] = a;
    strings.loss_gain[lane] = std::pow(10.0f, -3.0f / (hz * ring)) * (1.0f - a);
    const float shift = hz / midi_to_hz(kind.open[string_]);
    const float b = kind.stiffness * shift * shift;
    const float want = 12.0f * period * period * period * b / (8.0f * kPi * kPi);
    float d = max(1.0f, std::cbrt(want));
    for (int i = 0; i < 3; ++i) d -= (d * d * d - d - want) / (3.0f * d * d - 1.0f);
    d = clamp(d, 1.0f, max(1.0f, 0.2f * period));
    strings.stiff_a[lane] = (1.0f - d) / (1.0f + d);
    const float e = std::exp(-kTwoPi * min(9000.0f, 0.42f * rate_) / rate_);
    strings.edge_a[lane] = e;
    lag_ = a / (1.0f - a) + d + e / (1.0f - e);
    const float ease = 1.0f / (2.0f * z), twist = ease * (1.0f / 3.6f);
    strings.a[lane] = ease;
    strings.both[lane] = ease + twist;
    strings.twist[lane] = twist;
    strings.inverse[lane] = 1.0f / (ease + twist);
  }
  strings.springs[lane] = min(0.7f, 5.0f / (place_ * period));
  const float sets = kSets * place_ / hz;
  strings.heats[lane] = kSoftens / (rate_ * sets);
  strings.cools[lane] = std::exp(-1.0f / (rate_ * sets));
  strings.warm[lane] = kWarm;
  strings.extra[lane] = kCold - kWarm;
  const float grain = std::sqrt(rate_ * (1.0f / 48000.0f)) * min(scratch_, 1.5f);
  strings.grain[lane] = 0.07f * grain;
  strings.rough[lane] = 0.05f * grain;
  strings.rub[lane] = on_ && !plucked ? rub_ : 0.0f;

  const float bridge = clamp(place_ * period, 2.0f, 0.5f * period);
  const float nut = clamp(period - bridge - lag_, 2.0f, static_cast<float>(Strings::kLine - 8));
  if (still) {
    strings.nut_delay[lane] = nut;
    strings.bridge_delay[lane] = bridge;
    strings.fade[lane] = 0.0f;
    fall_ = false;
  } else if (fall_ && strings.fade[lane] <= 0.0f) {
    strings.old_nut[lane] = strings.nut_delay[lane];
    strings.fade[lane] = 1.0f;
    strings.fade_step[lane] = 1.0f / (0.007f * rate_);
    strings.nut_delay[lane] = nut;
    fall_ = false;
  }
  strings.nut_step[lane] = (nut - strings.nut_delay[lane]) * per;
  strings.bridge_step[lane] = (bridge - strings.bridge_delay[lane]) * per;
  strings.speed_step[lane] = (speed_ - strings.speed[lane]) * per;
  strings.weight_step[lane] = (weight_ - strings.weight[lane]) * per;

  // A finger that draws the string aside and lets it slip off its tip.
  if (pull_ > 0) {
    const int aside = max(2.0f, 0.009f * rate_ * per);
    if (pull_ == 1) pull_force_ = (snaps_ ? 3.4f : 1.9f) * std::sqrt(z) * db_to_gain(clamp(loudness(dynamic_), -40.0f, 6.0f) * 1.5f + 2.6f * clamp(rng_.gaussian(), -2.0f, 1.6f));
    if (pull_ <= aside) {
      const float to = pull_force_ * smooth_step(static_cast<float>(pull_) / static_cast<float>(aside));
      strings.push_step[lane] = (to - strings.push[lane]) * per;
      ++pull_;
    } else {
      const float soft = clamp(std::log(ask.attack / 0.02f) * 0.15f, 0.0f, 1.0f);
      // What the hand gives the instrument as it lets go is heard in the wood.
      if (pull_ == aside + 1) thumps_ = 0.16f * (0.25f + dynamic_) * bite_;
      // The soft pad of a thumb rolls off the string, a hard finger lets it snap.
      const float pad = 1.0f - clamp(dynamic_ * 1.3f, 0.0f, 1.0f);
      const float slip = 0.0002f + 0.005f * pad * pad + 0.003f * soft * soft + (0.006f + 0.05f * pad) * touch_ / hz;
      strings.push_step[lane] = -pull_force_ / (slip * rate_);
      if (++pull_ > aside + 1 + static_cast<int>(slip * rate_ * per)) pull_ = 0;
    }
  } else {
    strings.push_step[lane] = strings.push[lane] > 0.0f ? -strings.push[lane] * per : 0.0f;
  }

  // What of it reaches the wood. A bow near the bridge moves the string's end far
  // more than one over the board, and a player draws it less far there.
  float level = plucked ? 1.8f * (1.0f + 0.4f * slaps_) : std::pow(place_ * 10.0f, 1.2f) * fade_;
  if (way_kind_ == kShort) level *= 2.1f;
  if (way_kind_ == kThrown) level *= 3.4f;
  if (ask.harmonics) level *= 1.3f;
  gain_ = level * std::pow(z, 0.45f);
  // Over the board next to nothing is left but the first few partials; at the bridge
  // everything but the first few.
  const float board = smooth_step((0.3f - knob) * 3.4f), above = hz_to_midi(hz) - kRounder[group_], past = colour_ - 0.65f;
  float shelf = 4.0f * (1.0f - height()) + 14.0f * (knob - 0.4f) + 8.0f * (ask.press - 0.5f) + tint_ + 6.0f * ask.hand * leaning_.value + 3.0f * leads_ +
                4.0f * (min(arch_, 1.2f) - 0.8f) - 4.0f * changing_ - 0.3f * max(0.0f, at_ + bend_ - 9.0f);
  float hair = 1.0f + 1.5f * max(0.0f, knob - 0.5f) + (1.0f + 3.0f * flicker_) * glass_ + (trembles_ ? 0.0f : 0.8f) * board + 0.8f * clamp(2.5f * past, 0.0f, 1.0f);
  const float faint = clamp(1.0f - 1.8f * colour_, 0.0f, 1.0f);
  if (ask.harmonics) shelf -= 23.0f, hair *= 2.2f;
  // Left to ring, a string sounds rounder the higher it is and brighter the harder it was
  // struck.
  const float light = way_kind_ == kEachBow ? 7.5f : (trembles_ ? 7.8f + 3.0f * glass_ : 0.0f);  // the light end of the bow
  const float harder = past < 0.0f ? 1.0f : (way_kind_ == kShort || way_kind_ == kThrown ? -6.0f : 9.0f * (1.0f - 0.8f * height()));
  const float plain = db_to_gain(clamp(shelf + clamp(harder * past, -24.0f, 6.0f) + light - 2.0f * board + (13.0f + 7.0f * flicker_) * glass_ -
                                       7.0f * smooth_step(3.0f * height()) - clamp(above, 0.0f, 20.0f), -34.0f, 26.0f));
  gain_ *= db_to_gain(kind.loud + even_db_ + 2.0f * board + 0.6f * clamp(above - 2.0f, 0.0f, 16.0f) - (trembles_ ? 13.0f : 10.0f) * glass_);
  if (rests()) {
    sharp_ = plain - 1.0f;
    hair += 4.0f * faint;
  } else {
    // Drawn, it keeps its colour from soft to loud and from low to high, and is as loud to
    // the ear as if it had not.
    shelf += clamp((6.0f * smooth_step(2.0f - 4.0f * height()) - 4.0f) * past, -24.0f, 6.0f) +
             (trembles_ ? -1.0f : 5.0f) * board + (18.0f + 7.0f * flicker_) * glass_ + (way_kind_ == kEachBow ? 7.5f : 0.0f) + (trembles_ ? 16.0f : 0.0f);
    const float bright = way_kind_ == kShort ? plain : db_to_gain(clamp(shelf, -34.0f, 30.0f)), ratio = hz / round_hz(ask.harmonics);
    // The very highest notes speak more readily than they are wanted, near the bridge above
    // all, and so do harmonics. Round C4 four groups have their best notes at once. The
    // fullest bow keeps some room over it.
    const float note = hz_to_midi(hz), full = smooth_step((dynamic_ - 0.65f) / 0.35f), top = smooth_step((note - 82.0f) / 8.0f);
    const auto round = [note](float key, float wide) { return std::exp(-wide * (note - key) * (note - key)); };
    float less = 4.0f * top + 13.0f * glass_ * smooth_step((note - 86.0f) / 7.0f) + (1.8f + 0.8f * full) * round(60.0f, 0.03f) - 1.0f * round(79.0f, 0.02f);
    if (way_kind_ == kShort) less += (group_ == kGroups - 1 ? 1.2f : -1.2f) + 0.4f * full;
    if (trembles_) less += 2.0f + 2.0f * top;
    if (trembles_ || way_kind_ == kEachBow) less += (trembles_ ? 0.6f : 1.5f) * full;
    if (ask.harmonics) less += smooth_step((note - 68.0f) / 8.0f) * (3.5f + 10.0f * glass_) + 5.0f * round(79.0f, 0.03f) - 4.0f * smooth_step((note - 88.0f) / 5.0f);
    gain_ *= db_to_gain(-less);
    gain_ *= std::sqrt(heard(plain_heard_, ratio, plain) / heard(drawn_heard_, ratio, bright));
    sharp_ = bright - 1.0f;
    hair = (hair + 2.0f * faint) * (2.4f + 0.8f * smooth_step(2.5f * (colour_ - 0.35f))) * (1.0f + height()) * (trembles_ ? 2.4f - 1.2f * board : 1.0f);
  }
  rasp_ = plucked ? 0.5f * slaps_ + thumps_ : (trembles_ ? 0.045f : 0.035f) * std::sqrt(rate_ * (1.0f / 48000.0f)) * min(place_ * 10.0f, 1.1f) * scratch_ * hair;
  const float quick = still ? 1.0f : 0.35f;
  (*gains)[lane] += (gain_ - (*gains)[lane]) * quick;
  (*sharps)[lane] += (sharp_ - (*sharps)[lane]) * quick;
  (*rasps)[lane] += (rasp_ - (*rasps)[lane]) * quick;
}

}  // namespace string_section
}  // namespace livemix
