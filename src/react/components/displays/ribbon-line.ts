// The line a finger has drawn on Ribbon's display: what is kept of each moment,
// and how the past is laid on the paper over the ribbon, as with a broad pen
// whose ink fades and whose small turns smooth out as the line moves away.

import { clamp, lerp, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { RIBBON_PAST, ribbonRise, ribbonX, type RibbonLayout } from './ribbon-law'

type LineFrame = Pick<DisplayFrame, 'ctx' | 'colours' | 'now' | 'width'>

/** Where everything was at one moment. Places are octaves as they are drawn, through the glass. */
export interface Moment {
  at: number
  /** The first finger, and the second oscillator or the second finger; none where it is not there. */
  place: number | null
  other: number | null
  pedal: number
  press: number
  /** The finger was set down here anew: the line does not come from before. */
  fresh: boolean
}

/** The pen's nib lies nearly level: it draws broad upwards and thin sideways. */
const NIB: Point = [Math.cos(0.2), -Math.sin(0.2)]
const LAYERS = 18

export interface Pen {
  colour: string
  /** Its width where the pressure is 1, and how strongly it is laid. */
  width: number
  strength: number
}

/** A line of the past at one height over the ribbon: its middle, and half its width. */
interface Row {
  x: number
  half: number
}

/**
 * A line of the past, a row for every pixel of height from the ribbon up. As
 * it rises it is drawn smoother, over a pixel at the ribbon and over five at
 * the top: the roll of the finger is there while it is new and then only the
 * way it went.
 */
function rowsOf(
  frame: LineFrame,
  at: RibbonLayout,
  run: readonly Moment[],
  middle: number,
  where: (moment: Moment) => number | null,
  width: number,
): { from: number; rows: Row[] } {
  const height = at.field.h
  const points: (Row & { up: number })[] = []
  for (let i = run.length - 1; i >= 0; i--) {
    const place = where(run[i])
    if (place === null) continue
    points.push({
      up: ribbonRise(clamp(frame.now - run[i].at, 0, RIBBON_PAST), height),
      x: clamp(ribbonX(place, middle, at), -40, frame.width + 40),
      half: 0.5 * width * Math.min(1.3, run[i].press * run[i].press),
    })
  }
  if (points.length < 2) return { from: 0, rows: [] }
  const from = Math.ceil(points[0].up)
  const raw: Row[] = []
  let k = 0
  for (let up = from; up <= points[points.length - 1].up; up++) {
    while (k < points.length - 2 && points[k + 1].up < up) k += 1
    const [a, b] = [points[k], points[k + 1]]
    const t = clamp((up - a.up) / Math.max(1e-6, b.up - a.up), 0, 1)
    raw.push({ x: lerp(a.x, b.x, t), half: lerp(a.half, b.half, t) })
  }
  const rows = raw.map((_, i) => {
    const share = (from + i) / height
    const wide = 0.9 + 4.1 * share
    let sum = 0
    const row = { x: 0, half: 0 }
    const reach = Math.min(Math.ceil(2 * wide), i, raw.length - 1 - i)
    for (let d = -reach; d <= reach; d++) {
      const weight = Math.exp(-0.5 * (d / wide) ** 2)
      row.x += raw[i + d].x * weight
      row.half += raw[i + d].half * weight
      sum += weight
    }
    return { x: row.x / sum, half: (row.half / sum) * (1 - 0.6 * share) }
  })
  return { from, rows }
}

/** One edge of a line, as a curve through the middles between its rows. */
function edge(ctx: CanvasRenderingContext2D, points: readonly Point[], begin: boolean): void {
  if (begin) ctx.moveTo(points[0][0], points[0][1])
  else ctx.lineTo(points[0][0], points[0][1])
  for (let i = 1; i < points.length - 1; i++) {
    const [x, y] = points[i]
    ctx.quadraticCurveTo(x, y, (x + points[i + 1][0]) / 2, (y + points[i + 1][1]) / 2)
  }
  const last = points[points.length - 1]
  ctx.lineTo(last[0], last[1])
}

/** One line of the past, laid in layers of which the older parts have fewer, so that it fades without a seam. */
export function drawPast(
  frame: LineFrame,
  at: RibbonLayout,
  past: readonly Moment[],
  middle: number,
  where: (moment: Moment) => number | null,
  pen: Pen,
): void {
  const { ctx, colours } = frame
  const runs: Moment[][] = []
  let going = false
  for (const moment of past) {
    const there = where(moment) !== null
    if (there && (moment.fresh || !going)) runs.push([])
    if (there) runs[runs.length - 1].push(moment)
    going = there
  }
  for (const run of runs) {
    const { from, rows } = rowsOf(frame, at, run, middle, where, pen.width)
    if (rows.length < 2) continue
    // Each edge is half a nib to its side, and a hair more square to the way the line goes.
    const side = (sign: number, share: number): Point[] =>
      rows.map((row, i) => {
        const before = rows[Math.max(0, i - 1)]
        const after = rows[Math.min(rows.length - 1, i + 1)]
        const slope = (after.x - before.x) / 2
        const hair = (sign * 0.35) / Math.hypot(1, slope)
        const half = sign * share * row.half
        return [row.x + NIB[0] * half + hair, at.band.y - from - i + NIB[1] * half + hair * slope]
      })
    const [left, right] = [side(-1, 1), side(1, 1)]
    ctx.fillStyle = pen.colour
    for (let layer = 0; layer < LAYERS; layer++) {
      const top = ((LAYERS - layer) / LAYERS) * at.field.h - from
      const count = Math.min(rows.length, Math.round(top))
      if (count < 2) break
      ctx.globalAlpha = pen.strength * (0.03 + 0.2 * (layer / (LAYERS - 1)))
      ctx.beginPath()
      edge(ctx, left.slice(0, count), true)
      edge(ctx, right.slice(0, count).reverse(), false)
      ctx.closePath()
      ctx.fill()
    }
    // A broad line is silk: light runs along it, nearer one edge or the other as it turns.
    if (pen.width < 4) continue
    const light = side(1, 0).map(([x, y], i): Point => {
      const slope = (rows[Math.min(rows.length - 1, i + 2)].x - rows[Math.max(0, i - 2)].x) / 4
      return [x - rows[i].half * (0.45 - 0.7 * clamp(slope, -1, 1)), y]
    })
    ctx.beginPath()
    edge(ctx, light, true)
    ctx.strokeStyle = colours.plate
    ctx.lineWidth = 0.7
    ctx.globalAlpha = 0.5 * pen.strength
    ctx.stroke()
  }
  ctx.globalAlpha = 1
}
