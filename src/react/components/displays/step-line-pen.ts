// The pen of the Step Line display: how broad it is for a level and an opening
// of the filter, and the lines it writes.

import { clamp } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { type LinePoint } from './step-line-law'

/** How many pixels a stroke lies off its line for so many cents: the ear's cents, drawn far larger than the staff's. */
export const besidePx = (cents: number): number => 7 * Math.tanh(cents / 4)
/** How thick a stroke is, in pixels: by the level it is there or not, by the filter it is fine or broad. */
export function penWidth(point: Pick<LinePoint, 'open' | 'level'>, pen: number): number {
  const there = clamp(1 + Math.log10(Math.max(point.level, 1e-5)) / 1.6, 0, 1.1)
  const open = clamp((point.open + 0.4) / 5.6, 0, 1)
  return there * (1 + (pen - 1) * Math.pow(open, 1.3))
}

/** A place of the pen, and how broad it is there. */
export interface Stroke {
  x: number
  y: number
  width: number
}

/**
 * One line of the pen. The nib is held level, so it is broad along the staff
 * and fine where a slide crosses it. `wider` is added to every width, for an
 * edge drawn round a stroke; a stroke finer than `least` is left out.
 */
export function write(
  ctx: CanvasRenderingContext2D,
  line: readonly Stroke[],
  colour: string,
  wider: (width: number) => number = (width) => width,
): void {
  ctx.strokeStyle = colour
  ctx.lineCap = 'round'
  ctx.globalAlpha = 1
  let from: Stroke | null = null
  for (const [i, to] of line.entries()) {
    const width = wider(to.width)
    if (width < 0.35) {
      from = null
      continue
    }
    if (from) {
      const far =
        Math.abs(to.x - from.x) + Math.abs(to.y - from.y) + 2 * Math.abs(to.width - from.width)
      if (far < 0.9 && i < line.length - 1) continue
      ctx.beginPath()
      ctx.moveTo(from.x, from.y)
      ctx.lineTo(to.x, to.y)
      ctx.lineWidth = width
      ctx.stroke()
    }
    from = to
  }
}

/** Goes through places a frame apart in curves, so a slide or a vibrato has no corners in it. */
export function curved(line: readonly Stroke[]): Stroke[] {
  const out: Stroke[] = []
  line.forEach((to, i) => {
    const from = line[i - 1]
    if (from) {
      const before = line[i - 2] ?? from
      const after = line[i + 1] ?? to
      const parts = Math.min(8, Math.ceil(Math.hypot(to.x - from.x, to.y - from.y) / 2))
      for (let n = 1; n < parts; n++) {
        const t = n / parts
        const at = (key: keyof Stroke): number => {
          const [a, b, c, d] = [before[key], from[key], to[key], after[key]]
          const bend = 2 * a - 5 * b + 4 * c - d + t * (3 * b - a - 3 * c + d)
          return b + 0.5 * t * (c - a + t * bend)
        }
        out.push({ x: at('x'), y: at('y'), width: Math.max(0, at('width')) })
      }
    }
    out.push(to)
  })
  return out
}

/** Makes a line of places and openings into strokes of the nib. */
export function nibbed(line: Stroke[]): Stroke[] {
  let across = 0
  return line.map((at, i) => {
    const { x, y, width } = at
    const before = line[Math.max(0, i - 1)]
    const after = line[Math.min(line.length - 1, i + 1)]
    const dx = after.x - before.x
    const dy = after.y - before.y
    const steep = dx * dx + dy * dy > 1e-6 ? (dy * dy) / (dx * dx + dy * dy) : 0
    // A vibrato leans less than this, and keeps its breadth.
    across += (clamp((steep - 0.6) * 2.5, 0, 1) - across) * 0.6
    return { x, y, width: width * (1 - 0.7 * across) }
  })
}

/** The edge the filter rings at: one line round the broad of a stroke, and near the top of Resonance a second. */
export function ring(
  { ctx, colours }: Pick<DisplayFrame, 'ctx' | 'colours'>,
  lines: readonly (readonly Stroke[])[],
  resonance: number,
): void {
  for (const n of [1, 0]) {
    const strong = clamp((resonance - 0.12 - 0.45 * n) * 2.2, 0, 1)
    if (strong < 0.1) continue
    const gap = 3.4 + 4 * n
    const round = (line: number) => (width: number) =>
      width < 3 ? 0 : width + (gap + line) * Math.min(1, (width - 3) / 2.5)
    for (const line of lines) write(ctx, line, colours.ink, round(1.5 * strong))
    for (const line of lines) write(ctx, line, colours.plate, round(0))
  }
}
