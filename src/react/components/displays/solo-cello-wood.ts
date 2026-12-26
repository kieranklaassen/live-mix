// The cello as Solo Cello's display sees it: from close over the bridge, along
// the strings to the nut far off at the left. The black board lies over the
// red wood, the strings come together with the distance, and the grain of the
// wood runs along with them.
//
// The grain is what rings. Each of its twelve strips, on either side alike, is
// one part of the wood as the device reports it: the lowest resonance, the air
// in the box, is the outermost and the widest. A strip that rings is lighter,
// and it sways as slowly as the string is seen to go round.

import { clamp, fillRect, type Box, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>
type Ctx = CanvasRenderingContext2D

export const WOODS = 12
/** From one string to the next at the bridge, in pixels. */
const APART = 13.5
/** How much smaller a thing is at the nut: 1 + this many times. */
const FAR = 2
/** Where the board ends, as a share of the open string from the bridge. */
export const BOARD_END = 0.2
/** Half the breadth of the board, in pixels at the bridge. */
const BOARD = 27
/** How far out the grain is drawn strip by strip. */
const GRAIN = 60

export interface CelloView {
  field: Box
  foot: Box
  /** Where a share of the open string from the bridge lies across. */
  x(along: number): number
  /** The share that lies there. */
  along(x: number): number
  /** How large a thing is there beside one at the bridge. */
  size(along: number): number
  /** Where a thing lies that is `off` pixels beside the middle at the bridge. */
  y(along: number, off: number): number
}

export function celloView({ width, height }: Pick<DisplayView, 'width' | 'height'>): CelloView {
  const field: Box = { x: 4, y: 4, w: width - 8, h: height - 14 }
  const bridge = width - 27
  const nut = 9
  const reach = (bridge - nut) * (1 + FAR)
  const middle = field.y + field.h / 2 + 2
  const horizon = field.y + field.h / 2 - 7
  const size = (along: number) => 1 / (1 + FAR * along)
  return {
    field,
    foot: { x: 4, y: height - 7, w: width - 8, h: 3 },
    size,
    x: (along) => bridge - reach * along * size(along),
    along: (x) => {
      // Past the point all lines run to there is nothing.
      const far = Math.min((bridge - x) / reach, 0.99 / FAR)
      return far / (1 - FAR * far)
    },
    y: (along, off) => horizon + (middle + off - horizon) * size(along),
  }
}

/** How far beside the middle a string lies at the bridge: the low C nearest to whoever looks. */
export const offOf = (string: number): number => (1.5 - string) * APART

/** How light a strip of the wood is that swings so strongly, 0..1. */
export const woodLight = (swings: number): number =>
  swings > 1e-4 ? clamp(1 + (20 * Math.log10(swings / 0.5)) / 34, 0, 1.1) : 0

const edgeOf = (strip: number): number => GRAIN * (strip / WOODS) ** 1.2
/** How many places a line of the grain is drawn through. */
const STEPS = 12

/** The line between two strips on one side, as the strips beside it sway. */
function grainLine(
  view: CelloView,
  strip: number,
  side: number,
  light: ArrayLike<number>,
  phase: number,
): Point[] {
  const line: Point[] = []
  const [left, right] = [view.field.x, view.field.x + view.field.w]
  // The outermost strip is the lowest, with the fewest waves along the wood.
  const low = WOODS - strip
  const swing = 1.9 * (light[Math.min(WOODS - 1, low)] ?? 0) ** 1.5
  for (let n = 0; n <= STEPS; n++) {
    const x = left + ((right - left) * n) / STEPS
    const along = Math.max(-0.06, view.along(x))
    const wave =
      Math.sin((2.2 + 0.7 * low) * (1 - along) * Math.PI + strip) *
      Math.cos(2 * Math.PI * (phase + 0.13 * strip))
    line.push([x, view.y(along, side * edgeOf(strip) + side * swing * wave * 1.4)])
  }
  return line
}

function fillStrip(ctx: Ctx, inner: Point[], outer: Point[]): void {
  ctx.beginPath()
  inner.forEach(([x, y], n) => (n ? ctx.lineTo(x, y) : ctx.moveTo(x, y)))
  for (let n = outer.length - 1; n >= 0; n--) ctx.lineTo(outer[n][0], outer[n][1])
  ctx.closePath()
  ctx.fill()
}

/** The top of the instrument, lit from where the bow is, with each strip as light as its resonance rings. */
export function drawWood(
  { ctx, colours }: Paint,
  view: CelloView,
  light: ArrayLike<number>,
  phase: number,
): void {
  fillRect(ctx, view.field, colours.plate)
  // Varnish over varnish: the colour of the plate laid on itself is deeper and redder.
  ctx.globalCompositeOperation = 'multiply'
  fillRect(ctx, view.field, colours.plate, 0.8)
  ctx.globalCompositeOperation = 'source-over'
  ctx.lineWidth = 0.6
  for (const side of [-1, 1]) {
    let inner = grainLine(view, 0, side, light, phase)
    for (let strip = 0; strip < WOODS; strip++) {
      const outer = grainLine(view, strip + 1, side, light, phase)
      const rings = clamp(light[WOODS - 1 - strip] ?? 0, 0, 1)
      // Old varnish: darker towards the edge, and every other year of the tree a shade darker.
      const dark = 0.27 + 0.03 * strip + (strip % 2 ? 0.07 : 0)
      ctx.fillStyle = colours.ink
      ctx.globalAlpha = dark * (1 - 0.72 * rings)
      fillStrip(ctx, inner, outer)
      if (rings > 0.1) {
        ctx.fillStyle = colours.plate
        ctx.globalAlpha = 0.6 * rings ** 1.6
        fillStrip(ctx, inner, outer)
        ctx.fillStyle = colours.accent
        ctx.globalAlpha = 0.17 * rings ** 3
        fillStrip(ctx, inner, outer)
      }
      ctx.strokeStyle = colours.ink
      ctx.globalAlpha = 0.34
      ctx.beginPath()
      outer.forEach(([x, y], n) => (n ? ctx.lineTo(x, y) : ctx.moveTo(x, y)))
      ctx.stroke()
      inner = outer
    }
    // What lies further out than the grain is drawn.
    const edge = view.field.y + (side < 0 ? 0 : view.field.h)
    ctx.fillStyle = colours.ink
    ctx.globalAlpha = 0.74
    fillStrip(
      ctx,
      inner,
      inner.map(([x, y]): Point => [x, side < 0 ? Math.min(edge, y) : Math.max(edge, y)]),
    )
  }
  drawShoulder(ctx, colours.ink, view)
  ctx.globalAlpha = 1
}

/** Where the box ends and the neck goes on by itself: the dark the names are written on. */
function drawShoulder(ctx: Ctx, ink: string, view: CelloView): void {
  const { field } = view
  ctx.fillStyle = ink
  // In three steps, so that the edge of the wood is round.
  for (const [out, alpha] of [
    [0, 0.5],
    [2.2, 0.45],
    [4.5, 0.5],
  ]) {
    ctx.globalAlpha = alpha
    for (const side of [-1, 1]) {
      const edge = field.y + (side < 0 ? 0 : field.h)
      const root = view.x(0.5) - out
      ctx.beginPath()
      ctx.moveTo(field.x, view.y(0.5, 0))
      ctx.lineTo(root, view.y(0.5, side * 0.7 * BOARD))
      ctx.bezierCurveTo(
        root + 1,
        view.y(0.5, side * 1.3 * BOARD),
        view.x(0.4) - out,
        edge - side * 9,
        view.x(0.3) - out,
        edge + side,
      )
      ctx.lineTo(field.x, edge + side)
      ctx.closePath()
      ctx.fill()
    }
  }
}

/** The two holes the sound comes out of, at either side of the bridge. */
export function drawHoles({ ctx, colours }: Paint, view: CelloView): void {
  ctx.lineCap = 'round'
  for (const side of [-1, 1]) {
    const at = (along: number, off: number): Point => [view.x(along), view.y(along, side * off)]
    // The eye near the strings, over the end of the board, and the larger one far out behind the bridge.
    const [near, far] = [at(0.083, 33), at(-0.021, 39)]
    const middle = at(0.0245, 36)
    const long = far[0] - near[0]
    const eye = clamp(long / 62, 0.7, 1)
    const bends = [at(0.092, 41), at(0.058, 42.5), at(-0.002, 30), at(-0.031, 29.5)]
    const nick = [at(0.0245, 32.4), at(0.0245, 39.8)]
    // An edge of light, where the wood is thick, and the dark within it.
    for (const [shift, colour, alpha] of [
      [0.9, colours.accent, 0.34],
      [0, colours.ink, 0.95],
    ] as const) {
      const to = ([x, y]: Point): Point => [x, y + shift]
      ctx.strokeStyle = colour
      ctx.fillStyle = colour
      ctx.globalAlpha = alpha
      ctx.lineWidth = 1.9
      ctx.beginPath()
      ctx.moveTo(...to(near))
      ctx.bezierCurveTo(...to(bends[0]), ...to(bends[1]), ...to(middle))
      ctx.bezierCurveTo(...to(bends[2]), ...to(bends[3]), ...to(far))
      ctx.stroke()
      // It is widest in the middle, where it is notched.
      ctx.beginPath()
      ctx.ellipse(...to(middle), 0.2 * long, 1.9, side * -0.16, 0, 2 * Math.PI)
      ctx.fill()
      ctx.lineWidth = 0.9
      ctx.beginPath()
      ctx.moveTo(...to(nick[0]))
      ctx.lineTo(...to(nick[1]))
      ctx.stroke()
      ctx.beginPath()
      ctx.arc(...to(near), 2.5 * eye, 0, 2 * Math.PI)
      ctx.arc(...to(far), 3.1 * eye, 0, 2 * Math.PI)
      ctx.fill()
    }
  }
  ctx.globalAlpha = 1
}

/** The black board under the strings, from the nut to where the bow has room. */
export function drawBoard({ ctx, colours }: Paint, view: CelloView): void {
  const at = (along: number, off: number): Point => [view.x(along), view.y(along, off)]
  const shape = (more: number) => {
    const [a, b] = [at(1.06, -BOARD - more), at(BOARD_END, -BOARD - more)]
    const [c, d] = [at(BOARD_END, BOARD + more), at(1.06, BOARD + more)]
    ctx.beginPath()
    ctx.moveTo(...a)
    ctx.lineTo(...b)
    ctx.quadraticCurveTo(b[0] + 5, (b[1] + c[1]) / 2, ...c)
    ctx.lineTo(...d)
    ctx.closePath()
  }
  ctx.fillStyle = colours.ink
  // Its shade on the wood, and then itself.
  ctx.globalAlpha = 0.35
  shape(5)
  ctx.fill()
  ctx.globalAlpha = 0.93
  shape(0)
  ctx.fill()
  // A sheen along its near edge and round its end.
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 0.7
  ctx.globalAlpha = 0.3
  const [b, c] = [at(BOARD_END, -BOARD), at(BOARD_END, BOARD)]
  ctx.beginPath()
  ctx.moveTo(...b)
  ctx.quadraticCurveTo(b[0] + 5, (b[1] + c[1]) / 2, ...c)
  ctx.lineTo(...at(1.06, BOARD))
  ctx.moveTo(...b)
  ctx.lineTo(...at(1.06, -BOARD))
  ctx.stroke()
  // The nut, a sliver of bone.
  const [top, foot] = [at(1, -0.86 * BOARD), at(1, 0.86 * BOARD)]
  ctx.lineWidth = 1.4
  ctx.globalAlpha = 0.6
  ctx.beginPath()
  ctx.moveTo(...top)
  ctx.lineTo(...foot)
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** The bridge from above, where every string stands on the wood; `gives` is how far it is pushed now, in pixels. */
export function drawBridge(
  { ctx, colours }: Paint,
  view: CelloView,
  gives: number,
  mute: number,
): void {
  const x = view.x(0) + gives
  const [top, foot] = [view.y(0, -27), view.y(0, 27)]
  const shape = (left: number, right: number, more: number) => {
    ctx.beginPath()
    ctx.moveTo(x - left, top - more)
    ctx.quadraticCurveTo(x + right + 1.5, (top + foot) / 2, x - left, foot + more)
    ctx.lineTo(x + right, foot + more)
    ctx.quadraticCurveTo(x + right + 3.5, (top + foot) / 2, x + right, top - more)
    ctx.closePath()
  }
  ctx.fillStyle = colours.ink
  ctx.globalAlpha = 0.4
  shape(1, 6, 2)
  ctx.fill()
  ctx.fillStyle = colours.accent
  ctx.globalAlpha = 0.86
  shape(1.6, 1.6, 0)
  ctx.fill()
  // The mute rides on the strings behind the bridge and is pushed up on to it.
  const at = muteAt(view, mute)
  ctx.globalAlpha = 0.95
  ctx.fillStyle = colours.ink
  ctx.beginPath()
  ctx.ellipse(at[0], at[1], 3.6 + 0.8 * mute, 7.5 + 1.5 * mute, 0, 0, 2 * Math.PI)
  ctx.fill()
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 0.7
  ctx.globalAlpha = 0.4
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** How far behind the bridge the mute waits while it is off, in pixels. */
const MUTE_WAY = 16
export const muteAt = (view: CelloView, mute: number): Point => [
  view.x(0) + 2 + MUTE_WAY * (1 - mute),
  view.y(0, 0),
]
export const muteOfX = (view: CelloView, x: number): number =>
  clamp(1 - (x - view.x(0) - 2) / MUTE_WAY, 0, 1)
