// How Ensemble Poly's display draws one voice: a string of light, held at its
// key and at the pitch its filter is open to, with what the effect makes of it.
//
// Every copy the buckets make is drawn as five threads, from where the copy is
// in towards the string, so copies that cross weave a moving net. How far a
// copy stands off is how late its line is (`polyLines`), read a little further
// back along the sweep at every step up the string: that is what twists it.
// Only the slow sweep turns it. The quick one of an ensemble goes round six
// times a second, too fast to be looked at, and is a ripple along the threads.

import { clamp, dot, fillBetween, trace, type Box, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import {
  POLY_PHASE,
  polyComb,
  polyDry,
  polyLines,
  polyPhaseMs,
  type PolySettings,
} from './ensemble-poly-law'

/** The floor runs from A1 to F6; a key beyond it stands at the end. */
export const LOW_KEY = 33
export const HIGH_KEY = 89
/** The strings' scale: octaves of the filter, from 30 Hz to 9 kHz, the top of Cutoff. */
export const LOW_OCTAVE = Math.log2(30)
export const HIGH_OCTAVE = Math.log2(9000)
/** How far a copy that is a millisecond late stands from its string, and a string that is a cent off leans. */
const PX_PER_MS = 10
const PX_PER_CENT = 0.8
/** How much of a turn of the sweep a string shows from its foot to its tip. */
const TWIST = 0.8
const POINTS = 32
/** The threads each copy is drawn with, from where it is in towards the string. */
const THREADS = [1, 0.8, 0.6, 0.4, 0.2]

/** One string: what the device says of a voice, on its way there. */
export interface PolyString {
  key: number
  off: number
  open: number
  level: number
}

export interface PolyLayout {
  /** The strings stand in it: their floor is its foot. */
  field: Box
  words: number
  foot: Box
}

export function polyLayout(size: Pick<DisplayView, 'width' | 'height'>): PolyLayout {
  const { width, height } = size
  return {
    field: { x: 8, y: 16, w: width - 16, h: height - 38 },
    words: height - 13,
    foot: { x: 4, y: height - 8, w: width - 8, h: 4 },
  }
}

export const polyX = (at: PolyLayout, key: number): number =>
  at.field.x + clamp((key - LOW_KEY) / (HIGH_KEY - LOW_KEY), 0, 1) * at.field.w

/** Where a filter that is open so far ends a string; `octave` is log2 of its hertz. */
export const polyY = (at: PolyLayout, octave: number): number =>
  at.field.y + at.field.h * (1 - clamp((octave - LOW_OCTAVE) / (HIGH_OCTAVE - LOW_OCTAVE), 0.03, 1))
export const pxPerOctave = (at: PolyLayout): number => at.field.h / (HIGH_OCTAVE - LOW_OCTAVE)

/** The shape of a string that is held at both ends. */
const belly = (u: number): number => Math.pow(Math.sin(Math.PI * clamp(u, 0, 1)), 0.8)

/** One string with what the effect makes of it. */
export function drawString(
  frame: DisplayFrame,
  at: PolyLayout,
  set: PolySettings,
  string: PolyString,
  turn: number,
  look: { strength: number; lit: boolean; low: boolean; share: number },
): void {
  const { ctx, colours } = frame
  const { level } = string
  const foot = at.field.y + at.field.h
  const tip = polyY(at, string.open)
  const x = polyX(at, string.key)
  // On a narrow display the strings stand closer, and are as much slimmer.
  const room = clamp(at.field.w / 188, 0.6, 2)
  const lean = clamp(string.off * PX_PER_CENT, -14, 14)
  const colour = look.lit ? colours.accent : colours.ink
  const bright = look.strength * (0.35 + 0.65 * Math.sqrt(level))
  const place = (u: number, aside: number): Point => [
    x + lean * u * u + aside * belly(u),
    foot + (tip - foot) * u,
  ]
  const alongOf = <T>(value: (u: number) => T): T[] =>
    Array.from({ length: POINTS + 1 }, (_, i) => value(i / POINTS))
  const along = (aside: (i: number) => number): Point[] =>
    Array.from({ length: POINTS + 1 }, (_, i) => place(i / POINTS, aside(i)))
  const swell = PX_PER_MS * room * (0.35 + 0.65 * level)
  const heavy = look.low ? 0.9 : 0

  // The light the string stands in.
  const straight = along(() => 0)
  const wide = 2 * room + swell * 0.8
  fillBetween(
    ctx,
    along(() => -wide),
    along(() => wide),
    colour,
    0.13 * bright * look.share,
  )

  if (set.effect === POLY_PHASE) {
    // Its left side is what the left line leaves of every pitch, its right side what the right
    // one leaves: it is drawn in to the string where a piece is taken out.
    const span = HIGH_OCTAVE - LOW_OCTAVE
    const left = polyPhaseMs(set.amount, turn)
    const right = polyPhaseMs(set.amount, turn, true)
    const kept = (ms: number): number[] =>
      alongOf((u) =>
        polyComb(set.amount, ms, Math.pow(2, LOW_OCTAVE + (u * (foot - tip) * span) / at.field.h)),
      )
    const [keptLeft, keptRight] = [kept(left), kept(right)]
    for (const share of THREADS) {
      const threads = [
        along((i) => -wide * share * keptLeft[i]),
        along((i) => wide * share * keptRight[i]),
      ]
      if (share === 1) fillBetween(ctx, threads[0], threads[1], colour, 0.2 * bright * look.share)
      for (const thread of threads)
        trace(ctx, thread, {
          colour,
          width: share === 1 ? 1 : 0.5,
          alpha: bright * (share === 1 ? 0.95 : 0.5),
        })
    }
    trace(ctx, straight, { colour, width: 0.8 + heavy, alpha: bright })
  } else {
    // Each line of the buckets as a few threads, the outer one where the line is.
    const copies = polyLines(set.effect, set.amount, 0, 0).length
    const lines = alongOf((u) => {
      const there = turn + TWIST * u
      return polyLines(set.effect, set.amount, there, 3 * there)
    })
    for (let line = 0; line < copies; line++) {
      const { gain } = polyLines(set.effect, set.amount, turn, turn)[line]
      if (gain < 0.02) continue
      for (const share of THREADS) {
        trace(
          ctx,
          along((i) => swell * share * lines[i][line].off),
          {
            colour,
            width: (share === 1 ? 1.2 : 0.5) + 0.5 * heavy,
            alpha: bright * clamp(gain, 0, 1) * (share === 1 ? 0.95 : 0.5) * look.share,
          },
        )
      }
    }
    const dry = polyDry(set.effect, set.amount)
    if (dry > 0.02) trace(ctx, straight, { colour, width: 1.4 + heavy, alpha: bright * dry })
  }

  // The light at the tip.
  const size = (1.3 + 1.9 * set.resonance) * (0.5 + 0.5 * level)
  const [tx, ty] = place(1, 0)
  dot(ctx, tx, ty, size * 2.4, colours.accent, { alpha: 0.22 * bright })
  dot(ctx, tx, ty, size, colours.accent, { alpha: bright })
}
