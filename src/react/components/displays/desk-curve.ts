// The equaliser of a mixing desk as its display draws it: the curve of a bell
// and of a shelf, the line of it across the field, and the points that drag
// its bands. `desk-parts.ts` has the field and the rest of the skeleton.
//
// The curves are those of the kit's equaliser (`cpp/kit/equaliser.h`), whose
// sections keep the level of the circuit they are drawn from.

import {
  INK,
  clamp,
  crisp,
  dbOfY,
  fillBetween,
  hzOfX,
  rule,
  type Box,
  type Point,
} from '../display-kit'
import {
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
} from '../plate-display'
import { DESK_DB, deskLayout, deskX, deskY } from './desk-parts'

const LN10_20 = Math.LN10 / 20

/** A bell, in dB at `hz`: `q` is the centre over the width between the two points of half its gain. */
export function bellDb(hz: number, at: number, db: number, q: number): number {
  if (db === 0) return 0
  const f = hz / at
  const root = Math.exp(LN10_20 * Math.abs(db) * 0.5)
  const near = (1 - f * f) ** 2
  const wide = (f / q) ** 2
  const level = 10 * Math.log10((near + wide * root * root) / (near + wide / (root * root)))
  return db < 0 ? -level : level
}

/** A shelf under `at`, in dB at `hz`; half its gain at the corner. */
export function lowShelfDb(hz: number, at: number, db: number, q = Math.SQRT1_2): number {
  if (db === 0) return 0
  const s2 = (hz / at) ** 2
  const r2 = Math.exp((LN10_20 * Math.abs(db)) / 2)
  const w2 = 1 / (q * q)
  const top = (r2 - s2) ** 2 + w2 * r2 * s2
  const bottom = (1 / r2 - s2) ** 2 + (w2 * s2) / r2
  const level = 10 * Math.log10(top / bottom)
  return db < 0 ? -level : level
}

/** A shelf over `at`. */
export const highShelfDb = (hz: number, at: number, db: number, q = Math.SQRT1_2): number =>
  db - lowShelfDb(hz, at, db, q)

/** `bell_q` of the kit: a width that goes with the gain, a third of `q` near nothing. */
export const gripQ = (q: number, db: number, fullDb: number): number =>
  q * (1 - (2 / 3) * (1 - clamp(Math.abs(db) / fullDb, 0, 1)))

/**
 * One curve as points over the field, one for every second pixel; held between
 * `low` and `high` dB, a little past its edges when nothing is said.
 */
export function deskCurve(
  field: Box,
  db: (hz: number) => number,
  low = -DESK_DB - 3,
  high = DESK_DB + 3,
): Point[] {
  const points: Point[] = []
  for (let x = 0; x <= field.w; x += 2) {
    const level = clamp(db(hzOfX(field.x + x, field)), low, high)
    points.push([field.x + x, deskY(level, field)])
  }
  return points
}

/**
 * A line whose weight hangs under it: its upper edge is the curve, and
 * `width(i)` is how thick it is under point `i`, in pixels. It thins out over
 * a few pixels at both ends, as a brush leaves the paper. For a desk
 * that thickens a sound.
 */
export function brushed(
  frame: DisplayFrame,
  points: readonly Point[],
  width: (index: number) => number,
  colour: string,
  alpha = 1,
): void {
  const last = points.length - 1
  const lower = points.map(([x, y], index): Point => {
    const end = Math.min(1, Math.min(index, last - index) / 14)
    return [x, y - 1 + Math.max(1, width(index) * end * (2 - end))]
  })
  fillBetween(
    frame.ctx,
    points.map(([x, y]): Point => [x, y - 1]),
    lower,
    colour,
    alpha,
  )
}

/** The line where nothing is changed, and a mark at 100 Hz, 1 kHz and 10 kHz on it. */
export function drawScale(frame: DisplayFrame, field: Box): void {
  const y = deskY(0, field)
  const style = { colour: frame.colours.ink, alpha: INK.rule }
  rule(frame.ctx, field.x, y, field.x + field.w, y, style)
  for (const hz of [100, 1000, 10000]) {
    const x = crisp(deskX(hz, field))
    rule(frame.ctx, x, crisp(y) - 2.5, x, crisp(y) + 2.5, style)
  }
}

/** One band of a desk's equaliser, as its point needs it. */
export interface DeskBand {
  /** The gain's parameter, which is the point's key too, and the point's name. */
  gain: string
  name: string
  /** Where the band works now, in hertz. */
  hz: number
  /** How much of its gain the curve has there: 1 for a bell, a half for a shelf. */
  share: number
  /** What a move across to `hz` sets: a choice, or a frequency. Left out, the band stays. */
  move?(hz: number): Readonly<Record<string, number>>
  /** Where the band would work after that move, in hertz. */
  moved?(hz: number): number
  /** The parameters `move` sets, for a double press. */
  places?: readonly string[]
}

/**
 * The points of an equaliser. Each stands on the whole curve over its band's
 * place; up and down is its gain, across is its place. `others` is what the
 * rest of the curve does at a frequency, without the band.
 */
export function bandHandles(
  view: DisplayView,
  bands: readonly DeskBand[],
  others: (hz: number, without: string) => number,
): DisplayHandle[] {
  const { field } = deskLayout(view)
  return bands.map((band): DisplayHandle => {
    const spec = view.spec(band.gain)
    const y = deskY(band.share * view.value(band.gain) + others(band.hz, band.gain), field)
    const seen = clamp(y, field.y, field.y + field.h)
    return {
      key: band.gain,
      name: band.name,
      x: deskX(band.hz, field),
      y: seen,
      drag: (x, to, hold?: DisplayHold) => {
        // Past the field's edge a point waits on it: the hand moves it from where it is.
        const past = hold ? (hold.past ??= y - seen) : y - seen
        const hz = hzOfX(x, field)
        const at = band.moved ? band.moved(hz) : band.hz
        const db = (dbOfY(to + past, field, DESK_DB, -DESK_DB) - others(at, band.gain)) / band.share
        return {
          [band.gain]: clamp(db, spec?.min ?? -DESK_DB, spec?.max ?? DESK_DB),
          ...band.move?.(hz),
        }
      },
      reset: () =>
        Object.fromEntries(
          [band.gain, ...(band.places ?? [])].map((name) => [name, view.spec(name)?.default ?? 0]),
        ),
    }
  })
}

/** The choice whose frequency is nearest to `hz`, by octaves. */
export function nearestPlace(places: readonly number[], hz: number): number {
  let best = 0
  places.forEach((place, index) => {
    if (Math.abs(Math.log(place / hz)) < Math.abs(Math.log(places[best] / hz))) best = index
  })
  return best
}
