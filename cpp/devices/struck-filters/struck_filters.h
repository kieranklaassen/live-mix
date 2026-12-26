#pragma once

// Struck Filters: drums made of filters that nearly sing, hit by a pulse.
//
//   key ──────────────┐             ┌► filter 1 ┐
//   Row ─► stroke ─► pulse, breath ─┤    ▲▼     ├─► bent stage ─► Spread ─► out
//             │                     └► filter 2 ┘
//             └► a capacitor ─► Bend ─► the tuning of both
//
// - A filter with next to no damping answers a pulse by ringing at its own
//   pitch, and that ring is the drum. Pitch and ring are set by placing the
//   filter's pole exactly, so a drum is in tune however short it rings. The
//   pair of filters and what bends in them is in filter_pair.h.
// - Ring is the time a drum at 65 Hz takes to fall 60 dB. Others ring by
//   (65 / f) to the power 0.6: between a filter of one sharpness (1) and one
//   of one time (0), about where skins of growing size lie.
// - A stroke is a pulse of 12 ms (felt) down to 0.15 ms (a tick), never
//   longer than nine tenths of the drum's own period, since a longer push
//   cancels itself. What of it the first filter keeps is added up when it is
//   struck, and the pulse made as high as it has to be for the ring to come
//   out even over the keys. What a felt cannot wake in the second filter
//   stays asleep.
// - The same pulse charges a capacitor that runs empty over Bend Time and
//   holds the tuning up meanwhile. A harder stroke charges it further, and so
//   starts higher; a tick charges it at once, a felt over its whole push, so
//   that its pitch swells before it falls.
// - One filter to a pitch. A drum struck again before it is silent is the
//   same drum, with the new pulse on top of what still rings; only a key
//   that is held keeps its drum from another key of the same pitch.
// - A finger: its bend retunes both filters. Its press gives them back what
//   they lose, so that a pressed drum goes on singing, as strongly as it is
//   pressed, until the key is let go. Its place on the key goes from the
//   middle of a skin (front) to the rim (back): Shake and the second filter.
// - No two strokes are alike. Each falls on a place of its own on the skin,
//   with a force, a click, a pitch and a ring of its own, as far as Drift lets
//   it, and the hand of the row comes a few milliseconds late by chance.
// - The row is kit::StepPlayer. As a kit, the lowest held key is the first
//   drum of the row and the ones above it are the others: a hand drum, metal,
//   wood and a drop, octaves over their keys (rows.h).
//
// Eight drums at twice the rate, controls every sixth of a millisecond on a
// clock that starts with the first stroke after silence.

#include "../../kit/kit.h"
#include "../../kit/steps.h"
#include "filter_pair.h"
#include "params.gen.h"
#include "rows.h"

namespace livemix {

class StruckFilters : public kit::DeviceBase<struck_filters::kNumParams> {
 public:
  static constexpr int kVoices = 8;
  static_assert(kVoices == struck_filters_bank::kDrums, "the filters are made for as many drums");
  static constexpr int kFingers = 16;
  enum Play : int { kByHand = 0, kTogether, kAsKit, kUpward, kByChance };
  enum Meter : int { kMeterFirst = 0, kMeterSecond, kMeterPitch, kMeterStep, kMeterDrums };
  // What each of the eight drums tells the display, in this order.
  enum DrumMeter : int { kDrumRest = 0, kDrumSwing, kDrumOff, kDrumPart, kDrumMeters };

  void init(float sample_rate) {
    using namespace struck_filters;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    const float sr = this->sample_rate();
    rate2_ = 2.0f * sr;
    kit::SineTable::init();
    period_ = kit::clamp_int(static_cast<int>(sr / 6000.0f + 0.5f), 2, 64);
    tick_seconds_ = static_cast<float>(period_) / sr;
    ease_ = 1.0f - std::exp(-tick_seconds_ / kSmoothingSeconds);
    knob_ease_ = 1.0f - std::exp(-tick_seconds_ / (0.5f * kSmoothingSeconds));
    let_go_ease_ = 1.0f - std::exp(-tick_seconds_ / 0.004f);
    hush_ticks_ = static_cast<int>(kHushSeconds / tick_seconds_) + 1;
    bank_.air_coeff = 1.0f - std::exp(-kit::kTwoPi * kit::min(kAirHz, 0.4f * rate2_) / rate2_);
    bank_.dull_coeff = 1.0f - std::exp(-kit::kTwoPi * kDullHz / rate2_);
    bank_.couple_coeff = 1.0f - std::exp(-kit::kTwoPi * kCoupleHz / rate2_);
    bank_.deep_coeff = 1.0f - std::exp(-kit::kTwoPi * kDeepHz / rate2_);
    bank_.bent_coeff = 1.0f - std::exp(-kit::kTwoPi * kBentHz / rate2_);
    sag_in_ = 1.0f - std::exp(-tick_seconds_ / 0.008f);
    sag_out_ = 1.0f - std::exp(-tick_seconds_ / 0.15f);
    bank_.let_down = std::exp(-1.0f / (0.0002f * rate2_));
    air_level_ = 1.0f / kit::max(0.2f, std::sqrt(48000.0f / sr));
    for (int d = 0; d < kVoices; ++d) {
      drums_[d] = Drum();
      bank_.clear(d);
    }
    for (Finger& finger : fingers_) finger = Finger();
    draw_.seed(0x57A1CEEDu);
    steps_.init(sr, 0x0DD5EED5u);
    steps_.set_gate(kStepGate);
    for (Late& late : late_) late = Late();
    waiting_strokes_ = 0;
    down_[0].init();
    down_[1].init();
    for (kit::DcBlocker& block : block_) {
      block.set_cutoff(kBlockHz, sr);
      block.reset();
    }
    volume_.set_time(0.5f * kSmoothingSeconds, sr);
    volume_ease_ = 1.0f - kit::time_to_coeff(0.5f * kSmoothingSeconds, sr);
    for (int id = 0; id < kNumParams; ++id) apply(id);
    settle_knobs();
    start_clock();
    stamp_ = 0;
    last_ = 0;
    sounding_ = 0;
    idle_.reset(sr, 0.15f);
    asleep_ = true;
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void note_on(int note_id, float frequency, float gain) {
    if (!(frequency > 0.0f) || !(frequency < 1.0e6f)) return;
    if (!(gain == gain)) gain = 0.5f;
    gain = kit::clamp(gain, 0.0f, 1.0f);
    // Out of silence everything starts from the same place: the clock, the
    // slow wandering, and the knobs where they stand.
    if (sounding() == 0 && !steps_.running()) {
      settle_knobs();
      start_clock();
    }
    steps_.note_on(note_id, frequency, gain);
    // A finger that comes down is at rest on its key.
    Finger& finger = finger_of(note_id, true);
    finger = Finger();
    finger.id = note_id;
    finger.stamp = ++stamp_;
    if (play_ == kByHand) strike({note_id, frequency, gain}, Finger());
  }

  void note_off(int note_id) {
    steps_.note_off(note_id);
    // A stroke of the row that is still on its way falls with its key.
    for (Late& late : late_) {
      if (late.left > 0 && late.stroke.id == note_id) drop(&late);
    }
    if (Finger& finger = finger_of(note_id, false); finger.id == note_id) finger = Finger();
    let_go(note_id);
  }

  void note_finger(int note_id, int axis, float value) {
    if (!(value == value) || axis < 0 || axis > 2) return;
    value = axis == 0 ? kit::clamp(value, -48.0f, 48.0f) : kit::clamp(value, 0.0f, 1.0f);
    if (axis == 2) value = 2.0f * value - 1.0f;
    // Kept with the key too: when the row strikes, the finger is still there.
    Finger& finger = finger_of(note_id, false);
    if (finger.id == note_id) finger.at[axis] = value;
    for (int d = 0; d < kVoices; ++d) {
      Drum& drum = drums_[d];
      if (!drum.active || drum.id != note_id) continue;
      if (axis == 0) drum.bend_to = value;
      if (axis == 1) drum.press_to = value;
      if (axis == 2) drum.slide_to = value;
    }
  }

  float meter(int index) const {
    const Drum& drum = drums_[last_];
    switch (index) {
      case kMeterFirst:
        return drum.active ? bank_.swing1(last_) : 0.0f;
      case kMeterSecond:
        return drum.active ? bank_.swing2(last_) : 0.0f;
      case kMeterPitch:
        return drum.active ? drum.charge * knob_[struck_filters::kBend] + drum.bend : 0.0f;
      case kMeterStep:
        return steps_.running() ? static_cast<float>(steps_.step()) : -1.0f;
      default:
        return drum_meter((index - kMeterDrums) / kDrumMeters, (index - kMeterDrums) % kDrumMeters);
    }
  }

  void process(int frames) {
    frames = begin_block(frames);
    if (!idle_.wake(sounding() > 0 || steps_.running())) {
      silence_output(frames);
      if (!asleep_) {
        down_[0].reset();
        down_[1].reset();
        block_[0].reset();
        block_[1].reset();
        asleep_ = true;
      }
      return;
    }
    asleep_ = false;
    clear_input(frames);
    for (int i = 0; i < frames; ++i) {
      if (steps_.tick()) play_step(steps_.event());
      if (waiting_strokes_ > 0) play_late();
      if (until_tick_ == 0) {
        tick();
        until_tick_ = period_;
      }
      --until_tick_;
      float first[2] = {0.0f, 0.0f}, then[2] = {0.0f, 0.0f};
      if (sounding_ > 0) {
        bank_.move();
        bank_.run(&first[0], &first[1]);
        bank_.run(&then[0], &then[1]);
      }
      volume_after_ += volume_ease_ * (volume_.next() - volume_after_);
      const float volume = volume_after_;
      out_left_[i] = kit::soft_clip(volume * block_[0].process(down_[0].down(first[0], then[0])));
      out_right_[i] = kit::soft_clip(volume * block_[1].process(down_[1].down(first[1], then[1])));
    }
    idle_.settle(output_peak(frames), frames);
  }

 private:
  struct Stroke {
    int id = -1;
    float frequency = 0.0f;
    float gain = 0.0f;
    float accent = -1.0f;  // of the row, 0..1; below zero a hand's own
    float place = 0.0f;    // where on the skin the row struck it, -1 the middle .. 1 the rim
    int part = 0;          // in a kit: which of its drums this is (rows.h)
  };

  // A stroke of the row that a hand brings a few milliseconds late.
  struct Late {
    int left = 0;  // samples until it lands; none is no stroke
    Stroke stroke;
  };

  // Where a finger is: how far it bends, how hard it presses, and its place
  // on the key from -1, the front, to 1.
  struct Finger {
    int id = -1;
    uint32_t stamp = 0;
    float at[3] = {0.0f, 0.0f, 0.0f};
  };

  struct Drum {
    bool active = false;
    bool down = false;     // its key, or its step, is held
    bool waiting = false;  // a stroke waits until what rang here is hushed
    int id = -1;
    int wait_ticks = 0;
    uint32_t stamp = 0;
    Stroke next;
    float key = 0.0f;        // the frequency the key gave
    float charge = 0.0f;     // of the bend's capacitor
    float supply = 0.0f;     // what this stroke charges it to
    float given = 1.0f;      // how much of that it has had, 0..1
    float breath = 0.0f;     // level of the noise
    float let_go = 0.0f;     // 0 held .. 1 the hand is on the skin
    float cents = 0.0f;      // what is by chance in this stroke, in cents
    float cents2 = 0.0f;
    float longer = 1.0f;
    float rough = 0.0f, rough_now = 0.0f;  // what force adds to Grit
    float shake = 0.0f, level2 = 0.0f;     // Shake and Second Level with all that moves them
    float place = 0.0f;      // where on the skin this stroke fell, beside the finger's own
    struck_filters_rows::Part part;
    // The finger, where it is and where it goes.
    float bend = 0.0f, bend_to = 0.0f;
    float press = 0.0f, press_to = 0.0f;
    float feed = 0.0f;       // the press while the key is down
    float sag = 0.0f;        // how far the stage has given way to it
    float slide = 0.0f, slide_to = 0.0f;
    kit::Drift wander, wander2;
  };

  // One drum struck at gain 0.7 peaks near -21 dBFS at the default volume.
  static constexpr float kDrumGain = 0.095f;
  static constexpr float kRingHz = 65.406f;
  static constexpr float kRingSlope = 0.6f;
  static constexpr float kSecondRing = 0.85f;  // the second filter's ring by the same law, a little shorter
  static constexpr float kPulseLongest = 0.012f;
  static constexpr float kPulseShortest = 0.00015f;
  static constexpr float kPulsePeriods = 0.9f;
  static constexpr float kHushSeconds = 0.003f;
  static constexpr float kStepGate = 0.55f;
  static constexpr float kAirHz = 6500.0f;
  static constexpr float kDullHz = 1600.0f;
  static constexpr float kCoupleHz = 700.0f;
  static constexpr float kBlockHz = 7.0f;
  // The stage: how hard an ordinary stroke is driven with Grit at rest, how
  // much of that it gives way, how far it leans, and what goes in and comes out.
  static constexpr float kLeastDrive = 0.13f;
  static constexpr float kGiveWay = 0.35f;
  static constexpr float kLeanMost = 0.35f;
  static constexpr float kDeepHz = 1500.0f;
  static constexpr float kBentHz = 3000.0f;
  static constexpr float kSilent = 1.0e-6f;
  static constexpr float kFeedPerSecond = 30.0f;
  // The lowest pitch a drum has: under it there is a push and no note.
  static constexpr float kLowestHz = 26.0f;
  static constexpr float kSmallestHz = 1300.0f;  // of what a kit moves up by itself
  // How late the hand of the row may be with Drift all the way up, and the
  // part of a step it is never later than.
  static constexpr float kLateSeconds = 0.03f;
  static constexpr float kLateSteps = 0.2f;
  static constexpr int kLates = 16;

  // One drum for the display: the pitch it rests at in Hz, 0 while it is
  // silent; how far its first filter swings; how many semitones it is off that
  // pitch now; and which drum of a kit it is.
  float drum_meter(int d, int which) const {
    if (d < 0 || d >= kVoices || !drums_[d].active) return 0.0f;
    const Drum& drum = drums_[d];
    switch (which) {
      case kDrumRest: {
        const float semis = knob_[struck_filters::kTune] + drum.part.up + drum.bend;
        return kit::clamp(drum.key * kit::semitones_to_ratio(semis), kLowestHz, ceiling());
      }
      case kDrumSwing:
        return bank_.swing1(d);
      case kDrumOff:
        return drum.charge * knob_[struck_filters::kBend];
      default:
        return play_ == kAsKit ? static_cast<float>(drum.next.part) : 0.0f;
    }
  }

  // --- controls ----------------------------------------------------------------------------------

  void apply(int id) {
    using namespace struck_filters;
    switch (id) {
      case kPlay: {
        play_ = static_cast<int>(param(kPlay) + 0.5f);
        static constexpr int kOrder[5] = {kit::kNewest, kit::kTogether, kit::kLowest, kit::kUp, kit::kByChance};
        steps_.set_order(kOrder[play_]);
        // A run and a game of chance go on into the octave above.
        steps_.set_octaves(play_ == kUpward ? 3 : (play_ == kByChance ? 2 : 1));
        steps_.set_on(play_ != kByHand);
        for (Late& late : late_) drop(&late);
        set_row();
        break;
      }
      case kRow:
        set_row();
        break;
      case kRate:
        steps_.set_rate(param(kRate), 4.0f);
        break;
      case kChance:
        steps_.set_chance(param(kChance));
        break;
      case kSwing:
        steps_.set_swing(param(kSwing));
        break;
      case kVolume:
        volume_.set(kDrumGain * kit::db_to_gain(param(kVolume) + 6.0f), primed());
        break;
      default:
        break;
    }
  }

  void set_row() {
    using namespace struck_filters_rows;
    row_ = kit::clamp_int(static_cast<int>(param(struck_filters::kRow) + 0.5f), 0, kNumRows - 1);
    const Row& row = kRows[row_];
    kit::RowStep steps[16];
    for (int i = 0; i < row.steps; ++i) {
      steps[i] = row.step[i];
      if (play_ != kAsKit) steps[i].offset = 0;
    }
    steps_.set_row(steps, row.steps);
  }

  void settle_knobs() {
    for (int id = 0; id < struck_filters::kNumParams; ++id) knob_first_[id] = knob_[id] = param(id);
    volume_.snap(volume_.target);
    volume_after_ = volume_.target;
    tap(true);
  }

  void start_clock() {
    until_tick_ = 0;
    for (int d = 0; d < kVoices; ++d) {
      drums_[d].wander.seed(0x51F15EEDu + 7919u * static_cast<uint32_t>(d));
      drums_[d].wander.set_rate(0.31f, sample_rate());
      drums_[d].wander2.seed(0x0BADC0DEu + 104729u * static_cast<uint32_t>(d));
      drums_[d].wander2.set_rate(0.23f, sample_rate());
      drum_wander_[d] = drum_wander2_[d] = 0.0f;
    }
  }

  int sounding() const { return sounding_; }

  // --- strokes -----------------------------------------------------------------------------------

  void play_step(const kit::StepEvent& event) {
    for (int i = 0; i < event.offs; ++i) let_go(event.off[i].id);
    const int part = play_ == kAsKit ? struck_filters_rows::kRows[row_].step[event.step].offset : 0;
    // By chance it is not only which drum, but where on it as well.
    const float place = play_ == kByChance ? 1.7f * event.random - 0.85f : 0.0f;
    // The first stroke answers the hand that pressed the key: it is never late.
    const float latest = event.count == 0 ? 0.0f
                                          : kit::min(kLateSeconds * param(struck_filters::kDrift),
                                                     kLateSteps * 15.0f / param(struck_filters::kRate));
    for (int i = 0; i < event.ons; ++i) {
      const kit::StepNote& note = event.on[i];
      const Stroke stroke{note.id, note.frequency, note.gain, event.accent, place, part};
      const int late = static_cast<int>(latest * draw_.uniform() * sample_rate());
      Late* free = nullptr;
      for (Late& slot : late_) free = slot.left <= 0 ? &slot : free;
      if (late > 0 && free != nullptr) {
        free->left = late;
        free->stroke = stroke;
        ++waiting_strokes_;
      } else {
        strike(stroke, finger_on(note.id));
      }
    }
  }

  void play_late() {
    for (Late& late : late_) {
      if (late.left <= 0 || --late.left > 0) continue;
      --waiting_strokes_;
      strike(late.stroke, finger_on(late.stroke.id));
    }
  }

  void drop(Late* late) {
    if (late->left > 0) --waiting_strokes_;
    late->left = 0;
  }

  Finger finger_on(int id) {
    const Finger& finger = finger_of(id, false);
    return finger.id == id ? finger : Finger();
  }

  // The finger on a key; with none, the one that came down longest ago when
  // there has to be one, and else any.
  Finger& finger_of(int id, bool make) {
    int at = 0;
    for (int f = 0; f < kFingers; ++f) {
      if (fingers_[f].id == id) return fingers_[f];
      if (make && fingers_[f].stamp < fingers_[at].stamp) at = f;
    }
    return fingers_[at];
  }

  void let_go(int id) {
    for (Drum& drum : drums_) {
      if (drum.active && drum.id == id) drum.down = false;
    }
  }

  void strike(const Stroke& stroke, const Finger& finger) {
    int at = -1;
    for (int d = 0; d < kVoices; ++d) {
      Drum& drum = drums_[d];
      if (!drum.active) continue;
      const bool own = drum.id == stroke.id;
      const float pitch = drum.waiting ? drum.next.frequency : drum.key;
      if (pitch == stroke.frequency && (own || !drum.down) && (at < 0 || own)) {
        // The same drum again, whoever struck it before.
        if (at >= 0) drums_[at].down = false;
        at = d;
      } else if (own) {
        // The key has another drum now. The old one rings on, under no key.
        drum.down = false;
        drum.id = -1;
      }
    }
    if (at >= 0) {
      if (drums_[at].waiting) {
        drums_[at].next = stroke;
        drums_[at].id = stroke.id;
        drums_[at].down = true;
        lay(drums_[at], finger);
      } else {
        lay(drums_[at], finger);
        drums_[at].down = true;
        land(at, stroke, false);
      }
      return;
    }
    for (int d = 0; d < kVoices; ++d) {
      if (!drums_[d].active && (at < 0 || drums_[d].stamp < drums_[at].stamp)) at = d;
    }
    if (at >= 0) {
      lay(drums_[at], finger);
      drums_[at].down = true;
      land(at, stroke, true);
      return;
    }
    // All ring: the quietest makes way, one that is let go before one that is held.
    float least = 0.0f;
    for (int d = 0; d < kVoices; ++d) {
      const float level = loudness(d) + (drums_[d].down ? 1000.0f : 0.0f);
      if (at < 0 || level < least || (level == least && drums_[d].stamp < drums_[at].stamp)) {
        at = d;
        least = level;
      }
    }
    Drum& drum = drums_[at];
    if (!drum.waiting) {
      drum.wait_ticks = hush_ticks_;
      bank_.left_over[at] = bank_.pulse[at];
      bank_.phase[at] = 1.0f;
      bank_.pace[at] = 0.0f;
      drum.breath = 0.0f;
    }
    drum.waiting = true;
    drum.down = true;
    drum.next = stroke;
    drum.id = stroke.id;
    drum.stamp = ++stamp_;
    lay(drum, finger);
  }

  static void lay(Drum& drum, const Finger& finger) {
    drum.bend_to = finger.at[0];
    drum.press_to = finger.at[1];
    drum.slide_to = finger.at[2];
  }

  // How loud a drum is or, struck a moment ago, is about to be.
  float loudness(int d) const {
    const Drum& drum = drums_[d];
    if (drum.waiting) return drum.next.gain;
    const float rings = kit::max(bank_.swing1(d), bank_.swing2(d));
    return bank_.phase[d] < 1.0f ? kit::max(rings, drum.next.gain) : kit::max(rings, drum.breath);
  }

  void land(int d, const Stroke& stroke, bool fresh) {
    using namespace struck_filters;
    Drum& drum = drums_[d];
    if (fresh) {
      bank_.clear(d);
      if (!drum.active) ++sounding_;
      drum.press = drum.feed = drum.sag = 0.0f;
      drum.waiting = false;
    }
    // The finger is where it is as the stroke lands.
    drum.bend = drum.bend_to;
    if (fresh) drum.slide = drum.slide_to;
    drum.let_go = 0.0f;
    drum.active = true;
    drum.id = stroke.id;
    drum.key = stroke.frequency;
    drum.next = stroke;
    drum.stamp = ++stamp_;
    last_ = d;

    // Nine draws a stroke whatever Drift says, so that turning it does not
    // deal another hand.
    const float drift = param(kDrift);
    const float loose = drift * drift;
    float by_chance[9];
    for (float& value : by_chance) value = kit::clamp(draw_.gaussian(), -2.5f, 2.5f);
    drum.part = play_ == kAsKit && stroke.accent >= 0.0f ? struck_filters_rows::part_of(stroke.part)
                                                         : struck_filters_rows::Part();
    // No drum of a kit is moved up to where it would whistle.
    while (drum.part.up > 0.0f &&
           stroke.frequency * kit::semitones_to_ratio(param(kTune) + drum.part.up) > kSmallestHz) {
      drum.part.up -= 12.0f;
    }
    drum.cents = 40.0f * loose * by_chance[0];
    drum.cents2 = 150.0f * loose * by_chance[1];
    drum.longer = drum.part.longer * std::exp2(0.45f * drift * by_chance[2]);
    drum.place = kit::clamp(stroke.place + 0.6f * drift * by_chance[6], -1.0f, 1.0f);
    const float weaker = kit::db_to_gain(-2.5f * drift * std::fabs(by_chance[3]));

    float force = stroke.gain;
    float lean_on = 0.0f;
    if (stroke.accent >= 0.0f) {
      const float amount = param(kAccent);
      lean_on = amount * (stroke.accent - 0.5f);
      force *= 1.0f - amount * 0.75f * (1.0f - stroke.accent);
    }
    const float touch = param(kTouch);
    const float over = force - 0.7f;
    const float level = std::pow(kit::max(force, 1.0e-4f), 0.6f + 0.9f * touch) * weaker * drum.part.level;
    drum.supply = drum.part.bend * std::exp2(0.6f * drift * by_chance[7]) *
                  kit::max(0.0f, 1.0f + 2.1f * touch * over + 0.4f * lean_on);
    drum.given = 0.0f;
    drum.rough = 0.6f * touch * over + 0.15f * lean_on;
    const float hit = kit::clamp(param(kHit) + 1.2f * touch * over + 0.4f * lean_on + 0.25f * drift * by_chance[4] +
                                     drum.part.hit, 0.0f, 1.0f);

    const float n = kit::clamp(param(kNoise) + drum.part.noise, 0.0f, 1.0f);
    drum.breath = level * std::pow(n, 1.3f) * (1.0f - 0.3f * n) * kit::max(0.0f, 1.0f + 1.5f * touch * over) *
                  kit::db_to_gain(4.0f * drift * by_chance[5]);

    update(d, fresh);
    const float length = kit::clamp(kPulseLongest * std::exp(hit * kLogPulse), 6.0f / rate2_, kPulsePeriods / rest_hz_);
    float kept1, kept2;
    weigh(drum, length, hit, &kept1, &kept2);
    bank_.left_over[d] = fresh ? 0.0f : bank_.pulse[d];
    bank_.phase[d] = 0.0f;
    bank_.pace[d] = 1.0f / (length * rate2_);
    bank_.sharp[d] = hit;
    bank_.push1[d] = level * kept1;
    // A hard stroke wakes more of what is over the note, a soft one less.
    bank_.push2[d] = level * kept2 * std::exp2(1.6f * touch * over + 0.5f * drift * by_chance[8]);
    bank_.click[d] = 1.3f * level * hit * hit;
    if (fresh) bank_.dice[d] = draw_.next_u32() | 1u;
  }

  // How high the pulse has to be for a ring of one. The ring a push leaves is
  // the sum of what it gives at every moment, each turned on by the filter
  // from then to the end, with the tuning already moving under it. For the
  // second filter only the height a push of no length would need: what a
  // long one takes back from it is what a felt does.
  void weigh(const Drum& drum, float length, float sharp, float* first, float* second) const {
    constexpr int kParts = 24;
    const float part = length / static_cast<float>(kParts);
    const float keep = std::exp(-2.302585f * part / knob_[struck_filters::kBendTime]);
    const float bend = knob_[struck_filters::kBend] * (1.0f / 12.0f);
    float charge = drum.charge, given = 0.0f;
    float turn = 0.0f, re = 0.0f, im = 0.0f, straight = 0.0f;
    for (int i = 0; i < kParts; ++i) {
      const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(kParts);
      const float now = at * at * (3.0f - 2.0f * at);
      charge = charge * keep + drum.supply * (now - given);
      given = now;
      const float hz = kit::min(rest_hz_ * std::exp2(bend * charge), ceiling());
      const float to_go = 1.0f - at;
      const float bell = 16.0f * at * at * to_go * to_go;
      const float snap = 9.4814815f * at * to_go * to_go * to_go;
      const float push = (bell + (snap - bell) * sharp) * hz;
      turn += hz * part;
      re += push * kit::SineTable::cos_lookup(turn);
      im += push * kit::SineTable::lookup(turn);
      straight += push;
    }
    const float unit = 1.0f / (kit::kTwoPi * part);
    const float left = std::sqrt(re * re + im * im);
    *first = unit / kit::max(left, 0.3f * straight);
    *second = unit / (straight * rest2_hz_ / rest_hz_);
  }

  float ceiling() const { return kit::min(16000.0f, 0.42f * sample_rate()); }

  // --- the control clock ---------------------------------------------------------------------------

  void tick() {
    using namespace struck_filters;
    for (int id = 0; id < kNumParams; ++id) {
      // In two steps, so that a knob that jumps sets off without a corner.
      const float close = 1.0e-5f * (1.0f + std::fabs(param(id)));
      const float gap = param(id) - knob_first_[id];
      knob_first_[id] = std::fabs(gap) < close ? param(id) : knob_first_[id] + knob_ease_ * gap;
      const float rest = knob_first_[id] - knob_[id];
      knob_[id] = std::fabs(rest) < close ? knob_first_[id] : knob_[id] + knob_ease_ * rest;
    }
    tap(false);
    const float fade = std::exp(-2.302585f * tick_seconds_ / knob_[kBendTime]);
    const float out_of_breath = std::exp(-6.907755f * tick_seconds_ / knob_[kNoiseTime]);
    for (int d = 0; d < kVoices; ++d) {
      Drum& drum = drums_[d];
      if (!drum.active) continue;
      if (drum.waiting && --drum.wait_ticks <= 0) {
        const Stroke next = drum.next;
        land(d, next, true);
      }
      drum.charge = std::fabs(drum.charge) < 1.0e-5f ? 0.0f : drum.charge * fade;
      if (drum.given < 1.0f && !drum.waiting) {
        const float at = kit::min(1.0f, bank_.phase[d]);
        const float now = at * at * (3.0f - 2.0f * at);
        drum.charge += drum.supply * (now - drum.given);
        drum.given = now;
      }
      drum.breath = drum.breath < 1.0e-7f ? 0.0f : drum.breath * out_of_breath;
      drum.bend = follow(drum.bend, drum.bend_to, ease_);
      drum.press = follow(drum.press, drum.press_to, ease_);
      drum.slide = follow(drum.slide, drum.slide_to, ease_);
      drum.feed = follow(drum.feed, drum.down ? drum.press_to : 0.0f, ease_);
      drum.let_go = follow(drum.let_go, drum.down ? 0.0f : 1.0f, let_go_ease_);
      if (!drum.waiting && bank_.phase[d] >= 1.0f && drum.breath < kSilent && bank_.swing1(d) < kSilent &&
          bank_.swing2(d) < kSilent) {
        bank_.clear(d);
        drum.active = drum.down = false;
        drum.id = -1;
        --sounding_;
        continue;
      }
      update(d, false);
    }
  }

  static float follow(float value, float target, float ease) {
    const float gap = target - value;
    return std::fabs(gap) < 1.0e-5f ? target : value + ease * gap;
  }

  // Where the filters are listened to, at the next tick or at once.
  void tap(bool at_once) {
    using namespace struck_filters;
    // Low and high are half a turn apart, so the way leads through the band.
    // It turns the whole sound over, so it is eased once more than the others.
    tap_place_ = at_once ? knob_[kTap] : follow(tap_place_, knob_[kTap], knob_ease_);
    const float t = 2.0f * std::pow(tap_place_, 0.75f);
    const float turn = kit::kHalfPi * (t < 1.0f ? t : t - 1.0f);
    const float high = t < 1.0f ? 0.0f : std::sin(turn);
    const float band = t < 1.0f ? std::sin(turn) : std::cos(turn);
    // On the way to the high side the low one is let in again. The two carry
    // the ring turned against each other, so the note sinks into a notch and
    // what is not the note, click and breath and the other filter, stays.
    const float notch = kNotch * high * high;
    const float low = (t < 1.0f ? std::cos(turn) : 0.0f) + notch;
    tap_back_ = (1.0f + 0.8f * notch) * (1.0f - 0.45f * high * high);
    open_ = high * high;
    // Under the pitch the click and the breath are heard through the skin,
    // from the band on they come as they are.
    veil_ = t < 1.0f ? 0.42f * std::exp(-std::log(0.42f) * t) : 1.0f;
    if (at_once) {
      bank_.tap_low = low;
      bank_.tap_band = band;
      bank_.tap_high = high;
    }
    const float share = 1.0f / static_cast<float>(period_);
    bank_.tap_low_step = (low - bank_.tap_low) * share;
    bank_.tap_band_step = (band - bank_.tap_band) * share;
    bank_.tap_high_step = (high - bank_.tap_high) * share;
  }

  // Where the pole of a filter stands for a pitch and a fall in nepers a
  // second, exactly, and what the filter's two numbers are for it.
  void place(float hz, float fall, float* g, float* loss) const {
    const float s = std::sin(kit::kPi * hz / rate2_);
    const float r = std::exp(-fall / rate2_);
    const float turn = 4.0f * r * s * s;
    const float below = 1.0f / ((1.0f + r) * (1.0f + r) - turn);
    *g = std::sqrt(((1.0f - r) * (1.0f - r) + turn) * below);
    *loss = 2.0f * (1.0f - r) * (1.0f + r) * below;
  }

  float fall_of(const Drum& drum, float hz) const {
    using namespace struck_filters;
    float seconds = knob_[kRing] * drum.longer * std::exp(kRingSlope * std::log(kRingHz / hz));
    seconds = kit::clamp(seconds, 0.012f, 20.0f);
    // The hand on the skin: from its own ring to a dead stroke of a turn or two.
    const float hand = drum.let_go * knob_[kChoke];
    if (hand > 0.0f) {
      const float dead = kit::min(seconds, 0.02f + 1.5f / hz);
      seconds *= std::exp(hand * std::log(dead / seconds));
    }
    return 6.907755f / seconds;
  }

  // Works out where everything of one drum has to be at the next tick, or at
  // once when it is struck.
  void update(int d, bool at_once) {
    using namespace struck_filters;
    using namespace struck_filters_bank;
    Drum& drum = drums_[d];
    const float loose = knob_[kDrift] * knob_[kDrift];
    float wander = 0.0f, wander2 = 0.0f;
    if (!at_once) {
      wander = drum.wander.next(period_);
      wander2 = drum.wander2.next(period_);
      drum_wander_[d] = wander;
      drum_wander2_[d] = wander2;
    } else {
      wander = drum_wander_[d];
      wander2 = drum_wander2_[d];
    }
    const float ceiling = this->ceiling();
    const float cents = drum.cents + 25.0f * loose * wander;
    const float semis = knob_[kTune] + drum.part.up + drum.bend + 0.01f * cents;
    const float rest_hz = kit::clamp(drum.key * kit::semitones_to_ratio(semis), kLowestHz, ceiling);
    const float up = kit::semitones_to_ratio(drum.charge * knob_[kBend]);
    const float apart = kit::semitones_to_ratio(knob_[kSecond] + drum.part.second + 0.01f * (drum.cents2 + 35.0f * loose * wander2));
    const float rest2_hz = kit::clamp(rest_hz * apart, 12.0f, ceiling);
    rest_hz_ = rest_hz;
    rest2_hz_ = rest2_hz;

    float aim[kGlides];
    const float fall1 = fall_of(drum, rest_hz);
    const float fall2 = fall_of(drum, rest2_hz) / kSecondRing;
    place(kit::clamp(rest_hz * up, 12.0f, ceiling), fall1, &aim[kG1], &aim[kLoss1]);
    place(kit::clamp(rest2_hz * up, 12.0f, ceiling), fall2, &aim[kG2], &aim[kLoss2]);
    bank_.q1[d] = aim[kLoss1] / aim[kG1];
    bank_.q2[d] = aim[kLoss2] / aim[kG2];

    // What dies away by itself is let go before it is too small to count with.
    bank_.coupled[d] = std::fabs(bank_.coupled[d]) < 1.0e-12f ? 0.0f : bank_.coupled[d];
    bank_.left_over[d] = bank_.left_over[d] < 1.0e-12f ? 0.0f : bank_.left_over[d];
    float* const charges[8] = {bank_.c1a,       bank_.c1b,        bank_.c2a,       bank_.c2b,
                               bank_.deep_left, bank_.deep_right, bank_.bent_left, bank_.bent_right};
    for (float* charge : charges) {
      if (std::fabs(charge[d]) < 1.0e-12f) charge[d] = 0.0f;
    }

    // From the middle of the skin to its rim.
    const float place = kit::clamp(drum.slide + drum.place, -1.0f, 1.0f);
    float shake = knob_[kShake], level2 = knob_[kSecondLevel];
    shake += drum.part.shake * (1.0f - shake);
    level2 += drum.part.level2 * (1.0f - level2);
    shake += place > 0.0f ? 0.8f * place * (1.0f - shake) : place * shake;
    level2 += place > 0.0f ? 0.7f * place * (1.0f - level2) : 0.9f * place * level2;
    // A drum struck again somewhere else while it rings goes there and does not jump.
    shake = drum.shake = at_once ? shake : follow(drum.shake, shake, ease_);
    level2 = drum.level2 = at_once ? level2 : follow(drum.level2, level2, ease_);
    const float hard = shake * std::sqrt(shake);
    aim[kShake12] = 6.0f * hard;
    aim[kShake21] = 2.0f * hard;

    // Where it stands: the low drums in the middle, the others to one side or
    // the other by their pitch, the second filter a little further out.
    const float octave = std::log2(rest_hz * (1.0f / 80.0f));
    const float side = kit::SineTable::lookup(0.618034f * 12.0f * std::log2(drum.key * (1.0f / 440.0f)) + 0.2f);
    const float wide = knob_[kSpread];
    float pan_left, pan_right;
    kit::pan_gains(wide * side * kit::clamp(0.3f + 0.45f * octave, 0.0f, 0.9f), &pan_left, &pan_right);
    const float part = 0.75f * wide * (side >= 0.0f ? 1.0f : -1.0f);
    aim[kSide2L] = level2 * (1.0f - part);
    aim[kSide2R] = level2 * (1.0f + part);

    drum.rough_now = at_once ? drum.rough : follow(drum.rough_now, drum.rough, ease_);
    const float set = kit::clamp(knob_[kGrit] + drum.rough_now, 0.0f, 1.0f);
    const float grit = set + 0.25f * drum.press * (1.0f - set);
    // How far the ordinary stroke is driven.
    const float drive = kLeastDrive * std::exp2(grit * (7.4f - 1.9f * grit));
    // The stage gives way before it bends: how loud the drum rings moves its
    // working point, in a few milliseconds and back over a long breath.
    const float rings = (bank_.swing1(d) + level2 * bank_.swing2(d)) / kStrokeSwing;
    drum.sag += (rings > drum.sag ? sag_in_ : sag_out_) * (rings - drum.sag);
    const float way = drive * drum.sag;
    const float given = 1.0f / (1.0f + kGiveWay * way);
    const float lean = kLeanMost * way * given / (1.0f + way * given);
    aim[kDrive] = drive * given / kStrokeSwing;
    aim[kLean] = lean;
    aim[kRest] = lean / std::sqrt(1.0f + lean * lean);
    // Behind it is made up what an ordinary stroke has lost.
    const float full = drive / (1.0f + kGiveWay * drive);
    aim[kFat] = kStrokeSwing * std::sqrt(1.0f + full * full) / full;
    // A small drum is a little softer than a large one, and two filters
    // together are not to be louder than one by all that the second gives.
    const float smaller = std::exp2(-0.07f * kit::clamp(octave, 0.0f, 5.0f)) * 1.1f / (1.0f + 0.35f * level2);
    aim[kOutL] = kit::kSqrtHalf * 2.0f * pan_left * smaller * tap_back_;
    aim[kOutR] = kit::kSqrtHalf * 2.0f * pan_right * smaller * tap_back_;

    // The breath, made as loud for a drum that rings short as for one that
    // rings long: a filter stores noise by its sharpness and by the time it has.
    const float breath = drum.breath * air_level_ * 1.3f;
    const float open = open_;
    for (int f = 0; f < 2; ++f) {
      const float g = f == 0 ? aim[kG1] : aim[kG2];
      const float loss = f == 0 ? aim[kLoss1] : aim[kLoss2];
      const float fall = f == 0 ? fall1 : fall2;
      const float filled = 1.0f - std::exp(-2.0f * fall * (0.15f * knob_[kNoiseTime] + 0.002f));
      aim[kNoise1 + f] = breath / std::sqrt(0.333f * (g * g / loss * filled + 0.3f * open + 1.0e-4f));
    }
    aim[kBare] = 1.2f * veil_ * breath;
    aim[kTick] = veil_;

    // A pressing finger: over the first quarter it comes to hold the ring,
    // and how far it presses is the swing it holds.
    const float feed = drum.feed;
    const float grip = kit::clamp(4.0f * feed, 0.0f, 1.0f);
    aim[kHold] = grip * grip * (3.0f - 2.0f * grip);
    aim[kFeed] = aim[kHold] * kFeedPerSecond / rate2_;
    const float swing = 0.02f + 0.85f * feed * std::sqrt(feed);
    bank_.aim[d] = 1.0f / (swing * swing);

    if (drum.waiting) {
      // Its last ring goes down along half a cosine.
      const float left = static_cast<float>(drum.wait_ticks - 1) / static_cast<float>(hush_ticks_);
      const float hush = 0.5f - 0.5f * std::cos(kit::kPi * kit::clamp(left, 0.0f, 1.0f));
      aim[kOutL] *= hush;
      aim[kOutR] *= hush;
      aim[kNoise1] = aim[kNoise2] = aim[kBare] = aim[kTick] = 0.0f;
    }
    const float share = 1.0f / static_cast<float>(period_);
    for (int g = 0; g < kGlides; ++g) {
      if (at_once) bank_.glide[g][d] = aim[g];
      bank_.step[g][d] = at_once ? 0.0f : (aim[g] - bank_.glide[g][d]) * share;
    }
  }

  static constexpr float kLogPulse = -4.382027f;    // of the shortest pulse over the longest
  static constexpr float kStrokeSwing = 0.75f;
  static constexpr float kNotch = 0.62f;

  struck_filters_bank::Bank bank_;
  Drum drums_[kVoices];
  Finger fingers_[kFingers];
  Late late_[kLates];
  kit::StepPlayer<16> steps_;
  kit::Rng draw_;
  kit::Halfband2x down_[2];
  kit::DcBlocker block_[2];
  kit::Smoother volume_;
  kit::IdleGate idle_;
  float knob_[struck_filters::kNumParams] = {}, knob_first_[struck_filters::kNumParams] = {};
  float drum_wander_[kVoices] = {}, drum_wander2_[kVoices] = {};
  float rest_hz_ = 100.0f, rest2_hz_ = 100.0f;  // what update() last worked out
  float rate2_ = 96000.0f;
  float tick_seconds_ = 0.000167f;
  float ease_ = 0.03f, knob_ease_ = 0.06f, let_go_ease_ = 0.04f;
  float sag_in_ = 0.02f, sag_out_ = 0.001f;
  float air_level_ = 1.0f;
  float tap_place_ = 0.0f, tap_back_ = 1.0f, open_ = 0.0f, veil_ = 1.0f;  // what tap() last worked out
  float volume_after_ = 0.1f, volume_ease_ = 0.004f;
  int hush_ticks_ = 18;
  int period_ = 8;
  int until_tick_ = 0;
  int sounding_ = 0;
  int waiting_strokes_ = 0;
  int play_ = kByHand;
  int row_ = 0;
  int last_ = 0;
  uint32_t stamp_ = 0;
  bool asleep_ = true;
};

}  // namespace livemix
