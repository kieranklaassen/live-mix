// The moments of a slice that have a place on the beat: its stroke, the next one,
// and between the two the place where a held note is let go, if it is.
//
// What follows a stroke goes on at its own pace, for a drum falls and a string
// dies away as fast in every tempo. Only shortly before the next of those places
// is it made longer or shorter (ownUpTo). What is on its way to the next stroke
// has to be there by then and goes the whole way evenly: a sound that swells up
// to it, and a tone that slides to its pitch. Which is which is told here.

import type { Slice } from './fit-lay'
import { stillToCome } from './fit-level'
import { toneAt } from './fit-tones'

/** A sound that ends is this much softer, as a power, within so long: 14 dB in 45 ms. No string dies away as fast. */
const FALLS = 10 ** 1.4
const FALLS_SECONDS = 0.045
/** And before that it was no more than so much under the ring at its loudest: 16 dB. What is softer than that has no end of its own. */
const LOUD = 10 ** -1.6
/** It has fallen when it is down by 6 dB, and is gone when it is down by 15. */
const FALLEN = 1 / 4
const GONE = 1 / 32
/** It was held when it fell by no more than 6 dB in as long before that. What dies away, as a drum does, has no end. */
const HELD = 4
/** Going back in time the level still rises where it is this much more a step before: 1.1 dB. */
const RISES = 1.3
/** From there to the next stroke it is so long at least. What ends later ends with the slice. */
const SILENT_SECONDS = 0.012
/**
 * A note that ends so soon after its stroke is as long as it was in every tempo,
 * and one that ends so late is as long as the beat says. Between them it goes over.
 */
const SHORT_SECONDS = 0.1
const LONG_SECONDS = 0.16
/** An end that would move by less than this stays where its own pace brings it. */
const MOVES_SECONDS = 0.003
/** So long after what is copied of a stroke, at least, a note ends, and so much of it was there to be changed. */
const ROOM_SECONDS = 0.01
const CHANGES_SECONDS = 0.02
/** So long before the next stroke that one may be heard already. */
const LEADS_SECONDS = 0.008
/** How finely the level is looked at. */
const STEP_SECONDS = 0.005

/** A frame of the file and the one it is laid on, both counted from the stroke. */
export interface Knot {
  readonly at: number
  readonly place: number
}

/**
 * The knots about the end of a held note before the next stroke: where it begins
 * to fall, and where it is gone. None where it rings on up to that. The fall is as
 * quick as it was and comes where the change of tempo puts it.
 */
export function endOf(
  sound: readonly Float32Array[],
  sampleRate: number,
  { start, end, long, kept }: Slice,
): Knot[] {
  const step = Math.round(STEP_SECONDS * sampleRate)
  const count = end - start
  const falls = Math.round(FALLS_SECONDS / STEP_SECONDS)
  const still = stillToCome(sound, 0, count - Math.round(LEADS_SECONDS * sampleRate), step)
  const last = still.length - 1
  const first = Math.ceil(kept / step / 2)
  const isFalling = (k: number): boolean => still[k] > FALLS * still[Math.min(last, k + falls)]
  let from = last - falls
  while (from >= first && !(still[from] >= LOUD * still[first] && isFalling(from))) from -= 1
  if (from < first) return []
  // Back to the first step it falls from, on the same level as that.
  const level = still[from]
  while (from > first && still[from - 1] < RISES * level && isFalling(from - 1)) from -= 1
  // And back to where the fall begins, for it is before that that it was held or was not.
  let begins = from
  while (begins > first && still[begins - 1] >= RISES * still[begins]) begins -= 1
  if (still[Math.max(0, begins - falls)] > HELD * still[begins]) return []
  const under = (part: number, k: number): number => {
    let at = k
    while (at < last && still[at] > part * still[from]) at += 1
    return at
  }
  const fallen = under(FALLEN, from)
  const gone = under(GONE, fallen)
  if (count - gone * step < SILENT_SECONDS * sampleRate) return []
  const [before, after] = [Math.max(kept, (from - 1) * step), (gone + 1) * step]
  const [short, late] = [SHORT_SECONDS, LONG_SECONDS].map((seconds) => seconds * sampleRate)
  const part = Math.min(1, Math.max(0, (fallen * step - short) / (late - short)))
  const onTheBeat = Math.round((fallen * step * long) / count) - fallen * step
  const earliest = kept + Math.round(ROOM_SECONDS * sampleRate) - before
  const later = Math.max(earliest, Math.round(part * onTheBeat))
  if (Math.abs(later) < MOVES_SECONDS * sampleRate) return []
  if (before < kept + CHANGES_SECONDS * sampleRate || after + later > long - step) return []
  return [before, after].map((at) => ({ at, place: at + later }))
}

/** In so much of what lies before the next stroke it changes over to the file, which leads up to that one. */
const GOES_OVER_SECONDS = 0.013
/**
 * What is to be longer is made so from this long before there on, or from half as
 * long as what is put in: with less the last tones were read too slowly, and with
 * all of that, or 20 ms and no more, more strokes were off by 3 dB.
 */
const LONGER_FROM_SECONDS = 0.02
const LONGER_FROM_PART = 0.5
/** What is to be shorter leaves something out in so much time. */
const SHORTER_IN_SECONDS = 0.01

/** How far what follows a stroke goes on at its own pace, up to its end or to the next stroke: up to that frame it is copied. */
export function ownUpTo(
  sampleRate: number,
  { start, end, long, kept }: Slice,
  ends: readonly Knot[],
): number {
  const over = Math.round(GOES_OVER_SECONDS * sampleRate)
  const { at, place } = ends[0] ?? { at: end - start - over, place: long - over }
  const last =
    place > at
      ? at - Math.max(LONGER_FROM_SECONDS * sampleRate, LONGER_FROM_PART * (place - at))
      : place - SHORTER_IN_SECONDS * sampleRate
  return Math.max(kept, Math.round(last))
}

/** A swell is told by moments of this length, and by so many of them at least. */
const SWELL_SECONDS = 0.02
const SWELL_MOMENTS = 4
/** It is there when the loudest of the last quarter is this much over all before it, as a power: 2 dB. */
const SWELLS = 1.6

/**
 * Whether what rings on after the first `kept` frames grows louder up to the next
 * stroke: all of it, or its highs, as a cymbal that is turned round does over a
 * drum that dies away.
 */
export function swells(sound: readonly Float32Array[], sampleRate: number, kept: number): boolean {
  const step = Math.round(SWELL_SECONDS * sampleRate)
  const count = sound[0].length - Math.round(LEADS_SECONDS * sampleRate)
  const many = Math.floor((count - kept) / step)
  if (many < SWELL_MOMENTS) return false
  const rises = (powerAt: (x: Float32Array, i: number) => number): boolean => {
    let [before, last] = [0, 0]
    for (let k = 1; k <= many; k += 1) {
      const to = count - (k - 1) * step
      let power = 0
      for (const x of sound) for (let i = to - step; i < to; i += 1) power += powerAt(x, i)
      if (k <= Math.ceil(many / 4)) last = Math.max(last, power)
      else before = Math.max(before, power)
    }
    return last > SWELLS * before
  }
  return rises((x, i) => x[i] ** 2) || rises((x, i) => (x[i] - x[i - 1]) ** 2)
}

/** How often the strongest tone is looked at before the next stroke, how far apart, and how long a look is. */
const LOOKS = 4
const LOOKS_SECONDS = 0.04
const LOOK_SECONDS = 0.06
/** It slides when it goes the same way from look to look, by so many cents at least. */
const SLIDES = 12
/** And by no less in the end than this part of the most: the fall of a drum is slower and slower, and is its own. */
const STEADY = 0.8

/**
 * Whether the strongest tone of what rings on after the first `kept` frames is
 * on its way to the next stroke's: it slides, up or down, as fast in the end as
 * before.
 */
export function slides(tones: readonly Float32Array[], sampleRate: number, kept: number): boolean {
  const length = Math.round(LOOK_SECONDS * sampleRate)
  const count = tones[0].length - Math.round(LEADS_SECONDS * sampleRate)
  const highest = count - length
  const widest = LOOKS_SECONDS * sampleRate
  const apart = Math.min(widest, (highest - kept) / (LOOKS - 1))
  if (apart < widest / 2) return false
  const mono = new Float32Array(tones[0].length)
  for (const x of tones) for (let i = 0; i < mono.length; i += 1) mono[i] += x[i]
  const by = Math.round(length / 8)
  const looks = Array.from({ length: LOOKS }, (_, k) => Math.round(highest - k * apart) - by)
  const steps: number[] = []
  let hz = toneAt(mono, sampleRate, looks[0], length, by, 0)
  for (const at of looks.slice(1)) {
    const is = toneAt(mono, sampleRate, at, length, by, hz)
    steps.push(1200 * Math.log2(hz / is))
    hz = is
  }
  const least = (SLIDES * apart) / widest
  return (
    steps.every((step) => step * steps[0] > 0 && Math.abs(step) >= least) &&
    Math.abs(steps[0]) >= STEADY * Math.max(...steps.map(Math.abs))
  )
}

/**
 * The frame of the file that belongs to each frame that is laid: evenly from one
 * of `knots` to the next, and as it lies in the file before the first and after
 * the last.
 */
export function through(knots: readonly Knot[]): (place: number) => number {
  const last = knots[knots.length - 1]
  return (place) => {
    if (place <= knots[0].place) return place - knots[0].place + knots[0].at
    if (place >= last.place) return place - last.place + last.at
    let k = 1
    while (place > knots[k].place) k += 1
    const [from, to] = [knots[k - 1], knots[k]]
    return from.at + ((place - from.place) * (to.at - from.at)) / (to.place - from.place)
  }
}
