// The four strings of Solo Cello's display. One that is played has the shape
// the device says it has at this moment of its slowed period, inside the
// spindle the eye would see of it at full speed; its corners are lights that
// draw a tail behind them. One that is not played swings in as many halves of
// a wave as it shares with the note.

import { clamp, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { shade } from './bowed-paint'
import { glow } from './solo-cello-hands'
import { aside, cornerAt, cornersOf, wrap, type Corner } from './solo-cello-law'
import { WAY_SEC, partsOf, type CelloState, type StringSeen } from './solo-cello-play'
import { type CelloView } from './solo-cello-wood'

type Frame = Pick<DisplayFrame<CelloState>, 'ctx' | 'colours' | 'now'>

/** From one place a string is drawn through to the next, in pixels. */
const STEP = 4

/** How far aside it stands at a share of the open string from the bridge, in pixels at the bridge's size. */
export function swung(
  view: Pick<CelloView, 'of'>,
  one: StringSeen,
  along: number,
  phase = one.phase,
): number {
  if (along <= 0 || along >= (one.own ? one.end : 1)) return 0
  if (one.own) return one.scale * aside(one.sum, along / one.stop, phase)
  return (
    0.4 *
    view.of.swing *
    one.wide *
    Math.sin(one.halves * Math.PI * along) *
    Math.cos(2 * Math.PI * phase)
  )
}

/** Where a corner is in one of the like parts of a string, as a share of the open string; each goes against the one beside it. */
const cornerOn = (one: StringSeen, corner: Corner, part: number, phase: number): number => {
  const there = cornerAt(corner, phase + part / 2)
  return Math.min(one.end, one.stop * (part + there))
}

/** The string from the nut to behind the bridge, as it stands now. */
function placesOf(
  view: CelloView,
  one: StringSeen,
  n: number,
): [along: number, x: number, y: number][] {
  const alongs = [1.05, one.own ? one.end : 1]
  const from = view.x(alongs[1])
  const steps = Math.max(2, Math.ceil((view.x(0) - from) / STEP))
  for (let k = 1; k < steps; k++) alongs.push(view.along(from + ((view.x(0) - from) * k) / steps))
  if (one.own)
    for (const corner of cornersOf(one.wave))
      for (let k = 0; k < partsOf(one); k++) alongs.push(cornerOn(one, corner, k, one.phase))
  alongs.push(0, -0.07)
  return alongs
    .sort((a, b) => b - a)
    .map((along) => [along, view.x(along), view.y(along, view.off(n) + swung(view, one, along))])
}

function ribbon(
  ctx: CanvasRenderingContext2D,
  view: CelloView,
  places: readonly (readonly [number, number, number])[],
  thick: number,
  down = 0,
  put: () => void = () => ctx.fill(),
): void {
  const half = (along: number) => 0.5 * thick * (0.25 + 0.75 * view.size(Math.max(0, along)))
  ctx.beginPath()
  places.forEach(([along, x, y], k) => {
    if (k) ctx.lineTo(x, y + down - half(along))
    else ctx.moveTo(x, y + down - half(along))
  })
  for (let k = places.length - 1; k >= 0; k--) {
    const [along, x, y] = places[k]
    ctx.lineTo(x, y + down + half(along))
  }
  ctx.closePath()
  put()
}

/** What the eye sees of a string at full speed: all the places it is at in one period. */
function drawSpindle(frame: Frame, view: CelloView, one: StringSeen, n: number): void {
  const { ctx, colours } = frame
  const from = view.x(one.end)
  const steps = Math.max(partsOf(one) > 1 ? 8 * partsOf(one) : 3, Math.ceil((view.x(0) - from) / 7))
  const over: Point[] = []
  const under: Point[] = []
  for (let k = 0; k <= steps; k++) {
    const x = from + ((view.x(0) - from) * k) / steps
    const along = view.along(x)
    let [least, most] = [0, 0]
    for (let turn = 0; turn < 20; turn++) {
      const off = swung(view, one, along, turn / 20)
      least = Math.min(least, off)
      most = Math.max(most, off)
    }
    over.push([x, view.y(along, view.off(n) + least)])
    under.push([x, view.y(along, view.off(n) + most)])
  }
  ctx.beginPath()
  over.forEach(([x, y], k) => (k ? ctx.lineTo(x, y) : ctx.moveTo(x, y)))
  for (let k = under.length - 1; k >= 0; k--) ctx.lineTo(...under[k])
  ctx.closePath()
  ctx.fillStyle = colours.accent
  ctx.globalAlpha = 0.17 * clamp(2.5 * one.wide, 0, 1)
  ctx.fill()
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 0.6
  ctx.globalAlpha = 0.34 * clamp(2.5 * one.wide, 0, 1)
  ctx.stroke()
  ctx.globalAlpha = 1
}

/** The way a finger has slid: warmth on the string that goes out behind it. */
function drawWay(frame: Frame, view: CelloView, one: StringSeen, n: number): void {
  const { ctx, colours, now } = frame
  const stops = one.way.map((step) => step.stop)
  const far = Math.log2(Math.max(...stops) / Math.min(...stops))
  // A finger that rolls goes no way.
  const much = clamp((far - 0.07) / 0.1, 0, 1)
  if (one.way.length < 2 || much === 0) return
  ctx.strokeStyle = colours.plate
  ctx.lineCap = 'round'
  for (let k = 1; k < one.way.length; k++) {
    const old = clamp((now - one.way[k].at) / WAY_SEC, 0, 1)
    const [a, b] = [one.way[k - 1].stop, one.way[k].stop]
    ctx.globalAlpha = 0.85 * much * (1 - old) ** 1.5
    ctx.lineWidth = view.of.hands * (3.5 + 5.5 * (1 - old)) * (0.4 + view.size(b))
    ctx.beginPath()
    ctx.moveTo(view.x(a), view.y(a, view.off(n)))
    ctx.lineTo(view.x(b), view.y(b, view.off(n)))
    ctx.stroke()
  }
  ctx.globalAlpha = 1
}

export function drawString(frame: Frame, view: CelloView, state: CelloState, n: number): void {
  const { ctx, colours } = frame
  const one = state.strings[n]
  const places = placesOf(view, one, n)
  if (one.own) {
    drawWay(frame, view, one, n)
    if (one.wide > 0.05) drawSpindle(frame, view, one, n)
  }
  ribbon(ctx, view, places, view.of.thick[n] + 0.4, 2.2 * view.of.hands, () => shade(frame, 0.5))
  ctx.fillStyle = colours.accent
  const lit = one.own ? clamp(2 * one.wide, 0, 1) : clamp(1.2 * one.wide, 0, 0.5)
  if (one.own && lit > 0.05) {
    ctx.globalAlpha = 0.2 * lit
    ribbon(ctx, view, places, view.of.thick[n] + 5)
  }
  ctx.globalAlpha = 0.58 + 0.42 * lit
  ribbon(ctx, view, places, view.of.thick[n] + 0.5 * lit)
  ctx.globalAlpha = 1
}

/** The strings where they run under the hair, and whether the hair holds the one it draws. */
export function stringPlace(frame: Frame, view: CelloView, state: CelloState): void {
  const { ctx } = frame
  ctx.lineCap = 'butt'
  state.strings.forEach((one, n) => {
    const under = one.lies > 0.01
    const half = (1.7 + 3.1 * state.heavy) * view.of.hands
    const x = view.x(state.stands)
    const y = (at: number) => {
      const along = view.along(at)
      return view.y(along, view.off(n) + swung(view, one, along))
    }
    ctx.lineWidth = view.of.thick[n] * 0.8
    ctx.beginPath()
    ctx.moveTo(x - half, y(x - half))
    ctx.lineTo(x, y(x))
    ctx.lineTo(x + half, y(x + half))
    shade(frame, (under ? 0.95 : 0.4) * state.there, true)
    if (under) {
      ctx.beginPath()
      ctx.arc(x, y(x), 2.3 * view.of.hands, 0, 2 * Math.PI)
      shade(frame, state.there)
    }
  })
  ctx.globalAlpha = 1
}

/** The corners of a string that is played, each a light with the way it came behind it. */
export function drawBead(frame: Frame, view: CelloView, state: CelloState, n: number): void {
  const { ctx, colours } = frame
  const one = state.strings[n]
  if (!one.own || one.wide < 0.16) return
  const parts = partsOf(one)
  // Each part of a string that is touched has lights of its own, and none the light of them all.
  const strong = clamp(2.2 * (one.wide - 0.12), 0, 1) / Math.sqrt(parts)
  const place = (corner: Corner, part: number, phase: number): [along: number, at: Point] => {
    const along = cornerOn(one, corner, part, phase)
    return [along, [view.x(along), view.y(along, view.off(n) + swung(view, one, along, phase))]]
  }
  for (const corner of cornersOf(one.wave))
    for (let part = 0; part < parts; part++) {
      const lit = strong * corner.share
      ctx.strokeStyle = colours.accent
      ctx.lineCap = 'butt'
      const [along, at] = place(corner, part, one.phase)
      let last = at
      for (let k = 1; k <= 14; k++) {
        const [, next] = place(corner, part, wrap(one.phase - 0.011 * k))
        ctx.globalAlpha = 0.8 * lit * (1 - k / 15) ** 1.6
        ctx.lineWidth = 3.4 * (0.4 + 0.6 * view.of.hands) * (1 - k / 16)
        ctx.beginPath()
        ctx.moveTo(...last)
        ctx.lineTo(...next)
        ctx.stroke()
        last = next
      }
      const size = (0.7 + 0.45 * view.size(along)) * (0.4 + 0.6 * view.of.hands)
      glow(frame, at, (13 * size) / Math.sqrt(parts), colours.accent, 0.75 * lit)
      ctx.fillStyle = colours.accent
      ctx.globalAlpha = lit
      ctx.beginPath()
      ctx.arc(at[0], at[1], 2.5 * size, 0, 2 * Math.PI)
      ctx.fill()
    }
  ctx.globalAlpha = 1
}
