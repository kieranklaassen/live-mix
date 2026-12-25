// Native checks of cpp/kit/steps.h and cpp/kit/tank.h: the player of steps
// (times, orders, rows, gates, latch, chance) and the spring tank (times,
// chirp, decay, dark, silence) that several instruments share. Proved here
// once, so a device harness asserts what its device does with them and not
// the laws themselves. Compiled with the system C++ compiler by
// scripts/test-native.sh.

#include "../kit/kit.h"
#include "../kit/steps.h"
#include "../kit/tank.h"

#include <cfenv>
#include <cstdlib>
#include <limits>
#include <new>
#include <string>

#include "support/test_kit.h"

// Every allocation of the program is counted, so a block can be shown to make none.
static long g_allocations = 0;
void* operator new(std::size_t size) {
  ++g_allocations;
  void* place = std::malloc(size > 0 ? size : 1);
  if (place == nullptr) std::abort();
  return place;
}
void operator delete(void* place) noexcept { std::free(place); }
void operator delete(void* place, std::size_t) noexcept { std::free(place); }

using namespace livemix;
using namespace testkit;

namespace {

// --- the player of steps -------------------------------------------------------------------------

using Player = kit::StepPlayer<8>;
using Step = kit::RowStep;

Player player;

// One event as it was told, at its sample.
struct Told {
  long at;
  bool slid;
  int step;
  float accent, random;
  std::vector<kit::StepNote> off, on;
};

// Runs the player and writes down what it tells.
std::vector<Told> listen(Player& p, long samples, long from = 0) {
  std::vector<Told> out;
  for (long i = 0; i < samples; ++i) {
    if (!p.tick()) continue;
    const kit::StepEvent& e = p.event();
    Told told{from + i, e.slid, e.step, e.accent, e.random, {}, {}};
    told.off.assign(e.off, e.off + e.offs);
    told.on.assign(e.on, e.on + e.ons);
    out.push_back(told);
  }
  return out;
}

// The notes that begin, as the letters of their keys (id 0 is 'a') with an
// octave mark for each octave over the key; a comma between steps.
std::string tune(const std::vector<Told>& told, const float* hz) {
  std::string out;
  for (const Told& t : told) {
    if (t.on.empty()) continue;
    if (!out.empty()) out += ' ';
    for (const kit::StepNote& n : t.on) {
      out += static_cast<char>('a' + n.id);
      const int octaves = static_cast<int>(std::lround(std::log2(n.frequency / hz[n.id])));
      for (int k = 0; k < octaves; ++k) out += '\'';
      for (int k = 0; k > octaves; --k) out += ',';
      EXPECT(n.frequency == std::ldexp(hz[n.id], octaves), "a step's pitch is its key's, whole octaves away");
    }
  }
  return out;
}

void expect_tune(const std::string& got, const char* want, const char* what) {
  if (got != want) {
    std::printf("FAIL: %s: got \"%s\", expected \"%s\"\n", what, got.c_str(), want);
    ++failures();
  }
}

// Keys a, b, c, ... at pitches of no scale, pressed in the order given.
constexpr float kHz[8] = {110.0f, 131.3f, 164.9f, 196.7f, 220.5f, 247.1f, 262.3f, 294.9f};

void begin(Player& p, float rate, const char* keys, int order, int octaves = 1, uint32_t seed = 7) {
  p.init(rate, seed);
  p.set_order(order);
  p.set_octaves(octaves);
  p.set_rate(120.0f, 4.0f);
  for (const char* k = keys; *k != '\0'; ++k) p.note_on(*k - 'a', kHz[*k - 'a'], 0.5f);
}

void test_step_times() {
  // A minute of steps at rates whose steps are and are not whole samples:
  // step k is on the first sample at or after k steps, to the sample. The
  // keys are handed over between blocks, as a host does.
  struct Case {
    float rate, beats, steps;
  };
  const Case cases[] = {{48000.0f, 120.0f, 4.0f}, {44100.0f, 112.0f, 4.0f}, {96000.0f, 93.0f, 3.0f},
                        {48000.0f, 1200.0f, 1.0f}, {44100.0f, 7.0f, 0.5f}};
  for (const Case& c : cases) {
    for (int block : {1, 128, 2048}) {
      begin(player, c.rate, "", kit::kUp);
      player.set_rate(c.beats, c.steps);
      const long before = 4096;  // silence, a whole number of every block
      const long total = before + static_cast<long>(c.rate) * 60;
      long wrong = 0, steps = 0;
      const double step = static_cast<double>(c.rate) * 60.0 / (static_cast<double>(c.beats) * c.steps);
      for (long at = 0; at < total; at += block) {
        if (at == before) {
          player.note_on(1, 220.0f, 0.5f);
          player.note_on(2, 330.0f, 0.5f);
        }
        for (int i = 0; i < block; ++i) {
          if (!player.tick() || player.event().ons == 0) continue;
          const long want = before + static_cast<long>(std::ceil(static_cast<double>(steps) * step - 1.0e-4));
          if (at + i != want || player.event().count != steps) ++wrong;
          ++steps;
        }
      }
      EXPECT(wrong == 0, "every step of a minute begins on its own sample, at any block size");
      EXPECT_NEAR(steps, 60.0 * c.beats * c.steps / 60.0 / 1.0, 1.0, "a minute has its steps");
    }
  }
  // An hour, at a step that is no whole number of samples.
  begin(player, 44100.0f, "a", kit::kUp);
  player.set_rate(113.0f, 4.0f);
  const double step = 44100.0 * 60.0 / (113.0 * 4.0);
  long wrong = 0, steps = 0;
  for (long i = 0; i < 3600L * 44100L; ++i) {
    if (!player.tick() || player.event().ons == 0) continue;
    if (i != static_cast<long>(std::ceil(static_cast<double>(steps) * step - 1.0e-4))) ++wrong;
    ++steps;
  }
  std::printf("  steps: %ld of an hour, %ld off their sample\n", steps, wrong);
  EXPECT(wrong == 0, "an hour of steps stays on its samples");
}

void test_gate_swing_rate() {
  begin(player, 48000.0f, "a", kit::kUp);  // 6000 samples a step
  player.set_gate(0.25f);
  std::vector<Told> t = listen(player, 18000);
  EXPECT(t.size() == 6 && t[0].at == 0 && t[1].at == 1500 && t[1].off.size() == 1 && t[2].at == 6000 &&
             t[3].at == 7500,
         "a note ends when its gate closes");
  begin(player, 48000.0f, "a", kit::kUp);
  player.set_gate(1.0f);
  t = listen(player, 18000);
  EXPECT(t.size() == 3 && t[1].at == 6000 && t[1].off.size() == 1 && t[1].on.size() == 1,
         "a full gate ends a note on the sample the next begins");
  begin(player, 48000.0f, "a", kit::kUp);
  player.set_gate(0.0f);
  t = listen(player, 6000);
  EXPECT(t.size() == 2 && t[1].at == 1, "a gate of nothing is a sample long");

  // Swing: the second of each pair a third of a step late at 1, the pair as
  // long as ever.
  begin(player, 48000.0f, "ab", kit::kUp);
  player.set_swing(1.0f);
  player.set_gate(1.0f);
  t = listen(player, 24000);
  EXPECT(t.size() == 4 && t[1].at == 8000 && t[2].at == 12000 && t[3].at == 20000, "full swing is triplets");
  begin(player, 48000.0f, "ab", kit::kUp);
  player.set_swing(0.25f);
  player.set_gate(1.0f);
  t = listen(player, 24000);
  EXPECT(t.size() == 4 && t[1].at == 6500 && t[2].at == 12000 && t[3].at == 18500, "swing by a part");

  // The place in the row, as a slow wave reads it: even in time though the
  // steps swing, and it does not jump where the rate moves.
  begin(player, 48000.0f, "ab", kit::kUp);
  player.set_swing(1.0f);
  double worst = 0.0, jump = 0.0, last = 0.0;
  for (long i = 0; i < 48000; ++i) {
    if (i == 30000) player.set_rate(173.0f, 4.0f);
    player.tick();
    const double now = player.steps();
    if (i < 30000) worst = std::max(worst, std::fabs(now - static_cast<double>(i + 1) / 6000.0));
    jump = std::max(jump, now - last);
    EXPECT(now >= last, "the place in the row never goes back");
    last = now;
  }
  EXPECT(worst < 1.0e-9, "the place in the row is even in time under swing");
  EXPECT(jump < 1.01 * 173.0 / 60.0 * 4.0 / 48000.0, "the place in the row does not jump when the rate moves");

  // A rate moved within a step: half a step at the old one, half at the new.
  begin(player, 48000.0f, "a", kit::kUp);
  player.set_gate(1.0f);
  listen(player, 3000);
  player.set_rate(240.0f, 4.0f);
  t = listen(player, 6000, 3000);
  EXPECT(!t.empty() && t[0].at == 4500, "a step keeps its place when the rate moves");
}

void test_orders() {
  // Keys b, a, c pressed in that order. Eight steps of each order.
  struct Case {
    int order, octaves;
    const char* keys;
    const char* want;
  };
  const Case cases[] = {
      {kit::kUp, 1, "bac", "a b c a b c a b"},
      {kit::kUp, 2, "bac", "a b c a' b' c' a b"},
      {kit::kDown, 1, "bac", "c b a c b a c b"},
      {kit::kDown, 2, "bac", "c' b' a' c b a c' b'"},
      {kit::kUpDown, 1, "bac", "a b c b a b c b"},
      {kit::kUpDown, 2, "ab", "a b a' b' a' b a b"},
      {kit::kAsPlayed, 1, "bac", "b a c b a c b a"},
      {kit::kAsPlayed, 2, "bac", "b a c b' a' c' b a"},
      {kit::kNewest, 1, "bac", "c c c c c c c c"},
      {kit::kNewest, 2, "cab", "b b' b b' b b' b b'"},
      {kit::kLowest, 1, "bac", "a a a a a a a a"},
      {kit::kTogether, 1, "bac", "abc abc abc abc abc abc abc abc"},
      {kit::kTogether, 2, "ba", "ab a'b' ab a'b' ab a'b' ab a'b'"},
      {kit::kUp, 1, "a", "a a a a a a a a"},
      {kit::kUp, 3, "a", "a a' a'' a a' a'' a a'"},
      {kit::kUpDown, 1, "a", "a a a a a a a a"},
      {kit::kUpDown, 3, "a", "a a' a'' a' a a' a'' a'"},
      {kit::kUpDown, 1, "ba", "a b a b a b a b"},
      {kit::kUp, 1, "fedcba", "a b c d e f a b"},
      {kit::kDown, 1, "fbdcea", "f e d c b a f e"},
      {kit::kUpDown, 1, "abcdef", "a b c d e f e d"},
      {kit::kAsPlayed, 1, "fbdcea", "f b d c e a f b"},
  };
  for (const Case& c : cases) {
    begin(player, 48000.0f, c.keys, c.order, c.octaves);
    expect_tune(tune(listen(player, 8 * 6000), kHz), c.want, "the order of the steps");
  }

  // By chance: every key of every octave comes, about as often as the next,
  // and never twice running.
  begin(player, 48000.0f, "bac", kit::kByChance, 2);
  player.set_rate(6000.0f, 8.0f);
  std::vector<Told> t = listen(player, 60L * 6000);
  int seen[6] = {};
  bool twice = false;
  for (size_t i = 0; i < t.size(); ++i) {
    if (t[i].on.empty()) continue;
    const kit::StepNote& n = t[i].on[0];
    ++seen[n.id + (n.frequency > 1.5f * kHz[n.id] ? 3 : 0)];
    for (size_t k = i; k-- > 0;) {
      if (t[k].on.empty()) continue;
      twice = twice || t[k].on[0].frequency == n.frequency;
      break;
    }
  }
  int least = seen[0], most = seen[0], all = 0;
  for (int s : seen) {
    least = std::min(least, s);
    most = std::max(most, s);
    all += s;
  }
  EXPECT(all > 5000 && !twice, "chance never gives the same note twice running");
  EXPECT(least > 0.9 * all / 6 && most < 1.1 * all / 6, "chance gives every note as often");
}

void test_keys_in_flight() {
  // Going up a c e, b comes while c sounds: the way goes on up, and b has its
  // turn in the next round. Then c is let go while b sounds: e is next.
  begin(player, 48000.0f, "ace", kit::kUp);
  std::vector<Told> t = listen(player, 6000 + 2000);
  player.note_on(1, kHz[1], 0.5f);
  std::vector<Told> more = listen(player, 15000);  // four steps have begun
  t.insert(t.end(), more.begin(), more.end());
  expect_tune(tune(t, kHz), "a c e a", "a key that comes on the way up waits for its turn");
  more = listen(player, 6000);
  expect_tune(tune(more, kHz), "b", "and has it in the next round");
  player.note_off(2);
  more = listen(player, 2 * 6000);
  expect_tune(tune(more, kHz), "e a", "a key that has gone is stepped over");

  // The key that sounds is let go: its note ends on that sample, the others
  // go on at their time.
  begin(player, 48000.0f, "abc", kit::kUp);
  player.set_gate(1.0f);
  listen(player, 1000);
  player.note_off(0);
  t = listen(player, 11000, 1000);
  EXPECT(t.size() == 2 && t[0].at == 1000 && t[0].off.size() == 1 && t[0].off[0].id == 0 && t[0].on.empty(),
         "a key let go inside its step ends its note at once");
  EXPECT(t.size() == 2 && t[1].at == 6000 && t[1].on.size() == 1 && t[1].on[0].id == 1 && t[1].off.empty(),
         "the steps go on in time");

  // All let go: silence, and the next key is step one at once.
  player.note_off(1);
  player.note_off(2);
  EXPECT(!player.running(), "with no key the player stands");
  t = listen(player, 7000);
  EXPECT(t.size() == 1 && t[0].at == 0 && t[0].on.empty(), "what sounded ends, and nothing comes after it");
  player.note_on(5, kHz[5], 0.25f);
  t = listen(player, 7000);
  EXPECT(t.size() == 2 && t[0].at == 0 && t[0].step == 0 && t[0].on[0].gain == 0.25f && t[1].at == 6000,
         "the first key after silence is step one on its own sample");

  // One id down, elsewhere, and back, then one off: nothing stays.
  begin(player, 48000.0f, "", kit::kUp);
  player.set_gate(1.0f);
  int open = 0;
  const float pitches[3] = {220.0f, 330.0f, 220.0f};
  for (float hz : pitches) {
    player.note_on(9, hz, 0.5f);
    for (const Told& e : listen(player, 500)) open += static_cast<int>(e.on.size()) - static_cast<int>(e.off.size());
  }
  EXPECT(player.held() == 1 && open == 1, "one id is one key");
  player.note_off(9);
  for (const Told& e : listen(player, 20000)) open += static_cast<int>(e.on.size()) - static_cast<int>(e.off.size());
  EXPECT(open == 0 && player.held() == 0, "one id pressed three times is let go once");

  // A chord whose fingers land one after another: together from 60 ms on
  // they wait for their step, within it they join the first.
  begin(player, 48000.0f, "a", kit::kTogether);
  player.set_gate(1.0f);
  t = listen(player, 480);
  player.note_on(1, kHz[1], 0.5f);
  player.note_on(2, kHz[2], 0.5f);
  more = listen(player, 2520 + 480, 480);
  t.insert(t.end(), more.begin(), more.end());
  player.note_on(3, kHz[3], 0.5f);
  more = listen(player, 6000 - 3480 + 1, 3480);
  t.insert(t.end(), more.begin(), more.end());
  expect_tune(tune(t, kHz), "a bc abcd", "late fingers of the first chord join it");
  EXPECT(t.size() == 3 && t[1].at == 480 && t[2].at == 6000 && t[2].off.size() == 3, "and end with it");

  // A finger that lands on the very sample the gate closes, or the next step
  // begins, waits for its own step; one that is up again before any sample
  // was never there.
  begin(player, 48000.0f, "a", kit::kTogether);
  player.set_rate(300.0f, 4.0f);  // 2400 samples a step, less than 60 ms
  listen(player, 1200);
  player.note_on(1, kHz[1], 0.5f);
  t = listen(player, 1201, 1200);
  EXPECT(t.size() == 2 && t[0].at == 1200 && t[0].off.size() == 1 && t[0].on.empty() && t[1].at == 2400 &&
             t[1].on.size() == 2,
         "a finger on the closing gate waits");
  begin(player, 48000.0f, "a", kit::kTogether);
  player.set_rate(300.0f, 4.0f);
  player.set_gate(1.0f);
  listen(player, 100);
  player.note_on(1, kHz[1], 0.5f);
  player.note_off(1);
  EXPECT(listen(player, 2300, 100).empty(), "a finger up again at once is not told of");
  player.note_on(2, kHz[2], 0.5f);
  t = listen(player, 1, 2400);
  EXPECT(t.size() == 1 && t[0].off.size() == 1 && t[0].on.size() == 2, "a finger on the next step is struck with it");

  // Switched off, it ends what sounds and keeps account of the keys; on again
  // it begins at step one with those that are down.
  begin(player, 48000.0f, "ab", kit::kUp);
  player.set_gate(1.0f);
  listen(player, 7000);
  player.set_on(false);
  player.note_on(2, kHz[2], 0.5f);
  player.note_off(0);
  t = listen(player, 20000);
  EXPECT(t.size() == 1 && t[0].at == 0 && t[0].off.size() == 1 && t[0].on.empty() && !player.running(),
         "switched off it ends what sounds and plays no more");
  player.set_on(true);
  t = listen(player, 12000);
  EXPECT(t.size() == 2 && t[0].at == 0 && t[0].step == 0, "switched on it begins at once");
  expect_tune(tune(t, kHz), "b c", "with the keys that are down");

  // More keys than there is room for: the oldest goes, nothing is lost count of.
  begin(player, 48000.0f, "", kit::kTogether);
  for (int k = 0; k < 20; ++k) player.note_on(k, 100.0f + 10.0f * static_cast<float>(k), 0.5f);
  t = listen(player, 100);
  EXPECT(player.held() == 8 && t.size() == 1 && t[0].on.size() == 8 && t[0].on[0].id == 12, "eight keys of twenty");
}

void test_rows() {
  // Holds and rests to the sample: strike, hold, hold, rest, strike, rest.
  const Step row[6] = {{Step::kPlay, 0, 1.0f}, {Step::kHold}, {Step::kHold}, {Step::kRest}, {Step::kPlay, 0, 0.5f},
                       {Step::kRest}};
  begin(player, 48000.0f, "ab", kit::kUp);
  player.set_row(row, 6);
  player.set_gate(0.5f);
  std::vector<Told> t = listen(player, 12 * 6000);
  const long at[8] = {0, 15000, 24000, 27000, 36000, 51000, 60000, 63000};
  bool right = t.size() == 8;
  for (size_t i = 0; right && i < 8; ++i) {
    right = t[i].at == at[i] && t[i].on.size() == (i % 2 == 0 ? 1u : 0u) && t[i].off.size() == (i % 2 == 0 ? 0u : 1u);
  }
  EXPECT(right, "a held step joins with no new attack and a rest is silent, to the sample");
  EXPECT(right && t[0].accent == 1.0f && t[2].accent == 0.5f && t[0].step == 0 && t[2].step == 4,
         "a step tells its accent and its number");
  expect_tune(tune(t, kHz), "a b a b", "rests and holds take no key");

  // A slide hands the voice on: no end, a new pitch.
  const Step slides[4] = {{Step::kPlay}, {Step::kSlide}, {Step::kRest}, {Step::kSlide}};
  begin(player, 48000.0f, "abc", kit::kUp);
  player.set_row(slides, 4);
  player.set_gate(0.5f);
  t = listen(player, 4 * 6000);
  EXPECT(t.size() == 5 && t[1].at == 6000 && t[1].slid && t[1].off.size() == 1 && t[1].off[0].id == 0 &&
             t[1].on.size() == 1 && t[1].on[0].id == 1,
         "a slide goes on from the note that sounds");
  EXPECT(t.size() == 5 && t[2].at == 9000 && t[3].at == 18000 && !t[3].slid, "a slide out of a rest is struck");

  // Offsets in keys of the chord, from the lowest: past the end, the next octave.
  const Step walk[8] = {{Step::kPlay, 0}, {Step::kPlay, 1}, {Step::kPlay, 2},  {Step::kPlay, 3},
                        {Step::kPlay, 4}, {Step::kPlay, 6}, {Step::kPlay, -1}, {Step::kPlay, -4}};
  begin(player, 48000.0f, "bac", kit::kLowest);
  player.set_row(walk, 8);
  expect_tune(tune(listen(player, 8 * 6000), kHz), "a b c a' b' a'' c, c,,", "a row walks on the keys of the chord");
  begin(player, 48000.0f, "a", kit::kLowest);
  player.set_row(walk, 8);
  expect_tune(tune(listen(player, 4 * 6000), kHz), "a a' a'' a'''", "on one key it walks in octaves");

  // A row of five against an order of three: each keeps its own count.
  const Step five[5] = {{Step::kPlay}, {Step::kPlay}, {Step::kRest}, {Step::kPlay}, {Step::kPlay}};
  begin(player, 48000.0f, "abc", kit::kUp);
  player.set_row(five, 5);
  expect_tune(tune(listen(player, 10 * 6000), kHz), "a b c a b c a b", "a row and an order turn apart");

  // Exchanged while it runs, for a shorter one and for none.
  listen(player, 4 * 6000);
  player.set_row(row, 2);
  listen(player, 6000);
  EXPECT(player.step() < 2, "a shorter row is entered inside it");
  player.set_row(nullptr, 0);
  t = listen(player, 3 * 6000);
  EXPECT(tune(t, kHz).size() == 5, "no row is a step that plays");
}

void test_chance() {
  // Thinning takes notes away and leaves the others where and what they were.
  begin(player, 48000.0f, "abcd", kit::kByChance, 2, 11);
  player.set_rate(6000.0f, 8.0f);
  const std::vector<Told> full = listen(player, 60L * 4000);
  for (float chance : {0.75f, 0.3f}) {
    begin(player, 48000.0f, "abcd", kit::kByChance, 2, 11);
    player.set_rate(6000.0f, 8.0f);
    player.set_chance(chance);
    const std::vector<Told> thin = listen(player, 60L * 4000);
    size_t k = 0;
    long struck = 0, all = 0;
    bool same = true;
    for (const Told& t : full) {
      if (t.on.empty()) continue;
      ++all;
      while (k < thin.size() && (thin[k].on.empty() || thin[k].at < t.at)) ++k;
      if (k >= thin.size() || thin[k].at != t.at) continue;
      ++struck;
      same = same && thin[k].on[0].frequency == t.on[0].frequency && thin[k].random == t.random;
    }
    EXPECT_NEAR(static_cast<double>(struck) / static_cast<double>(all), chance, 0.03, "chance is how often a step sounds");
    EXPECT(same, "the notes that chance leaves are the ones that were there");
    EXPECT(!thin.empty() && thin[0].at == 0, "the first key is answered whatever the chance");
  }

  // The same seed gives the same notes, another seed others; a step's own
  // chance counts from the first step on.
  const Step row[2] = {{Step::kPlay, 0, 0.0f, 0.5f}, {Step::kPlay}};
  std::vector<long> times[3];
  for (int pass = 0; pass < 3; ++pass) {
    begin(player, 48000.0f, "ab", kit::kUp, 1, pass == 2 ? 5u : 4u);
    player.set_row(row, 2);
    for (const Told& t : listen(player, 200L * 6000)) {
      if (!t.on.empty()) times[pass].push_back(t.at);
    }
  }
  EXPECT(times[0] == times[1], "the same seed plays the same");
  EXPECT(times[0] != times[2], "another seed plays otherwise");
  EXPECT_NEAR(times[0].size(), 150.0, 20.0, "a step has a chance of its own");
}

void test_latch() {
  begin(player, 48000.0f, "", kit::kUp);
  player.set_latch(true);
  player.note_on(0, kHz[0], 0.5f);
  player.note_on(1, kHz[1], 0.5f);
  listen(player, 1000);
  player.note_off(0);
  player.note_off(1);
  std::vector<Told> t = listen(player, 23000, 1000);
  expect_tune(tune(t, kHz), "b a b", "latched keys play on with no finger down");
  // A new chord takes the old one's place, and the steps stay in time.
  listen(player, 1000);
  player.note_on(2, kHz[2], 0.5f);
  player.note_on(3, kHz[3], 0.5f);
  EXPECT(player.held() == 2, "the first key after all are up begins a new chord");
  t = listen(player, 17000, 25000);
  EXPECT(t.size() >= 3 && t[0].at == 27000 && t[0].on.empty(), "what sounded of the old chord has its gate");
  EXPECT(t.size() >= 3 && t[1].at == 30000 && t[1].on.size() == 1 && t[1].on[0].id == 2, "and the steps run on");
  player.note_off(2);
  player.set_latch(false);
  EXPECT(player.held() == 1 && player.running(), "latch off lets go what no finger holds");
  player.note_off(3);
  EXPECT(!player.running(), "and the last finger ends it");
}

// Anything at all, at random: what begins ends, once, and the lists stay whole.
void test_steps_at_random() {
  kit::Rng rng;
  rng.seed(99);
  long allocations = 0;
  static int open[64];
  for (int round = 0; round < 40; ++round) {
    player.init(48000.0f, static_cast<uint32_t>(round + 1));
    for (int& o : open) o = 0;
    bool sane = true;
    const long before = g_allocations;
    for (int i = 0; i < 60000; ++i) {
      if (rng.uniform() < 0.004f) {
        const int id = static_cast<int>(rng.uniform() * 14.0f);
        switch (static_cast<int>(rng.uniform() * 14.0f)) {
          case 0: case 1: case 2: case 3: case 4:
            player.note_on(id, 60.0f + 900.0f * rng.uniform(), rng.uniform());
            break;
          case 5: case 6: case 7: player.note_off(id); break;
          case 8: player.set_order(static_cast<int>(rng.uniform() * 9.0f)); break;
          case 9: player.set_octaves(static_cast<int>(rng.uniform() * 5.0f)); break;
          case 10: {
            Step row[16];
            for (Step& s : row) {
              s.kind = static_cast<Step::Kind>(static_cast<int>(rng.uniform() * 4.0f));
              s.offset = static_cast<int>(rng.bipolar() * 6.0f);
              s.chance = 0.5f + rng.uniform();
            }
            player.set_row(row, 1 + static_cast<int>(rng.uniform() * 16.0f));
            break;
          }
          case 11: player.set_rate(100.0f + 4000.0f * rng.uniform(), 4.0f); player.set_gate(1.2f * rng.uniform()); break;
          case 12: player.set_on(rng.uniform() < 0.7f); player.set_latch(rng.uniform() < 0.3f); player.set_swing(rng.uniform()); break;
          default:
            if (rng.uniform() < 0.3f) player.restart();
            if (rng.uniform() < 0.1f) player.stop();
            break;
        }
      }
      if (!player.tick()) continue;
      const kit::StepEvent& e = player.event();
      for (int k = 0; k < e.offs; ++k) --open[e.off[k].id];
      for (int k = 0; k < e.ons; ++k) ++open[e.on[k].id];
      int now = 0;
      for (int k = 0; k < 14; ++k) {
        sane = sane && open[k] >= 0 && open[k] <= 1;
        now += open[k];
      }
      sane = sane && now == player.sounding() && (e.offs > 0 || e.ons > 0);
    }
    player.stop();
    if (player.tick()) {
      for (int k = 0; k < player.event().offs; ++k) --open[player.event().off[k].id];
    }
    allocations += g_allocations - before;
    for (int o : open) sane = sane && o == 0;
    EXPECT(sane, "whatever is pressed and turned, every note that begins ends once");
  }
  EXPECT(allocations == 0, "the player allocates nothing");

  // Nonsense.
  const float nan = std::numeric_limits<float>::quiet_NaN();
  begin(player, 48000.0f, "", kit::kUp);
  player.note_on(1, nan, 0.5f);
  player.note_on(1, -4.0f, 0.5f);
  player.note_on(1, 220.0f, nan);
  player.note_off(77);
  EXPECT(player.held() == 0 && !player.running() && !player.tick(), "what is no key is no key");
  player.set_rate(nan, 4.0f);
  player.set_gate(nan);
  player.set_swing(nan);
  player.set_chance(nan);
  player.set_order(-3);
  player.set_octaves(0);
  player.note_on(1, 220.0f, 0.5f);
  EXPECT(player.tick() && player.event().ons == 1, "settings that are no numbers leave it playing");
  player.set_rate(1.0e9f, 1.0e9f);
  EXPECT(listen(player, 1600).size() <= 201, "no rate is over a step in 16 samples");
}

void cost_of_steps() {
  begin(player, 48000.0f, "abcdefgh", kit::kUpDown, 3);
  player.set_rate(150.0f, 8.0f);
  long events = 0;
  report_cost("steps, 8 keys at 20 a second,", 60.0f, 48000.0f, [&] {
    for (long i = 0; i < 60L * 48000; ++i) events += player.tick() ? 1 : 0;
  });
  EXPECT(events == 2 * 1200, "all of them");
}

// --- the spring tank -----------------------------------------------------------------------------

kit::SpringTank tank;

struct Springs {
  std::vector<float> first, second;
};

Springs ring(kit::SpringTank& t, const std::vector<float>& in) {
  Springs out{std::vector<float>(in.size()), std::vector<float>(in.size())};
  for (size_t i = 0; i < in.size(); ++i) t.process(in[i], &out.first[i], &out.second[i]);
  return out;
}
std::vector<float> ring_mono(kit::SpringTank& t, const std::vector<float>& in) {
  std::vector<float> out(in.size());
  for (size_t i = 0; i < in.size(); ++i) out[i] = t.process(in[i]);
  return out;
}

// A soft burst of a tone, 20 ms long, and `seconds` in all.
std::vector<float> burst(double hz, float rate, double seconds) {
  std::vector<float> x(static_cast<size_t>(seconds * rate), 0.0f);
  const size_t n = static_cast<size_t>(0.02 * rate);
  for (size_t i = 0; i < n; ++i) {
    const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n));
    x[i] = static_cast<float>(w * std::sin(2.0 * kPi * hz * static_cast<double>(i) / rate));
  }
  return x;
}

// When the burst has come through, in ms: the middle of the energy of the
// loudest 20 ms that begin within `about` ± `reach` ms.
double arrival(const std::vector<float>& y, float rate, double about, double reach) {
  const long n = static_cast<long>(0.02 * rate);
  const long lo = std::max(0L, static_cast<long>((about - reach) * 0.001 * rate));
  const long hi = static_cast<long>((about + reach) * 0.001 * rate);
  double best = -1.0;
  long from = lo;
  for (long s = lo; s <= hi; s += 4) {
    const double e = rms(y, static_cast<size_t>(s), static_cast<size_t>(s + n));
    if (e > best) {
      best = e;
      from = s;
    }
  }
  double energy = 0.0, moment = 0.0;
  for (long i = from; i < from + n; ++i) {
    const double e = static_cast<double>(y[static_cast<size_t>(i)]) * y[static_cast<size_t>(i)];
    energy += e;
    moment += e * static_cast<double>(i);
  }
  return moment / energy / rate * 1000.0 - 10.0;
}

void plain_tank(float rate, float first_ms, float second_ms) {
  tank.init(rate, 1);
  tank.set_drift(0.0f);
  tank.set_dark(0.0f);
  tank.set_decay(12.0f);
  tank.set_times(first_ms, second_ms);
}

void test_tank_times_and_chirp() {
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    plain_tank(rate, 29.0f, 37.0f);
    Springs y = ring(tank, burst(600.0, rate, 0.3));
    EXPECT_NEAR(arrival(y.first, rate, 29.0, 9.0), 29.0, 0.4, "the first spring answers after its time");
    EXPECT_NEAR(arrival(y.second, rate, 37.0, 9.0), 37.0, 0.4, "the second after its own");
    EXPECT_NEAR(arrival(y.first, rate, 87.0, 9.0), 87.0, 1.0, "the next echo is two crossings later");
    EXPECT_NEAR(arrival(y.first, rate, 145.0, 9.0), 145.0, 1.6, "and the next two more");
    plain_tank(rate, 20.0f, 45.0f);
    tank.set_size(1.5f);
    y = ring(tank, burst(600.0, rate, 0.2));
    EXPECT_NEAR(arrival(y.first, rate, 30.0, 9.0), 30.0, 0.5, "size scales the first time");
    EXPECT_NEAR(arrival(y.second, rate, 67.5, 9.0), 67.5, 0.5, "and the second");

    // The chirp: the higher the later, and three times as much at the second
    // echo, which has crossed three times.
    double last = 0.0;
    std::printf("  tank %.0f Hz, first echo at:", rate);
    for (double hz : {500.0, 1000.0, 2000.0, 3000.0, 3500.0, 4000.0}) {
      plain_tank(rate, 29.0f, 37.0f);
      const double at = arrival(ring(tank, burst(hz, rate, 0.3)).first, rate, 33.0, 14.0);
      std::printf(" %.0f Hz %.1f ms", hz, at);
      EXPECT(at > last, "the higher a wave the later it comes");
      last = at;
    }
    std::printf("\n");
    EXPECT(last > 36.0, "the top is dragged far behind");
    plain_tank(rate, 29.0f, 37.0f);
    y = ring(tank, burst(3000.0, rate, 0.3));
    const double once = arrival(y.first, rate, 32.0, 10.0) - 29.0;
    const double thrice = arrival(y.first, rate, 94.0, 14.0) - 87.0;
    EXPECT(once > 1.5 && once < 4.5, "3 kHz is a few milliseconds behind at the first echo");
    EXPECT_NEAR(thrice / once, 3.0, 0.45, "and three times as far behind at the second");
  }
  // Tension: slack spreads the chirp over the band, taut keeps it at the top.
  double behind[2];
  for (int k = 0; k < 2; ++k) {
    plain_tank(48000.0f, 29.0f, 37.0f);
    tank.set_tension(static_cast<float>(k));
    behind[k] = arrival(ring(tank, burst(3000.0, 48000.0f, 0.2)).first, 48000.0f, 32.0, 10.0) - 29.0;
  }
  EXPECT(behind[0] > 2.0 * behind[1], "a slack coil drags the middle of its band behind, a taut one does not");

  // Thrown back upside down once on the way round: the second echo is the
  // first one turned over.
  plain_tank(48000.0f, 30.0f, 40.0f);
  const std::vector<float> in = burst(200.0, 48000.0f, 0.2);
  const std::vector<float> out = ring(tank, in).first;
  double one = 0.0, two = 0.0;
  for (size_t i = 0; i < 960; ++i) {
    one += static_cast<double>(in[i]) * out[i + 1440];
    two += static_cast<double>(in[i]) * out[i + 4320];
  }
  EXPECT(one > 0.0 && two < -0.5 * one, "each echo is the one before upside down");
}

// A tone that comes in over 200 ms, so that nothing but the tone goes in.
std::vector<float> soft_sine(float hz, float seconds, float rate, float gain = 1.0f) {
  std::vector<float> x = sine(hz, seconds, rate, gain);
  const size_t n = static_cast<size_t>(0.2f * rate);
  for (size_t i = 0; i < n; ++i) {
    x[i] *= static_cast<float>(0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / static_cast<double>(n)));
  }
  return x;
}

// The first spring's time to -60 dB at `hz`: a burst goes in, and what energy
// is still to come is read each time an echo has passed (at 29 ms, an echo
// every 58), between 3 and 45 dB down.
double burst_rt60(float rate, double hz, double decay) {
  const std::vector<float> y = ring(tank, burst(hz, rate, 0.4 + 1.5 * decay)).first;
  std::vector<double> left(y.size() + 1, 0.0);
  for (size_t i = y.size(); i-- > 0;) left[i] = left[i + 1] + static_cast<double>(y[i]) * y[i];
  double n = 0.0, st = 0.0, sd = 0.0, stt = 0.0, std_ = 0.0;
  for (int k = 0;; ++k) {
    const double t = 0.02 + 0.058 * k;
    const size_t at = static_cast<size_t>(t * rate);
    if (at >= y.size()) break;
    const double level = 10.0 * std::log10(left[at] / left[0]);
    if (level < -45.0) break;
    n += 1.0;
    st += t;
    sd += level;
    stt += t * t;
    std_ += t * level;
  }
  return -60.0 * (n * stt - st * st) / (n * std_ - st * sd);
}

void test_tank_decay() {
  for (float rate : {44100.0f, 48000.0f, 96000.0f}) {
    for (float decay : {0.7f, 2.0f, 6.0f}) {
      for (float dark : {0.0f, 0.5f, 1.0f}) {
        tank.init(rate, 1);
        tank.set_decay(decay);
        tank.set_dark(dark);
        const double share = 0.8 * std::pow(0.15 / 0.8, dark);
        tank.set_drift(0.0f);
        const double low = burst_rt60(rate, 200.0, decay);
        tank.clear();
        const double high = burst_rt60(rate, 2000.0, decay * share);
        std::printf("  tank %.0f Hz, decay %.1f s dark %.1f: lows %.2f s, 2 kHz %.2f s\n", rate, decay, dark, low, high);
        // (Where 2 kHz is to be gone at once the wire takes some of the lows too.)
        const double spared = dark < 1.0f ? 0.08 : (decay > 1.0f ? 0.25 : 0.45);
        EXPECT_NEAR(low / decay, 1.0, spared, "decay is the lows' time to -60 dB");
        EXPECT_NEAR(high / (decay * share), 1.0, 0.12, "dark is how much sooner 2 kHz is gone");
      }
    }
  }
}

void test_tank_level_and_band() {
  const float rate = 48000.0f;
  for (float decay : {0.4f, 2.0f, 8.0f}) {
    tank.init(rate, 1);
    tank.set_dark(0.0f);
    tank.set_decay(decay);
    kit::Svf in_band, out_band;
    in_band.set(1200.0f, 0.7f, rate);
    out_band = in_band;
    const std::vector<float> in = noise(6.0f, rate, 0.5f);
    double went = 0.0, came = 0.0;
    for (size_t i = 0; i < in.size(); ++i) {
      const double a = in_band.bandpass(in[i]), b = out_band.bandpass(tank.process(in[i]));
      if (i < in.size() / 2) continue;
      went += a * a;
      came += b * b;
    }
    EXPECT_NEAR(10.0 * std::log10(came / went), -3.0, 2.0, "noise comes out as loud whatever the decay");
  }
  // A tone standing on a resonance.
  double most = 0.0;
  for (float hz = 220.0f; hz < 260.0f; hz += 2.0f) {
    tank.init(rate, 1);
    tank.set_decay(3.0f);
    tank.set_drift(0.0f);
    most = std::max(most, peak(ring_mono(tank, sine(hz, 3.0f, rate)), 96000));
  }
  std::printf("  tank: a held tone stands up to %.1f dB over what went in\n", db(most));
  EXPECT(db(most) < 14.5, "a held tone stands no higher than it is said to");

  // Nothing over the transition frequency goes in, and none of it folds back
  // or comes up again as an image.
  for (double hz : {6000.0, 7300.0, 9000.0, 12100.0, 19000.0}) {
    tank.init(rate, 1);
    EXPECT(db(peak(ring_mono(tank, soft_sine(static_cast<float>(hz), 1.0f, rate)), 24000)) < -60.0,
           "what is over the springs' band is not heard");
  }
  tank.init(rate, 1);
  const std::vector<float> y = ring_mono(tank, soft_sine(1500.0f, 1.0f, rate));
  for (double image : {8100.0, 11100.0, 17700.0}) {
    EXPECT(tone_level(y, image, rate, 24000) < 0.0002 * tone_level(y, 1500.0, rate, 24000), "no images of the springs' rate");
  }
  // Bass: a third octave under the coil's corner and an octave lower again.
  double level[2];
  const float lows[2] = {60.0f, 30.0f};
  for (int k = 0; k < 2; ++k) {
    tank.init(rate, 1);
    tank.set_decay(0.2f);
    level[k] = rms(ring(tank, sine(lows[k], 3.0f, rate)).first, 48000);
  }
  EXPECT(db(level[0] / level[1]) > 5.0, "the coil gives less the lower it goes");
}

void test_tank_silence() {
  for (float rate : {44100.0f, 96000.0f}) {
    tank.init(rate, 1);
    EXPECT(tank.asleep() && tank.process(0.0f) == 0.0f, "a new tank is empty");
    tank.set_decay(1.0f);
    tank.set_tension(0.0f);
    std::vector<float> in = impulse(4.0f, rate);
    // No figure of it ever falls among the denormals: the processor would
    // have raised its flag for one.
    std::feclearexcept(FE_ALL_EXCEPT);
    const std::vector<float> y = ring_mono(tank, in);
    const bool underflow = std::fetestexcept(FE_UNDERFLOW) != 0;
    EXPECT(!underflow, "no denormals on the way to silence");
    size_t last = 0;
    for (size_t i = 0; i < y.size(); ++i) {
      if (y[i] != 0.0f) last = i;
    }
    const double seconds = static_cast<double>(last) / rate;
    EXPECT(tank.asleep() && seconds > 1.0 && seconds < 3.2, "after the last echo there is exact silence");
    EXPECT(peak(y, last > 100 ? last - 100 : 0) < 1.0e-6, "and nothing is cut off that could be heard");

    // Woken, it is the tank it was when new.
    tank.set_drift(0.0f);
    const std::vector<float> again = ring_mono(tank, in);
    tank.init(rate, 1);
    tank.set_drift(0.0f);
    tank.set_decay(1.0f);
    tank.set_tension(0.0f);
    EXPECT(ring_mono(tank, in) == again, "settings made while it is empty are there at once");
  }
}

void test_tank_moved() {
  // Settings thrown from end to end ten times a second under a steady low
  // tone, then moved by a twentieth of the way as a hand does. A click would be sound over
  // 1.2 kHz, where there is none: the reference is the same tone left alone.
  const float rate = 48000.0f;
  const std::vector<float> in = soft_sine(250.0f, 3.0f, rate, 0.5f);
  const auto edge = [&](int which, float share) {
    tank.init(rate, 1);
    tank.set_decay(2.0f);
    kit::Svf high[4];
    const float q[4] = {0.51f, 0.60f, 0.90f, 2.56f};
    for (int k = 0; k < 4; ++k) high[k].set(1200.0f, q[k], rate);
    double most = 0.0;
    for (size_t i = 0; i < in.size(); ++i) {
      if (i >= 48000 && i % 4800 == 0) {
        const float t = (i / 4800) % 2 == 0 ? 0.5f - 0.5f * share : 0.5f + 0.5f * share;
        if (which == 1) tank.set_decay(0.5f + 5.5f * t);
        if (which == 2) tank.set_dark(t);
        if (which == 3) tank.set_tension(t);
        if (which == 4) tank.set_drift(t);
        if (which == 5) tank.set_size(0.8f + 0.5f * t);
      }
      float h = tank.process(in[i]);
      for (kit::Svf& section : high) h = section.highpass(h);
      if (i > 48000) most = std::max(most, std::fabs(static_cast<double>(h)));
    }
    return db(most);
  };
  const double alone = edge(0, 1.0f);
  const char* names[] = {"", "decay", "dark", "tension", "drift", "size"};
  std::printf("  tank over 1.2 kHz with a tone of 250 Hz inside: left alone %.1f dB", alone);
  for (int which = 1; which <= 5; ++which) {
    const double thrown = edge(which, 1.0f), moved = edge(which, 0.05f);
    std::printf(", %s %.1f and %.1f", names[which], thrown, moved);
    EXPECT(thrown < -40.0, "a setting thrown from end to end bends what is inside and does not click");
    // (Set at once, without the glide, the size leaves -15 dB here and the tension -39.)
    EXPECT(moved < (which == 5 ? -55.0 : alone + 3.0), "a setting moved a little is not heard as a step");
  }
  std::printf("\n");
}

void test_tank_at_random() {
  // Anything at any moment, loud: bounded, and nothing allocated.
  kit::Rng rng;
  rng.seed(5);
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float inf = std::numeric_limits<float>::infinity();
  const float rates[] = {8000.0f, 22050.0f, 44100.0f, 96000.0f, 192000.0f, nan};
  for (float rate : rates) {
    const long before = g_allocations;
    tank.init(rate, 3);
    float most = 0.0f;
    bool sane = true;
    for (int i = 0; i < 400000; ++i) {
      if (rng.uniform() < 0.0005f) {
        const float v = rng.uniform();
        switch (static_cast<int>(rng.uniform() * 8.0f)) {
          case 0: tank.set_decay(12.0f * v); break;
          case 1: tank.set_dark(v); break;
          case 2: tank.set_tension(v); break;
          case 3: tank.set_size(3.0f * v); break;
          case 4: tank.set_times(100.0f * v, 100.0f * rng.uniform()); break;
          case 5: tank.set_drift(v); break;
          case 6: tank.set_decay(v < 0.5f ? nan : inf); tank.set_size(nan); tank.set_dark(-inf); break;
          default: break;
        }
      }
      float x = rng.bipolar();
      if (i % 5000 == 0) x = nan;
      if (i % 7001 == 0) x = -inf;
      float a, b;
      tank.process(x, &a, &b);
      sane = sane && a - a == 0.0f && b - b == 0.0f;
      most = std::max(most, std::max(std::fabs(a), std::fabs(b)));
    }
    EXPECT(sane && most < 12.0f, "the tank stays bounded whatever is done to it");
    EXPECT(g_allocations == before, "the tank allocates nothing");
  }

  // The same seed, the same tail; another seed, another swing.
  std::vector<float> tails[3];
  for (int pass = 0; pass < 3; ++pass) {
    tank.init(48000.0f, pass == 2 ? 2u : 1u);
    tank.set_drift(1.0f);
    tails[pass] = ring_mono(tank, impulse(1.5f, 48000.0f));
  }
  EXPECT(tails[0] == tails[1] && tails[0] != tails[2], "a tank is its seed's");
  tank.init(48000.0f, 1);
  tank.set_drift(1.0f);
  const Springs apart = ring(tank, impulse(1.5f, 48000.0f));
  double off = 0.0;
  for (size_t i = 0; i < apart.first.size(); ++i) {
    off = std::max(off, std::fabs(static_cast<double>(apart.first[i]) + apart.second[i] - tails[0][i]));
  }
  EXPECT(off < 1.0e-6, "one pickup is the sum of the two springs");
}

void cost_of_tank() {
  float sum = 0.0f;
  for (float rate : {48000.0f, 96000.0f}) {
    tank.init(rate, 1);
    report_cost("spring tank", 20.0f, rate, [&] {
      for (long i = 0; i < static_cast<long>(20.0f * rate); ++i) sum += tank.process(i % 999 == 0 ? 1.0f : 0.0f);
    });
  }
  EXPECT(sum - sum == 0.0f, "finite");
}

}  // namespace

int main() {
  test_step_times();
  test_gate_swing_rate();
  test_orders();
  test_keys_in_flight();
  test_rows();
  test_chance();
  test_latch();
  test_steps_at_random();
  cost_of_steps();
  test_tank_times_and_chirp();
  test_tank_decay();
  test_tank_level_and_band();
  test_tank_silence();
  test_tank_moved();
  test_tank_at_random();
  cost_of_tank();
  return finish("studio_kit");
}
