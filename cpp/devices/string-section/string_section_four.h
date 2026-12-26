#pragma once

#include "../../kit/kit.h"

#if defined(__wasm_simd128__)
#include <wasm_simd128.h>
#endif

namespace livemix {
namespace string_section {

using namespace kit;

// Four numbers that are worked on at once: one for each of four players. Every
// step is the plain arithmetic on each of them, so what the players do is the
// same whether the processor takes them together or one by one.
typedef float Four __attribute__((vector_size(16)));
typedef uint32_t FourBits __attribute__((vector_size(16)));

inline Four four(float x) { return Four{x, x, x, x}; }

inline Four least(Four a, Four b) {
#if defined(__wasm_simd128__)
  return (Four)wasm_f32x4_pmin((v128_t)b, (v128_t)a);
#else
  const FourBits which = (FourBits)(a < b);
  return (Four)(((FourBits)a & which) | ((FourBits)b & ~which));
#endif
}
inline Four most(Four a, Four b) {
#if defined(__wasm_simd128__)
  return (Four)wasm_f32x4_pmax((v128_t)b, (v128_t)a);
#else
  const FourBits which = (FourBits)(a > b);
  return (Four)(((FourBits)a & which) | ((FourBits)b & ~which));
#endif
}
inline Four size_of(Four a) { return (Four)((FourBits)a & FourBits{0x7fffffffu, 0x7fffffffu, 0x7fffffffu, 0x7fffffffu}); }

// Four places of one line each: from where `at` stands, four samples on, turned
// so that the first of all four comes first.
struct Taps {
  Four a, b, c, d;
};
inline Four load_four(const float* at) {
#if defined(__wasm_simd128__)
  return (Four)wasm_v128_load(at);
#else
  Four x;
  __builtin_memcpy(&x, at, sizeof x);
  return x;
#endif
}
inline Taps turned(const float* w, const float* x, const float* y, const float* z) {
  const Four r0 = load_four(w), r1 = load_four(x), r2 = load_four(y), r3 = load_four(z);
#if defined(__wasm_simd128__)
  const v128_t p = wasm_i32x4_shuffle((v128_t)r0, (v128_t)r1, 0, 4, 1, 5), q = wasm_i32x4_shuffle((v128_t)r2, (v128_t)r3, 0, 4, 1, 5);
  const v128_t s = wasm_i32x4_shuffle((v128_t)r0, (v128_t)r1, 2, 6, 3, 7), t = wasm_i32x4_shuffle((v128_t)r2, (v128_t)r3, 2, 6, 3, 7);
  return {(Four)wasm_i32x4_shuffle(p, q, 0, 1, 4, 5), (Four)wasm_i32x4_shuffle(p, q, 2, 3, 6, 7), (Four)wasm_i32x4_shuffle(s, t, 0, 1, 4, 5),
          (Four)wasm_i32x4_shuffle(s, t, 2, 3, 6, 7)};
#else
  return {Four{r0[0], r1[0], r2[0], r3[0]}, Four{r0[1], r1[1], r2[1], r3[1]}, Four{r0[2], r1[2], r2[2], r3[2]}, Four{r0[3], r1[3], r2[3], r3[3]}};
#endif
}

// Four rows of chance, each its own.
struct Chance {
  FourBits state = {1u, 2u, 3u, 4u};
  void seed(uint32_t value) {
    Rng rng;
    rng.seed(value * 2654435761u + 77u);
    for (int i = 0; i < 4; ++i) state[i] = rng.next_u32() | 1u;
  }
  // From -1 to 1.
  Four next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    // The upper bits as the fraction of a number between 2 and 4, less 3.
    return (Four)((state >> 9) | FourBits{0x40000000u, 0x40000000u, 0x40000000u, 0x40000000u}) - four(3.0f);
  }
};

}  // namespace string_section
}  // namespace livemix
