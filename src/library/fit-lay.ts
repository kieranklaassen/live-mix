// How what rings on after a stroke is laid: in stretches, each as it was and a
// little later or earlier than it was, with a short crossfade from one to the
// next. What dies away has its level where it is laid and not where it was read.

import { crossed } from './fit-round'

/** How finely the level of what rings on is looked at. */
const LEVEL_SECONDS = 0.01
/**
 * What goes on may be so much louder than it was, as a power: 3 dB. Two partials
 * that beat are softer at times than each, and no note was let go for that.
 */
const LET_GO = 2

/** A stroke and what rings on after it, up to the next one. */
export interface Slice {
  /** Its frames in the loop. */
  readonly start: number
  readonly end: number
  /** The frames it is laid on. */
  readonly place: number
  readonly placeEnd: number
  /** How many of them, from the stroke on, stay as they are. */
  readonly kept: number
}

/** A stretch of what rings on. */
export interface Stretch {
  /** What it is read from, and the frame of the stroke in that. */
  readonly sound: readonly Float32Array[]
  readonly stroke: number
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

/** The power of the sound from `start` to `end` in steps, and from each step on the most there still is. */
function stillToCome(
  audio: readonly Float32Array[],
  start: number,
  end: number,
  step: number,
): Float64Array {
  const count = Math.max(1, Math.ceil((end - start) / step))
  const most = new Float64Array(count)
  for (let k = count - 1; k >= 0; k -= 1) {
    const from = start + k * step
    const to = Math.min(end, from + step)
    let power = 0
    for (const x of audio) for (let i = from; i < to; i += 1) power += x[i] * x[i]
    const mean = power / Math.max(1, to - from)
    most[k] = k + 1 < count ? Math.max(mean, most[k + 1]) : mean
  }
  return most
}

/** `steps` read at `at`, a place between two of its middles, with no corner: it would be one in the sound. */
function between(steps: Float64Array, at: number): number {
  const place = Math.min(steps.length - 1, Math.max(0, at - 0.5))
  const below = Math.floor(place)
  const above = Math.min(steps.length - 1, below + 1)
  const on = place - below
  return steps[below] + on * on * (3 - 2 * on) * (steps[above] - steps[below])
}

/**
 * Makes `made` no more than 3 dB louder than `sound` from frame `from` to `to`, and
 * past that as much softer as it was there: a note can be let go before the next
 * stroke.
 */
export function noLouder(
  made: readonly Float32Array[],
  sound: readonly Float32Array[],
  from: number,
  to: number,
  sampleRate: number,
): void {
  const step = Math.round(LEVEL_SECONDS * sampleRate)
  const [is, was] = [made, sound].map((x) => stillToCome(x, from, to, step))
  for (let i = from; i < made[0].length; i += 1) {
    const at = (i - from) / step
    const power = between(is, at)
    const gain = power > 0 ? Math.min(1, Math.sqrt((LET_GO * between(was, at)) / power)) : 1
    for (const x of made) x[i] *= gain
  }
}

/**
 * Lays what rings on in a slice, in `stretches`, the first of which goes on
 * from the stroke as it did. It is brought up to its level by no more than
 * `most`: after a sound that breaks off there is only noise.
 */
export function layStretches(
  stretches: readonly Stretch[],
  most: number,
  sampleRate: number,
  { start, end, place, placeEnd, kept }: Slice,
  out: readonly Float32Array[],
): void {
  const rings = end - start - kept
  const wanted = placeEnd - place - kept
  const [{ sound, stroke }] = stretches
  const step = Math.round(LEVEL_SECONDS * sampleRate)
  const level = stillToCome(sound, stroke + kept, stroke + end - start, step)
  /** What brings a stretch to the level due at frame `at`, which is another than its own in what dies away. */
  const gain = (at: number, later: number): number => {
    const due = between(level, ((at - kept) * rings) / wanted / step)
    const is = between(level, (at - later - kept) / step)
    return is > 0 ? Math.min(most, Math.sqrt(due / is)) : 1
  }

  stretches.forEach(({ sound, stroke, later, from, fade }, s) => {
    const next = s + 1 < stretches.length ? stretches[s + 1] : null
    const before = s > 0 ? stretches[s - 1] : null
    const alike = before
      ? alikeness(
          before.sound,
          before.stroke + from - before.later,
          sound,
          stroke + from - later,
          fade,
          1,
        )
      : 0
    out.forEach((y, c) => {
      const x = sound[c]
      for (let i = 0; before !== null && i < fade; i += 1) {
        const at = from + i
        const on = crossed(i, fade)
        y[place + at] =
          evened(on, alike) *
          ((1 - on) * gain(at, before.later) * before.sound[c][before.stroke + at - before.later] +
            on * gain(at, later) * x[stroke + at - later])
      }
      const to = next ? next.from : placeEnd - place
      for (let at = s > 0 ? from + fade : kept; at < to; at += 1) {
        y[place + at] = gain(at, later) * x[stroke + at - later]
      }
    })
  })
}
