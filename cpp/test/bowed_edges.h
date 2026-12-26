#pragma once

// Where a bowed instrument is asked for something out of the way: a bow that waits on
// a high note, a key that is up before the hand has moved, a pluck beside a held
// key, the highest sample rates, a note soon after a silence. All of them are measured
// on every one of the instruments.

#include "bowed_measure.h"

namespace bowed_measure {

// A bow that is on the string and comes again waits before it takes the third string of
// a chord. With the loosest hand on the highest note that wait is many periods long, and
// the weight is a number all the while.
inline void a_bow_that_waits_keeps_its_weight(const Instrument& is) {
  Asked ask;
  ask.is = &is, ask.hand = 1.0f;
  int broken = 0;
  for (uint32_t seed = 1; seed <= 200; ++seed) {
    kit::Rng rng;
    rng.seed(seed);
    RightArm arm;
    for (float wait : {0.0f, 0.064f, 0.064f}) {
      arm.begin(ask, kLong, 1.0f, 0.8f, wait, false, rng);
      bool whole = true;
      for (int i = 0; i < 600; ++i) {
        arm.step(ask, is.strings[3].impedance, 0.1f, 1.0f / is.highest_hz, 1, 0.0f, 1.0f / 1500.0f, rng);
        whole = whole && std::isfinite(arm.weight()) && std::isfinite(arm.speed());
      }
      broken += whole ? 0 : 1;
    }
  }
  EXPECT(broken == 0, SAY("of 600 bows that come again %d weigh what is no number", broken));
}

// A key that is down and up again before the hand has moved is a very short note.
inline void the_shortest_key_sounds(float note) {
  for (int stroke = kLong; stroke <= kPlucked; ++stroke) {
    const Knobs knobs = {{kStroke, static_cast<float>(stroke)}, {kRoom, 0.0f}};
    const Stereo at_once = play(knobs, {on(0.0, 1, note, 0.8f), off(0.0, 1)}, 0.5), soon = play(knobs, {on(0.0, 1, note, 0.8f), off(0.001, 1)}, 0.5);
    const double a = level(at_once.left, 0.0, 0.5), b = level(soon.left, 0.0, 0.5);
    EXPECT(a > -70.0 && std::fabs(a - b) < 3.0, SAY("stroke %d, up at once: %.1f dB, and %.1f when it is up after a thousandth of a second", stroke, a, b));
  }
  // Under a held key it leaves the held one sounding, and of its own id only the last is meant.
  const Stereo held = play(kStill, {on(0.0, 1, note), on(0.8, 2, note + 2.0f), off(0.8, 2)}, 1.8);
  EXPECT(std::fabs(cents(pitch(held.left, midi(note), 1.2, 1.7), midi(note))) < 4.0 && level(held.left, 1.2, 1.7) > level(held.left, 0.4, 0.75) - 6.0, "a held key sings on after the shortest one over it");
  const Stereo twice = play(kStill, {on(0.0, 1, note), off(0.0, 1), on(0.0, 1, note + 5.0f)}, 1.4), once = play(kStill, {on(0.0, 1, note + 5.0f)}, 1.4);
  EXPECT(std::fabs(level(twice.left, 0.5, 1.3) - level(once.left, 0.5, 1.3)) < 1.0, "a key that comes twice at one moment is the last of the two");
  const Stereo ends = play({{kRoom, 0.0f}, {kSympathy, 0.0f}, {kRelease, 0.1f}}, {on(0.0, 1, note), off(0.0, 1), on(0.0, 2, note + 7.0f), off(0.0, 2)}, 4.0);
  EXPECT(peak(ends.left, at(3.7), at(4.0)) == 0.0, "and the shortest keys leave nothing hanging");
}

// A stroke of its own is as strong as its own key, on whichever string it falls and
// whatever is still held. A thrown bow comes down several times and no two notes take that
// alike, so it is the mean of four notes that is told.
inline void a_stroke_has_its_own_strength(float note) {
  for (int stroke : {static_cast<int>(kPlucked), static_cast<int>(kShort), static_cast<int>(kThrown)}) {
    double worst = 0.0;
    for (float gain : {0.1f, 1.0f}) {
      double mean = 0.0;
      for (float over : {12.0f, 16.0f, 17.0f, 21.0f}) {
        for (float held : {0.1f, 1.0f}) {
          const Stereo s = play(with(kStill, {{kStroke, static_cast<float>(stroke)}, {kSympathy, 0.0f}}), {on(0.0, 1, note, held), on(1.5, 2, note + over, gain)}, 1.9);
          double sum = 0.0;
          for (int n = 1; n <= 5; ++n) sum += std::pow(tone_level(s.left, n * midi(note + over), kRate, at(1.505), at(1.89)), 2);
          mean += (held > 0.5f ? 2.5 : -2.5) * std::log10(sum + 1.0e-20);
        }
      }
      worst = std::max(worst, std::fabs(mean));
    }
    EXPECT(worst < (stroke == kPlucked ? 1.0 : 3.5), SAY("stroke %d beside a soft and a loud held key: %.1f dB apart", stroke, worst));
  }
}

// The lowest there is, dragged down to near where the string ends, has its pitch at every rate, and
// the first the room answers is its nearest wall.
inline void the_highest_rates(const Instrument& is, float lowest) {
  const float bend = std::ceil(12.0f * std::log2(is.lowest_hz * 1.1f / midi(lowest)));
  for (float rate : {176400.0f, 192000.0f}) {
    for (float down : {0.0f, bend}) {
      const double hz = midi(lowest + down);
      const Stereo s = play(kStill, {on(0.0, 1, lowest), finger(0.0, 1, 0, down)}, 1.6, rate);
      double best = 0.0, off = 0.0;
      for (double c = -500.0; c <= 500.0; c += 5.0) {
        double sum = 0.0;
        for (int n = 1; n <= 6; ++n) sum += tone_level(s.left, n * hz * std::exp2(c / 1200.0), rate, at(0.8, rate), at(1.6, rate));
        if (sum > best) best = sum, off = c;
      }
      EXPECT(std::fabs(off) <= 15.0, SAY("at %.0f Hz a note of %.1f Hz is %.0f cents off", rate, hz, off));
    }
    static Room room;
    room.init(is, rate);
    room.set_size(1.0f);
    const int first = static_cast<int>(7.0f * is.room * 0.001f * rate);
    float early = 0.0f;
    for (int i = 0; i < first; ++i) {
      float left, right;
      room.process(i == 0 ? 1.0f : 0.0f, i == 0 ? 1.0f : 0.0f, &left, &right);
      early = std::max(early, std::max(std::fabs(left), std::fabs(right)));
    }
    EXPECT(early == 0.0f, SAY("at %.0f Hz the room answers before its nearest wall: %g", rate, early));
  }
}

// A note after a silence is the same in every block, asleep or not yet.
inline void a_note_after_any_silence(float note) {
  double worst = 0.0, when = 0.0;
  for (double gap = 0.3; gap < 4.5; gap += 0.06) {
    std::vector<float> line[2];
    for (int k : {0, 1}) line[k] = play({}, {on(0.0, 1, note), off(0.3, 1), on(0.3 + gap, 2, note + 5.0f)}, 0.7 + gap, kRate, k ? 2048 : 128).left;
    const double off_by = difference(line[0], line[1]);
    if (off_by > worst) worst = off_by, when = gap;
  }
  EXPECT(worst < 1.0e-5, SAY("a note %.2f s after the last differs by %g between blocks of 128 and 2048", when, worst));
}

// The reading of the hair stays on the hair, with the loosest hand as well.
inline void the_reading_stays_on_the_hair(float note) {
  float least = 9.0f, most = -9.0f;
  for (float gain : {0.2f, 0.7f, 1.0f}) {
    player.init(kRate);
    player.set_param(kHand, 1.0f);
    player.note_on(1, midi(note), gain);
    for (int i = 0; i < 3000; ++i) {
      player.process(480);
      least = std::min(least, player.meter(0)), most = std::max(most, player.meter(0));
    }
  }
  EXPECT(least >= 0.0f && most <= 1.0f && most - least > 0.8f, SAY("the hair under the string reads %.2f to %.2f", least, most));
}

// Which knob was turned first is nothing one hears.
inline void knobs_in_any_order(float note) {
  if (Played::kCount == kKnobs) return;
  for (float wood : {1.0f, 2.0f}) {
    const Stereo one = play({{kWolf, 1.0f}, {kWoodKnob, wood}}, {on(0.0, 1, note)}, 1.0), other = play({{kWoodKnob, wood}, {kWolf, 1.0f}}, {on(0.0, 1, note)}, 1.0);
    EXPECT(one.left == other.left, SAY("the wolf and wood %.0f sound alike in either order: %g apart", wood, difference(one.left, other.left)));
  }
}

// `lowest` is the lowest key there is and `string` the lowest string as a key.
inline void edges(const Instrument& is, float lowest, float string) {
  a_bow_that_waits_keeps_its_weight(is);
  the_shortest_key_sounds(string + 14.0f);
  a_stroke_has_its_own_strength(string + 2.0f);
  the_highest_rates(is, lowest);
  a_note_after_any_silence(string + 14.0f);
  the_reading_stays_on_the_hair(string + 14.0f);
  knobs_in_any_order(string + 14.0f);
}

}  // namespace bowed_measure
