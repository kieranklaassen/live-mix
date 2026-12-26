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
import { inkIsLight, shade } from './bowed-paint'
import { CELLO, type BowedSize } from './bowed-sizes'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>
type Ctx = CanvasRenderingContext2D

export const WOODS = 12

/**
 * An instrument as it lies in its window. All of it is drawn as if its neck
 * lay to the left, and the canvas is turned for one that stands or is held up:
 * so `field` is the window as it is seen from there, a little more of it where
 * it is turned, and a place in it is one on the window only through `onWindow`.
 */
export interface CelloView {
  of: BowedSize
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
  /** How far beside the middle a string lies at the bridge. */
  off(string: number): number
  /** The window's box, and a place of the instrument's on it, and back. */
  window: Box
  onWindow(place: Point): Point
  ofWindow(place: Point): Point
  /** Turns the canvas until the instrument's places are the canvas's. */
  turn(ctx: Ctx): void
}

type Size = Pick<DisplayView, 'width' | 'height'>

export function bowedView({ width, height }: Size, of: BowedSize): CelloView {
  const window: Box = { x: 4, y: 4, w: width - 8, h: height - 14 }
  const { bridge, long, turn, mirrored } = of.lies(window)
  const [cos, sin, hand] = [Math.cos(turn), Math.sin(turn), mirrored ? -1 : 1]
  const reach = long * (1 + of.far)
  const horizon = bridge[1] - of.rise
  const size = (along: number) => 1 / (1 + of.far * along)
  const onWindow = ([x, y]: Point): Point => {
    const [a, b] = [x - bridge[0], y - bridge[1]]
    return [bridge[0] + hand * (a * cos - b * sin), bridge[1] + a * sin + b * cos]
  }
  const ofWindow = ([x, y]: Point): Point => {
    const [a, b] = [hand * (x - bridge[0]), y - bridge[1]]
    return [bridge[0] + a * cos + b * sin, bridge[1] - a * sin + b * cos]
  }
  let field = window
  if (turn !== 0 || mirrored) {
    const corners = [0, 1, 2, 3].map((n) =>
      ofWindow([window.x + (n % 2) * window.w, window.y + (n >> 1) * window.h]),
    )
    const [xs, ys] = [corners.map(([x]) => x), corners.map(([, y]) => y)]
    const [x, y] = [Math.min(...xs), Math.min(...ys)]
    field = { x, y, w: Math.max(...xs) - x, h: Math.max(...ys) - y }
  }
  return {
    of,
    field,
    foot: { x: 4, y: height - 7, w: width - 8, h: 3 },
    size,
    x: (along) => bridge[0] - reach * along * size(along),
    along: (x) => {
      // Past the point all lines run to there is nothing.
      const far = Math.min((bridge[0] - x) / reach, 0.99 / of.far)
      return far / (1 - of.far * far)
    },
    y: (along, off) => horizon + (bridge[1] + off - horizon) * size(along),
    off: (string) => (1.5 - string) * of.apart,
    window,
    onWindow,
    ofWindow,
    turn(ctx) {
      if (turn === 0 && !mirrored) return
      ctx.translate(bridge[0], bridge[1])
      ctx.scale(hand, 1)
      ctx.rotate(turn)
      ctx.translate(-bridge[0], -bridge[1])
    },
  }
}

export const celloView = (size: Size): CelloView => bowedView(size, CELLO)

/** How light a strip of the wood is that swings so strongly, 0..1. */
export const woodLight = (swings: number): number =>
  swings > 1e-4 ? clamp(1 + (20 * Math.log10(swings / 0.5)) / 34, 0, 1.1) : 0

const edgeOf = (view: CelloView, strip: number): number => view.of.grain * (strip / WOODS) ** 1.2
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
    const along = Math.max(view.of.body ? -0.6 : -0.06, view.along(x))
    const wave =
      Math.sin((2.2 + 0.7 * low) * (1 - along) * Math.PI + strip) *
      Math.cos(2 * Math.PI * (phase + 0.13 * strip))
    line.push([x, view.y(along, side * edgeOf(view, strip) + side * swing * wave * 1.4)])
  }
  return line
}

/** The path round a strip. */
function stripPath(ctx: Ctx, inner: Point[], outer: Point[]): void {
  ctx.beginPath()
  inner.forEach(([x, y], n) => (n ? ctx.lineTo(x, y) : ctx.moveTo(x, y)))
  for (let n = outer.length - 1; n >= 0; n--) ctx.lineTo(outer[n][0], outer[n][1])
  ctx.closePath()
}

function fillStrip(ctx: Ctx, inner: Point[], outer: Point[]): void {
  stripPath(ctx, inner, outer)
  ctx.fill()
}

/** The top of the instrument, lit from where the bow is, with each strip as light as its resonance rings. */
export function drawWood(
  { ctx, colours }: Paint,
  view: CelloView,
  light: ArrayLike<number>,
  phase: number,
  varnish = 0.8,
): void {
  const paint = { ctx, colours }
  const { field } = view
  const glows = inkIsLight(colours)
  fillRect(ctx, field, colours.plate)
  // Varnish over varnish: the colour of the plate laid on itself is deeper and redder.
  ctx.globalCompositeOperation = 'multiply'
  fillRect(ctx, field, colours.plate, glows ? 0.4 * varnish : varnish)
  ctx.globalCompositeOperation = 'source-over'
  ctx.lineWidth = 0.6
  for (const side of [-1, 1]) {
    let inner = grainLine(view, 0, side, light, phase)
    for (let strip = 0; strip < WOODS; strip++) {
      const outer = grainLine(view, strip + 1, side, light, phase)
      const rings = clamp(light[WOODS - 1 - strip] ?? 0, 0, 1)
      // Old varnish: darker towards the edge, and every other year of the tree a shade darker.
      // A plate that is dark itself has less light to lose.
      const dark = (glows ? 0.55 : 1) * (0.27 + 0.03 * strip + (strip % 2 ? 0.07 : 0))
      stripPath(ctx, inner, outer)
      shade(paint, dark * (1 - 0.72 * rings))
      if (rings > 0.1) {
        ctx.fillStyle = colours.plate
        ctx.globalAlpha = 0.6 * rings ** 1.6
        fillStrip(ctx, inner, outer)
        ctx.fillStyle = colours.accent
        ctx.globalAlpha = 0.17 * rings ** 3
        fillStrip(ctx, inner, outer)
      }
      ctx.beginPath()
      outer.forEach(([x, y], n) => (n ? ctx.lineTo(x, y) : ctx.moveTo(x, y)))
      shade(paint, 0.34, true)
      inner = outer
    }
    // What lies further out than the grain is drawn.
    const edge = field.y + (side < 0 ? 0 : field.h)
    stripPath(
      ctx,
      inner,
      inner.map(([x, y]): Point => [x, side < 0 ? Math.min(edge, y) : Math.max(edge, y)]),
    )
    shade(paint, glows ? 0.5 : 0.74)
  }
  if (!view.of.body) drawShoulder(paint, view)
  ctx.globalAlpha = 1
}

/** Where the box ends and the neck goes on by itself: the dark the names are written on. */
function drawShoulder(paint: Paint, view: CelloView): void {
  const { ctx } = paint
  const { field } = view
  const { board } = view.of
  // In three steps, so that the edge of the wood is round.
  for (const [out, alpha] of [
    [0, 0.5],
    [2.2, 0.45],
    [4.5, 0.5],
  ]) {
    for (const side of [-1, 1]) {
      const edge = field.y + (side < 0 ? 0 : field.h)
      const root = view.x(0.5) - out
      ctx.beginPath()
      ctx.moveTo(field.x, view.y(0.5, 0))
      ctx.lineTo(root, view.y(0.5, side * 0.7 * board))
      ctx.bezierCurveTo(
        root + 1,
        view.y(0.5, side * 1.3 * board),
        view.x(0.4) - out,
        edge - side * 9,
        view.x(0.3) - out,
        edge + side,
      )
      ctx.lineTo(field.x, edge + side)
      ctx.closePath()
      shade(paint, alpha)
    }
  }
}

/** The two holes the sound comes out of, at either side of the bridge. */
export function drawHoles(paint: Paint, view: CelloView): void {
  const { ctx, colours } = paint
  const [longer, wider, large] = view.of.holes
  // On a body seen whole they lie about the middle of the bridge.
  const shift = view.of.body ? 0.0245 : 0
  ctx.lineCap = 'round'
  for (const side of [-1, 1]) {
    const at = (along: number, off: number): Point => [
      view.x((along - shift) * longer),
      view.y((along - shift) * longer, side * off * wider),
    ]
    // The eye near the strings, over the end of the board, and the larger one far out behind the bridge.
    const [near, far] = [at(0.083, 33), at(-0.021, 39)]
    const middle = at(0.0245, 36)
    const long = far[0] - near[0]
    const eye = large * (view.of.body ? 1 : clamp(long / 62, 0.7, 1))
    const bends = [at(0.092, 41), at(0.058, 42.5), at(-0.002, 30), at(-0.031, 29.5)]
    const nick = [at(0.0245, 32.4), at(0.0245, 39.8)]
    // An edge of light, where the wood is thick, and the dark within it.
    for (const dark of [false, true]) {
      const to = ([x, y]: Point): Point => [x, dark ? y : y + 0.9]
      const put = (line: boolean) => {
        if (dark) {
          shade(paint, 0.95, line)
          return
        }
        ctx.globalAlpha = 0.34
        ctx.strokeStyle = ctx.fillStyle = colours.accent
        if (line) ctx.stroke()
        else ctx.fill()
      }
      ctx.lineWidth = 0.5 + 1.4 * large
      ctx.beginPath()
      ctx.moveTo(...to(near))
      ctx.bezierCurveTo(...to(bends[0]), ...to(bends[1]), ...to(middle))
      ctx.bezierCurveTo(...to(bends[2]), ...to(bends[3]), ...to(far))
      put(true)
      // It is widest in the middle, where it is notched.
      ctx.beginPath()
      ctx.ellipse(...to(middle), 0.2 * long, 0.4 + 1.5 * large, side * -0.16, 0, 2 * Math.PI)
      put(false)
      ctx.lineWidth = 0.9 * large
      ctx.beginPath()
      ctx.moveTo(...to(nick[0]))
      ctx.lineTo(...to(nick[1]))
      put(true)
      ctx.beginPath()
      ctx.arc(...to(near), 2.5 * eye, 0, 2 * Math.PI)
      ctx.arc(...to(far), 3.1 * eye, 0, 2 * Math.PI)
      put(false)
    }
  }
  ctx.globalAlpha = 1
}

/** The black board under the strings, from the nut to where the bow has room. */
export function drawBoard(paint: Paint, view: CelloView): void {
  const { ctx, colours } = paint
  const { board, boardEnd } = view.of
  const at = (along: number, off: number): Point => [view.x(along), view.y(along, off)]
  const shape = (more: number) => {
    const [a, b] = [at(1.06, -board - more), at(boardEnd, -board - more)]
    const [c, d] = [at(boardEnd, board + more), at(1.06, board + more)]
    ctx.beginPath()
    ctx.moveTo(...a)
    ctx.lineTo(...b)
    ctx.quadraticCurveTo(b[0] + 0.19 * board, (b[1] + c[1]) / 2, ...c)
    ctx.lineTo(...d)
    ctx.closePath()
  }
  // Its shade on the wood, and then itself.
  shape(0.19 * board)
  shade(paint, 0.35)
  shape(0)
  shade(paint, 0.93)
  // A sheen along its near edge and round its end.
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 0.7
  ctx.globalAlpha = 0.3
  const [b, c] = [at(boardEnd, -board), at(boardEnd, board)]
  ctx.beginPath()
  ctx.moveTo(...b)
  ctx.quadraticCurveTo(b[0] + 0.19 * board, (b[1] + c[1]) / 2, ...c)
  ctx.lineTo(...at(1.06, board))
  ctx.moveTo(...b)
  ctx.lineTo(...at(1.06, -board))
  ctx.stroke()
  // The nut, a sliver of bone.
  const [top, foot] = [at(1, -0.86 * board), at(1, 0.86 * board)]
  ctx.lineWidth = 1.4
  ctx.globalAlpha = 0.6
  ctx.beginPath()
  ctx.moveTo(...top)
  ctx.lineTo(...foot)
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** The bridge from above, where every string stands on the wood; `gives` is how far it is pushed now, in pixels. */
export function drawBridge(paint: Paint, view: CelloView, gives: number, mute: number): void {
  const { ctx, colours } = paint
  const { bridge } = view.of
  const large = bridge / 27
  const x = view.x(0) + gives
  const [top, foot] = [view.y(0, -bridge), view.y(0, bridge)]
  const shape = (left: number, right: number, more: number) => {
    ctx.beginPath()
    ctx.moveTo(x - left, top - more)
    ctx.quadraticCurveTo(x + right + 1.5 * large, (top + foot) / 2, x - left, foot + more)
    ctx.lineTo(x + right, foot + more)
    ctx.quadraticCurveTo(x + right + 3.5 * large, (top + foot) / 2, x + right, top - more)
    ctx.closePath()
  }
  shape(1, 6 * large, 2)
  shade(paint, 0.4)
  ctx.fillStyle = colours.accent
  ctx.globalAlpha = 0.86
  shape(0.4 + 1.2 * large, 0.4 + 1.2 * large, 0)
  ctx.fill()
  // The mute rides on the strings behind the bridge and is pushed up on to it.
  const at = muteAt(view, mute)
  const wide = 0.4 + 0.6 * large
  ctx.beginPath()
  ctx.ellipse(
    at[0],
    at[1],
    wide * (3.6 + 0.8 * mute),
    large * (7.5 + 1.5 * mute),
    0,
    0,
    2 * Math.PI,
  )
  shade(paint, 0.95)
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 0.7
  ctx.globalAlpha = 0.4
  ctx.stroke()
  ctx.globalAlpha = 1
}

export const muteAt = (view: CelloView, mute: number): Point => [
  view.x(0) + 2 + view.of.muteWay * (1 - mute),
  view.y(0, 0),
]
export const muteOfX = (view: CelloView, x: number): number =>
  clamp(1 - (x - view.x(0) - 2) / view.of.muteWay, 0, 1)
