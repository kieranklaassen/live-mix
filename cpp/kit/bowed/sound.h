#pragma once

// From the hands to the sound. See bowed.h.

#include "bowed.h"

namespace livemix {
namespace bowed {

template <class Of>
inline void Bowed<Of>::init(float sample_rate) {
  ask_.is = &Of::kIs;
  init_base(sample_rate, Of::kMin, Of::kMax, Of::kDefault);
  kit::SineTable::init();
  const float rate = this->sample_rate();
  times_ = rate < 70000.0f ? 2 : 1;
  inner_rate_ = rate * static_cast<float>(times_);
  lowest_hz_ = kit::max(Of::kIs.lowest_hz, inner_rate_ / static_cast<float>(BowedString::kLine - 64));
  grain_scale_ = std::sqrt(inner_rate_ / 96000.0f);
  for (int v = 0; v < kStrings; ++v) dull_a_[v] = std::exp(-kit::kTwoPi * Of::kIs.strings[v].round / inner_rate_);
  scrape_a_ = 1.0f - std::exp(-kit::kTwoPi * 18000.0f / inner_rate_);
  rumble_a_ = 1.0f - std::exp(-kit::kTwoPi * Of::kIs.rumble_hz / inner_rate_);
  breath_a_ = 1.0f - std::exp(-kit::kTwoPi * 600.0f / inner_rate_);
  rough_a_ = 1.0f - std::exp(-kit::kTwoPi * 105.0f / inner_rate_);
  loud_up_ = 1.0f - std::exp(-1.0f / (0.0005f * rate));
  loud_down_ = 1.0f - std::exp(-1.0f / (0.25f * rate));
  clock_.reset(static_cast<int>(rate / 1500.0f + 0.5f));
  dt_ = static_cast<float>(clock_.period) / rate;
  half_.init();
  bridge_.init(Of::kIs, inner_rate_);
  body_.init(Of::kIs, rate);
  room_.init(Of::kIs, rate);
  // Under the air that swings in the box it radiates next to nothing.
  box_.set(Of::kIs.box_hz, Of::kIs.box_q, rate);
  bare_low_.set_cutoff(Of::kIs.bare_low, rate);
  bare_high_.set_cutoff(Of::kIs.bare_high, rate);  // a string by itself moves too little air for its lowest notes
  near_.set_cutoff(Of::kIs.near_hz, rate);
  top_.set_cutoff(Of::kIs.air_hz, rate);
  kit::Smoother* smoothers[] = {&volume_, &body_mix_, &room_mix_, &mute_hz_, &mute_gain_};
  for (kit::Smoother* s : smoothers) s->set_time(kSmoothingSeconds, rate);
  for (int v = 0; v < kStrings; ++v) {
    voices_[v].string.reset(Of::kIs.strings[v], inner_rate_);
    voices_[v].string.set_bridge_loss(Of::kIs.saddle_hz);
  }
  for (Key& key : keys_) key = Key();
  now_ = 0;
  order_ = 0;
  way_ = -1.0f;
  hand_at_ = 2.0f;
  newest_ = 3;
  live_ = false;
  slept_ = true;
  idle_.reset(rate, 0.25f);
  for (int id = 0; id < kCount; ++id) apply(id);
  wake();
}

template <class Of>
inline void Bowed<Of>::set_param(int id, float value) {
  if (store_param(id, value)) apply(id);
}

template <class Of>
inline void Bowed<Of>::apply(int id) {
  const float x = param(id);
  const bool ramp = primed() && live_;
  if constexpr (Of::kIs.woods > 1) {
    if (id == kCount - 2) return choose_wood();
    if (id == kCount - 1) id = kVolume;
  }
  switch (id) {
    case kStrokeRate: ask_.stroke_rate = x; break;
    case kPress: ask_.press = x; break;
    case kSpeed: ask_.speed = Of::kIs.draw_slowest * std::pow(Of::kIs.draw_range, x); break;
    case kPlace: ask_.place = x; break;
    case kAttack: ask_.attack = x; break;
    case kRelease: ask_.release = x; break;
    case kSwell: ask_.swell = x; break;
    case kVibrato: ask_.vibrato = x; break;
    case kVibratoRate: ask_.vibrato_rate = x; break;
    case kVibratoDelay: ask_.vibrato_delay = x; break;
    case kSlide: ask_.slide = x; break;
    case kWolf: bridge_.set_wolf(x); break;
    case kRosin: {
      const float cold = 0.72f + 0.4f * x, warm = 0.3f;
      const float grain = 0.015f + 0.5f * x * x;
      for (Voice& voice : voices_) voice.string.set_rosin(cold, warm, grain * grain_scale_);
      roughness_ = (0.3f + 2.5f * x) * grain_scale_;
      grit_ = 0.05f + 22.0f * x * x * x * x;
      ask_.patchy = 0.03f + 0.12f * x;
      ask_.grip_drop = cold - warm;
      ask_.soften = BowedString::kSoftens;
      break;
    }
    case kBody: body_mix_.set(x * std::sqrt(x), ramp); break;
    case kMute:
      mute_hz_.set(Of::kIs.mute_hz * std::pow(Of::kIs.mute_range, x), ramp);
      mute_gain_.set(kit::db_to_gain(2.5f * x), ramp);
      break;
    case kRoom:
      room_.set_size(x);
      room_mix_.set(x * (0.75f + 0.25f * x), ramp);
      break;
    case kTouch: ask_.touch = x; break;
    case kHand: ask_.hand = x; break;
    case kVolume: volume_.set(kit::db_to_gain(x), ramp); break;
    default: break;
  }
}

// Another box under the strings: at once while they are still, and while they
// sound the one is let go of before the other comes.
template <class Of>
inline void Bowed<Of>::choose_wood() {
  const int wood = static_cast<int>(param(kCount - 2) + 0.5f);
  if (primed() && live_) {
    body_.turn_to(wood);
  } else {
    body_.choose(wood);
    bridge_.set_box(body_.smaller());
  }
}

// Everything that runs by itself starts from the same place, whenever it is that
// the first key after a silence comes.
template <class Of>
inline void Bowed<Of>::wake() {
  kit::Smoother* smoothers[] = {&volume_, &body_mix_, &room_mix_, &mute_hz_, &mute_gain_};
  for (kit::Smoother* s : smoothers) s->snap(s->target);
  if (body_.arrive()) bridge_.set_box(body_.smaller());
  clock_.counter = 0;
  ask_.among = ask_.pace = 1.0f;
  last_on_ = last_up_ = now_;
  line_.reset();
  ask_.tension = 0.0f;
  slid_ = false;
  last_far_ = 0.0f;
  hands_.seed(0x5E110u + 7919u * order_);
  hair_.seed(0xB0A12u + 104729u * order_);
  body_.stand_still();
  if (slept_) {
    body_.silence();
    room_.silence();
    half_.reset();
    mute_.reset();
    box_.reset();
    bare_low_.reset();
    bare_high_.reset();
    near_.reset();
    top_.reset();
    loud_ = 0.0f;
    slept_ = false;
  }
  for (int v = 0; v < kStrings; ++v) {
    Voice& voice = voices_[v];
    voice.string.silence();
    voice.hand.reset();
    voice.arm.reset();
    voice.ear.reset();
    voice.pull = Pull();
    voice.felt = Felt();
    voice.key = voice.rings = -1;
    voice.bend = 0.0f;
    voice.slide = 0.5f;
    voice.held = 1.0f;
    voice.open_hz = voice.hz = voice.meant = Of::kIs.strings[v].open_hz;
    voice.designed_hz = voice.designed_ring = 0.0f;
    voice.designed_edge = voice.evened_for = 0.0f;
    voice.evened = voice.evened_to = 1.0f;
    voice.level = voice.seen = voice.bowed = voice.ear_time = 0.0f;
    voice.place = 0.1f;
    voice.speed = voice.speed_step = voice.weight = voice.weight_step = 0.0f;
    rough_ = scrape_ = rumble_ = breath_ = 0.0f;
    voice.rasp = voice.rasp_step = voice.settling = 0.0f;
    voice.sharp = voice.sharp_step = voice.dull = voice.thin = 0.0f;
    voice.gain = voice.gain_step = voice.hang = voice.hang_step = 0.0f;
    voice.runs = false;
    voice.free = true;
    voice.left = false;
    voice.light = 0.0f;
  }
  bridge_.silence();
}

template <class Of>
inline void Bowed<Of>::control() {
  give_strings();
  for (const Key& key : keys_) {
    if (key.brief) note_off(key.id);
  }
  // One arm feeds all the strings that lie under the bow, and each gets less.
  int under = 0;
  for (const Voice& voice : voices_) under += voice.arm.on() && !voice.arm.lifting() ? 1 : 0;
  if (under > 0) {
    ask_.among += (share_of(under) - ask_.among) * kit::min(1.0f, dt_ * 30.0f);
  }
  bool alive = false;
  for (int v = 0; v < kStrings; ++v) {
    step_voice(v);
    const Voice& voice = voices_[v];
    alive = alive || voice.key >= 0 || voice.arm.on() || voice.level > kStill || voice.pull.left > 0;
  }
  if (body_.turns(sample_rate())) {
    bridge_.set_box(body_.smaller());
    for (Voice& voice : voices_) voice.evened_for = 0.0f;
  }
  body_.sway(ask_.hand * kSway, dt_, hands_);
  bridge_.settle();
  body_.settle();
  if (alive) return;
  live_ = false;
  for (Voice& voice : voices_) {
    voice.string.silence();
    voice.runs = false;
    voice.rings = -1;
  }
  bridge_.silence();
}

template <class Of>
inline void Bowed<Of>::step_voice(int v) {
  Voice& voice = voices_[v];
  const BowedString::Make& make = Of::kIs.strings[v];
  const float n = 1.0f / static_cast<float>(clock_.period);
  voice.level = voice.string.take_level();
  voice.seen = kit::max(voice.level, voice.seen * (1.0f - kit::min(1.0f, 18.0f * dt_)));

  // Once a note has rung out and its key is up the finger goes too, and the
  // string hangs there as it is tuned, for the others to stir.
  const float sympathy = param(kSympathy);
  if (!voice.free && voice.key < 0 && !voice.arm.on() && voice.pull.left == 0 && voice.level < 2.5e-4f) {
    voice.free = true;
    voice.light = 0.0f;
    voice.rings = -1;
    voice.felt = Felt();
    voice.bend = 0.0f;
    voice.slide = 0.5f;
    voice.held = 1.0f;
    voice.open_hz = make.open_hz;
    voice.hand.place(0.0f, true, 0.0f, Roll());
    voice.hand.expect(0.0f);
  }

  // A finger on glass: the hand goes after it in a few thousandths of a second.
  const float follow = kit::min(1.0f, dt_ * 220.0f);
  const float drag = (voice.felt.bend - voice.bend) * follow;
  voice.bend = std::fabs(voice.felt.bend - voice.bend) < 1.0e-4f ? voice.felt.bend : voice.bend + drag;
  voice.slide += (voice.felt.slide - voice.slide) * follow;
  const bool dragged = std::fabs(drag) > 0.02f;

  const float strength = voice.arm.strength();
  const float up = voice.hand.step(ask_, strength, voice.arm.leant(ask_.touch), voice.arm.opened(), std::fabs(drag) / dt_, dt_, hands_) + voice.bend;
  const float meant = kit::clamp(voice.open_hz * std::exp2(up * (1.0f / 12.0f)), lowest_hz_, Of::kIs.highest_hz);
  // What the ear mends is owed to the bow; a string that rings by itself needs less.
  const bool bow_on = voice.arm.on() && voice.weight > 0.0f;
  voice.bowed += ((bow_on ? 1.0f : 0.0f) - voice.bowed) * kit::min(1.0f, dt_ * 40.0f);
  const float hz = meant * std::exp2(voice.hand.mended() * voice.bowed * (1.0f / 1200.0f));
  voice.hz = hz;
  voice.meant = meant;

  // The bow keeps its distance from the bridge, or nearly, while the string
  // gets shorter: up there it stands in the middle of what is left.
  // A string that was plucked stays that when the key is let go, or it would swell there.
  if (voice.arm.on()) voice.plucked = stroke() == kPlucked;
  const bool plucked = voice.plucked && !voice.free;
  const float shorter = std::exp2(Of::kIs.follows * std::log2(kit::max(hz / make.open_hz, 1.0f)));
  const float knob = kit::clamp(ask_.place + 0.9f * (voice.slide - 0.5f) + (plucked ? 0.0f : voice.arm.strays()), 0.0f, 1.0f);
  ask_.stands = knob;
  const float stands = plucked ? Of::kIs.pluck_far * std::pow(Of::kIs.pluck_near, knob) : Of::kIs.bow_far * std::pow(Of::kIs.bow_near, knob);
  const float place = kit::min(stands * shorter * (1.0f + 0.5f * voice.arm.astray()), plucked ? 0.46f : 0.3f);
  voice.place += (place - voice.place) * (voice.level < 1.0e-4f ? 1.0f : kit::min(1.0f, dt_ * 50.0f));

  voice.string.set_rosin_time(kSets * voice.place / hz);

  // How the string loses what it has.
  const bool open = voice.hand.open() && std::fabs(voice.bend) < 0.1f;
  float ring = 2.2f * (open ? make.ring_open : make.ring_stopped) / hz;
  if (voice.free) {
    ring *= 0.05f + 0.95f * sympathy * sympathy;
    if (sympathy <= 0.0f) ring = 0.12f;
  } else {
    // A string that was only touched has no hand to stop it, and the whole box behind it.
    if (Of::kIs.rings > 0.0f && !sustains() && stroke() != kShort) ring = kit::max(ring, (plucked ? 0.6f : 1.0f) * Of::kIs.rings * std::sqrt(220.0f / hz));
    if (voice.key < 0 && !voice.arm.on()) ring = kit::min(ring, Of::kIs.springs && sustains() ? 0.12f + 2.0f * ask_.pace : 9.0f);
    if (voice.key < 0 && !voice.arm.on()) ring = kit::min(ring, 0.2f + (Of::kIs.springs && !sustains() ? 7.0f : 3.2f) * ask_.release);
    // A plucked string cannot be fed: the finger that presses less lets it die.
    if (!voice.felt.pressed) {
      voice.held += (1.0f - voice.held) * follow;
    } else if (!bow_on) {
      voice.held += (0.12f + 1.1f * voice.felt.press - voice.held) * follow;
    }
    ring *= voice.held;
    if (voice.left && !voice.arm.on()) ring = kit::min(ring, 0.22f);
    if (voice.arm.chokes()) ring = kit::min(ring, 0.35f);
    if (voice.arm.lands()) ring = kit::min(ring, 0.1f);
    if (voice.arm.stopped()) ring = kit::min(ring, 0.25f);
  }
  // The hair lies in the way of the finest waves, the more the farther out it stands.
  const float shortness = std::log2(kit::max(hz / make.open_hz, 1.0f));
  float edge = (open ? make.edge_open : make.edge_stopped) * (1.0f - 0.45f * voice.light) *
               (Of::kIs.pads > 0.0f && !voice.free && !plucked ? std::exp2(-Of::kIs.pads * shortness) : 1.0f) *
               (bow_on ? std::exp2(1.6f * (knob - 0.4f)) : (plucked ? Of::kIs.pluck_edge : 1.0f));
  if (Of::kIs.rings > 0.0f && stroke() == kThrown && !voice.free) edge = make.edge_stopped * 1.4f * std::exp2(0.6f * shortness + 0.8f * (knob - 0.4f));
  if (std::fabs(hz - voice.designed_hz) > 0.004f * hz || std::fabs(ring - voice.designed_ring) > 0.02f * ring ||
      std::fabs(edge - voice.designed_edge) > 0.02f * edge) {
    voice.designed_hz = hz;
    voice.designed_ring = ring;
    voice.designed_edge = edge;
    voice.string.set_end(std::pow(10.0f, -3.0f / (hz * ring)), edge);
    voice.string.set_stiffness(hz);
  }
  const float trim = voice.string.bridge_lag() + bridge_.lag(hz, make.impedance) * inner_rate_;
  if (voice.hand.take_fall() && !voice.string.falling()) {
    if (voice.hand.fits()) {
      voice.string.refit(hz, voice.place, trim);
    } else {
      if (voice.level > 1.0e-5f) voice.string.fall(static_cast<int>(0.009f * inner_rate_));
      voice.string.jump_length(hz, voice.place, trim);
    }
  } else {
    voice.string.set_length(hz, voice.place, trim, clock_.period * times_);
  }

  // The bow.
  const int snaps = voice.string.take_snaps();
  const float t = voice.hand.travel();
  const float easing = voice.hand.travelling() ? 4.0f * t * (1.0f - t) * kit::min(1.0f, 0.3f + 0.1f * voice.hand.far()) : 0.0f;
  voice.arm.step(ask_, make.impedance, voice.place, 1.0f / hz, snaps, easing, dt_, hands_);
  voice.string.expect_snap(voice.arm.speed(), voice.place);
  if (voice.taken) {
    // What rings there still is let go of first.
    voice.comes = voice.level > 1.0e-3f ? kit::max(0.0f, voice.comes - dt_ * 400.0f) : 0.0f;
    if (voice.comes <= 0.0f) {
      voice.taken = false;
      voice.string.sets_out(voice.arm.speed(), hz);
      voice.speed = voice.arm.speed();
      voice.weight = voice.arm.weight();
      voice.bowed = 1.0f;  // the finger knows already what this bow takes off the pitch
    }
  } else if (voice.comes < 1.0f) {
    voice.comes = kit::min(1.0f, voice.comes + dt_ * 125.0f);
  }
  voice.speed_step = (voice.arm.speed() - voice.speed) * n;
  voice.weight_step = (voice.arm.weight() - voice.weight) * n;

  // The plucking finger.
  if (voice.arm.take_pluck()) {
    const float touch = kit::lerp(0.7f, strength, ask_.touch);
    const float soft = kit::clamp(std::log(ask_.attack / 0.02f) * 0.15f, 0.0f, 1.0f);
    const float slip = (Of::kIs.pluck_quick + Of::kIs.pluck_soft * soft * soft) * (1.45f - 0.7f * touch) + Of::kIs.pluck_lags / hz;
    voice.pull.aside = static_cast<int>(0.011f * inner_rate_);
    voice.pull.slip = static_cast<int>(slip * inner_rate_) + 1;
    voice.pull.left = voice.pull.aside + voice.pull.slip;
    voice.pull.force = voice.arm.alike() * ask_.among * Of::kIs.pluck * std::pow(10.0f, RightArm::reaches(Of::kIs, touch - 0.7f)) * std::sqrt(make.impedance);
  }

  // The ear: every few periods, while the bow is on.
  voice.ear.listen(meant, sample_rate());
  voice.ear_time += dt_;
  // After whole periods, or the other partials would tilt what it takes for the pitch.
  const float turns = kit::clamp(std::ceil(0.02f * meant), 2.0f, 5.0f);
  if (voice.ear_time + 0.5f * dt_ >= turns / meant) {
    float cents = 0.0f;
    if (voice.ear.judge(meant, voice.ear_time, &cents) && bow_on && !dragged && !voice.hand.travelling() &&
        std::fabs(cents) < 170.0f && voice.arm.slips() > 0.75f && voice.arm.slips() < 1.4f) {
      // Only a string that sings has a pitch to go by, and under a bow that keeps
      // turning the wave is thrown about.
      if (stroke() != kTremolo) voice.hand.mend(kit::clamp(cents, -25.0f, 25.0f), kit::min(0.45f, (6.0f + 9.5f * voice.arm.fresh()) * voice.ear_time));
    }
    voice.ear.settle();
    voice.ear_time = 0.0f;
  }

  // Into the body: a bow near the bridge moves it far more than one over the
  // fingerboard, and the player draws it less far. How hard the string hangs on
  // the bridge is what the others feel of it.
  // A fast bow is loud, and a player who draws fast all the time holds back a
  // little; a short stroke is meant to be heard as well as a long one.
  const float balance = plucked ? 1.0f
                                : std::pow(voice.place * 10.0f, 1.2f) * std::pow(ask_.speed * Of::kIs.draw_usual, -0.4f) *
                                      (stroke() == kShort ? (Of::kIs.springs ? 2.0f : 1.4f) : (stroke() == kThrown ? 1.15f : 1.0f));
  // Where the wood gives little of a note the player gives it more.
  // It is the note that is meant for which that is known, and not each place the
  // finger rolls or slides over on its way.
  const float goal = kit::clamp(voice.open_hz * std::exp2((voice.hand.goal() + voice.bend) * (1.0f / 12.0f)), lowest_hz_, Of::kIs.highest_hz);
  if (goal != voice.evened_for) {
    voice.evened_for = goal;
    voice.evened_to = kit::db_to_gain(-body_.learnt(goal)) / kit::max(body_.answer(goal), 1.0e-3f);
  }
  voice.evened += (voice.evened_to - voice.evened) * (voice.level < 1.0e-4f ? 1.0f : kit::min(1.0f, dt_ * (voice.arm.slurred() ? 110.0f : 35.0f)));
  const float evened = voice.evened;
  // An open string gives itself away: it is louder, and the bow goes easier on it.
  const float eased = (open ? 1.0f - 0.23f * voice.bowed : 1.0f) * (1.0f - 0.3f * voice.light);
  const float gain = balance * evened * eased * (plucked ? 1.0f : voice.arm.quiet()) / std::pow(make.impedance, Of::kIs.evens);
  voice.gain_step = (gain * voice.comes - voice.gain) * n;
  // Near the bridge the short end of the string is stiff and hands the box the
  // hair's own scratch; over the board, on a thick string or high up on it, the
  // corner that runs along the string is round and little of it is left.
  const float high_up = 12.0f * std::log2(kit::max(hz / make.open_hz, 1.0f));
  const float edges = voice.free ? 0.0f
                                 : (Of::kIs.turns_soft > 0.0f && knob < 0.4f ? 0.6f : 1.0f) * Of::kIs.plain_edge * (knob - 0.4f) + 8.0f * (ask_.press - 0.5f) + 6.0f * (voice.arm.opened() - 0.8f) - 4.0f * voice.arm.changing() - 14.0f * voice.light + make.tone -
                                       make.dull * kit::max(0.0f, high_up - 7.0f) - Of::kIs.rounds * kit::max(0.0f, std::log2(hz * 0.002f));
  const float sharp = kit::db_to_gain(kit::clamp(edges, -24.0f, Of::kIs.thins > 0.0f ? 16.0f : 12.0f)) - 1.0f;
  const float moving = std::fabs(voice.arm.speed()) * (voice.arm.weight() > 0.0f ? 1.0f : 0.0f);
  const float rasp = Of::kIs.rasp * grit_ * std::sqrt(moving) * (0.4f + 6.0f * moving) * voice.arm.scratch() * evened * grain_scale_ * std::sqrt(voice.arm.quiet()) * (1.0f + 0.8f * voice.light) *
                     (1.0f + 1.5f * kit::max(0.0f, knob - 0.5f)) * std::exp2(Of::kIs.rasp_climbs * std::log2(hz / Of::kIs.strings[0].open_hz));
  voice.rasp_step = (rasp - voice.rasp) * n * 0.5f;
  voice.settling = Of::kIs.rumble * rasp / kit::max(voice.arm.scratch(), 0.1f) * voice.arm.settling();
  voice.sharp_step = (sharp - voice.sharp) * n * (voice.arm.blends() ? 0.022f : 0.2f);
  voice.thin += ((plucked || voice.free ? 0.0f : Of::kIs.thins * kit::max(0.0f, knob - 0.6f) * 2.5f) - voice.thin) * 0.2f;
  const float hang = voice.free ? 2.2f * sympathy * (0.15f + 0.85f * sympathy) : 1.0f;
  voice.hang_step = (hang - voice.hang) * n * 0.05f;
  if (voice.hang < 1.0e-3f && hang == 0.0f) voice.hang_step = -voice.hang * n;
  voice.runs = !voice.free || sympathy > 0.0f || voice.level > kStill || voice.hang > 1.0e-6f;
}

template <class Of>
inline float Bowed<Of>::pulled(Pull& pull, float* flesh) {
  const int past = pull.aside + pull.slip - pull.left;
  --pull.left;
  if (past < pull.aside) {
    const float u = static_cast<float>(past) / static_cast<float>(pull.aside);
    *flesh = 2.5f * smooth_step(u * 4.0f) * (1.0f - u * u);
    return pull.force * smooth_step(u);
  }
  const float u = static_cast<float>(past - pull.aside + 1) / static_cast<float>(pull.slip);
  *flesh = 0.0f;
  return pull.force * (1.0f - smooth_step(u));
}

template <class Of>
inline void Bowed<Of>::process(int frames) {
  frames = begin_block(frames);
  if (!idle_.wake(live_)) {
    silence_output(frames);
    slept_ = true;
    return;
  }
  clear_input(frames);
  for (int i = 0; i < frames; ++i) {
    float inner[2] = {0.0f, 0.0f};
    if (live_) {
      if (clock_.tick()) control();
      ++now_;
      for (int k = 0; k < times_; ++k) {
        float pull = 0.0f, load = 0.0f, out = 0.0f;
        for (int v = 0; v < kStrings; ++v) {
          Voice& voice = voices_[v];
          if (!voice.runs) continue;
          const float z = Of::kIs.strings[v].impedance;
          const float wave = 2.0f * z * voice.string.arriving();
          pull += voice.hang * wave;
          load += voice.hang * voice.hang * z;
          voice.dull = flush_denormal(wave + (voice.dull - wave) * dull_a_[v]);
          out += voice.gain * voice.hang * (wave + voice.sharp * (wave - voice.dull) - voice.thin * voice.dull);
        }
        const float speed = bridge_.move(pull, load);
        const float grain = hair_.bipolar();
        float rasp = 0.0f, breath = 0.0f;
        rough_ += (grain - rough_) * rough_a_;
        const float hiss = rough_ * roughness_;
        for (int v = 0; v < kStrings; ++v) {
          Voice& voice = voices_[v];
          if (!voice.runs) continue;
          float push = 0.0f, flesh = 0.0f;
          if (voice.pull.left > 0) push = pulled(voice.pull, &flesh);
          voice.string.tick(speed * voice.hang, voice.speed, voice.weight, push, flesh, grain * voice.arm.scratch(), hiss * voice.speed);
          rasp += voice.rasp * (0.15f + 2.7f * voice.string.slides());
          breath += voice.settling;
        }
        // The hair goes by with a noise of its own, louder while the string slips.
        rumble_ += (grain - rumble_) * rumble_a_;
        scrape_ += (rasp * (grain + Of::kIs.rumble * rumble_) - scrape_) * scrape_a_;
        inner[k] = out + scrape_;
        if (Of::kIs.settles > 0.0f) {
          breath_ += (breath * rumble_ - breath_) * breath_a_;
          inner[k] += breath_;
        }
      }
      for (int v = 0; v < kStrings; ++v) {
        Voice& voice = voices_[v];
        voice.ear.take(voice.string.bridge_wave());
        voice.speed += voice.speed_step;
        voice.weight += voice.weight_step;
        voice.gain += voice.gain_step;
        voice.sharp += voice.sharp_step;
        voice.hang += voice.hang_step;
        voice.rasp += voice.rasp_step;
      }
    }
    float x = times_ == 2 ? half_.down(inner[0], inner[1]) : inner[0];
    const float mute_hz = mute_hz_.next();
    if (!mute_hz_.settled() || clock_.counter == 1) mute_.set(mute_hz, 0.72f, sample_rate());
    x = mute_.lowpass(x) * mute_gain_.next();
    float left, right;
    body_.process(box_.highpass(x), &left, &right);
    const float bare = bare_high_.process(bare_low_.lowpass(x)) * 0.5f;
    // Above the last of the resonances there is a little of hair and string themselves.
    const float hair = near_.highpass(x) * Of::kIs.near + top_.highpass(x) * Of::kIs.air;
    left += hair;
    right += hair;
    const float mix = body_mix_.next();
    left = bare + (left - bare) * mix;
    right = bare + (right - bare) * mix;
    float room_left, room_right;
    room_.process(left, right, &room_left, &room_right);
    const float wet = room_mix_.next();
    left += wet * room_left;
    right += wet * room_right;
    // A player listens: where all the strings swell together the arm gives way.
    const float a = std::fabs(left), b = std::fabs(right), most = a > b ? a : b;
    loud_ = flush_denormal(loud_ + (most - loud_) * (most > loud_ ? loud_up_ : loud_down_));
    const float ride = loud_ > Of::kIs.enough ? 0.1f + 0.9f * Of::kIs.enough / loud_ : 1.0f;
    const float volume = volume_.next() * Of::kIs.output * ride;
    out_left_[i] = kit::soft_clip(left * volume);
    out_right_[i] = kit::soft_clip(right * volume);
  }
  idle_.settle(output_peak(frames), frames);
}

// What the bow and the hands do, for the eye. First the newest note alone; then
// all four strings, from the low one up: how far each swings, how much of it
// sounds past the finger, and with how many newtons the bow lies on it; then
// where the bow stands, the wood, and the wave on the newest string.
template <class Of>
inline float Bowed<Of>::meter(int index) const {
  const Voice& voice = voices_[newest_];
  switch (index) {
    case 0: return voice.arm.hair();
    case 1: return voice.speed;
    case 2: return voice.weight;
    case 3: return static_cast<float>(newest_);
    case 4: return 1.0f - 1.0f / kit::max(voice.hz / Of::kIs.strings[newest_].open_hz, 1.0f);
    case 5: return voice.level;
    case 6: return voice.arm.slips();
    default: break;
  }
  index -= kNewest;
  if (index < 0) return 0.0f;
  if (index < 3 * kStrings) {
    const int v = index / 3;
    const Voice& one = voices_[v];
    if (index % 3 == 0) return one.runs && live_ ? one.seen : 0.0f;
    if (index % 3 == 1) return kit::min(1.0f, Of::kIs.strings[v].open_hz / kit::max(one.meant, 1.0f));
    return one.arm.on() ? one.weight : 0.0f;
  }
  index -= 3 * kStrings;
  if (index == 0) return voice.place;
  --index;
  // The low resonances one by one, and the crowd over them in two parts.
  if (index < kWoods) {
    const int low = kWoods - 2;
    if (index < low) return body_.swings(index, index == low - 1 ? Of::kIs.lows : index + 1);
    const int middle = Of::kIs.lows + 34;
    return index == low ? body_.swings(Of::kIs.lows, middle) : body_.swings(middle, Body::kModes);
  }
  index -= kWoods;
  return index < kShape && live_ && voice.runs ? voice.string.shape(index, kShape, voice.hz) : 0.0f;
}

}  // namespace bowed
}  // namespace livemix
