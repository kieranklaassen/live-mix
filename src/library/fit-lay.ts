// How what rings on after a stroke is laid by jumps: in stretches, each as it
// was and a little later or earlier than it was, with a short crossfade from one
// to the next, at places where the waves lie alike. What dies away has its level
// where it is laid and not where it was read.

import { between, stillToCome } from './fit-level'
import { crossed } from './fit-round'

/** How finely the level of what rings on is looked at. */
const LEVEL_SECONDS = 0.01
/** A crossfade from one stretch to the next: a whole wave of 50 Hz. */
const FADE_SECONDS = 0.02
/** No jump in what rings on is longer than this: more of them, and not further ones. */
const JUMP_SECONDS = 0.04
/** How far from its place a stretch may be taken to lie in phase: half a wave of 40 Hz. */
export const REACH_SECONDS = 0.0125
/** What rings on is brought up to its level by no more than 12 dB: after a sound that breaks off there is only noise. */
const MOST_GAIN = 4

/** A stroke and what rings on after it, up to the next one. */
export interface Slice {
  /** Its frames in the loop. */
  readonly start: number
  readonly end: number
  /** How many frames it is to have. */
  readonly long: number
  /** How many of them, from the stroke on, stay as they are. */
  readonly kept: number
}

/** A stretch of what rings on. */
interface Stretch {
  /** How many frames later it is laid than it was, counted from the stroke. */
  readonly later: number
  /** The frame after the stroke it takes over at, and for how many it does so. */
  readonly from: number
  readonly fade: number
}

/** How alike one sound is from `a` on and another from `b` on, 1 where the two are the same wave. */
export function alikeness(
  one: readonly Float32Array[],
  a: number,
  other: readonly Float32Array[],
  b: number,
  frames: number,
  step: number,
): number {
  let both = 0
  let first = 0
  let second = 0
  for (let c = 0; c < one.length; c += 1) {
    const x = one[c]
    const y = other[c]
    for (let i = 0; i < frames; i += step) {
      const p = x[a + i]
      const q = y[b + i]
      both += p * q
      first += p * p
      second += q * q
    }
  }
  return first > 0 && second > 0 ? both / Math.sqrt(first * second) : 0
}

/**
 * What a crossfade that has come as far as `on` has to be brought up by, for
 * two sounds `alike` so much to keep their level: nothing for the same wave,
 * up to 3 dB for two that have nothing to do with each other.
 */
export const evened = (on: number, alike: number): number =>
  1 / Math.sqrt(on * on + (1 - on) * (1 - on) + 2 * Math.max(0, alike) * on * (1 - on))

/**
 * What rings on in a slice, laid in `stretches`, the first of which goes on from
 * the stroke as it did.
 */
function inStretches(
  stretches: readonly Stretch[],
  audio: readonly Float32Array[],
  sampleRate: number,
  { start, end, long, kept }: Slice,
): Float32Array[] {
  const rings = end - start - kept
  const wanted = long - kept
  const step = Math.round(LEVEL_SECONDS * sampleRate)
  const level = stillToCome(audio, start + kept, end, step)
  /** What brings a stretch to the level due at frame `at`, which is another than its own in what dies away. */
  const gain = (at: number, later: number): number => {
    const due = between(level, ((at - kept) * rings) / wanted / step)
    const is = between(level, (at - later - kept) / step)
    return is > 0 ? Math.min(MOST_GAIN, Math.sqrt(due / is)) : 1
  }

  const out = audio.map(() => new Float32Array(long))
  stretches.forEach(({ later, from, fade }, s) => {
    const next = s + 1 < stretches.length ? stretches[s + 1] : null
    const before = s > 0 ? stretches[s - 1] : null
    const at = start + from
    const alike = before ? alikeness(audio, at - before.later, audio, at - later, fade, 1) : 0
    out.forEach((y, c) => {
      const x = audio[c]
      for (let i = from; before !== null && i < from + fade; i += 1) {
        const on = crossed(i - from, fade)
        y[i] =
          evened(on, alike) *
          ((1 - on) * gain(i, before.later) * x[start + i - before.later] +
            on * gain(i, later) * x[start + i - later])
      }
      const to = next ? next.from : long
      for (let i = s > 0 ? from + fade : kept; i < to; i += 1) {
        y[i] = gain(i, later) * x[start + i - later]
      }
    })
  })
  return out
}

/** The best of the whole numbers `from` to `to`: every fourth is tried, then those beside the best. */
export function bestOf(
  from: number,
  to: number,
  worth: (at: number, step: number) => number,
): number {
  let best = from
  let most = -Infinity
  const look = (first: number, last: number, by: number): void => {
    for (let at = first; at <= last; at += by) {
      const is = worth(at, by)
      if (is > most) [most, best] = [is, at]
    }
  }
  look(from, to, 4)
  most = -Infinity
  look(Math.max(from, best - 3), Math.min(to, best + 3), 1)
  return best
}

/** What rings on in a slice, laid by jumps between places where the waves lie alike: from its stroke on, which is left out. */
export function byJumps(
  audio: readonly Float32Array[],
  sampleRate: number,
  slice: Slice,
): Float32Array[] {
  const { start, end, long, kept } = slice
  const rings = end - start - kept
  const wanted = long - kept
  const longer = wanted - rings
  // From here on a frame of the slice is counted from its hit, in the file and as it is laid.
  const jumps = Math.max(
    2,
    Math.ceil(Math.abs(longer) / (JUMP_SECONDS * sampleRate)),
    // Where it is made more than twice as long, as many as keep each of them inside what rings on.
    Math.ceil((2 * longer) / rings),
  )
  const part = wanted / (jumps + 1)
  const fade = Math.floor(Math.min(FADE_SECONDS * sampleRate, part, rings / (jumps + 1)))
  const fadeAt = (jump: number): number => kept + Math.round(part * jump - fade / 2)
  const reach = Math.round(REACH_SECONDS * sampleRate)

  // Each piece is laid so many frames later than it was: none for the first, which goes on from
  // the hit, and all of `longer` for the last, which runs into the next.
  const later = new Array<number>(jumps + 1).fill(0)
  later[jumps] = longer
  const meet = (jump: number, a: number, b: number, step: number): number => {
    const at = start + fadeAt(jump)
    return alikeness(audio, at - a, audio, at - b, fade, step)
  }
  for (let piece = 1; piece < jumps; piece += 1) {
    const due = Math.round((longer * piece) / jumps)
    const least = Math.max(due - reach, fadeAt(piece + 1) + fade - (end - start))
    const most = Math.min(due + reach, fadeAt(piece) - kept)
    // The two last jumps share what is over of a wave, and the worse of them counts: left to one
    // of them, half a wave would cancel the note.
    later[piece] = bestOf(Math.min(least, due), Math.max(most, due), (at, step) => {
      const before = meet(piece, later[piece - 1], at, step)
      return piece + 1 < jumps ? before : Math.min(before, meet(jumps, at, longer, step))
    })
  }
  const stretches = later.map((frames, piece) => ({
    later: frames,
    from: piece === 0 ? kept : fadeAt(piece),
    fade: piece === 0 ? 0 : fade,
  }))
  return inStretches(stretches, audio, sampleRate, slice)
}
