#pragma once

#include "math.h"
#include "smooth.h"

namespace livemix {
namespace kit {

// Two four-pole low-passes, 24 dB an octave, each built from the law of its
// circuit and solved with no delay in the loop:
//
//   RoundPole         a ladder of transistor pairs. It bends where the sound
//                     enters, and its bass thins as it begins to sing.
//   BitingPole        four transconductance stages in a row. Each can only move
//                     its capacitor so fast, so it bends on edges near the
//                     cutoff. It keeps its bass and sings cleanly.
//   BitingPoles<N>    N of the latter side by side, for the voices of a chord.
//
// Use, at twice the sample rate through kit::Halfband2x:
//
//   filter.prepare(2.0f * sample_rate, 64);  // glides over 64 ticks: 32 samples
//   ...
//   if (clock.tick()) filter.set(cutoff_hz, resonance);  // every 32 samples
//   float a, b;
//   over.up(drive * x, &a, &b);
//   a = filter.process(a);
//   b = filter.process(b);
//   y = over.down(a, b);
//
// What they share:
// - Level: they begin to bend near an input of 1. Drive is the caller's gain
//   before the filter, and nothing gives back the level it adds.
// - set(hz, resonance): the cutoff from 5 Hz to 0.45 of the rate given, the
//   resonance from 0 to 1. The loop sings from 0.909 (four_pole::kSings) up,
//   and at 1 has 1.1 times the gain that takes. A value out of range is brought
//   in, and one that is no number is taken as the lowest. Both glide in a
//   straight line over the ticks given to prepare. The first set after prepare
//   or reset is taken at once, so call it before the first process.
// - jump(hz, resonance): the same with no glide, for a cutoff that is moved on
//   every tick, by an oscillator say. It costs about a fifth more.
// - Pitch: singing by itself, either sounds within 5 cents of the cutoff from
//   31 Hz to 8 kHz. The bends slow a loud loop down, and set makes up for it. A
//   sound driven through a singing filter pulls at its pitch, as in a circuit.
// - Rest: with nothing coming in, a filter at rest is exactly silent at any
//   resonance, and one that does not sing dies away to exact zero. A filter
//   that sings has to be started by a sound, or by a little noise.
// - No input makes it run away. One that is no number is taken as 0.
// - What folds back at twice the rate, measured with a saw of up to C6 through
//   cutoffs of up to 16 kHz: over 60 dB down for RoundPole at a drive of 2, and
//   for BitingPole at a drive of 1 (at 2, over 50). Driven harder than that and
//   wide open, run them at four times the rate.
//
// How the bends are solved: a pair's tanh(v) is v times tanh(v) / v. That share
// is read where the voltage is heading, one tick on, and what is left is a
// linear loop, solved exactly. The share is never over 1, so a guess that is
// off is a corner a little off for one tick, and never a runaway.

namespace four_pole {

constexpr float kSings = 1.0f / 1.1f;  // the resonance at which the loop begins to sing
constexpr float kFullLoop = 4.4f;      // the loop's gain at resonance 1: four poles sing at 4
constexpr float kLargest = 100.0f;     // the largest input taken, 40 dB over where bending starts
constexpr float kFlat = 18.0f;         // v squared from which the tanh below is 1

// tanh(v) / v as a numerator and a denominator, within 0.05 % of the true one.
struct Share {
  float over;
  float under;
};
inline Share tanh_share(float v) {
  const float v2 = v * v;
  const float size = v < 0.0f ? -v : v;
  const bool flat = v2 > kFlat;
  return {flat ? 1.0f : 10395.0f + v2 * (1260.0f + v2 * 21.0f),
          flat ? size : 10395.0f + v2 * (4725.0f + v2 * (210.0f + v2))};
}

inline float taken(float x) {
  const float low = x > -kLargest ? x : (x <= -kLargest ? -kLargest : 0.0f);
  return low < kLargest ? low : kLargest;
}

inline float resonance_taken(float resonance) {
  return resonance > 0.0f ? min(resonance, 1.0f) : 0.0f;
}

// Half a tick's turn at the cutoff, tan(pi hz / rate). `sag` is the share of
// its pitch that a loop at resonance 1 loses to the bends, given back here.
inline float turn(float hz, float resonance, float sag, float rate) {
  const float over = max(resonance - kSings, 0.0f) * (1.0f / (1.0f - kSings));
  const float f = hz > 5.0f ? min(hz * (1.0f + sag * over), 0.45f * rate) : 5.0f;
  const float x = kPi * f / rate;
  if (x > 0.7f) return std::tan(x);
  const float x2 = x * x;
  return x * (15.0f - x2) / (15.0f - 6.0f * x2);
}

// Where a stage is heading: its voltage one tick on, from how far half a tick
// moves it now and moved it before. The 0.4 of the difference is measured:
// it holds the pitch of a filter that sings at 8 kHz.
inline float heading(float y, float moved, float moved_before) {
  return flush_denormal(y + 2.0f * moved + 0.4f * (moved - moved_before));
}

}  // namespace four_pole

// The ladder. Each of its four capacitors is filled by the current of a pair
// below and drained by the pair above, and a pair gives tanh of its voltage:
//
//   C dy1/dt = tanh(x - k y4) - S(y1),   C dy(n)/dt = S(y(n-1)) - S(y(n))
//
// with S(y) = 2 tanh(y / 2). The pair at the input is driven twice as hard as
// those of the ladder: that is a choice of voice. The bass bends at the input
// as well, and at a steady cutoff the output stays under 1.2 whatever comes in.
// The two transistors of the input are never quite alike (kLean), which gives a
// second harmonic some 40 dB down.
//
// The loop takes its share of the bass too: at resonance r what is far under
// the cutoff comes out at 1 / (1 + 4.4 r), 14.6 dB down at 1. A filter that
// sings by itself at 1 gives a sine of 0.15, its harmonics 55 dB down.
//
// Cost: about 65 ns a tick in WebAssembly on the machine it was built on, 0.65 %
// of real time for one voice at twice 48 kHz.
class RoundPole {
 public:
  void prepare(float rate, int glide_ticks) {
    rate_ = rate;
    turn_.length = loop_.length = glide_ticks < 1 ? 1 : glide_ticks;
    reset();
  }

  void reset() {
    for (int i = 0; i < 4; ++i) state_[i] = moved_[i] = ahead_[i] = 0.0f;
    entered_ = current_ = 0.0f;
    primed_ = false;
  }

  void set(float hz, float resonance) { take(hz, resonance, primed_); }
  void jump(float hz, float resonance) { take(hz, resonance, false); }

  float process(float x) {
    using namespace four_pole;
    x = taken(x);
    const float g = turn_.next();
    const float k = loop_.next();

    // The shares, each where its voltage is heading.
    const float entering = x - k * ahead_[3];
    const float bent = pair_share(entering);
    float keeps[4];   // what a stage's voltage is of what flows into it
    float passes[4];  // and what it passes to the next
    for (int i = 0; i < 4; ++i) {
      // The ladder's voltages stay small: a shorter form of the share does.
      const float half = 0.5f * ahead_[i];
      const float v2 = half * half;
      const float over = 15.0f + v2;
      const float under = 15.0f + 6.0f * v2;
      const float whole = 1.0f / (under + g * over);
      keeps[i] = under * whole;
      passes[i] = over * whole;
    }

    // Between two ticks the input travels, and a pair passes something else on
    // the way than the mean of what it passes at both ends. By Simpson's rule:
    const float on_the_way = 0.5f * (entering + entered_);
    const float current = bent * entering;
    state_[0] += g * (4.0f / 3.0f) *
                 (pair_share(on_the_way) * on_the_way - 0.5f * (current + current_));
    entered_ = entering;
    current_ = current;

    // The loop is linear now: the fourth voltage, then the others from it.
    const float held =
        passes[2] * (state_[2] + g * passes[1] * (state_[1] + g * passes[0] * state_[0]));
    const float through = keeps[3] * g * (passes[2] * g) * (passes[1] * g) * (passes[0] * g) * bent;
    const float y4 =
        (keeps[3] * (state_[3] + g * held) + through * x) / (1.0f + through * k);
    float flow = bent * (x - k * y4);
    float y = 0.0f;
    for (int i = 0; i < 4; ++i) {
      const float filled = state_[i] + g * flow;
      y = keeps[i] * filled;
      flow = passes[i] * filled;
      const float moved = y - state_[i];
      state_[i] = flush_denormal(y + moved);
      ahead_[i] = heading(y, moved, moved_[i]);
      moved_[i] = moved;
    }
    return y;
  }

 private:
  static constexpr float kLean = 0.03f;   // how unlike the input's two transistors are
  static constexpr float kSag = 0.00504f;  // measured: 8.7 cents at resonance 1

  // What the input's pair passes of its voltage: tanh(v + lean) less what it
  // passes at rest, over v.
  static float pair_share(float v) {
    const four_pole::Share share = four_pole::tanh_share(v);
    return share.over * (1.0f - kLean * kLean) / (share.under + kLean * v * share.over);
  }

  void take(float hz, float resonance, bool glide) {
    const float r = four_pole::resonance_taken(resonance);
    turn_.set(four_pole::turn(hz, r, kSag, rate_), glide);
    loop_.set(four_pole::kFullLoop * r, glide);
    primed_ = true;
  }

  float rate_ = 96000.0f;
  bool primed_ = false;
  LinearRamp turn_;
  LinearRamp loop_;
  float state_[4] = {};  // the capacitors, half a tick on
  float moved_[4] = {};
  float ahead_[4] = {};
  float entered_ = 0.0f;  // the input's voltage and current a tick ago
  float current_ = 0.0f;
};

// The four transconductance stages, `Lanes` filters of them that know nothing
// of each other. A stage charges its capacitor with a current that follows the
// difference between what comes in and what it holds, up to a limit:
//
//   C dy(n)/dt = tanh(y(n-1) - y(n))
//
// A slow sound leaves no difference and passes straight, however loud. A steep
// one near the cutoff finds the stage at its limit, and its edges turn to
// slopes. The resonance comes back through a stage of its own, which has the
// input, dulled by one more pole at the cutoff or at 4 kHz, on its other side:
//
//   y0 = x - k L tanh((y4 - 0.7 x') / L),   L = 0.35
//
// So the loop does not take the bass away (2.4 dB at resonance 1), and the way
// back runs out before the four stages do: a filter that sings by itself at 1
// gives a clean sine of 0.23, its third harmonic 51 dB down.
//
// For voices: give each a lane, reset the lane when its voice starts, and hand
// all of them their samples together. In a device built with the vector
// instructions ("vector": true) a multiple of 4 is worked four lanes at once.
//
//   BitingPoles<8> filters;                 // six voices, two lanes unused
//   filters.set(voice, cutoff_hz, resonance);
//   filters.process(in, out);               // float in[8], out[8]
//
// Cost in WebAssembly on the machine it was built on: one filter about 70 ns a
// tick, 0.7 % of real time at twice 48 kHz. Eight lanes with the vector
// instructions about 210 ns, 2 % for all eight. Without them eight lanes cost a
// little more than eight filters. An unused lane costs what a used one does.
template <int Lanes>
class BitingPoles {
 public:
  void prepare(float rate, int glide_ticks) {
    rate_ = rate;
    glide_ = glide_ticks < 1 ? 1 : glide_ticks;
    side_most_ = four_pole::turn(kSideHz, 0.0f, 0.0f, rate);
    for (int n = 0; n < Lanes; ++n) reset(n);
  }

  void reset(int lane) {
    for (int i = 0; i < 4; ++i) {
      state_[i][lane] = moved_[i][lane] = ahead_[i][lane] = 0.0f;
    }
    side_[lane] = 0.0f;
    left_[lane] = 0;
    primed_[lane] = false;
  }

  void set(int lane, float hz, float resonance) { take(lane, hz, resonance, primed_[lane]); }
  void jump(int lane, float hz, float resonance) { take(lane, hz, resonance, false); }

  // One tick of every lane. `in` and `out` are two arrays.
  void process(const float* __restrict in, float* __restrict out) {
    using namespace four_pole;
#if defined(__clang__) && defined(__wasm_simd128__)
#pragma clang loop vectorize(enable) interleave(disable)
#endif
    for (int n = 0; n < Lanes; ++n) {
      const float x = taken(in[n]);
      const int left = left_[n];
      const float g = left > 1 ? turn_[n] + turn_step_[n] : turn_to_[n];
      const float loop = left > 1 ? loop_[n] + loop_step_[n] : loop_to_[n];
      left_[n] = left > 0 ? left - 1 : 0;
      turn_[n] = g;
      loop_[n] = loop;

      // The shares, each where its difference is heading.
      const float a1 = ahead_[0][n], a2 = ahead_[1][n], a3 = ahead_[2][n], a4 = ahead_[3][n];
      const float gs = min(g, side_most_);
      const float slid = (x - side_[n]) * gs / (1.0f + gs);
      const float beside = kKeep * (side_[n] + slid);
      side_[n] = flush_denormal(side_[n] + 2.0f * slid);
      const float returns = a4 - beside;
      const Share way = tanh_share(returns * (1.0f / kRoom));
      const float k = loop * way.over / way.under;
      const Share d1 = tanh_share(x - k * returns - a1);
      const Share d2 = tanh_share(a1 - a2);
      const Share d3 = tanh_share(a2 - a3);
      const Share d4 = tanh_share(a3 - a4);

      // Each stage: y = hold + pass * (what comes in).
      const float w1 = 1.0f / (d1.under + g * d1.over), w2 = 1.0f / (d2.under + g * d2.over);
      const float w3 = 1.0f / (d3.under + g * d3.over), w4 = 1.0f / (d4.under + g * d4.over);
      const float hold1 = d1.under * w1 * state_[0][n], pass1 = g * d1.over * w1;
      const float hold2 = d2.under * w2 * state_[1][n], pass2 = g * d2.over * w2;
      const float hold3 = d3.under * w3 * state_[2][n], pass3 = g * d3.over * w3;
      const float hold4 = d4.under * w4 * state_[3][n], pass4 = g * d4.over * w4;

      // The loop is linear now: the fourth voltage, then the others from it.
      const float held = hold4 + pass4 * (hold3 + pass3 * (hold2 + pass2 * hold1));
      const float through = pass1 * pass2 * pass3 * pass4;
      const float entering = x + k * beside;
      const float solved = (through * entering + held) / (1.0f + through * k);
      const float y1 = hold1 + pass1 * (entering - k * solved);
      const float y2 = hold2 + pass2 * y1;
      const float y3 = hold3 + pass3 * y2;
      const float y4 = hold4 + pass4 * y3;
      settle(0, n, y1);
      settle(1, n, y2);
      settle(2, n, y3);
      settle(3, n, y4);
      out[n] = y4;
    }
  }

 private:
  static constexpr float kKeep = 0.7f;    // of the input, on the other side of the way back
  static constexpr float kSideHz = 4000.0f;  // the highest its pole there goes
  static constexpr float kRoom = 0.35f;   // the level at which the way back runs out
  static constexpr float kSag = 0.0475f;  // measured: 80 cents at resonance 1

  void settle(int stage, int lane, float y) {
    const float moved = y - state_[stage][lane];
    state_[stage][lane] = flush_denormal(y + moved);
    ahead_[stage][lane] = four_pole::heading(y, moved, moved_[stage][lane]);
    moved_[stage][lane] = moved;
  }

  void take(int lane, float hz, float resonance, bool glide) {
    const float r = four_pole::resonance_taken(resonance);
    turn_to_[lane] = four_pole::turn(hz, r, kSag, rate_);
    loop_to_[lane] = four_pole::kFullLoop * r;
    left_[lane] = glide ? glide_ : 0;
    const float share = 1.0f / static_cast<float>(glide_);
    turn_step_[lane] = (turn_to_[lane] - turn_[lane]) * share;
    loop_step_[lane] = (loop_to_[lane] - loop_[lane]) * share;
    primed_[lane] = true;
  }

  float rate_ = 96000.0f;
  int glide_ = 64;
  float side_most_ = 0.1f;
  bool primed_[Lanes] = {};
  int left_[Lanes] = {};  // ticks the glide still has to go
  float turn_[Lanes] = {}, turn_to_[Lanes] = {}, turn_step_[Lanes] = {};
  float loop_[Lanes] = {}, loop_to_[Lanes] = {}, loop_step_[Lanes] = {};
  float state_[4][Lanes] = {};  // the capacitors, half a tick on
  float moved_[4][Lanes] = {};
  float ahead_[4][Lanes] = {};
  float side_[Lanes] = {};  // the capacitor at the way back's other side
};

// One of them by itself.
class BitingPole {
 public:
  void prepare(float rate, int glide_ticks) { one_.prepare(rate, glide_ticks); }
  void reset() { one_.reset(0); }
  void set(float hz, float resonance) { one_.set(0, hz, resonance); }
  void jump(float hz, float resonance) { one_.jump(0, hz, resonance); }
  float process(float x) {
    float y;
    one_.process(&x, &y);
    return y;
  }

 private:
  BitingPoles<1> one_;
};

}  // namespace kit
}  // namespace livemix
