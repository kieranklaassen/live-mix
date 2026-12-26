#pragma once

// The rows of Step Line: up to sixteen steps each, four to a beat. A step
// strikes, holds on, rests, or slides on to a note of its own without a new
// attack. Its offset counts keys of the held chord from the one the way of
// playing gives, and past the chord's end it goes on in the next octave, so
// one key alone gives octaves and a chord gives its own tune.

#include "../../kit/steps.h"

namespace livemix {
namespace step_line_rows {

struct Row {
  int count;
  float swing;  // 0 even, 1 as in triplets
  kit::RowStep steps[16];
};

constexpr kit::RowStep play(int offset = 0, float accent = 0.0f, float chance = 1.0f) {
  return {kit::RowStep::kPlay, offset, accent, chance};
}
constexpr kit::RowStep slide(int offset, float accent = 0.0f) {
  return {kit::RowStep::kSlide, offset, accent, 1.0f};
}
constexpr kit::RowStep hold() { return {kit::RowStep::kHold, 0, 0.0f, 1.0f}; }
constexpr kit::RowStep rest() { return {kit::RowStep::kRest, 0, 0.0f, 1.0f}; }

constexpr int kNumRows = 12;

// In the order of the Row control.
constexpr Row kRows[kNumRows] = {
    // Straight: every step strikes, the first of four a little harder.
    {4, 0.0f, {play(0, 0.6f), play(), play(0, 0.25f), play()}},
    // With rests: x.xx .x.x
    {8, 0.0f, {play(0, 0.8f), rest(), play(), play(0, 0.3f), rest(), play(0, 0.7f), rest(), play()}},
    // Off the beat: the beat itself is empty.
    {8, 0.0f, {rest(), rest(), play(0, 0.7f), play(), rest(), rest(), play(1, 0.9f), rest()}},
    // Long and short.
    {8, 0.0f, {play(0, 0.7f), hold(), hold(), play(2), play(1, 0.5f), hold(), hold(), rest()}},
    // Held in threes: 3 3 3 3 2 2, each held to its end, low and high in turn.
    {16, 0.0f,
     {play(0, 0.8f), hold(), hold(), play(3), hold(), hold(), play(1, 0.5f), hold(), hold(), play(4), hold(),
      hold(), play(0, 0.6f), hold(), play(2), hold()}},
    // Walking: two steps a note, through the chord and back.
    {16, 0.0f,
     {play(0, 0.7f), hold(), play(1), hold(), play(2, 0.4f), hold(), play(3), hold(), play(4, 0.6f), hold(),
      play(3), hold(), play(2, 0.4f), hold(), play(1), hold()}},
    // Rubber: every struck note is bent on to the next.
    {8, 0.0f,
     {play(0, 0.8f), slide(1), hold(), slide(0), rest(), play(0, 0.4f), slide(-1), rest()}},
    // Gallop: long short short, leaning.
    {4, 0.0f, {play(0, 0.8f), rest(), play(0, 0.1f), play(1, 0.2f)}},
    // Shuffle: the second of each pair comes late, and is an octave up now and then.
    {8, 1.0f,
     {play(0, 0.8f), play(0), rest(), play(1, 0.3f), play(0, 0.5f), rest(), play(1), play(2, 0.4f)}},
    // Sixteen wide: far leaps both ways, no two halves alike.
    {16, 0.0f,
     {play(0, 1.0f), play(3), rest(), play(-1, 0.5f), play(4, 0.4f), hold(), rest(), play(0, 0.7f), play(5),
      rest(), play(-2, 0.8f), slide(0), rest(), play(6, 0.3f), play(2), rest()}},
    // Now and then: most steps are drawn anew each time round.
    {16, 0.0f,
     {play(0, 0.8f), rest(), play(1, 0.2f, 0.35f), play(0, 0.0f, 0.5f), rest(), play(2, 0.4f, 0.6f), rest(),
      play(3, 0.0f, 0.3f), play(0, 0.6f, 0.7f), rest(), play(-1, 0.3f, 0.5f), rest(), play(4, 0.0f, 0.4f),
      play(1, 0.2f, 0.4f), rest(), play(5, 0.5f, 0.3f)}},
    // Long held: one breath of sixteen steps that moves twice.
    {16, 0.0f,
     {play(0, 0.4f), hold(), hold(), hold(), hold(), hold(), slide(1), hold(), hold(), hold(), hold(), hold(),
      slide(-1), hold(), hold(), rest()}},
};

}  // namespace step_line_rows
}  // namespace livemix
