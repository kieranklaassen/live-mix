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

const SHEETS = 7
/** A light on a floor or a wall, wider than high, with no edge to it. */
export function pool(
  ctx: Ctx,
  [x, y]: readonly [number, number],
  [wide, high]: readonly [number, number],
  colour: string,
  alpha: number,
): void {
  if (alpha < 0.01) return
  ctx.fillStyle = colour
  ctx.globalAlpha = 1 - (1 - Math.min(0.95, alpha)) ** (1 / SHEETS)
  for (let sheet = 0; sheet < SHEETS; sheet++) {
    const share = Math.sqrt(1 - Math.sqrt((sheet + 0.5) / SHEETS))
    ctx.beginPath()
    ctx.ellipse(x, y, wide * share, high * share, 0, 0, 2 * Math.PI)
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

export function drawHall(frame: DisplayFrame<SectionState>, view: StageView): void {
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
      pool(ctx, [x, y - view.size * 3], [wide, view.deep * 1.5], colours.plate, 0.95 * warm)
      pool(ctx, [x, y], [wide * 0.9, view.deep * 0.9], colours.accent, 0.6 * warm * warm)
    }
  })
  ctx.globalAlpha = 1
}
