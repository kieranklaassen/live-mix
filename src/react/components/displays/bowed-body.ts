// The body of a bowed instrument that is seen nearly whole: its outline with
// the two hollows the bow has its room in, what is fixed to it, and the dark it
// stands before. The wood inside is `drawWood`, whose strips are as light as
// the resonances ring; the edge of the plate is lit with the lowest of them,
// the air in the box, for at the edge the wood is thin.

import { clamp, fillRect, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { shade } from './bowed-paint'
import { type Outline } from './bowed-sizes'
import { type CelloView } from './solo-cello-wood'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>
type Curve = readonly [Point, Point, Point]

/** One side of a body from the neck to the button: each curve by its two handles and its end, as shares. */
function curves({ shoulder, waist }: Outline): Curve[] {
  const broad = shoulder[2]
  return [
    shoulder,
    // In a little, and out to the upper corner.
    [
      [broad[0] - 0.11, broad[1]],
      [0.2, 0.2],
      [0.145, 0.236],
    ],
    [
      [0.128, 0.19],
      [0.09, waist],
      [0.03, waist],
    ],
    // And the lower one, a little further out.
    [
      [-0.04, waist],
      [-0.085, 0.195],
      [-0.108, 0.262],
    ],
    [
      [-0.15, 0.24],
      [-0.2, 0.318],
      [-0.3, 0.318],
    ],
    [
      [-0.42, 0.318],
      [-0.49, 0.19],
      [-0.49, 0],
    ],
  ]
}

/** Draws the outline as a path, `out` pixels further out all round. */
function outline(paint: Paint, view: CelloView, body: Outline, out = 0): void {
  const { ctx } = paint
  const half = curves(body)
  const at = (side: number, [along, wide]: Point): Point => [
    view.x(along) + (along > 0.4 ? -out : along < -0.4 ? out : 0),
    view.y(along, side * wide * body.broad) + side * out * (wide > 0 ? 1 : 0),
  ]
  ctx.beginPath()
  ctx.moveTo(...at(-1, body.neck))
  for (const [a, b, end] of half) ctx.bezierCurveTo(...at(-1, a), ...at(-1, b), ...at(-1, end))
  // Back up the other side: the same curves from their ends.
  for (let n = half.length - 1; n >= 0; n--) {
    const [a, b] = half[n]
    ctx.bezierCurveTo(...at(1, b), ...at(1, a), ...at(1, n ? half[n - 1][2] : body.neck))
  }
  ctx.closePath()
}

/** The dark behind it, its shade, and the wood within its outline as `wood` draws it. */
export function drawBody(
  paint: Paint,
  view: CelloView,
  body: Outline,
  air: number,
  wood: () => void,
): void {
  const { ctx, colours } = paint
  const { field } = view
  fillRect(ctx, field, colours.plate)
  ctx.beginPath()
  ctx.rect(field.x, field.y, field.w, field.h)
  shade(paint, 0.9)
  const lit = clamp(air, 0, 1)
  // The air that goes in and out of it, as a light round the box.
  for (const [out, much] of [
    [9, 0.05],
    [6, 0.07],
    [3.5, 0.1],
  ] as const) {
    outline(paint, view, body, out)
    ctx.fillStyle = colours.plate
    ctx.globalAlpha = much * (1 + 2.4 * lit)
    ctx.fill()
  }
  ctx.save()
  outline(paint, view, body)
  ctx.clip()
  wood()
  // Towards the edge the arch falls away from the light.
  ctx.lineWidth = 9
  outline(paint, view, body)
  shade(paint, 0.3, true)
  ctx.lineWidth = 4.5
  shade(paint, 0.3, true)
  ctx.restore()
  // The line inlaid along the edge, and the edge itself.
  outline(paint, view, body, -2.6)
  ctx.lineWidth = 0.7
  shade(paint, 0.75, true)
  outline(paint, view, body)
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 1
  ctx.globalAlpha = 0.5 + 0.4 * lit
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** What the strings are tied to behind the bridge, and what the chin rests on beside it. */
export function drawTail(paint: Paint, view: CelloView, body: Outline): void {
  const { ctx, colours } = paint
  const { board, apart } = view.of
  const at = (along: number, off: number): Point => [view.x(along), view.y(along, off)]
  const edge = () => {
    ctx.strokeStyle = colours.accent
    ctx.lineWidth = 0.7
    ctx.globalAlpha = 0.4
    ctx.stroke()
    ctx.globalAlpha = 1
  }
  if (body.chin) {
    // On the side of the low string, over the edge.
    const side = Math.sign(apart)
    const [x, y] = at(-0.36, side * 0.17 * body.broad)
    const large = body.broad * view.size(-0.36)
    ctx.beginPath()
    ctx.ellipse(x, y, 0.105 * large, 0.125 * large, side * 0.35, 0, 2 * Math.PI)
    shade(paint, 0.9)
    edge()
  }
  const wide = 0.95 * board
  const [a, b] = [at(-0.075, -wide), at(-0.075, wide)]
  const [c, d] = [at(-0.42, 0.45 * wide), at(-0.42, -0.45 * wide)]
  ctx.beginPath()
  ctx.moveTo(...a)
  ctx.quadraticCurveTo(a[0] - 0.12 * board, (a[1] + b[1]) / 2, ...b)
  ctx.lineTo(...c)
  ctx.lineTo(...d)
  ctx.closePath()
  shade(paint, 0.95)
  edge()
}

/** The neck past the nut: the box with the four pegs, and the scroll it ends in. */
export function drawScroll(paint: Paint, view: CelloView): void {
  const { ctx, colours } = paint
  const { board } = view.of
  const small = view.size(1)
  const nut = view.x(1)
  const middle = view.y(1, 0)
  const wide = 0.8 * board * small
  const long = 1.7 * board * small
  const curl = 0.52 * board * small
  const line = (alpha: number, width: number) => {
    ctx.strokeStyle = colours.accent
    ctx.globalAlpha = alpha
    ctx.lineWidth = width
    ctx.stroke()
  }
  // The pegs stand out at either side, two and two.
  ctx.lineCap = 'round'
  for (let n = 0; n < 4; n++) {
    const x = nut - long * (0.22 + 0.19 * n)
    const side = n % 2 ? 1 : -1
    ctx.beginPath()
    ctx.moveTo(x, middle)
    ctx.lineTo(x, middle + side * 1.55 * wide)
    line(0.75, 1.5)
  }
  ctx.beginPath()
  ctx.moveTo(nut, middle - wide)
  ctx.lineTo(nut - long, middle - 0.5 * wide)
  ctx.lineTo(nut - long, middle + 0.5 * wide)
  ctx.lineTo(nut, middle + wide)
  ctx.closePath()
  ctx.fillStyle = colours.plate
  ctx.globalAlpha = 1
  ctx.fill()
  shade(paint, 0.35)
  ctx.beginPath()
  ctx.moveTo(nut - 0.12 * long, middle)
  ctx.lineTo(nut - 0.92 * long, middle)
  ctx.lineWidth = 0.6 * wide
  shade(paint, 0.85, true)
  ctx.beginPath()
  ctx.arc(nut - long - 0.6 * curl, middle, curl, 0, 2 * Math.PI)
  ctx.fillStyle = colours.plate
  ctx.globalAlpha = 1
  ctx.fill()
  // The turns of it.
  ctx.beginPath()
  for (let k = 0; k <= 24; k++) {
    const round = (k / 24) * 3.6 * Math.PI
    const radius = curl * (1 - 0.82 * (k / 24))
    const [x, y] = [
      nut - long - 0.6 * curl + radius * Math.cos(round),
      middle + radius * Math.sin(round),
    ]
    if (k) ctx.lineTo(x, y)
    else ctx.moveTo(x, y)
  }
  line(0.8, 0.8)
  ctx.globalAlpha = 1
}
