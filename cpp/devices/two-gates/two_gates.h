#pragma once

// Two Gates: two oscillators and two gates made of light, played as one
// instrument or as two players.
//
//        ┌──────────── bends back ───────────┐
//        ▼                                   │
//   second ──► bends, rings ──► first ──► folder ──► gate 1 ──┐
//      │                                                      ├──► springs ──► volume
//      └─────► folder ───────────────────────────► gate 2 ────┘
//                 ▲                                  ▲
//   keys ──► hand (which key has which oscillator)   │
//     └────► steps (pulse, row of five) ──► stroke ──► lamp ──► cell
//
// folder.h has the tone, gate.h the lamp, the cell and the circuit, hand.h the
// keys, oscillator.h one oscillator with its folder and gate.
//
// Bending. The second adds to the phase of the first (and with Bend Back the
// first to that of the second, one sample at twice the rate later). A sine
// that is bent this way is what a sine bent in frequency by the same wave is,
// but its phase is never integrated from the bend, so the pitch stays exact
// at any depth and a drone is after an hour where it was at its start. A slow
// second bends the speed itself, by up to half of it each way.
//
// How far a note may be bent and folded falls as it gets higher, by what fits
// under the top of the band (`fit`).
//
// Everything a control or a finger moves is looked at every 16 samples and
// goes in straight lines in between. The two oscillators, folders and gates
// run at twice the sample rate, the cell and the springs at the rate itself.

#include <cmath>
#include <cstdint>

#include "../../kit/kit.h"
#include "../../kit/steps.h"
#include "../../kit/tank.h"
#include "hand.h"
#include "oscillator.h"
#include "params.gen.h"

namespace livemix {

class TwoGates : public kit::DeviceBase<two_gates::kNumParams> {
 public:
  static constexpr int kVoices = 2;
  static constexpr int kRowSteps = 5;
  enum Second : int { kTogether = 0, kOwnKey, kFixed, kSlow };
  enum Play : int { kStruck = 0, kHeld, kPulse, kInRow };
  enum Meter : int { kLight1 = 0, kLight2, kFolds, kStep, kFolds2, kPitch1, kPitch2, kApart };

  void init(float sample_rate) {
    using namespace two_gates;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    kit::SineTable::init();
    table_.init();
    hand_.reset();
    player_.init(sr, 0x2A7E5u);
    chance_.seed(0x71C35u);
    touch_.seed(0x4D19Bu);
    tank_.init(sr, 0x5B21u);
    tank_.set_times(31.0f, 41.0f);
    tank_.set_decay(1.9f);
    tank_.set_dark(0.45f);
    for (int o = 0; o < 2; ++o) {
      Oscillator& osc = osc_[o];
      osc = Oscillator();
      osc.filter.init(2.0f * sr);
      // No two cells of a kind are alike: the second closes a little later.
      osc.cell_slow = o == 0 ? 1.0f : 1.09f;
      osc.pitch_drift.seed(0x3E11u + 977u * static_cast<uint32_t>(o));
      osc.fold_drift.seed(0x9C4Fu + 1553u * static_cast<uint32_t>(o));
      osc.pitch_drift.set_rate(o == 0 ? 0.19f : 0.27f, sr);
      osc.fold_drift.set_rate(o == 0 ? 0.11f : 0.08f, sr);
      osc.set_time(sr / kPeriod);
      osc.pitch.snap(std::log2(220.0f));
      half_[o].init();
      block_[o] = 0.0f;
    }
    kit::Smoother* const knobs[] = {&shape_, &fold_, &motion_, &index_, &back_, &ring_, &slow_, &memory_};
    for (kit::Smoother* s : knobs) s->set_time(kSmoothingSeconds, sr / kPeriod);
    kit::Smoother* const switches[] = {&capacitors_, &load_, &makeup_, &waves_[0], &waves_[1], &waves_[2], &between_};
    for (kit::Smoother* s : switches) s->set_time(0.015f, sr / kPeriod);
    volume_.set_time(kSmoothingSeconds, sr);
    spring_.set_time(kSmoothingSeconds, sr);
    summer_ = 1.0f - std::exp(-kit::kPi * kSummerHz / sr);
    wire_ = 1.0f - std::exp(-kit::kPi * kWireHz / sr);
    block_coeff_ = kit::kTwoPi * 14.0f / sr;
    heard_falls_ = std::exp(-1.0f / (0.08f * sr));
    running_ = false;
    ringing_out_ = 0;
    clock_.reset(kPeriod);
    idle_.reset(sr, 0.1f);
    for (int id = 0; id < kNumParams; ++id) apply(id);
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency == frequency)) return;
    frequency = kit::clamp(frequency, 8.0f, kit::min(12000.0f, 0.25f * sample_rate()));
    gain = gain == gain ? kit::clamp(gain, 0.0f, 1.0f) : 0.5f;
    hand_.press(note_id, frequency, gain, apart());
    player_.note_on(note_id, frequency, gain);
    lay_row();
    if (by_hand()) give_out(note_id);
  }

  void note_off(int note_id) {
    hand_.release(note_id, apart());
    player_.note_off(note_id);
    lay_row();
    if (by_hand()) give_out(-1, false);
    for (Osc& osc : osc_) {
      if (osc.id != note_id || hand_.find(note_id) != nullptr) continue;
      // The finger is gone: what it pressed fades as a stroke does.
      if (osc.pressing.value > 0.0f && osc.stroke > 0.0f) {
        osc.lamp.fall_from(kit::min(1.0f, osc.pressing.value / osc.stroke));
      }
      osc.pressing.set(0.0f, false);
      osc.pressed_light.snap(0.0f);
      if (play() == kHeld) osc.lamp.let_go();
    }
  }

  void note_finger(int note_id, int axis, float value) {
    if (axis < 0 || axis > 2 || !(value == value)) return;
    hand_.move(note_id, axis, value);
    const bool down = hand_.find(note_id) != nullptr;
    for (int o = 0; o < 2; ++o) {
      Osc& osc = osc_[o];
      // A key that is down can be pressed though its gate is dark: that opens it.
      const bool here = down && osc.id == note_id && osc.placed;
      if (osc.id != note_id || !(here || (running_ && osc.lit()))) continue;
      two_gates::Hand::set(osc.finger, axis, value);
      if (axis != 1) continue;
      const float leaning = weight(osc.finger.press);
      if (!down) {
        osc.pressing.value = leaning;
      } else if (leaning > 0.001f) {
        if (!running_) start();
        osc.pressing.set_target(leaning);
      }
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(running_ || player_.running() || !tank_.asleep())) {
      silence_output(frames);
      return;
    }
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      if (player_.tick()) take_steps(player_.event());
      float gate[2] = {0.0f, 0.0f};
      if (running_) {
        if (clock_.tick()) look();
        if (running_) sound(gate);
      }
      if (!running_ && ringing_out_ > 0) {
        // What the two filters down still hold.
        --ringing_out_;
        for (int o = 0; o < 2; ++o) gate[o] = settle(o, half_[o].down(0.0f, 0.0f));
        if (ringing_out_ == 0) block_[0] = block_[1] = 0.0f;
      }
      const float spring = spring_.next();
      const float volume = volume_.next();
      float first = 0.0f, second = 0.0f;
      const float send = (gate[0] + gate[1]) * spring;
      tank_.process(kit::clamp(send, -4.0f, 4.0f), &first, &second);
      first = kSpringTop * kit::fast_tanh(first * (1.0f / kSpringTop));
      second = kSpringTop * kit::fast_tanh(second * (1.0f / kSpringTop));
      const float left = kNear * gate[0] + kFar * gate[1] + 0.85f * first + 0.25f * second;
      const float right = kFar * gate[0] + kNear * gate[1] + 0.25f * first + 0.85f * second;
      out_left_[i] = kit::soft_clip(left * volume);
      out_right_[i] = kit::soft_clip(right * volume);
    }
    idle_.settle(output_peak(frames), frames);
  }

  float meter(int index) const {
    switch (index) {
      case kLight1:
        return running_ ? kit::min(1.0f, osc_[0].cell.n) : 0.0f;
      case kLight2:
        return running_ ? kit::min(1.0f, osc_[1].cell.n) : 0.0f;
      case kFolds:
        return running_ ? folds_now_[0] : 0.0f;
      case kStep:
        return player_.running() && play() == kInRow ? static_cast<float>(player_.step() + 1) : 0.0f;
      case kFolds2:
        return running_ ? folds_now_[1] : 0.0f;
      case kPitch1:
        return running_ ? hz_now_[0] : 0.0f;
      case kPitch2:
        return running_ ? hz_now_[1] : 0.0f;
      case kApart:
        return running_ && second() == kOwnKey && !osc_[1].shared ? 1.0f : 0.0f;
      default:
        return 0.0f;
    }
  }

 private:
  using Osc = two_gates::Oscillator;

  static constexpr float kLevel = 0.62f;       // of one gate, before Volume
  static constexpr float kNear = 0.80f, kFar = 0.60f;
  static constexpr float kSpringTop = 0.8f;
  static constexpr float kDeepest = 5.0f;      // radians at Bend 1
  static constexpr float kDeepestBack = 1.6f;  // and at Bend Back 1
  static constexpr float kMiddleC = 261.6256f;
  static constexpr int kDownTail = 64;
  static constexpr float kResting = 0.25f;     // the press of a finger that lies on a key it has struck
  // How much of Bend, and of Bend Back, is left between two notes that each
  // have a key. Their difference is no part of the chord and lies under it.
  static constexpr float kBetweenPlayers = 0.15f;

  // --- what is set -------------------------------------------------------------------------------

  int choice(int id) const { return static_cast<int>(param(id) + 0.5f); }
  int second() const { return choice(two_gates::kSecond); }
  int play() const { return choice(two_gates::kPlay); }
  // Two keys are two notes. In a row each step is one note for both.
  bool apart() const { return second() == kOwnKey && play() != kInRow; }
  bool by_hand() const { return play() == kStruck || play() == kHeld; }

  // What a finger's press is to the lamp. A held gate follows it from the
  // lightest touch. A struck one has had its stroke, and a hand that only lies
  // on the key does not light it again: it has to lean in.
  float weight(float press) const {
    if (play() == kHeld) return kit::max(0.0f, press);
    return kit::max(0.0f, (press - kResting) * (1.0f / (1.0f - kResting)));
  }

  void apply(int id) {
    using namespace two_gates;
    const bool glide = running_;
    switch (id) {
      case two_gates::kWave:
        for (int w = 0; w < 3; ++w) waves_[w].set(choice(id) == w ? 1.0f : 0.0f, glide);
        break;
      case kShape:
        shape_.set(param(id), glide);
        break;
      case kFold:
        fold_.set(param(id), glide);
        break;
      case kFoldMotion:
        motion_.set(param(id), glide);
        break;
      case two_gates::kSecond:
        if (shared_choice_ != apart()) {
          shared_choice_ = apart();
          hand_.share(apart());
          // The keys that are down are dealt out anew.
          if (running_ && by_hand()) give_out(-1, false);
        }
        aim_second(!glide);
        [[fallthrough]];
      case kBend:
      case kBack: {
        const bool slow = second() == kSlow;
        index_.set(slow ? 0.0f : kDeepest * std::pow(param(kBend), 1.6f), glide);
        slow_.set(slow ? 0.5f * param(kBend) * std::sqrt(param(kBend)) : 0.0f, glide);
        back_.set(slow ? 0.0f : kDeepestBack * param(kBack), glide);
        break;
      }
      case kTune2:
      case kLevel2:
        aim_second(!glide);
        break;
      case kRing:
        ring_.set(param(id), glide);
        break;
      case kGate: {
        const GateFilter::Setting to = GateFilter::setting(choice(id));
        capacitors_.set(std::log2(to.capacitors), glide);
        load_.set(to.load, glide);
        makeup_.set(to.makeup, glide);
        break;
      }
      case kMemory:
        memory_.set(param(id), glide);
        break;
      case two_gates::kPlay:
        player_.set_on(!by_hand());
        if (shared_choice_ != apart()) {
          shared_choice_ = apart();
          hand_.share(apart());
        }
        lay_row();
        // A row may have left an oscillator an octave off its key.
        if (running_ && by_hand()) give_out(-1, false);
        break;
      case kRow:
        lay_row();
        break;
      case kRate:
      case kSteps: {
        static constexpr float kABeat[6] = {0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f};
        player_.set_rate(param(kRate), kABeat[choice(kSteps)]);
        break;
      }
      case kChance:
        player_.set_chance(play() == kInRow ? 1.0f - 0.55f * param(kChance) : 1.0f);
        break;
      case kSpring:
        spring_.set(1.5f * param(id) * std::sqrt(param(id)), !still());
        break;
      case kVolume:
        volume_.set(kit::db_to_gain(param(id)), !still());
        break;
      default:
        break;  // Attack, Hold, Decay, Glide and Drift are read where they are used
    }
  }
  bool still() const { return !running_ && tank_.asleep(); }

  // --- the row -----------------------------------------------------------------------------------

  // Five steps of each row, twice: through the keys of a chord, and for one
  // key alone, where a step to the next key is an octave.
  void lay_row() {
    using R = kit::RowStep;
    static constexpr R kRows[6][2][kRowSteps] = {
        // Climb
        {{{R::kPlay, 0, 1.0f}, {R::kPlay, 1, 0.2f}, {R::kPlay, 2, 0.4f}, {R::kPlay, 3, 0.2f}, {R::kPlay, 4, 0.6f}},
         {{R::kPlay, 0, 1.0f}, {R::kPlay, 0, 0.2f}, {R::kPlay, 1, 0.6f}, {R::kPlay, 1, 0.2f}, {R::kPlay, 2, 0.5f}}},
        // Hand drum
        {{{R::kPlay, 0, 1.0f}, {R::kRest}, {R::kPlay, 1, 0.0f}, {R::kPlay, 1, 0.8f}, {R::kRest}},
         {{R::kPlay, 0, 1.0f}, {R::kRest}, {R::kPlay, 0, 0.0f}, {R::kPlay, 1, 0.8f}, {R::kRest}}},
        // Gallop
        {{{R::kPlay, 0, 1.0f}, {R::kHold}, {R::kPlay, 2, 0.3f}, {R::kPlay, 0, 0.1f}, {R::kPlay, 0, 0.5f}},
         {{R::kPlay, 0, 1.0f}, {R::kHold}, {R::kPlay, 1, 0.3f}, {R::kPlay, 0, 0.1f}, {R::kPlay, 0, 0.5f}}},
        // Slide
        {{{R::kPlay, 0, 1.0f}, {R::kSlide, 2}, {R::kSlide, 1}, {R::kSlide, 3}, {R::kHold}},
         {{R::kPlay, 0, 1.0f}, {R::kHold}, {R::kSlide, 1}, {R::kHold}, {R::kSlide, 0}}},
        // Fall
        {{{R::kPlay, 5, 1.0f}, {R::kPlay, 3, 0.5f}, {R::kPlay, 1, 0.3f}, {R::kHold}, {R::kHold}},
         {{R::kPlay, 2, 1.0f}, {R::kPlay, 1, 0.5f}, {R::kPlay, 0, 0.3f}, {R::kHold}, {R::kHold}}},
        // Wander
        {{{R::kPlay, 0, 0.6f}, {R::kPlay, 0, 0.0f, 0.6f}, {R::kRest}, {R::kPlay, 0, 1.0f, 0.8f}, {R::kPlay, 0, 0.2f, 0.7f}},
         {{R::kPlay, 0, 0.6f}, {R::kPlay, 0, 0.0f, 0.6f}, {R::kRest}, {R::kPlay, 0, 1.0f, 0.8f}, {R::kPlay, 0, 0.2f, 0.7f}}}};
    if (play() != kInRow) {
      player_.set_row(nullptr, 0);
      player_.set_order(kit::kTogether);
      player_.set_octaves(1);
      player_.set_chance(1.0f);
      return;
    }
    const int row = choice(two_gates::kRow);
    player_.set_row(kRows[row][hand_.held() == 1 ? 1 : 0], kRowSteps);
    player_.set_order(row == kWander ? kit::kByChance : kit::kLowest);
    player_.set_octaves(row == kWander ? 2 : 1);
    player_.set_chance(1.0f - 0.55f * param(two_gates::kChance));
  }
  static constexpr int kWander = 5;

  void take_steps(const kit::StepEvent& e) {
    if (e.ons == 0) return;  // a gate of light is not shut by a key: it goes out by itself
    if (play() == kPulse) {
      give_out(-1);
      const two_gates::Draw draw = drawn();
      for (int o = 0; o < 2; ++o) {
        const two_gates::Key* key = hand_.of(o);
        for (int k = 0; key != nullptr && k < e.ons; ++k) {
          if (e.on[k].id == key->id) strike(o, 0.0f, draw);
        }
      }
      return;
    }
    two_gates::Key key;
    key.id = e.on[0].id;
    key.hz = kit::min(e.on[0].frequency, kit::min(12000.0f, 0.25f * sample_rate()));
    key.gain = e.on[0].gain * (0.62f + 0.38f * e.accent);
    if (const two_gates::Key* held = hand_.find(key.id)) key.finger = held->finger;
    const bool slides = e.slides() > 0;
    const two_gates::Draw draw = slides ? two_gates::Draw() : drawn();
    for (int o = 0; o < 2; ++o) {
      place(o, key, o == 1, slides, false);
      if (!slides) strike(o, e.accent, draw);
    }
  }

  // --- the hand ----------------------------------------------------------------------------------

  // Gives each oscillator the key the hand has for it, and strikes the gate
  // of whichever has `struck`. A note that changes over to the other
  // oscillator takes its lamp along.
  void give_out(int struck, bool strikes = true) {
    const two_gates::Lamp lamps[2] = {osc_[0].lamp, osc_[1].lamp};
    const float strokes[2] = {osc_[0].stroke, osc_[1].stroke};
    const int had[2] = {osc_[0].id, osc_[1].id};
    const bool shared = hand_.shared();
    bool hit[2] = {false, false};
    for (int o = 0; o < 2; ++o) {
      const two_gates::Key* key = hand_.of(o);
      if (key == nullptr) continue;
      hit[o] = strikes && key->id == struck;
      if (running_ && !hit[o] && had[o] != key->id && had[1 - o] == key->id) {
        osc_[o].lamp = lamps[1 - o];
        osc_[o].stroke = strokes[1 - o];
      }
      // A gate that was struck rings on the note it was struck on. A key that
      // only comes back to an oscillator, another one let go, does not move it.
      if (play() == kStruck && !hit[o] && had[o] != key->id && had[1 - o] != key->id) continue;
      place(o, *key, o == 1 && shared, false, hit[o]);
    }
    if (!hit[0] && !hit[1]) return;
    const two_gates::Draw draw = drawn();
    for (int o = 0; o < 2; ++o) {
      if (hit[o]) strike(o, 0.0f, draw);
    }
  }

  // An oscillator goes to a key's note.
  void place(int o, const two_gates::Key& key, bool shared, bool slides, bool anew) {
    Osc& osc = osc_[o];
    const bool another = osc.id != key.id;
    osc.id = key.id;
    osc.placed = true;
    osc.shared = shared;
    osc.finger = key.finger;
    const float from = osc.key_octave;
    osc.key_octave = std::log2(key.hz);
    osc.touch.set(key.gain, running_);
    // The bend of the last finger is not this one's, though the id may be.
    if (another || anew) osc.bend.snap(key.finger.bend * (1.0f / 12.0f));
    if (o == 1 && second() >= kFixed) {
      aim_second(!running_);
      return;
    }
    float glide = kit::max(param(two_gates::kGlide), slides ? 0.03f : 0.0f);
    if (another && play() == kHeld && !apart() && hand_.held() > 1 && running_ && osc.lit()) {
      // A held line goes from key to key as a hand does: a far key takes longer
      // than a near one, down is quicker than up, and no two ways are the same.
      const float way = 12.0f * (osc.key_octave - from);
      const float takes = (way > 0.0f ? 1.15f : 0.85f) * (0.024f + 0.0045f * kit::min(24.0f, std::fabs(way)));
      glide = kit::max(glide, takes * std::exp2(0.6f * touch_.bipolar()));
    }
    osc.pitch.set_time(running_ && osc.lit() ? 0.25f * glide : 0.0f, sample_rate() / two_gates::kPeriod);
    osc.pitch.set_target(osc.key_octave);
    if (o == 1) aim_second(!running_);
  }

  // Where the second stands against the first, and how loud.
  void aim_second(bool now) {
    using namespace two_gates;
    Osc& osc = osc_[1];
    const float tune = param(kTune2);
    const int kind = second();
    between_.set(kind == kOwnKey && !osc.shared ? kBetweenPlayers : 1.0f, !now);
    if (kind >= kFixed) {
      osc.pitch.set_time(0.004f, sample_rate() / kPeriod);
      osc.pitch.set(std::log2(kind == kSlow ? 2.0f : kMiddleC), !now);
      osc.offset.set(tune * (kind == kSlow ? 1.0f / 8.0f : 1.0f / 12.0f), !now);
      osc.loud.set(kind == kSlow ? 0.0f : param(kLevel2), !now);
      fixed_ = true;
      return;
    }
    if (fixed_) osc.pitch.set(osc.key_octave, !now);
    fixed_ = false;
    osc.offset.set(osc.shared ? tune * (1.0f / 12.0f) : 0.0f, !now);
    osc.loud.set(osc.shared ? param(kLevel2) : 1.0f, !now);
  }

  // Three draws for every stroke whatever Chance says, so that turning it
  // moves the strokes and does not deal them anew.
  two_gates::Draw drawn() {
    const float amount = param(two_gates::kChance);
    two_gates::Draw draw;
    draw.fold = amount * chance_.bipolar();
    draw.light = amount * chance_.bipolar();
    draw.length = amount * chance_.bipolar();
    return draw;
  }

  void strike(int o, float accent, const two_gates::Draw& draw) {
    if (!running_) start();
    Osc& osc = osc_[o];
    osc.draw = draw;
    osc.accent = accent;
    osc.stroke = kit::clamp((0.28f + 0.72f * osc.touch.target) * std::exp2(0.9f * draw.light), 0.05f, 1.2f);
    osc.lamp.strike();
    if (play() == kHeld) osc.leans = 0.7f * (1.35f - 0.6f * osc.touch.target) * std::exp2(0.6f * touch_.bipolar());
  }

  // Out of the dark: the waves begin where they always begin, and whatever
  // was set in the silence is simply there.
  void start() {
    using namespace two_gates;
    if (still()) {
      volume_.snap(volume_.target);
      spring_.snap(spring_.target);
    }
    for (Osc& osc : osc_) osc.rest();
    kit::Smoother* const all[] = {&shape_, &fold_, &motion_, &index_, &back_, &ring_, &slow_, &memory_,
                                  &capacitors_, &load_, &makeup_, &waves_[0], &waves_[1], &waves_[2], &between_};
    for (kit::Smoother* s : all) s->snap(s->target);
    last_first_ = 0.0f;
    clock_.reset(kPeriod);
    running_ = true;
  }

  // --- every 16 samples --------------------------------------------------------------------------

  void look() {
    using namespace two_gates;
    if (!osc_[0].lit() && !osc_[1].lit()) {
      running_ = false;
      ringing_out_ = kDownTail;
      return;
    }
    const bool fresh = osc_[0].fresh;
    const float shape = shape_.next(), fold = fold_.next(), motion = motion_.next();
    const float between = between_.next();
    // Under the first one's key the second is the plainer of the two; on its own it is a whole voice.
    const float alone = (1.0f - between) * (1.0f / (1.0f - kBetweenPlayers));
    const float deep = between * index_.next(), deep_back = between * back_.next(), ring = ring_.next(), slow = slow_.next();
    const float memory = memory_.next();
    set(capacitors_line_, std::exp2(capacitors_.next()), fresh);
    set(load_line_, load_.next(), fresh);
    set(makeup_line_, makeup_.next(), fresh);
    const float wave[3] = {waves_[0].next(), waves_[1].next(), waves_[2].next()};
    const float drift = param(kDrift);

    double hz[2];
    for (int o = 0; o < 2; ++o) {
      Osc& osc = osc_[o];
      osc.finger_to(hand_.find(osc.id) != nullptr, weight(osc.finger.press), play() == kHeld);
      if (osc.fresh) osc.snap_all();
      const float cents = kDriftCents * drift * osc.pitch_drift.next(kPeriod);
      const double octave = static_cast<double>(osc.pitch.next()) + osc.offset.next();
      const float bent = osc.bend.next();
      const bool own = o == 0 || second() < kFixed;
      hz[o] = kit::clamp(static_cast<float>(std::exp2(octave + (own ? bent : 0.0f) + cents / 1200.0)), 0.05f,
                         0.3f * sample_rate());
    }
    // What fits under the top of the band.
    const float first = static_cast<float>(hz[0]), other = static_cast<float>(hz[1]);
    const float index = kit::min(deep, kit::max(0.0f, (kTopHz - first) / other - 1.0f));
    const float index_back = kit::min(deep_back, kit::max(0.0f, (kTopHz - other) / first - 1.0f));
    const float swing[2] = {1.0f + 0.8f * index * other / first, 1.0f + 0.8f * index_back * first / other};

    set(bend_line_, index * (1.0f / kit::kTwoPi), fresh);
    set(back_line_, index_back * (1.0f / kit::kTwoPi), fresh);
    set(ring_line_, ring, fresh);
    set(slow_line_, slow, fresh);

    for (int o = 0; o < 2; ++o) {
      Osc& osc = osc_[o];
      const bool now = osc.fresh;
      const float sr = sample_rate();
      set(osc.turn, static_cast<float>(hz[o] / (2.0 * sample_rate())), now);

      const float lamp = osc.lamp.level() * osc.stroke;
      const float pressing = osc.pressing.next(), pressed = osc.pressed.next();
      const float voltage = kit::min(1.0f, kit::max(lamp, pressing));
      const float touch = osc.touch.next();
      const float stroke_felt = play() == kHeld ? touch * osc.lamp.level() : touch;
      const float felt = touch + (kit::max(stroke_felt, pressing) - touch) * pressed;
      osc.lean(kPeriod / sr);
      const float lean = osc.lean_now * (1.0f - pressed);
      const float loud = kLevel * (0.34f + 0.66f * felt) * std::exp2(kLeanLoud * lean) * (o == 0 ? 1.0f : osc.loud.next());

      float folds = fold * (0.51f + 0.70f * felt + kLeanFold * lean) + motion * voltage + 0.45f * osc.draw.fold + 0.8f * (osc.slide.next() - 0.5f) +
                    kFoldDrift * drift * osc.fold_drift.next(kPeriod);
      folds = kit::clamp(folds * (o == 0 ? 1.0f : 0.75f + 0.25f * alone), 0.0f, 1.0f);
      folds_now_[o] = folds;
      hz_now_[o] = static_cast<float>(hz[o]);
      const float most = kFoldHz / (static_cast<float>(hz[o]) * swing[o]);
      const float drive = kit::max(FoldTable::kRestDrive,
                                   kit::min(most, FoldTable::kRestDrive + (FoldTable::kFullDrive - FoldTable::kRestDrive) *
                                                                              std::pow(folds, 1.4f)));
      float offset, note, gain;
      table_.levels(drive, &offset, &note, &gain);
      const float share = shape * (o == 0 ? 1.0f : 0.5f + 0.5f * alone);
      set(osc.drive, drive, now);
      set(osc.bias, FoldTable::bias_of(drive), now);
      set(osc.offset_out, offset, now);
      set(osc.note, note, now);
      set(osc.level, gain, now);
      set(osc.over, gain * FoldTable::overtones_of(drive), now);
      set(osc.folded, loud * (1.0f - share), now);
      const float waves = loud * share;
      if ((wave[1] > 0.0f || wave[2] > 0.0f) && waves > 0.0f) {
        const float at = static_cast<float>(hz[o]) * swing[o];
        if (kit::max(at, osc.edge_hz) > 1.005f * kit::min(at, osc.edge_hz)) {
          osc.edge_hz = at;
          osc.edges.set(edge_of(at));
        }
      }
      set(osc.edge, edge_of(kit::max(1.0f, osc.edge_hz)), now);
      set(osc.pulse_offset, osc.edges.offset, now);
      set(osc.triangle, waves * wave[0] * 1.15f, now);
      set(osc.square, waves * wave[1] * osc.edges.square_gain, now);
      set(osc.pulse, waves * wave[2] * osc.edges.pulse_gain, now);

      // The lamp.
      osc.times.rise = 1.0f / (param(kAttack) * sr);
      osc.times.stay = static_cast<int>(param(kHold) * sr);
      osc.times.fall = kit::min(1.0f, kFallShare / (param(kDecay) * std::exp2(1.6f * osc.draw.length) * sr));
      osc.times.settle = 1.0f / (0.06f * sr);
      osc.times.kept = Lamp::kKept * (1.0f + 0.25f * lean) * (1.0f - pressed);
      const Key* key = hand_.of(o);
      osc.lamp.keep(play() == kHeld && key != nullptr && key->id == osc.id);
      set(osc.struck_light, osc.stroke, now);
      set(osc.pressed_light, pressing, now);
      if (key == nullptr || key->id != osc.id) {
        if (hand_.find(osc.id) == nullptr) osc.pressing.snap(settle_to_zero(pressing * (1.0f - kPeriod * osc.times.fall)));
      }
      osc.summer = summer_;
      osc.wire = wire_;
      osc.rates.set(memory, osc.cell_slow, sr);
      osc.fresh = false;
    }
  }
  static void set(two_gates::Line& line, float value, bool now) {
    if (now) {
      line.snap(value);
    } else {
      line.aim(value);
    }
  }

  // --- each sample -------------------------------------------------------------------------------

  void sound(float* gate) {
    using namespace two_gates;
    Osc& first = osc_[0];
    Osc& second = osc_[1];
    float light[2], step[2];
    for (int o = 0; o < 2; ++o) {
      Osc& osc = osc_[o];
      const float n = osc.shine();
      step[o] = 0.5f * (n - osc.light_before);
      light[o] = osc.light_before;
      osc.light_before = n;
      Line* const lines[] = {&osc.turn, &osc.drive, &osc.bias, &osc.offset_out, &osc.note, &osc.level, &osc.over, &osc.folded,
                             &osc.triangle, &osc.square, &osc.pulse, &osc.edge, &osc.pulse_offset};
      for (Line* line : lines) line->next();
    }
    const float bend = bend_line_.next(), back = back_line_.next();
    const float ring = ring_line_.next(), slow = slow_line_.next();
    const GateFilter::Setting setting = {capacitors_line_.next(), load_line_.next(), makeup_line_.next()};
    float out[2][2];
    for (int s = 0; s < 2; ++s) {
      light[0] += step[0];
      light[1] += step[1];
      float other = 0.0f, sine = 0.0f;
      const float y2 = second.wave(table_, back * last_first_, &other);
      const float y1 = first.wave(table_, bend * other, &sine);
      last_first_ = sine;
      first.turn_by(static_cast<double>(first.turn.value) * (1.0f + slow * other));
      second.turn_by(second.turn.value);
      out[0][s] = first.filter.process(y1 * (1.0f - ring + 1.35f * ring * other), light[0], setting);
      out[1][s] = second.filter.process(y2, light[1], setting);
    }
    for (int o = 0; o < 2; ++o) {
      gate[o] = settle(o, half_[o].down(out[o][0], out[o][1]));
      osc_[o].heard = kit::max(std::fabs(gate[o]), osc_[o].heard * heard_falls_);
    }
  }

  // Takes off what little offset the folds leave when they are bent.
  float settle(int o, float x) {
    block_[o] = flush_denormal(block_[o] + block_coeff_ * (x - block_[o]));
    return x - block_[o];
  }

  static constexpr float kTopHz = 12000.0f;     // where the widest line of a bent sine may lie
  static constexpr float kFoldHz = 8000.0f;     // the hardest drive for a note, times its pitch
  static constexpr float kSummerHz = 2600.0f;  // the overtones of the folds go through these two low-passes
  static constexpr float kWireHz = 7000.0f;
  static constexpr float kDriftCents = 9.0f;
  static constexpr float kFoldDrift = 0.10f;
  static constexpr float kLeanLoud = 0.95f;     // octaves of level, as far as a held key is leant on: 5.7 dB
  static constexpr float kLeanFold = 0.35f;
  static constexpr float kFallShare = 8.0f;     // time constants of the lamp in one Decay

  two_gates::FoldTable table_;
  two_gates::Hand hand_;
  Osc osc_[2];
  kit::StepPlayer<two_gates::Hand::kMaxKeys> player_;
  kit::SpringTank tank_;
  kit::Halfband2x half_[2];
  kit::Rng chance_;  // what Chance draws
  kit::Rng touch_;   // and how a hand never does the same thing twice, while keys are held
  kit::Smoother shape_, fold_, motion_, index_, back_, ring_, slow_, memory_;
  kit::Smoother between_;  // 1 while the two share a key, kBetweenPlayers while each has its own
  kit::Smoother capacitors_, load_, makeup_, waves_[3];
  kit::Smoother volume_, spring_;
  two_gates::Line bend_line_, back_line_, ring_line_, slow_line_, capacitors_line_, load_line_, makeup_line_;
  kit::ControlClock clock_;
  kit::IdleGate idle_;
  float block_[2] = {0.0f, 0.0f};
  float block_coeff_ = 0.0f;
  float summer_ = 1.0f, wire_ = 1.0f;
  float heard_falls_ = 0.0f;
  float last_first_ = 0.0f;
  float folds_now_[2] = {0.0f, 0.0f};  // what a display reads: how far each is folded,
  float hz_now_[2] = {0.0f, 0.0f};     // and the pitch it has
  int ringing_out_ = 0;
  bool running_ = false;
  bool fixed_ = false;
  bool shared_choice_ = true;
};

}  // namespace livemix
