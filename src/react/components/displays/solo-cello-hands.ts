// The two hands on Solo Cello's display: the bow with its hair on the string,
// the finger that plucks in its place, and the finger of the left hand with
// the way it has slid.
//
// The hair goes by as fast as the picture has slowed the string, so while it
// holds the string the two go together, and where it lets go the string snaps
// back under it. A heavy bow lies broad on the string with its stick near; a
// light one touches with its edge. How much of the hair has gone by is the
// light on the stick, which climbs from the hand to the tip and back.

import { clamp, dice, dot, lerp, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { shade } from './bowed-paint'
import { type CelloView } from './solo-cello-wood'

type Paint = Pick<DisplayFrame, 'ctx' | 'colours'>

export interface BowSeen {
  /** Where it crosses the string, in pixels. */
  x: number
  y: number
  /** How heavily it lies, 0..1, and how surely it is there at all: a bow in the air is a shade. */
  heavy: number
  there: number
  /** How far the hair has gone by, in pixels. */
  gone: number
  /** The place along the hair, 0 at the hand and 1 at the tip. */
  hair: number
  /** How far it leans from square to the strings. */
  lean: number
  rosin: number
}

/** How heavily a bow lies, 0..1, from its weight in newtons: from a tenth of one to eight. */
export const heavyOf = (newtons: number): number =>
  newtons > 0.01 ? clamp(Math.log(newtons / 0.12) / Math.log(8 / 0.12), 0.04, 1) : 0
/** How heavily Press lays it on a middle string at the usual speed, for a bow nobody draws. */
export const heavyAtRest = (press: number): number => 0.12 + 0.72 * press

/** From one grain of rosin in the hair to the next, in pixels, and the least room they go round in. */
const SPECK = 7.5
const SPECK_ROOM = 120

export function drawBow(frame: Paint, view: CelloView, bow: BowSeen): void {
  const { ctx, colours } = frame
  const { field } = view
  const { hands } = view.of
  if (bow.there < 0.02) return
  const [top, foot] = [field.y - 2, field.y + field.h + 2]
  const size = hands * (0.72 + 0.28 * view.size(clamp(view.along(bow.x), 0, 0.5)))
  const wide = size * (3.4 + 6.2 * bow.heavy)
  const off = size * (10.5 - 4.6 * bow.heavy) + 0.5 * wide
  const x = (y: number, aside = 0) => bow.x + aside + bow.lean * (y - bow.y)
  const band = (from: number, to: number, colour: string | null, alpha: number) => {
    ctx.beginPath()
    ctx.moveTo(x(top, from), top)
    ctx.lineTo(x(top, to), top)
    ctx.lineTo(x(foot, to), foot)
    ctx.lineTo(x(foot, from), foot)
    ctx.closePath()
    if (colour === null) {
      shade(frame, alpha * bow.there)
      return
    }
    ctx.fillStyle = colour
    ctx.globalAlpha = alpha * bow.there
    ctx.fill()
  }
  // Its shade on what lies under it: a bow in the air throws it further off.
  const high = 2.5 + 4 * (1 - bow.there)
  band(-off - 1 + high, 0.5 * wide + 1.5 + high, null, 0.36)
  // The stick, round and dark, with the light on it up to where the hair is now.
  band(-off - 2.4 * size, -off + 2.4 * size, null, 1)
  band(-off - 1.5 * size, -off + 1.3 * size, colours.plate, 0.85)
  const upTo = lerp(foot, top, clamp(bow.hair, 0, 1))
  ctx.strokeStyle = colours.accent
  ctx.lineCap = 'butt'
  ctx.lineWidth = 0.4 + 0.7 * hands
  ctx.globalAlpha = 0.95 * bow.there
  ctx.beginPath()
  ctx.moveTo(x(foot, -off - 0.3), foot)
  ctx.lineTo(x(upTo, -off - 0.3), upTo)
  ctx.stroke()
  // The hair.
  band(-0.5 * wide, 0.5 * wide, colours.accent, 0.9)
  ctx.lineWidth = 0.5
  ctx.beginPath()
  for (let line = 1; line < 4; line++) {
    const at = wide * (line / 4 - 0.5)
    ctx.moveTo(x(top, at), top)
    ctx.lineTo(x(foot, at), foot)
  }
  shade(frame, 0.24 * bow.there, true)
  // Rosin in it, by which one sees it go.
  ctx.lineWidth = 0.9
  ctx.beginPath()
  const room = Math.max(SPECK_ROOM, SPECK * Math.ceil((field.h + 24) / SPECK))
  for (let n = 0; n < Math.round(room / SPECK); n++) {
    const at = (n + 0.8 * dice(n, 1)) * SPECK + bow.gone
    const y = top - 8 + (((at % room) + room) % room)
    const aside = wide * 0.82 * (dice(n, 2) - 0.5)
    const long = 2.5 + 4 * dice(n, 3)
    ctx.moveTo(x(y, aside), y)
    ctx.lineTo(x(y + long, aside), y + long)
  }
  shade(frame, (0.42 + 0.4 * bow.rosin) * bow.there, true)
  ctx.globalAlpha = 1
}

export interface Dust {
  x: number
  y: number
  vx: number
  vy: number
  age: number
}

/** Grains of rosin thrown off where the string lets go of the hair. */
export function drawDust({ ctx, colours }: Paint, dust: readonly Dust[]): void {
  for (const grain of dust)
    dot(ctx, grain.x, grain.y, 0.8, colours.accent, { alpha: 0.85 * (1 - grain.age) ** 1.5 })
}

const SHEETS = 14
/** A round light with no edge, in so many sheets. */
export function glow(
  { ctx }: Pick<Paint, 'ctx'>,
  [x, y]: Point,
  radius: number,
  colour: string,
  alpha: number,
): void {
  if (alpha < 0.01) return
  ctx.fillStyle = colour
  ctx.globalAlpha = 1 - (1 - Math.min(0.95, alpha)) ** (1 / SHEETS)
  for (let sheet = 0; sheet < SHEETS; sheet++) {
    ctx.beginPath()
    ctx.arc(x, y, radius * Math.sqrt(1 - Math.sqrt((sheet + 0.5) / SHEETS)), 0, 2 * Math.PI)
    ctx.fill()
  }
  ctx.globalAlpha = 1
}

/**
 * A fingertip on a string: flesh in the colour of the wood, with the light on
 * its rim. `roll` is how far it is rolled from the middle of its place, -1 to
 * 1: it leans, and the light goes over to the other side. One that only
 * touches, `light` of 1, is a ring the string is seen through.
 */
export function drawFinger(
  { ctx, colours }: Paint,
  [x, y]: Point,
  size: number,
  roll: number,
  there: number,
  light = 0,
): void {
  if (there < 0.02) return
  const firm = there * (1 - 0.86 * light)
  const [wide, high] = [(6.1 - 0.9 * light) * size, (7.6 - 1.1 * light) * size]
  const lean = 0.42 * roll
  ctx.beginPath()
  ctx.ellipse(x + 1.5, y + 2, wide * 1.1, high * 1.05, lean, 0, 2 * Math.PI)
  shade({ ctx, colours }, 0.5 * firm)
  glow({ ctx }, [x, y], 15 * size, colours.accent, 0.22 * there)
  ctx.fillStyle = colours.plate
  ctx.globalAlpha = firm
  ctx.beginPath()
  ctx.ellipse(x, y, wide, high, lean, 0, 2 * Math.PI)
  ctx.fill()
  ctx.strokeStyle = colours.accent
  ctx.lineWidth = 1.1
  ctx.globalAlpha = 0.95 * there
  ctx.stroke()
  if (light > 0.5) return
  // The light on the flesh lies where it is rolled away from.
  ctx.fillStyle = colours.accent
  ctx.globalAlpha = 0.55 * there
  ctx.beginPath()
  ctx.ellipse(
    x - 1.7 * size * (0.4 + roll),
    y - 2.4 * size,
    1.9 * size,
    2.7 * size,
    lean,
    0,
    2 * Math.PI,
  )
  ctx.fill()
  ctx.globalAlpha = 1
}
