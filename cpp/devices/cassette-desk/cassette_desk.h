#pragma once

// Cassette Desk: a channel, a group or the sum of a small mixer with a
// four-track cassette deck built into it.
//
//   in ─► twice the rate ─► input or adding amplifier ─► low and high ─►
//         noise reduction ( tape ) ─► moving tape ─► back to the rate ─►
//         + hiss ─► leak ─► contact with the head ─► band of the tape ─►
//         × supply ─► × output ─► out
//
// It has no iron and no valves. What it does comes from three things: one
// cheap amplifier, a tape that is never still, and a noise reduction that is
// never quite right.
//
// - A channel has the input amplifier (console.h). It runs on a low voltage,
//   so it stops soon and sooner to one side. Up to full level it is clean,
//   and Gain up to 30 dB is there to run it into its rails step by step.
//   Turned up it loses the lowest lows and the top, as its gain is bought.
//   A group and the sum have an adding amplifier in its place.
// - The tape (tape.h) is in a channel and in a group. In the sum it stands
//   still, unless Tape says otherwise, and what is left is the amplifier and
//   the small supply that gives way when a mix is loud.
// - Loud passages are held down as a whole before anything bends, and loud
//   highs wear themselves out. Drive is Gain times Amount and is given back.
// - Breathing is how far the noise reduction is off (tape.h).
// - The deck (deck.h) wanders by Wow. Strips 1 to 4 lie on one cassette, 5 to
//   8 on the next and so on: those on one wander as one. The first and the
//   last of the four lie at the edge of the tape, where it touches worst.
// - Wear lifts the tape off the head, a little all the time and in dips, and
//   lets it lean between its guides, so left and right drift apart.
// - Bounces copies the track onto the tape again, up to four times. It is
//   not run again: the losses of the band add up in decibels, the wandering
//   and the hiss as chance does, the flaws one by one.
// - With Amount at none all of this is a wire, and the equaliser is left.

#include <initializer_list>

#include "../../kit/kit.h"
#include "../../kit/desk.h"
#include "console.h"
#include "deck.h"
#include "params.gen.h"
#include "small_box.h"
#include "tape.h"

namespace livemix {

class CassetteDesk : public kit::DeviceBase<cassette_desk::kNumParams> {
 public:
  // What the manifest reports as latencySamples.
  static constexpr int kLatency = cassette_desk_dsp::Transport::kLatency;

  void init(float sample_rate) {
    using namespace cassette_desk;
    using cassette_desk_dsp::SmallBox;
    init_base(sample_rate, kParamMin, kParamMax, kParamDefault);
    kit::SineTable::init();
    const float sr = this->sample_rate();
    const float twice = 2.0f * sr;
    for (kit::Smoother* s : {&drive_, &share_, &output_, &own_gain_[0], &own_gain_[1]}) s->set_time(kSmoothingSeconds, sr);
    for (kit::Smoother* s : {&low_, &high_, &fast_, &breathing_, &wow_, &wear_, &passes_, &leak_, &on_, &edge_})
      s->set_time(kGlideSeconds, sr / kPeriod);
    places_.init(sr);
    transport_.init();
    input_.init(sr);
    adding_.init(sr);
    tape_.init(sr);
    supply_.init(sr);
    box_.init(sr, SmallBox::kLowsHz, SmallBox::kMiddleHz, SmallBox::kHighsHz);
    contact_.init(sr);
    band_.init(sr);
    bleed_.init(sr);
    motor_.init(sr);
    for (kit::Curve& c : shelf_) c.init(twice);
    for (kit::Section& s : shelf_of_) s.reset();
    tolerance_ = kit::strip_tolerance(static_cast<int>(kParamDefault[kStrip]));
    hiss_of_ = 0;
    equalising_ = taped_ = hissing_ = false;
    count_ = 0;
    jump_ = kit::Two{};
    idle_.reset(sr, kHoldSeconds);
    for (int id = 0; id < kNumParams; ++id) apply(id);
    settle();
  }

  void set_param(int id, float value) {
    if (store_param(id, value)) apply(id);
  }

  void process(int frames) {
    frames = begin_block(frames);
    const bool was_asleep = idle_.asleep();
    if (!idle_.wake(input_present(frames))) {
      silence_output(frames);
      if (!resting_) clear();
      sleep(frames);
      return;
    }
    // Whatever was turned while nothing sounded is there at once.
    if (was_asleep) settle();
    resting_ = false;

    for (int i = 0; i < frames; ++i) {
      float l, r;
      take_input(i, &l, &r);
      l = guard(l);
      r = guard(r);
      const bool sounding = l != 0.0f || r != 0.0f;
      if ((count_ & (kPeriod - 1)) == 0) tick();
      ++count_;
      heats();

      const kit::Two driven = kit::Two{l, r} * static_cast<double>(all_.in);
      if (at_input_.in != 0.0f) input_.listen(driven, kRail);
      if (at_sum_.in != 0.0f) adding_.listen(driven, kRail);

      kit::Two earlier = {};
      bool second = false;
      transport_.process(&l, &r, late_, late_step_, [&](float* a, float* b) {
        input_.process(a, b, at_input_);
        adding_.process(a, b, at_sum_);
        if (equalising_) {
          for (kit::Curve& c : shelf_) c.tick();
          shelf_of_[0].process(a, b, shelf_[0], shelf_[1]);
          shelf_of_[1].process(a, b, shelf_[2], shelf_[3]);
        }
        if (all_.in != 0.0f) {
          const kit::Two out = kit::Two{*a, *b} * static_cast<double>(all_.in);
          if (second) {
            if (taped_) tape_.listen(earlier, out);
            if (at_sum_.in != 0.0f) sag_ = supply_.process(*a, *b, all_.in, kGive);
          }
          earlier = out;
          second = true;
        }
        if (taped_) tape_.process(a, b, all_, tape_share_);
      });
      late_ += 2.0 * late_step_;
      away_ += away_step_;

      if (leaking_) bleed_.process(&l, &r, all_);
      if (hissing_) hiss(&l, &r, sounding);
      if (taped_) {
        contact_.process(&l, &r, away_ + tape_share_ * (2.0 - fast_now_) * tape_.dull());
        band_.process(&l, &r);
      }

      box_.process(&l, &r, all_.share, all_.in);
      const float output = output_.next() * lift_ * kit::lerp(1.0f, sag_, leaning_);
      l *= output * (1.0f + all_.share * own_gain_[0].next());
      r *= output * (1.0f + all_.share * own_gain_[1].next());
      out_left_[i] = l;
      out_right_[i] = r;
    }
    idle_.settle(output_peak(frames), frames);
  }

  // 0: by how much a loud passage is held down now, by the tape and by the
  // supply, in dB. For the display: 1, how much too fast the tape runs, in
  // percent; 2, how far a flaw holds it off the head; 3, how far the whole desk
  // turns the level up or down, in dB, with what it gives back; 4, how much
  // further off the head the tape seems, by the highs that are gone from it;
  // 5, how much of its hiss comes through, 1 for one tape at home level. All
  // are 0 at rest.
  float meter(int index) const {
    if (index >= 6) return box_.turned(index - 6);
    if (idle_.asleep()) return 0.0f;
    if (index == 0) {
      const float tape = 1.0f + tape_share_ * (kit::min(tape_.held(0), tape_.held(1)) - 1.0f);
      return -kit::gain_to_db(tape * kit::lerp(1.0f, supply_.gain(), leaning_));
    }
    if (index == 1) return 100.0f * next_.pace;
    if (index == 2) return kit::min(static_cast<float>(next_.away[0] > next_.away[1] ? next_.away[0] : next_.away[1]), 1.0f);
    if (index == 3) {
      const kit::Two turn = input_.kept(at_input_.share) * adding_.kept(at_sum_.share) * tape_.turned(tape_share_);
      return kit::gain_to_db(lift_ * kit::lerp(1.0f, sag_, leaning_) * mean(turn));
    }
    if (index == 4) return kit::min(tape_share_ * (2.0f - fast_now_) * mean(tape_.dull()), 14.0f);
    if (index == 5) return let_through() * mean(1.0 + static_cast<double>(tape_share_) * (tape_.opened() - 1.0));
    return 0.0f;
  }

  // For the harness: the circuit by itself, with the balance it is given left alone.
  void circuit_alone() { box_.hold_still(); }

 private:
  static constexpr int kPeriod = cassette_desk_dsp::kTick;
  static constexpr float kGlideSeconds = 0.02f;
  static constexpr float kHoldSeconds = 2.0f;
  static constexpr float kCeiling = 16.0f;
  static constexpr double kRail = 2.0;   // where the small amplifiers are cut off, about
  static constexpr float kGive = 0.24f;  // the supply: 1.5 dB with both sides at 0 dBFS

  static float guard(float x) {
    if (x >= -kCeiling && x <= kCeiling) return x;
    return x > kCeiling ? kCeiling : (x < -kCeiling ? -kCeiling : 0.0f);
  }
  static float mean(kit::Two sides) { return static_cast<float>(0.5 * (sides[0] + sides[1])); }
  int choice(int id) const { return static_cast<int>(param(id) + 0.5f); }

  void apply(int id) {
    using namespace cassette_desk;
    switch (id) {
      case kPlace:
        places_.set(choice(kPlace), primed());
        on_.set(tape_runs(), primed());
        box_.set_place(choice(kPlace));
        break;
      case kTape: on_.set(tape_runs(), primed()); break;
      case kStrip: {
        const int strip = choice(kStrip);
        tolerance_ = kit::strip_tolerance(strip);
        for (int c = 0; c < 2; ++c) own_gain_[c].set(tolerance_.side[c].gain - 1.0f, primed());
        const int track = (strip - 1) % 4;
        edge_.set(track == 0 || track == 3 ? 1.0f : 0.0f, primed());
        const kit::Two was = reading_at(count_ / kPeriod + 1).late;
        motor_.seed(static_cast<uint32_t>(101 + (strip - 1) / 4), static_cast<uint32_t>(7001 + strip));
        // The new cassette takes over where the old one was, and glides.
        if (primed()) jump_ += was - reading_at(count_ / kPeriod + 1).late;
        break;
      }
      case kGain:
      case kAmount: {
        drive_.set(param(kAmount) * kit::db_to_gain(param(kGain)), primed());
        share_.set(kit::min(param(kAmount), 1.0f), primed());
        break;
      }
      case kLow: low_.set(param(kLow), primed()); break;
      case kHigh: high_.set(param(kHigh), primed()); break;
      case kSpeed: fast_.set(param(kSpeed) > 0.5f ? 1.0f : 0.0f, primed()); break;
      case kBreathing: breathing_.set(param(kBreathing), primed()); break;
      case kWow: wow_.set(std::pow(param(kWow), 1.4f), primed()); break;
      case kWear: wear_.set(param(kWear), primed()); break;
      case kBounces: passes_.set(1.0f + std::floor(param(kBounces) + 0.5f), primed()); break;
      case kLeak: leak_.set(param(kLeak), primed()); break;
      case kHiss: {
        const float amount = param(kHiss);
        // As the knob's square, from none to -48 dBFS.
        const float db = amount > 0.0f ? -48.0f + 40.0f * std::log10(amount) : -120.0f;
        for (kit::Hiss& side : hiss_) side.set(db, kHissTilt, primed());
        hiss_db_ = db;
        if (amount > 0.0f) hissing_ = true;
        break;
      }
      case kOutput: output_.set(kit::db_to_gain(param(kOutput)), primed()); break;
      default: break;
    }
    turned_ = true;
  }

  float tape_runs() const {
    const int tape = choice(cassette_desk::kTape);
    return tape == 1 || (tape == 0 && choice(cassette_desk::kPlace) != kit::kPlaceSum) ? 1.0f : 0.0f;
  }

  // Everything where it is wanted, at once.
  void settle() {
    for (kit::Smoother* s : {&drive_, &share_, &output_, &own_gain_[0], &own_gain_[1], &low_, &high_, &fast_, &breathing_,
                             &wow_, &wear_, &passes_, &leak_, &on_, &edge_})
      s->snap(s->target);
    places_.set(choice(cassette_desk::kPlace), false);
    // Each side of each strip at each place hisses by itself.
    if (hiss_of_ != kit::hiss_seed(tolerance_, choice(cassette_desk::kPlace), 0)) {
      hiss_of_ = kit::hiss_seed(tolerance_, choice(cassette_desk::kPlace), 0);
      for (int c = 0; c < 2; ++c) {
        hiss_[c].init(sample_rate(), hiss_of_ + static_cast<uint64_t>(c));
        hiss_[c].set(hiss_db_, kHissTilt, false);
      }
    }
    for (kit::Curve& c : shelf_) c.snap();
    band_.snap();
    jump_ = kit::Two{};
    turned_ = true;
    box_.reset();
    known_drive_ = -1.0f;
    control();
    heats();
    // Where the tape is in the middle of the stretch the desk wakes in.
    const int64_t tick = count_ / kPeriod;
    next_ = reading_at(tick);
    const kit::Two late = offset_of(next_), away = distance_of(next_);
    next_ = reading_at(tick + 1);
    late_step_ = (offset_of(next_) - late) * (0.5 / kPeriod);
    away_step_ = (distance_of(next_) - away) * (1.0 / kPeriod);
    const double in = static_cast<double>(count_ & (kPeriod - 1));
    late_ = late + 2.0 * in * late_step_;
    away_ = away + in * away_step_;
  }

  // The parts empty. The levels go on falling by themselves (sleep).
  void clear() {
    transport_.reset();
    input_.empty();
    adding_.empty();
    contact_.reset();
    band_.reset();
    bleed_.reset();
    for (kit::Section& s : shelf_of_) s.reset();
    for (kit::Hiss& side : hiss_) side.reset();
    resting_ = true;
  }

  void tick_levels() {
    tape_.tick();
    supply_.tick();
    input_.tick();
    adding_.tick();
  }
  void sleep(int frames) {
    for (int i = 0; i < frames; ++i) {
      if ((count_ & (kPeriod - 1)) == 0) {
        tick_levels();
      }
      const bool still = tape_.rest(), full = supply_.rest(), in = input_.rest(), out = adding_.rest();
      if (still && full && in && out) {
        count_ += frames - i;
        return;
      }
      ++count_;
    }
  }

  // Every 32 samples: the next place of the tape, and what else moves.
  void tick() {
    tick_levels();
    control();
    jump_ = jump_ * 0.97;
    if (jump_[0] < 1.0e-9 && jump_[0] > -1.0e-9) jump_ = kit::Two{};
    next_ = reading_at(count_ / kPeriod + 1);
    late_step_ = (offset_of(next_) - late_) * (0.5 / kPeriod);
    away_step_ = (distance_of(next_) - away_) * (1.0 / kPeriod);
  }

  cassette_desk_dsp::Reading reading_at(int64_t tick) const { return motor_.at(tick, deck_); }

  // In samples of twice the rate, held to the room between the heads.
  kit::Two offset_of(const cassette_desk_dsp::Reading& at) const {
    const double room = 2.0 * cassette_desk_dsp::Transport::kHeads - 6.0;
    const kit::Two x = (at.late + jump_) * (2.0 * sample_rate() / room);
    return x * room / kit::root_of(1.0 + x * x);
  }
  kit::Two distance_of(const cassette_desk_dsp::Reading& at) const { return kit::two(near_) + kFlaw * at.away; }

  void control() {
    if (!turned_) return;
    bool moving = false;
    for (kit::Smoother* s : {&low_, &high_, &fast_, &breathing_, &wow_, &wear_, &passes_, &leak_, &on_, &edge_}) {
      s->next();
      moving = moving || !s->settled();
    }
    moving = moving || !share_.settled();
    const kit::SideTolerance& left = tolerance_.side[0];
    const kit::SideTolerance& right = tolerance_.side[1];

    // Kept in the path while they stand at none until the glide there is over.
    const bool equal = low_.value != 0.0f || high_.value != 0.0f || moving;
    if (equal && !equalising_) {
      for (kit::Section& s : shelf_of_) s.reset();
    }
    equalising_ = equal;
    for (int c = 0; c < 2; ++c) {
      shelf_[c].low_shelf(kLowHz * tolerance_.side[c].low_corner, low_.value, 0.6f);
      shelf_[2 + c].high_shelf(kHighHz * tolerance_.side[c].high_corner, high_.value, 0.55f);
    }

    const float share = share_.value * on_.value;
    const bool taped = share > 0.0f || moving;
    if (taped && !taped_) {
      tape_.reset();
      contact_.reset();
      band_.reset();
      band_.snap();
      band_.set(1.0f, 0.0f, 1.0f, 1.0f);
      band_.snap();
    }
    taped_ = taped;
    tape_share_ = share;
    fast_now_ = fast_.value;

    const float wear = wear_.value, passes = 1.0f + on_.value * (passes_.value - 1.0f), slow = 2.0f - fast_.value;
    deck_.uneven = share * wow_.value * std::sqrt(passes);
    deck_.fast = fast_.value;
    deck_.skew = share * slow * (2.0e-6f + 22.0e-6f * wear * wear);
    deck_.flaws = kit::min(1.0f, 0.35f * wear * wear * passes * (0.7f + 0.6f * edge_.value));
    deck_.depth = share * (0.25f + 0.75f * wear);
    times_ = passes;
    near_ = share * slow * passes * (0.02f * (0.5f + edge_.value) + 0.9f * wear * std::sqrt(std::sqrt(wear)));
    band_.set(fast_.value, share * passes, 0.5f * (left.low_corner + right.low_corner), 0.5f * (left.high_corner + right.high_corner));
    tape_.set_breathing(breathing_.value);
    tape_.set_hold(kHold);

    const float leak = leak_.value;
    leaking_ = leak > 0.0f || moving;
    // -60 dB at the bottom, -17 at the top, and again with each pass.
    const float across = leak > 0.0f ? kit::min(-60.0f + 43.0f * std::sqrt(leak) + 10.0f * std::log10(passes), -12.0f) : -120.0f;
    bleed_.set(across, 3500.0f);

    kit::StageSpec small;
    small.up = 2.6f, small.down = 2.0f, small.knee = 1.0f;
    small.shift = 0.4f, small.conduct = 0.8f, small.recover = 0.06f, small.second = 0.006f;
    input_.set(left.bend(small), right.bend(small));
    small.up = 2.4f, small.down = 2.2f, small.shift = 0.0f, small.second = 0.003f;
    adding_.set(left.bend(small), right.bend(small));
    turned_ = moving;
  }

  // How hot each part runs, worked out again only when something moves.
  void heats() {
    const float drive = drive_.next(), share = share_.next();
    const kit::PlaceParts& at = places_.tick();
    if (drive == known_drive_ && share == known_share_ && tape_share_ == known_tape_ && at.input == known_.input && at.sum == known_.sum && at.output == known_.output) return;
    known_drive_ = drive, known_share_ = share, known_tape_ = tape_share_, known_ = at;
    all_ = kit::Heat::at(drive);
    all_.share = all_.in == 0.0f ? 0.0f : share;
    at_input_ = part_of(at.input);
    at_sum_ = part_of(at.sum);
    input_.set_gain(at_input_.in);
    // A group draws half of what the whole mix draws from the supply.
    leaning_ = at_sum_.share * at.output * at.output;
    // What a piece of music at home level loses on average to the rails, the
    // tape and the supply, for each drive: so Gain changes how the desk
    // sounds and not how loud. Measured, and followed within 1 dB.
    const float over = 20.0f * std::log10(kit::max(drive, 1.0e-3f)) - 8.0f;
    const float slope = 1.3f + at.sum * (0.35f + 0.95f * at.output * at.output) + tape_share_ * (2.05f - 0.35f * at.sum);
    // Far up the input's own corners take from it too.
    const float thinned = 0.55f * at.input * std::log(1.0f + std::exp(0.3f * (over - 14.0f)));
    const float lost = slope * std::log(1.0f + std::exp(0.2f * over)) + thinned + 0.05f - 0.2f * tape_share_;
    lift_ = 1.0f + all_.share * (kit::db_to_gain(lost) - 1.0f);
  }
  kit::Heat part_of(float part) const {
    kit::Heat heat = kit::Heat::at(all_.in * part);
    heat.share = heat.in == 0.0f ? 0.0f : all_.share * part;
    return heat;
  }

  float let_through() const { return all_.share * std::sqrt(times_) / lift_; }

  // The tape's own noise comes back through the opening, so it rises with
  // the sound; the amplifiers' stands still.
  void hiss(float* left, float* right, bool sounding) {
    const float more = let_through();
    const kit::Two open = 1.0 + static_cast<double>(tape_share_) * (tape_.opened() - 1.0);
    *left += more * static_cast<float>(open[0]) * hiss_[0].process(sounding);
    *right += more * static_cast<float>(open[1]) * hiss_[1].process(sounding);
  }

  static constexpr float kLowHz = 100.0f;
  static constexpr float kHighHz = 10000.0f;
  static constexpr float kHold = 0.395f;
  static constexpr float kHissTilt = 1.5f;
  static constexpr double kFlaw = 3.5;

  kit::Smoother drive_, share_, output_, own_gain_[2];
  kit::Smoother low_, high_, fast_, breathing_, wow_, wear_, passes_, leak_, on_, edge_;
  kit::Places places_;
  kit::PlaceParts known_ = {};
  float known_drive_ = -1.0f, known_share_ = -1.0f, known_tape_ = -1.0f;
  kit::Heat all_, at_input_, at_sum_;

  cassette_desk_dsp::Transport transport_;
  cassette_desk_dsp::SmallAmp input_, adding_;
  cassette_desk_dsp::Tape tape_;
  cassette_desk_dsp::SmallSupply supply_;
  kit::Character<cassette_desk_dsp::SmallBox> box_;
  cassette_desk_dsp::Contact contact_;
  cassette_desk_dsp::Band band_;
  cassette_desk_dsp::Motor motor_;
  cassette_desk_dsp::DeckState deck_;
  cassette_desk_dsp::Reading next_;
  kit::Bleed bleed_;
  kit::Curve shelf_[4];  // low left and right, high left and right
  kit::Section shelf_of_[2];
  kit::StripTolerance tolerance_;
  kit::Hiss hiss_[2];
  kit::IdleGate idle_;

  int64_t count_ = 0;  // samples since init, asleep or not
  kit::Two late_ = {}, late_step_ = {}, away_ = {}, away_step_ = {}, jump_ = {};
  uint64_t hiss_of_ = 0;
  float hiss_db_ = -120.0f;
  float lift_ = 1.0f, tape_share_ = 0.0f, fast_now_ = 1.0f, near_ = 0.0f, times_ = 1.0f, sag_ = 1.0f, leaning_ = 0.0f;
  bool equalising_ = false, taped_ = false, leaking_ = false, hissing_ = false, turned_ = true, resting_ = true;
};

}  // namespace livemix
