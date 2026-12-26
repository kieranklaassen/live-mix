// A fingerprint as Fingertip's display draws it: ridges of light on dark glass.
//
// Each material has a print of its own, one of the ways ridges run on a real
// finger, and each stands for what sounds. Air is a whorl that winds outwards
// in short breaths. String is an arch: lines from side to side, lifted in the
// middle as a string is by a bow. Throat is a loop, one vault within another.
// Glass is rings as fine and as even as those a wet finger rubs from a rim.
// Skin is the rings a drum's skin moves in. The ten fingers have ten prints:
// each wavers and breaks off in its own places.
//
// The print is always there and always as large. What shows of it is what
// touches the glass: a light finger rests on its middle, and one that presses
// lays more and more of its ridges down (`fingertipReach`).

import { clamp, dice, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'

export const AIR = 0
export const STRING = 1
export const THROAT = 2
export const GLASS = 3
export const SKIN = 4

/** Half the height of a whole print, in pixels, and its breadth beside its height. */
const WHOLE = 26
export const PRINT_BREADTH = 0.76
/** From one ridge to the next, beside half the height of a print. */
const APART = 0.15

/** Half the height of what touches the glass, in pixels, from a pressure as the device reports it. */
export const fingertipReach = (press: number): number => 5 + 19 * clamp(press, 0, 1.1)

/** Half the breadth of it: the nail is narrower than the flesh. */
export const fingertipBreadth = (reach: number, tip: number): number =>
  reach * PRINT_BREADTH * (1 - 0.3 * tip)

type Line = [number, number][]

/** The ridges of one finger on one material, the middle of the print at 0, a whole print from -1 to 1. */
function ridges(material: number, finger: number): Line[] {
  const lines: Line[] = []
  const seed = 40 * material + finger
  const turn = (draw: number) => 2 * Math.PI * dice(seed, draw)
  const [a, b, c] = [turn(1), turn(2), turn(3)]
  const waver = (u: number, v: number): [number, number] => [
    u + 0.022 * Math.sin(4.1 * v + 2.3 * u + a),
    v + 0.024 * Math.sin(3.7 * u - 2.9 * v + b),
  ]
  const lean = 0.12 * (dice(seed, 4) - 0.5)
  if (material === STRING) {
    for (let from = -1.5; from < 1.05; from += APART) {
      const line: Line = []
      const lift = 0.12 + 0.5 * clamp((from + 1.1) / 1.1, 0, 1)
      for (let u = -0.84; u <= 0.85; u += 0.07) {
        const up = lift * Math.exp(-(((u - lean) / 0.36) ** 2)) - 0.3 * u * u * (from + 1)
        line.push(waver(u, from + up))
      }
      lines.push(line)
    }
  } else if (material === THROAT) {
    for (let n = 0; n < 9; n++) {
      const line: Line = []
      const half = 0.05 + 0.76 * APART * n
      const top = -0.2 + APART * n
      const at = (side: number, v: number): [number, number] =>
        waver(side * half + (0.1 + lean) * Math.max(0, -v) ** 1.6, v)
      for (let v = -1.1; v < top - half; v += 0.09) line.push(at(-1, v))
      for (let t = 1; t > -0.01; t -= 0.1)
        line.push(at(Math.cos(Math.PI * t), top - half + half * Math.sin(Math.PI * t)))
      for (let v = top - half - 0.09; v > -1.1; v -= 0.09) line.push(at(1, v))
      lines.push(line)
    }
  } else if (material === AIR) {
    for (const arm of [0, Math.PI]) {
      const line: Line = []
      for (let angle = 0.7; angle < 7.6 * Math.PI; angle += 0.12 + 0.5 / (1 + angle)) {
        const r = (APART * angle) / Math.PI
        line.push(
          waver(PRINT_BREADTH * r * Math.cos(angle + arm + c), r * Math.sin(angle + arm + c)),
        )
      }
      lines.push(line)
    }
  } else {
    const fine = material === GLASS
    for (let r = fine ? 0.06 : 0.07; r < 1.15; r += fine ? 0.112 : APART * 1.08) {
      const line: Line = []
      for (let k = 0; k <= 36; k++) {
        const angle = (k / 36) * 2 * Math.PI + c
        const off = fine ? 0 : 0.05 * Math.sin(2 * angle + a) + 0.03 * Math.sin(3 * angle + b)
        const [x, y] = [PRINT_BREADTH * (r + off) * Math.cos(angle), (r + off) * Math.sin(angle)]
        // The rings of a rim lie one against the other at the front; those of a skin about one middle.
        line.push(fine ? [x, y + 0.3 * r - 0.16] : [x, y])
      }
      lines.push(line)
    }
  }
  return lines.flatMap((line, n) => broken(line, seed, n, material))
}

/** A ridge with the places where it breaks off: breath is broken everywhere, a rim of glass nowhere. */
function broken(line: Line, seed: number, n: number, material: number): Line[] {
  if (material === GLASS) return [line]
  const pieces: Line[] = []
  const long = material === AIR ? 9 : 30
  let from = 0
  let k = 0
  while (from < line.length) {
    const to = from + Math.round(long * (0.6 + 0.8 * dice(seed + 7 * n, 10 + k++)))
    pieces.push(line.slice(from, to))
    from = to + 1
  }
  return pieces.filter((piece) => piece.length > 1)
}

const prints = new Map<number, Line[]>()
function printOf(material: number, finger: number): Line[] {
  const key = 100 * material + finger
  let print = prints.get(key)
  if (!print) prints.set(key, (print = ridges(material, finger)))
  return print
}

export interface PrintPlace {
  x: number
  y: number
  /** Half the height of what touches, in pixels. */
  reach: number
  /** How far its top leans to the side, in pixels for one of height. */
  lean: number
  /** How far it is rolled, -1 to 1: other ridges come down on that side. */
  roll: number
  material: number
  /** Whose print it is, 0 to 9. */
  finger: number
}

/** How strongly a ridge is laid from the middle of what touches to its edge: so many steps, each to its share of the way. */
const STEPS: readonly (readonly [number, number])[] = [
  [0.62, 1],
  [0.84, 0.62],
  [1.02, 0.26],
]

/** The ridges that touch the glass, fading to the edge of the touch. */
export function drawRidges(
  ctx: CanvasRenderingContext2D,
  at: PrintPlace,
  style: { colour: string; alpha: number; tip: number },
): void {
  if (style.alpha < 0.02) return
  const wide = fingertipBreadth(at.reach, style.tip)
  const [aside, down] = [0.3 * at.roll * wide, 0]
  const firm = clamp((at.reach - 5) / 17, 0, 1)
  ctx.strokeStyle = style.colour
  ctx.lineCap = 'round'
  ctx.lineJoin = 'round'
  // Ridges that are pressed grow broad, and those of glass stay fine.
  ctx.lineWidth =
    (at.material === GLASS ? 0.6 : 0.95) + (at.material === GLASS ? 0.25 : 0.55) * firm
  let inner = 0
  for (const [outer, share] of STEPS) {
    ctx.beginPath()
    for (const line of printOf(at.material, at.finger)) {
      let pen = false
      let last: Point | null = null
      for (const [u, v] of line) {
        const [x, y] = [u * WHOLE, -v * WHOLE]
        const far = Math.hypot((x - aside) / wide, (y - down) / at.reach)
        const point: Point = [at.x + x + aside - y * at.lean, at.y + y]
        if (far >= inner && far < outer) {
          if (!pen) ctx.moveTo(...(last ?? point))
          ctx.lineTo(...point)
          pen = true
        } else pen = false
        last = far < outer ? point : null
      }
    }
    ctx.globalAlpha = style.alpha * share
    ctx.stroke()
    inner = outer
  }
  ctx.globalAlpha = 1
}

/** The haze is laid in so many sheets that together are a hill with a flat foot, (1 - r²)² high. */
const HAZE = Array.from({ length: 16 }, (_, k) => Math.sqrt(1 - Math.sqrt((k + 0.5) / 16)))

/** The light under a finger: strongest in its middle, and further out round flesh than round a nail. */
export function drawHaze(
  { ctx }: Pick<DisplayFrame, 'ctx'>,
  at: PrintPlace,
  style: { colour: string; alpha: number; tip: number },
): void {
  if (style.alpha < 0.01) return
  const out = 1.75 - 0.5 * style.tip
  ctx.fillStyle = style.colour
  const sheet = 1 - (1 - Math.min(0.95, style.alpha)) ** (1 / HAZE.length)
  for (const far of HAZE) {
    ellipse(ctx, at, out * far, style.tip)
    ctx.globalAlpha = sheet
    ctx.fill()
  }
  ctx.globalAlpha = 1
}

/** The edge of what touches, so many times as large, leaning as the finger does. */
export function ellipse(
  ctx: CanvasRenderingContext2D,
  at: PrintPlace,
  times: number,
  tip: number,
): void {
  const high = at.reach * times
  const wide = fingertipBreadth(high, tip)
  ctx.beginPath()
  ctx.ellipse(at.x + 0.3 * at.roll * wide, at.y, wide, high, Math.atan(at.lean), 0, 2 * Math.PI)
}
