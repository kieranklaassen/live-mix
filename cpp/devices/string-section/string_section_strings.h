#pragma once

#include "string_section_four.h"

namespace livemix {
namespace string_section {

// Four strings under four bows, one for each player of a row of four. They share
// nothing but the time it takes to work them out.
//
//      finger                  bow                     bridge
//        │◄──── nut line ───────●──── bridge line ──────►│
//
// The hair holds a string or lets it slip, and the rosin decides which: firm while
// it is cold, soft once a slip has warmed it. What the hair pulls at is the skin of
// the string, so part of every jolt goes into a twist. A quick one runs off and is
// lost; a slow one is held by the short end of the string like a spring, or the bow
// would roll a string along that it ought to draw aside.
// Nothing here says how loud or how bright a player is: that comes from how fast
// the bow goes, how heavily it lies and where it stands.
class Strings {
 public:
  // Long enough for the lowest bass at 192 kHz. At half that rate and under only half
  // of a line is gone round, so that no more of it has to stay near at hand.
  static constexpr int kLine = 8192;

  void set_rate(float rate) { mask_ = (rate > 100000.0f ? kLine : kLine / 2) - 1; }
  float longest() const { return static_cast<float>(mask_ - 7); }

  void silence() {
    for (int p = 0; p < 4; ++p) {
      for (int i = 0; i < kLine + 4; ++i) nut_[p][i] = bridge_[p][i] = 0.0f;
    }
    const Four z = four(0.0f);
    loss = stiff_x1 = stiff_y1 = edge = heat = turned_ = z;
    speed = speed_step = weight = weight_step = push = push_step = fade = fade_step = z;
    loss_a = loss_gain = stiff_a = edge_a = nut_step = bridge_step = z;
    // Nor does a player who has not begun yet keep anything of the note they had before.
    twist = springs = warm = extra = heats = cools = grain = rough = rub = z;
    a = both = inverse = four(1.0f);
    nut_delay = old_nut = four(100.0f);
    bridge_delay = four(10.0f);
    write_ = 0;
  }

  // What each player asks of the string, and how far it moves with each sample.
  Four speed = {}, speed_step = {}, weight = {}, weight_step = {};
  Four nut_delay = {100, 100, 100, 100}, nut_step = {}, bridge_delay = {10, 10, 10, 10}, bridge_step = {};
  Four loss_a = {}, loss_gain = {}, stiff_a = {}, edge_a = {};
  Four a = {1, 1, 1, 1}, both = {1, 1, 1, 1}, inverse = {1, 1, 1, 1};  // how easily the string moves; with its twist; and one over it
  Four twist = {}, springs = {}, warm = {}, extra = {}, heats = {}, cools = {}, grain = {}, rough = {}, rub = {};
  Four push = {}, push_step = {};
  // A finger that falls: the old length, how much of it is still heard.
  Four old_nut = {100, 100, 100, 100}, fade = {}, fade_step = {};
  Chance hair;

  // `n` samples of the wave each string brings to its bridge, and of the hair's
  // own noise while it slips.
  template <bool kFalls>
  void run(int n, Four* wave, Four* hiss) {
    Four v = speed, w = weight, nd = nut_delay, bd = bridge_delay, ls = loss, x1 = stiff_x1, y1 = stiff_y1, ed = edge, ht = heat,
         pu = push, fd = fade, tw = turned_;
    Chance chance = hair;
    int at = write_;
    const int mask = mask_;
    const Four one = four(1.0f), tiny = four(1.0e-20f), zero = four(0.0f);
    for (int i = 0; i < n; ++i) {
      Four came = read(bridge_, bd, at, mask);
      ed = came + (ed - came) * edge_a;
      wave[i] = ed;
      Four x = read(nut_, nd, at, mask);
      if (kFalls) {
        x += (read(nut_, old_nut, at, mask) - x) * fd;
        fd = most(fd - fade_step, zero);
      }
      ls = loss_gain * x + ls * loss_a + tiny;
      const Four s1 = stiff_a * (ls - y1) + x1;
      x1 = ls;
      y1 = s1;
      const Four from_nut = -s1, from_bridge = -ed;
      const Four noise = chance.next();
      const Four skin = from_nut + from_bridge - v * (one + rough * noise) - tw;
      const Four hold = -skin * inverse;
      const Four grip = w * (warm + extra / (one + ht + ht * ht)) * (one + grain * noise);
      const Four pull = most(least(hold, grip), -grip);
      const Four slip = size_of(skin + pull * both);
      ht = (ht + heats * slip) * cools;
      tw += springs * (pull * twist - tw);
      hiss[i] = noise * (slip + rub);
      const Four f = (pull + pu) * a;
      put(nut_, at, mask, from_bridge + f);
      put(bridge_, at, mask, from_nut + f);
      at = (at + 1) & mask;
      v += speed_step;
      w += weight_step;
      nd += nut_step;
      bd += bridge_step;
      pu = most(pu + push_step, zero);
    }
    speed = v;
    weight = w;
    nut_delay = nd;
    bridge_delay = bd;
    loss = ls;
    stiff_x1 = x1;
    stiff_y1 = y1;
    edge = ed;
    heat = ht;
    turned_ = tw;
    push = pu;
    fade = fd;
    hair = chance;
    write_ = at;
  }

 private:
  // The lines carry their first samples once more behind their end, so that four
  // in a row can be read from anywhere.
  static Four read(const float (*line)[kLine + 4], Four delay, int at, int mask) {
#if defined(__wasm_simd128__)
    const v128_t whole = wasm_i32x4_trunc_sat_f32x4((v128_t)delay);
    const Four t = delay - (Four)wasm_f32x4_convert_i32x4(whole);
    const v128_t from = wasm_v128_and(wasm_i32x4_sub(wasm_i32x4_splat(at - 2), whole), wasm_i32x4_splat(mask));
    const Taps y = turned(line[0] + wasm_i32x4_extract_lane(from, 0), line[1] + wasm_i32x4_extract_lane(from, 1), line[2] + wasm_i32x4_extract_lane(from, 2),
                          line[3] + wasm_i32x4_extract_lane(from, 3));
#else
    int whole[4];
    Four t;
    for (int p = 0; p < 4; ++p) {
      whole[p] = static_cast<int>(delay[p]);
      t[p] = delay[p] - static_cast<float>(whole[p]);
    }
    const Taps y = turned(line[0] + ((at - 2 - whole[0]) & mask), line[1] + ((at - 2 - whole[1]) & mask), line[2] + ((at - 2 - whole[2]) & mask),
                          line[3] + ((at - 2 - whole[3]) & mask));
#endif
    // y.d is the newest of the four, y.c the one the delay names.
    const Four half = four(0.5f);
    const Four c1 = half * (y.b - y.d);
    const Four c2 = y.d - four(2.5f) * y.c + y.b + y.b - half * y.a;
    const Four c3 = half * (y.a - y.d) + four(1.5f) * (y.c - y.b);
    return ((c3 * t + c2) * t + c1) * t + y.c;
  }
  static void put(float (*line)[kLine + 4], int at, int mask, Four x) {
#if defined(__wasm_simd128__)
    wasm_v128_store32_lane(line[0] + at, (v128_t)x, 0);
    wasm_v128_store32_lane(line[1] + at, (v128_t)x, 1);
    wasm_v128_store32_lane(line[2] + at, (v128_t)x, 2);
    wasm_v128_store32_lane(line[3] + at, (v128_t)x, 3);
#else
    for (int p = 0; p < 4; ++p) line[p][at] = x[p];
#endif
    if (at < 4) {
      for (int p = 0; p < 4; ++p) line[p][mask + 1 + at] = x[p];
    }
  }

  float nut_[4][kLine + 4] = {}, bridge_[4][kLine + 4] = {};
  Four loss = {}, stiff_x1 = {}, stiff_y1 = {}, edge = {}, heat = {}, turned_ = {};
  int write_ = 0, mask_ = kLine / 2 - 1;
};

// The wood of four instruments, no two alike: a few low resonances of its own for
// each, and over them a row of broad ones that stand somewhere else in each of them.
// Together the instruments of a group have the crowd of resonances one alone would
// need, and no two players' tones colour alike when a finger rolls.
template <int kRows>
class Woods {
 public:
  void silence() {
    for (int k = 0; k < kRows; ++k) y1_[k] = y2_[k] = four(0.0f);
    x1_ = x2_ = four(0.0f);
  }
  void set(int row, int player, float hz, float q, float rate) {
    const float w = kTwoPi * min(hz, 0.45f * rate) / rate;
    const float alpha = std::sin(w) / (2.0f * q);
    const float n = 1.0f / (1.0f + alpha);
    feeds_[row][player] = alpha * n;
    c1_[row][player] = 2.0f * std::cos(w) * n;
    c2_[row][player] = -(1.0f - alpha) * n;
  }
  // How strongly each resonance is heard: at once, or for four of them at a time led
  // there over the samples until the next four are.
  void shade(int row, Four gain) { b_[row] = gain * feeds_[row]; }
  void shade_one(int row, int player, float gain) {
    b_[row][player] = gain * feeds_[row][player];
    steps_[row][player] = 0.0f;
  }
  void leads(int four_rows) { moving_ = four_rows; }
  void lead(int row, Four gain, float per) { steps_[row] = (gain * feeds_[row] - b_[row]) * per; }
  // Adds what the wood gives to `out`.
  void run(int n, const Four* in, Four* out) {
    Four x1 = x1_, x2 = x2_;
    for (int i = 0; i < n; ++i) {
      const Four x = in[i];
      moved_[i] = x - x2 + four(1.0e-20f);
      x2 = x1;
      x1 = x;
    }
    x1_ = x1;
    x2_ = x2;
    for (int k = 0; k < kRows; k += 4) {
      if (4 * moving_ == k) {
        four_of_them<true>(k, n, out);
      } else {
        four_of_them<false>(k, n, out);
      }
    }
  }

  static constexpr int kStretch = 128;

 private:
  template <bool kMoves>
  void four_of_them(int k, int n, Four* out) {
    Four p1 = y1_[k], p2 = y2_[k], q1 = y1_[k + 1], q2 = y2_[k + 1], r1 = y1_[k + 2], r2 = y2_[k + 2], s1 = y1_[k + 3], s2 = y2_[k + 3];
    Four b[4] = {b_[k], b_[k + 1], b_[k + 2], b_[k + 3]};
    const Four* step = steps_ + k;
    const Four* c = c1_ + k;
    const Four* d = c2_ + k;
    for (int i = 0; i < n; ++i) {
      const Four u = moved_[i];
      const Four p = b[0] * u + c[0] * p1 + d[0] * p2;
      const Four q = b[1] * u + c[1] * q1 + d[1] * q2;
      const Four r = b[2] * u + c[2] * r1 + d[2] * r2;
      const Four s = b[3] * u + c[3] * s1 + d[3] * s2;
      p2 = p1;
      p1 = p;
      q2 = q1;
      q1 = q;
      r2 = r1;
      r1 = r;
      s2 = s1;
      s1 = s;
      out[i] += (p + q) + (r + s);
      if (kMoves) {
        for (int j = 0; j < 4; ++j) b[j] += step[j];
      }
    }
    for (int j = 0; j < 4; ++j) b_[k + j] = b[j];
    y1_[k] = p1;
    y2_[k] = p2;
    y1_[k + 1] = q1;
    y2_[k + 1] = q2;
    y1_[k + 2] = r1;
    y2_[k + 2] = r2;
    y1_[k + 3] = s1;
    y2_[k + 3] = s2;
  }

  Four feeds_[kRows] = {}, b_[kRows] = {}, steps_[kRows] = {}, c1_[kRows] = {}, c2_[kRows] = {}, y1_[kRows] = {}, y2_[kRows] = {};
  Four x1_ = {}, x2_ = {};
  int moving_ = -1;
  Four moved_[kStretch] = {};
};

}  // namespace string_section
}  // namespace livemix
