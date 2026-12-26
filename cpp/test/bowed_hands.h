#pragma once

// What every bowed instrument has to do under a hand, whatever its size: speak, follow
// a finger on the glass, never click, sound the same in every block and let go of its
// keys. The notes are a cello's; `up` is how many semitones over that this one is
// tuned. Before it is included `Played` names the instrument, as for bowed_measure.h.

#include "bowed_measure.h"

namespace bowed_measure {

inline float up = 0.0f;
inline double hardly_heard = -50.0;       // dB: a light hand on a soft key is no louder than this
inline const float* least_of = nullptr;  // the ends of the knobs
inline const float* most_of = nullptr;

// Whatever is asked of the player within reason, a note comes.
inline void every_note_speaks() {
  kit::Rng rng;
  rng.seed(20251u);
  int silent = 0, off_pitch = 0;
  for (int i = 0; i < 200; ++i) {
    const float note = up + 36.0f + std::floor(rng.uniform() * 40.0f);
    const Knobs k = {{kPress, 0.25f + 0.5f * rng.uniform()}, {kSpeed, 0.2f + 0.7f * rng.uniform()},
                     {kPlace, 0.9f * rng.uniform()},         {kAttack, 0.02f + 0.3f * rng.uniform()},
                     {kSwell, rng.uniform()},                {kVibrato, 0.7f * rng.uniform()},
                     {kRosin, 0.8f * rng.uniform()},         {kSympathy, rng.uniform()},
                     {kWolf, 0.5f * rng.uniform()},          {kMute, 0.6f * rng.uniform()},
                     {kString, std::floor(rng.uniform() * 4.99f)}};
    const Stereo s = play(k, {on(0.0, 1, note, 0.35f + 0.6f * rng.uniform())}, 0.9);
    if (level(s.left, 0.45, 0.88) < hardly_heard) ++silent;
    double near = 0.0, away = 0.0;
    for (int n = 1; n <= 5; ++n) {
      near += std::pow(tone_level(s.left, n * midi(note), kRate, at(0.5), at(0.88)), 2);
      away += std::pow(tone_level(s.left, (n + 0.5) * midi(note), kRate, at(0.5), at(0.88)), 2);
    }
    if (near < 4.0 * away) ++off_pitch;
  }
  // A bow that is only thrown at the string sounds however light the hand is.
  const double light = level(play({{kStroke, kThrown}, {kPress, 0.12f}}, {on(0.0, 1, up + 50.0f)}, 0.8).left, 0.02, 0.6);
  EXPECT(light > -42.0, SAY("a light thrown bow is heard: %.1f dB", light));
  EXPECT(silent == 0 && off_pitch <= 4, SAY("200 random players: %d notes do not speak, %d have no clear pitch", silent, off_pitch));
}

inline void fingers_on_glass() {
  const std::vector<Event> keys = {on(0.0, 1, up + 50.0f), off(1.2, 1)};
  auto and_then = [&](std::vector<Event> more) {
    std::vector<Event> all = keys;
    all.insert(all.end(), more.begin(), more.end());
    return all;
  };
  const Stereo plain = play({}, keys, 2.0);

  // What is not for this note, or is no number, changes nothing.
  const Stereo same = play({}, and_then({finger(0.5, 7, 0, 5.0f), finger(0.5, 1, 0, std::nanf("")), finger(0.5, 1, 3, 1.0f), finger(0.5, -1, 1, 1.0f), finger(1.5, 9, 1, 1.0f)}), 2.0);
  EXPECT(same.left == plain.left && same.right == plain.right, "a note no finger speaks to sounds bit for bit as before");

  // The bend: an octave each way and two octaves, on the note where it stops.
  double worst = 0.0;
  for (float bend : {-12.0f, 12.0f, 24.0f, 2.0f}) {
    const Stereo s = play(kStill, {on(0.0, 1, up + 52.0f), finger(0.6, 1, 0, bend)}, 1.8);
    worst = std::max(worst, std::fabs(cents(pitch(s.left, midi(up + 52.0f + bend), 1.1, 1.7), midi(up + 52.0f + bend))));
  }
  EXPECT(worst < 3.0, SAY("a bent note is in tune where it stops: %.2f cents", worst));
  for (float bend : {-48.0f, 48.0f}) {
    const Stereo s = play({}, {on(0.0, 1, up + 40.0f), on(0.0, 2, up + 76.0f), finger(0.3, 1, 0, bend), finger(0.3, 2, 0, bend), off(1.0, 1), off(1.0, 2)}, 1.4);
    EXPECT(finite(s.left) && loudest(s) < 1.0, SAY("a bend of %.0f semitones stays whole: %.2f", bend, loudest(s)));
  }

  // The press: from a whisper to a full bow, louder and brighter, and no jump.
  const Stereo soft = play(kStill, {on(0.0, 1, up + 50.0f), finger(0.4, 1, 1, 0.1f)}, 1.6);
  const Stereo hard = play(kStill, {on(0.0, 1, up + 50.0f), finger(0.4, 1, 1, 1.0f)}, 1.6);
  const double louder = level(hard.left, 0.8, 1.5) - level(soft.left, 0.8, 1.5);
  const double brighter = db(energy_above(hard.left, 1500.0, kRate, at(0.8), at(1.5))) - db(energy_above(soft.left, 1500.0, kRate, at(0.8), at(1.5)));
  EXPECT(louder > 14.0 && std::fabs(brighter) < 4.0, SAY("a hard finger is %.1f dB louder than a soft one and of nearly the same colour, %.1f dB", louder, brighter));

  // What one finger pressed is not left to the note that comes after it.
  for (float stroke : {static_cast<float>(kLong), static_cast<float>(kPlucked)}) {
    double b[2];
    for (int k : {0, 1}) {
      std::vector<Event> two = {on(0.0, 1, up + 50.0f), on(0.9, 2, up + 52.0f), off(0.95, 1)};
      if (k == 1) two.push_back(finger(0.4, 1, 1, 0.0f));
      b[k] = level(play({{kStroke, stroke}, {kHand, 0.0f}, {kLeftHand, 0.0f}}, two, 1.8).left, 1.1, 1.6);
    }
    EXPECT(std::fabs(b[1] - b[0]) < 1.0, SAY("after a note let down to nothing the next is itself again: %.1f against %.1f dB", b[1], b[0]));
  }
  const Stereo taken = play(kStill, {on(0.0, 1, up + 50.0f), finger(0.8, 1, 1, 0.7f)}, 1.4), left = play(kStill, {on(0.0, 1, up + 50.0f)}, 1.4);
  EXPECT(max_step(taken.left, at(0.79), at(0.85)) < 1.5 * max_step(left.left, at(0.7), at(0.9)), "the finger takes over without a jump");

  // The place on the key is the place of the bow.
  auto bright = [](float slide) {
    const Stereo s = play(kStill, {on(0.0, 1, up + 50.0f), finger(0.3, 1, 2, slide)}, 1.6);
    return partials(s.left, midi(up + 50.0f), 0.8, 1.5, 20);
  };
  const auto board = bright(0.0f), middle_of_it = bright(0.5f), bridge = bright(1.0f), untouched = partials(play(kStill, {on(0.0, 1, up + 50.0f)}, 1.6).left, midi(up + 50.0f), 0.8, 1.5, 20);
  EXPECT(apart(board, bridge) > 4.0 && apart(middle_of_it, untouched) < 0.1, SAY("from board to bridge under one finger: %.1f dB apart", apart(board, bridge)));

  // One note of two moves and the other stays.
  const Stereo pair = play(kStill, {on(0.0, 1, up + 45.0f), on(0.0, 2, up + 57.4f), finger(0.6, 2, 0, 3.0f)}, 1.8);
  EXPECT(std::fabs(cents(pitch(pair.left, midi(up + 45.0f), 1.0, 1.7), midi(up + 45.0f))) < 4.0 && tone_level(pair.left, midi(up + 60.4f), kRate, at(1.0), at(1.7)) > 8.0 * tone_level(pair.left, midi(up + 57.4f), kRate, at(1.0), at(1.7)),
         "one finger of two moves its own note alone");

  // A key that is up still rings, and its finger still moves it.
  const Stereo tail = play(with(kStill, {{kRelease, 3.0f}}), {on(0.0, 1, up + 57.5f), off(0.8, 1), finger(0.9, 1, 0, -2.0f)}, 1.8);
  EXPECT(tone_level(tail.left, midi(up + 55.5f), kRate, at(1.1), at(1.6)) > 5.0 * tone_level(tail.left, midi(up + 57.5f), kRate, at(1.1), at(1.6)), "a ringing note bends");

  // The finger lifts to nothing and the next key of the line has no finger: it sings as if none had been.
  const Stereo after = play(kStill, {on(0.0, 1, up + 50.0f), finger(0.3, 1, 1, 0.6f), finger(0.5, 1, 1, 0.0f), on(0.6, 2, up + 55.0f), off(0.62, 1)}, 2.0);
  const Stereo alone = play(kStill, {on(0.0, 1, up + 50.0f), on(0.6, 2, up + 55.0f), off(0.62, 1)}, 2.0);
  const double lower = level(alone.left, 1.0, 1.9) - level(after.left, 1.0, 1.9);
  EXPECT(std::fabs(lower) < 1.0, SAY("a note after a pressed one is as loud as ever: %.2f dB apart", lower));

  kit::Rng rng;
  rng.seed(77u);
  std::vector<Event> wild = {on(0.0, 1, up + 45.0f), on(0.0, 2, up + 60.0f)};
  for (int i = 0; i < 1000; ++i) {
    const int axis = static_cast<int>(rng.uniform() * 2.999f);
    wild.push_back(finger(0.05 + 0.002 * i, 1 + (i & 1), axis, axis == 0 ? 12.0f * rng.bipolar() : rng.uniform()));
  }
  const Stereo storm = play({}, wild, 2.4);
  EXPECT(finite(storm.left) && loudest(storm) < 1.0, SAY("a thousand values a note: %.2f at most", loudest(storm)));
}

// Under a held key the bow turns by itself: seldom when it is soft, often when it is loud,
// and each time the level gives for a moment.
inline void the_bow_turns() {
  int turns[2] = {}, k = 0;
  std::vector<double> dips;
  for (float gain : {0.15f, 1.0f}) {
    for (float note : {up + 43.0f, up + 50.0f, up + 57.0f}) {
      player.init(kRate);
      player.set_param(kVibrato, 0.0f), player.set_param(kRoom, 0.0f);
      player.note_on(1, midi(note), gain);
      std::vector<double> now, hair;
      for (int i = 0; i < 1600; ++i) {
        now.push_back(level(render(player, 0.01f, kRate).left, 0.0, 0.01));
        hair.push_back(player.meter(0));
      }
      // The hair under the string goes one way, and at a turn the other.
      for (size_t i = 50; i + 30 < hair.size(); ++i) {
        if ((hair[i] - hair[i - 1]) * (hair[i + 1] - hair[i]) >= 0.0) continue;
        ++turns[k];
        const double before = middle({now.begin() + i - 25, now.begin() + i - 8}), after = middle({now.begin() + i + 9, now.begin() + i + 26});
        dips.push_back(std::min(before, after) - *std::min_element(now.begin() + i - 5, now.begin() + i + 9));
      }
    }
    ++k;
  }
  EXPECT(turns[0] >= 4 && turns[0] <= 10 && turns[1] >= 14 && turns[1] <= 28 && middle(dips) > 2.0 && middle(dips) < 11.0,
         SAY("in three times sixteen seconds the bow turns %d times when it is soft and %d when it is loud, %.1f dB deep", turns[0], turns[1], middle(dips)));
}

inline void nothing_clicks() {
  const Stereo quiet = play({}, {on(0.0, 1, up + 50.0f), on(0.0, 2, up + 57.0f)}, 2.0);
  const double usual = jolt(quiet.left, 0.2, 2.0);
  std::vector<Event> steals;
  for (int i = 0; i < 12; ++i) steals.push_back(on(0.15 * i, 1 + i, up + 45.0f + 5.0f * (i % 6)));
  // The higher the note the sharper its own corners: the same keys, each let go before the next, say how sharp.
  std::vector<Event> apart_from = steals;
  for (int i = 0; i < 12; ++i) apart_from.insert(apart_from.begin() + 2 * i + 1, off(0.15 * i + 0.14, 1 + i));
  const double high = std::max(usual, jolt(play({}, apart_from, 2.0).left, 0.2, 2.0));
  const double stolen = jolt(play({}, steals, 2.0).left, 0.2, 2.0);
  std::vector<Event> again;
  for (int i = 0; i < 12; ++i) again.push_back(on(0.12 * i, 1, up + (i % 3 == 1 ? 53.0f : 50.0f)));
  const double struck = jolt(play({}, again, 1.6).left, 0.2, 1.6);
  std::vector<Event> choices = {on(0.0, 1, up + 50.0f), on(0.0, 2, up + 57.0f)};
  for (int i = 0; i < 12; ++i) choices.push_back(knob(0.2 + 0.1 * i, i % 3 == 0 ? kStroke : (i % 3 == 1 ? kString : kLeftHand), static_cast<float>(i % 3)));
  const double chosen = jolt(play({}, choices, 1.8).left, 0.2, 1.8);
  EXPECT(stolen < std::max(4.0 * usual, 2.0 * high) && struck < 4.0 * usual && chosen < 4.0 * usual, SAY("no clicks: %.3f as it sounds and %.3f key by key, %.3f stealing, %.3f striking again, %.3f choosing", usual, high, stolen, struck, chosen));

  // Every knob from end to end while two strings sound.
  double worst = 0.0;
  int which = 0;
  for (int id = 0; id < Played::kCount; ++id) {
    std::vector<Event> sweep = {on(0.0, 1, up + 48.0f), on(0.0, 2, up + 57.0f)};
    for (int i = 0; i <= 60; ++i) {
      const float u = i / 60.0f;
      sweep.push_back(knob(0.3 + 0.01 * i, id, least_of[id] + (most_of[id] - least_of[id]) * (id == kVolumeKnob ? 0.8f * u : u)));
    }
    const Stereo s = play({}, sweep, 1.0);
    const double jump = jolt(s.left, 0.2, 1.0) / std::max(loudest(s), 0.05);
    if (jump > worst) worst = jump, which = id;
    EXPECT(finite(s.left) && loudest(s) < 1.01, SAY("knob %d swept while it sounds stays whole", id));
  }
  EXPECT(worst < 1.6, SAY("no knob clicks when it is swept: %.2f at knob %d", worst, which));
}

inline void the_same_in_every_block() {
  const std::vector<Event> music = {on(0.0, 1, up + 50.0f), on(0.3, 2, up + 55.0f), off(0.5, 1), off(0.8, 2)};
  // A silence long enough to fall asleep in, and the same again after it.
  std::vector<Event> twice = music;
  for (const Event& e : music) twice.push_back({e.seconds + 4.0, e.act});
  const Stereo whole = play({{kRoom, 0.1f}, {kSympathy, 0.1f}}, twice, 5.6, kRate, 128);
  EXPECT(peak(whole.left, at(3.6), at(3.95)) == 0.0, "it falls quite silent between");
  for (int block : {1, 2048}) {
    const Stereo other = play({{kRoom, 0.1f}, {kSympathy, 0.1f}}, twice, 5.6, kRate, block);
    const double off_by = std::max(difference(whole.left, other.left), difference(whole.right, other.right));
    EXPECT(off_by < 1.0e-5, SAY("blocks of %d give the same sound: %g", block, off_by));
  }
}

inline void keys_come_and_go() {
  // Nothing of what was played before an init is left after it: not the haste of a
  // bow that was leaving one string for another either.
  const std::vector<Event> slow = {on(0.0, 1, up + 50.0f), off(0.6, 1)};
  const Knobs lasting = {{kRelease, 4.0f}};
  const Stereo first = play(lasting, slow, 1.6);
  play({}, {on(0.0, 1, up + 50.0f), on(0.4, 2, up + 57.0f), on(0.42, 3, up + 50.0f), on(0.44, 4, up + 57.0f)}, 0.45);
  EXPECT(play(lasting, slow, 1.6).left == first.left, "an init leaves nothing behind");
  // Back on a string it was just leaving, the bow leaves it as slowly as it is asked to.
  const Stereo returns = play(with(kStill, lasting), {knob(0.0, kString, 3.0f), on(0.0, 1, up + 50.0f), knob(0.5, kString, 4.0f), on(0.5, 2, up + 64.0f), knob(0.53, kString, 3.0f), on(0.53, 3, up + 52.0f), off(0.7, 1), off(0.7, 2), off(1.2, 3)}, 1.8);
  EXPECT(level(returns.left, 1.4, 1.6) > level(returns.left, 0.9, 1.15) - 9.0, "a bow that comes back is in no haste to go");
  // There is one bow: gone over to the next string it leaves the last to ring.
  const Stereo over = play(kStill, {on(0.0, 1, up + 50.0f), on(1.0, 2, up + 64.0f), off(1.05, 1)}, 1.6);
  const double gone = db(tone_level(over.left, midi(up + 50.0f), kRate, at(0.6), at(0.95))) - db(tone_level(over.left, midi(up + 50.0f), kRate, at(1.25), at(1.6)));
  EXPECT(gone > 12.0, SAY("the string the bow has left is %.1f dB down a quarter of a second later", gone));
  // One id for three notes, and one release.
  const Stereo s = play({{kRoom, 0.0f}, {kSympathy, 0.1f}}, {on(0.0, 5, up + 50.0f), on(0.3, 5, up + 57.0f), on(0.6, 5, up + 50.0f), off(1.0, 5)}, 6.0);
  EXPECT(level(s.left, 0.7, 1.0) > -45.0 && peak(s.left, at(5.5), at(6.0)) == 0.0, "one id used three times ends with one release");
  // Two keys held: when the later goes the hand returns to the first.
  const Stereo back = play(kStill, {on(0.0, 1, up + 50.0f), on(0.5, 2, up + 52.0f), off(1.0, 2)}, 2.2);
  EXPECT(std::fabs(cents(pitch(back.left, midi(up + 50.0f), 1.5, 2.1), midi(up + 50.0f))) < 3.0, "the hand goes back to a key that is still held");
}

}  // namespace bowed_measure
