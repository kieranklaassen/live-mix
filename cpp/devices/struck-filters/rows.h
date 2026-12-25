#pragma once

// The rows the pulse of Struck Filters plays: sixteen steps at most, four to
// a beat. A step's offset says which of the held keys it strikes when they
// are played as a kit, counted from the lowest, which is the bass drum; with
// fewer keys down than the row asks for, the count goes on in the next
// octave. The other ways of playing choose the key by themselves and leave
// the offsets out.

#include "../../kit/kit.h"
#include "../../kit/steps.h"

namespace livemix {
namespace struck_filters_rows {

struct Row {
  int steps;
  kit::RowStep step[16];
};

constexpr kit::RowStep hit(int drum, float accent, float chance = 1.0f) {
  return {kit::RowStep::kPlay, drum, accent, chance};
}
constexpr kit::RowStep rest() { return {kit::RowStep::kRest, 0, 0.0f, 1.0f}; }

constexpr int kNumRows = 8;

constexpr Row kRows[kNumRows] = {
    // Even: one stroke a beat, bass drum and answer in turn.
    {8, {hit(0, 1.0f), rest(), rest(), rest(), hit(1, 0.5f), rest(), rest(), rest()}},
    // Heartbeat: two strokes close together, the second softer, then a wait.
    {8, {hit(0, 1.0f), rest(), hit(0, 0.35f), rest(), rest(), rest(), rest(), rest()}},
    // Four square: bass drum and answer in turn on the beats, ticks between.
    {16,
     {hit(0, 1.0f), rest(), hit(2, 0.3f), rest(), hit(1, 0.9f), rest(), hit(2, 0.4f), hit(0, 0.3f, 0.7f), hit(0, 0.9f),
      rest(), hit(2, 0.3f), hit(3, 0.2f, 0.6f), hit(1, 1.0f), rest(), hit(2, 0.4f), hit(4, 0.1f, 0.5f)}},
    // Off the beat: nothing on the beat after the first.
    {16,
     {hit(0, 0.7f), rest(), rest(), hit(1, 0.9f), rest(), rest(), hit(2, 0.6f), rest(), rest(), hit(1, 0.3f),
      rest(), hit(0, 1.0f), rest(), rest(), hit(3, 0.5f), rest()}},
    // Threes: three, three and two, with nothing in the gaps.
    {8, {hit(0, 1.0f), rest(), rest(), hit(1, 0.7f), rest(), rest(), hit(2, 0.5f), rest()}},
    // Broken: a beat that stumbles, with holes in it, some of its strokes only now and then.
    {16,
     {hit(0, 1.0f), rest(), rest(), hit(1, 0.9f), rest(), rest(), rest(), hit(0, 0.5f), rest(), rest(),
      hit(2, 0.2f, 0.6f), rest(), rest(), hit(1, 1.0f), hit(3, 0.1f, 0.5f), rest()}},
    // Running: every step, rising to the next beat.
    {16,
     {hit(0, 1.0f), hit(2, 0.0f), hit(1, 0.2f), hit(3, 0.4f), hit(0, 0.7f), hit(2, 0.0f), hit(1, 0.2f), hit(3, 0.4f),
      hit(0, 0.8f), hit(2, 0.0f), hit(1, 0.2f), hit(4, 0.4f), hit(0, 0.6f), hit(3, 0.3f), hit(2, 0.5f), hit(1, 0.8f)}},
    // Slow drips: far apart, and never quite when one waits for them.
    {16,
     {hit(0, 0.7f), rest(), rest(), rest(), rest(), rest(), rest(), hit(2, 0.3f, 0.8f), rest(), rest(), hit(4, 0.9f),
      rest(), rest(), rest(), rest(), hit(3, 0.1f, 0.5f)}},
};

}  // namespace struck_filters_rows
}  // namespace livemix
