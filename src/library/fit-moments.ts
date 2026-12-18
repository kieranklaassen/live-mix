// The moments of a slice that have a place on the beat: its stroke, the next
// one, and between the two the place where the sound ends, if it does.
//
// What rings on is made longer or shorter evenly between them. About an end it
// goes on as fast as it did, so that a note is over as quickly as it was.

import type { Slice } from './fit-lay'
import { stillToCome } from './fit-level'

/** A sound that ends is this much softer, as a power, within so long: 14 dB in 45 ms. No string dies away as fast. */
const FALLS = 10 ** 1.4
const FALLS_SECONDS = 0.045
/** And before that it was no more than so much under the ring at its loudest: 16 dB. What is softer than that has no end of its own. */
const LOUD = 10 ** -1.6
/** It has fallen when it is down by 6 dB, and is gone when it is down by 15. */
const FALLEN = 1 / 4
const GONE = 1 / 32
/** From there to the next stroke it is so long at least. What ends later ends with the slice. */
const SILENT_SECONDS = 0.012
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
 * The knots about the end of a sound before the next stroke: where it begins to
 * fall, and where it is gone. None where it rings on up to that. The fall comes
 * where the change of tempo puts it.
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
  while (from > first && still[from - 1] < 1.3 * level && isFalling(from - 1)) from -= 1
  const under = (part: number, k: number): number => {
    let at = k
    while (at < last && still[at] > part * still[from]) at += 1
    return at
  }
  const fallen = under(FALLEN, from)
  const gone = under(GONE, fallen)
  if (count - gone * step < SILENT_SECONDS * sampleRate) return []
  const [before, after] = [Math.max(kept, (from - 1) * step), (gone + 1) * step]
  // What is copied with the stroke stays, and there is a moment left before the next one.
  const later = Math.max(kept - before, Math.round((fallen * step * long) / count) - fallen * step)
  if (after <= before || after + later > long - step) return []
  return [before, after].map((at) => ({ at, place: at + later }))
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
