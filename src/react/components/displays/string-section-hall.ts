// The hall String Section's display is seen in: a dark one, with a wall of
// wooden slats behind and risers that go up in arcs. It has no light but the
// players' own. The floor before each group is lit as that group sounds, and
// the wall gives back as much of it as Room lets it.

import { clamp, lerp } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { type SectionState } from './string-section-play'
import { GROUPS, riser, type StageView } from './string-section-seats'

type Ctx = CanvasRenderingContext2D

/**
 * Darkens what is drawn already by laying the plate's own colour over it as a
 * stained glass would lie, `times` over: a rust goes to a deep red, and to black.
 */
export function shade(
  ctx: Ctx,
  plate: string,
  times: number,
  path: () => void,
  how: 'fill' | 'stroke' = 'fill',
): void {
  ctx.save()
  ctx.globalCompositeOperation = 'multiply'
  ctx.fillStyle = plate
  ctx.strokeStyle = plate
  ctx.beginPath()
  path()
  for (let left = times; left > 0.01; left -= 1) {
    ctx.globalAlpha = Math.min(1, left)
    if (how === 'fill') ctx.fill()
    else ctx.stroke()
  }
  ctx.restore()
}

/** An ellipse that is no part of what the path held before it. */
export function oval(
  ctx: Ctx,
  [x, y]: readonly [number, number],
  wide: number,
  high = wide,
  turn = 0,
): void {
  ctx.moveTo(x + wide * Math.cos(turn), y + wide * Math.sin(turn))
  ctx.ellipse(x, y, wide, high, turn, 0, 2 * Math.PI)
}

/** The sheets a wide light is laid in, from the outer one in: how much of it each has. */
const WIDE_SHEETS = Array.from({ length: 7 }, () => 1 / 7)
/** A light no wider than a hand shows no steps in three, if the outer one is thin. */
export const SMALL_SHEETS = [0.16, 0.32, 0.52]

/** Lights of one strength on a floor or a wall or a string, with no edge to them. */
export function pool(
  ctx: Ctx,
  places: readonly (readonly [number, number])[],
  [wide, high]: readonly [number, number],
  colour: string,
  alpha: number,
  sheets: readonly number[] = WIDE_SHEETS,
): void {
  if (alpha < 0.01) return
  const dark = 1 - Math.min(0.95, alpha)
  ctx.fillStyle = colour
  let laid = 0
  for (const much of sheets) {
    // It falls off as the square of what is left to its edge.
    const share = Math.sqrt(1 - Math.sqrt(laid + much / 2))
    laid += much
    ctx.globalAlpha = 1 - dark ** much
    ctx.beginPath()
    for (const place of places) oval(ctx, place, wide * share, high * share)
    ctx.fill()
  }
  ctx.globalAlpha = 1
}

/** The arc of a riser's front edge, from one end to the other. */
function arcOf(ctx: Ctx, view: StageView, desk: number, down: number): void {
  for (let n = 0; n <= 20; n++) {
    const [x, y] = riser(view, (n / 10 - 1) * 1.12, desk)
    if (n === 0) ctx.moveTo(x, y + down)
    else ctx.lineTo(x, y + down)
  }
}

const SLATS = 34

type Lit = Pick<DisplayFrame<SectionState>, 'ctx' | 'colours' | 'state' | 'value'>

/** What was drawn of the hall last, and what it was drawn from. */
export interface HallSeen {
  canvas: HTMLCanvasElement
  still: string
  warm: number[]
  at: number
}

/** The hall is dim and its light is slow: it is drawn anew no more often than this, in seconds. */
const ANEW_SEC = 0.06
/** The least a group's light has to have changed by to be seen. */
const SEEN = 0.012

/** The hall, kept as a picture while nothing in it changes. */
export function drawHall(frame: DisplayFrame<SectionState>, view: StageView): void {
  const { ctx, colours, state, width, height, now } = frame
  if (typeof document === 'undefined') return paintHall(frame, view)
  const { a: scale } = ctx.getTransform()
  const { half, desks } = view
  const still = [width, height, scale, half, desks, colours.plate, colours.accent]
    .concat(frame.value('room'))
    .join()
  const warm = state.fours.map((four) => four.warm)
  const seen = state.hall
  const stale =
    seen?.still !== still ||
    now < seen.at ||
    (now - seen.at > ANEW_SEC && warm.some((one, n) => Math.abs(one - seen.warm[n]) > SEEN))
  if (stale) {
    const canvas = seen?.canvas ?? document.createElement('canvas')
    const own = canvas.getContext('2d')
    if (!own) return paintHall(frame, view)
    // To give it its size clears it as well.
    canvas.width = Math.ceil(width * scale)
    canvas.height = Math.ceil(height * scale)
    own.scale(scale, scale)
    paintHall({ ctx: own, colours, state, value: (name) => frame.value(name) }, view)
    state.hall = { canvas, still, warm, at: now }
  }
  if (state.hall) {
    const { canvas } = state.hall
    ctx.globalAlpha = 1
    ctx.drawImage(canvas, 0, 0, canvas.width / scale, canvas.height / scale)
  }
}

function paintHall(frame: Lit, view: StageView): void {
  const { ctx, colours, state } = frame
  const { field } = view
  const [left, right, top, end] = [field.x, field.x + field.w, field.y, field.y + field.h]
  const all = () => ctx.rect(left, top, field.w, field.h)
  ctx.fillStyle = colours.plate
  ctx.globalAlpha = 1
  ctx.fillRect(left, top, field.w, field.h)
  shade(ctx, colours.plate, 1.55, all)
  // The wall: slats, each a little nearer or further, brighter over who sounds.
  const room = clamp(frame.value('room'), 0, 1)
  const foot = riser(view, 0, view.desks - 1)[1] + 2
  const slat = field.w / SLATS
  for (let n = 0; n < SLATS; n++) {
    const across = ((n + 0.5) / SLATS) * 2 - 1
    const g = clamp(((across * (field.w / 2)) / view.half + 1) * 2.5 - 0.5, 0, 4)
    const [below, over] = [Math.floor(g), Math.ceil(g)]
    const warmOf = (group: number) =>
      0.5 * (state.fours[2 * group].warm + state.fours[2 * group + 1].warm)
    const warm = lerp(warmOf(below), warmOf(over), g - below)
    const high = top + (field.h * 0.1 + 0.6 * (n % 3)) * (1 - 0.5 * across * across)
    ctx.fillStyle = colours.plate
    ctx.globalAlpha = 0.1 + 0.12 * (n % 2) + 0.2 * room + 0.6 * warm * (0.15 + 0.85 * room)
    ctx.fillRect(left + n * slat + 0.3, high, slat - 0.9, end - high)
  }
  // The wall goes dark towards the ceiling.
  for (let n = 0; n < 16; n++)
    shade(ctx, colours.plate, 0.14, () => ctx.rect(left, top, field.w, (foot - top) * (1 - n / 17)))
  // The risers, the ones at the back first, each a step darker at its edge.
  for (let desk = view.desks - 1; desk >= 0; desk--) {
    const rises = view.deep * 0.55
    ctx.beginPath()
    arcOf(ctx, view, desk, -rises)
    ctx.lineTo(right, end)
    ctx.lineTo(left, end)
    ctx.closePath()
    ctx.fillStyle = colours.plate
    ctx.globalAlpha = 0.5
    ctx.fill()
    shade(ctx, colours.plate, 0.75, () => {
      arcOf(ctx, view, desk, -rises)
      ctx.lineTo(right, end)
      ctx.lineTo(left, end)
      ctx.closePath()
    })
    ctx.beginPath()
    arcOf(ctx, view, desk, -rises)
    ctx.strokeStyle = colours.accent
    ctx.lineWidth = 0.6
    ctx.globalAlpha = 0.2
    ctx.stroke()
  }
  GROUPS.forEach((_, g) => {
    for (const half of view.desks === 4 ? [1, 0] : [0]) {
      const { warm } = state.fours[2 * g + half]
      const [x, y] = riser(view, (2 * g + 1) / 5 - 1, half * 2 + (view.desks > 1 ? 0.5 : 0))
      const wide = view.half * 0.3
      pool(ctx, [[x, y - view.size * 3]], [wide, view.deep * 1.5], colours.plate, 0.95 * warm)
      pool(ctx, [[x, y]], [wide * 0.9, view.deep * 0.9], colours.accent, 0.6 * warm * warm)
    }
  })
  ctx.globalAlpha = 1
}
