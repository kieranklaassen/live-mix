// What a finger did on a note, kept: for each axis a line through points, as
// seconds from the note's start and a value. A phrase carries them beside its
// notes (`PhraseNote.fingers`), a render follows them (`FingerWalk`), and what
// a hand sent, some hundreds of values a second, is thinned to the few points
// that say the same (`thinFingers`).

import { FINGER_AXES, type FingerAxis } from './Device'

/** Seconds from the note's start, and the value there. */
export type FingerPoint = readonly [atSec: number, value: number]

/**
 * What the finger on a note does, in the axes' own units (`FINGER_AXES`):
 * `bend` in semitones, `press` and `slide` 0..1. Straight between two points.
 * Before the first the axis is as the note was struck, and after the last it
 * stays, also once the key is let go.
 */
export type NoteFingers = Readonly<Partial<Record<FingerAxis, readonly FingerPoint[]>>>

/** How far a thinned line may be from what was sent: 2 cents, and a hundredth of a press or a slide. */
export const FINGER_TOLERANCE: Readonly<Record<FingerAxis, number>> = {
  bend: 0.02,
  press: 0.01,
  slide: 0.01,
}

/** The points in the order of time, one to a moment (the last that was written), and none that is no number. */
function inOrder(points: readonly FingerPoint[]): FingerPoint[] {
  const sorted = points
    .filter(([atSec, value]) => Number.isFinite(atSec) && Number.isFinite(value))
    .sort((a, b) => a[0] - b[0])
  return sorted.filter((point, i) => i === sorted.length - 1 || sorted[i + 1][0] > point[0])
}

/**
 * The fewest of `points` whose line is within `tolerance` of every one of
 * them. The first and the last are always kept.
 */
export function thinFinger(points: readonly FingerPoint[], tolerance: number): FingerPoint[] {
  const all = inOrder(points)
  const last = all.length - 1
  if (last < 2) return all
  // The shortest way from the first point to the last, where a step from one point to a later
  // one is allowed when the line between them passes every point on the way. `steps[i]` is how
  // many it takes from there to the end, worked out from the end.
  const steps = new Array<number>(last + 1).fill(Infinity)
  const next = new Array<number>(last + 1).fill(last)
  steps[last] = 0
  for (let from = last - 1; from >= 0; from -= 1) {
    const [start, value] = all[from]
    // The slopes a line from here can have and pass everything so far.
    let least = -Infinity
    let most = Infinity
    for (let to = from + 1; to <= last && least <= most; to += 1) {
      const span = all[to][0] - start
      const rise = all[to][1] - value
      const slope = rise / span
      if (slope >= least && slope <= most && steps[to] + 1 < steps[from]) {
        steps[from] = steps[to] + 1
        next[from] = to
      }
      least = Math.max(least, (rise - tolerance) / span)
      most = Math.min(most, (rise + tolerance) / span)
    }
  }
  const kept = [all[0]]
  for (let at = 0; at < last;) {
    at = next[at]
    kept.push(all[at])
  }
  // A finger that went nowhere is one point.
  return kept.length === 2 && kept[0][1] === kept[1][1] ? [kept[0]] : kept
}

/** Every axis thinned (`thinFinger`), by `FINGER_TOLERANCE` where no tolerance is given. */
export function thinFingers(
  fingers: NoteFingers,
  tolerance: Partial<Record<FingerAxis, number>> = {},
): NoteFingers {
  const thinned: Partial<Record<FingerAxis, readonly FingerPoint[]>> = {}
  for (const axis of FINGER_AXES) {
    const points = thinFinger(fingers[axis] ?? [], tolerance[axis] ?? FINGER_TOLERANCE[axis])
    if (points.length > 0) thinned[axis] = points
  }
  return thinned
}

/** The same lines drawn over `ratio` times as long, as a phrase at another tempo has them. */
export function fingersAtTempo(fingers: NoteFingers, ratio: number): NoteFingers {
  return Object.fromEntries(
    Object.entries(fingers).map(([axis, points]) => [
      axis,
      points.map(([atSec, value]): FingerPoint => [atSec * ratio, value]),
    ]),
  )
}

interface Line {
  readonly axis: FingerAxis
  readonly points: readonly FingerPoint[]
  next: number
  said: number | undefined
}

/** Follows the finger of one note as time goes on: in a render, or beside a clock. */
export class FingerWalk {
  private lines: Line[]

  constructor(fingers: NoteFingers) {
    this.lines = FINGER_AXES.flatMap((axis) => {
      const points = inOrder(fingers[axis] ?? [])
      return points.length > 0 ? [{ axis, points, next: 0, said: undefined }] : []
    })
  }

  /**
   * Tells every axis that has moved by `atSec`, seconds from the note's start,
   * which never goes back. False once there is nothing more to come.
   */
  follow(atSec: number, tell: (axis: FingerAxis, value: number) => void): boolean {
    for (const line of this.lines) {
      const { points } = line
      while (line.next < points.length && points[line.next][0] <= atSec) line.next += 1
      if (line.next === 0) continue
      const [from, value] = points[line.next - 1]
      const to = points.at(line.next)
      const now = to ? value + ((to[1] - value) * (atSec - from)) / (to[0] - from) : value
      if (now === line.said) continue
      line.said = now
      tell(line.axis, now)
    }
    this.lines = this.lines.filter(({ next, points }) => next < points.length)
    return this.lines.length > 0
  }
}
