// One player on String Section's display, seen from the front: a dark figure
// with a face, an instrument in the plate's colour and a bow in its ink. Violins
// and violas are under the chin with the bow aslant, a cello stands between the
// knees and a bass beside whoever plays it, both with the bow near level.

import { clamp, dice, dot, lerp, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { SMALL_SHEETS, oval, pool, shade } from './string-section-hall'
import { type SectionState } from './string-section-play'
import { GROUPS, PLUCKED, plays, type GroupSeen, type Seat } from './string-section-seats'

interface Hold {
  /** Where the hair crosses the string, the way of the strings to the scroll, and of the bow to its tip. */
  contact: Point
  scroll: Point
  bow: number
  /** The bow's length, and where it lies when nobody plays: its middle, and its slope. */
  long: number
  lap: Point
  rest: number
  /** The instrument's body: its middle, half its length and half its width. */
  body: Point
  half: Point
  head: number
}
// In a player's own measure: 0 is between the feet, up is less than nothing, and 15 is a head's top.
const HOLDS: Readonly<Record<GroupSeen['hold'], Hold>> = {
  chin: {
    contact: [2.1, -9.7],
    scroll: [6.3, -8.5],
    bow: -1.02,
    long: 12.5,
    lap: [-0.6, -4.6],
    rest: -0.32,
    body: [1.5, -10],
    half: [2.2, 1.35],
    head: 13,
  },
  knees: {
    contact: [0.5, -5.4],
    scroll: [2.7, -14.6],
    bow: 0.12,
    long: 12.5,
    lap: [-2.6, -5],
    rest: 1.15,
    body: [0.3, -4.7],
    half: [4, 2.5],
    head: 13,
  },
  stands: {
    contact: [1.5, -5.9],
    scroll: [3.4, -18.4],
    bow: 0.1,
    long: 11.5,
    lap: [-3.2, -6],
    rest: 1.2,
    body: [1.1, -5.6],
    half: [5, 3.1],
    head: 16.4,
  },
}

const along = ([x, y]: Point, angle: number, far: number): Point => [
  x + Math.cos(angle) * far,
  y + Math.sin(angle) * far,
]

/** The dark of everybody at one desk's depth, laid at once: heads, shoulders and what they sit on. */
export function drawBodies(frame: DisplayFrame<SectionState>, seats: readonly Seat[]): void {
  const { ctx, colours, state } = frame
  shade(ctx, colours.plate, 3.4, () => {
    for (const seat of seats) {
      const { x, y, size: s } = seat
      const { head } = HOLDS[GROUPS[seat.group].hold]
      const sway = swayOf(state, seat) * s
      const at = (dx: number, dy: number): [number, number] => [
        x + dx * s + sway * (-dy / 14),
        y + dy * s,
      ]
      const top = -head + 2.4
      ctx.moveTo(...at(-3.2, 0.9))
      ctx.quadraticCurveTo(...at(-4.8, 0.5), ...at(-3.8, -4.4))
      ctx.quadraticCurveTo(...at(-3.9, top + 0.9), ...at(-1.6, top + 0.2))
      ctx.lineTo(...at(-0.8, top - 1))
      ctx.lineTo(...at(0.8, top - 1))
      ctx.lineTo(...at(1.6, top + 0.2))
      ctx.quadraticCurveTo(...at(3.9, top + 0.9), ...at(3.8, -4.4))
      ctx.quadraticCurveTo(...at(4.8, 0.5), ...at(3.2, 0.9))
      ctx.closePath()
      const [hx, hy] = at(0, -head)
      ctx.moveTo(hx + 2.25 * s, hy)
      ctx.arc(hx, hy, 2.25 * s, 0, 2 * Math.PI)
      // Some wear their hair long, and some in a knot.
      const hair = dice(8 * seat.group + seat.player, 3)
      if (hair < 0.36) {
        ctx.moveTo(...at(-2.25, -head))
        ctx.quadraticCurveTo(...at(-3, 3 - head), ...at(-1.7, 3.8 - head))
        ctx.lineTo(...at(2, 3.4 - head))
        ctx.quadraticCurveTo(...at(2.7, 2 - head), ...at(2.25, -head))
        ctx.closePath()
      } else if (hair < 0.56) {
        const [kx, ky] = at(0.4, -2.5 - head)
        ctx.moveTo(kx + s, ky)
        ctx.arc(kx, ky, s, 0, 2 * Math.PI)
      }
    }
  })
}

/** A body goes with its own bow, a little. */
function swayOf(state: SectionState, seat: Seat): number {
  const bow = state.bows[8 * seat.group + seat.player]
  const { ready } = state.fours[2 * seat.group + (seat.player >> 2)]
  return (bow.hair - 0.5) * 2.2 * ready
}

/**
 * Two who share a desk and a light, each with a face, an instrument, a left hand
 * on its neck and a bow. What is alike on them is laid at once.
 */
export function drawPlayers(frame: DisplayFrame<SectionState>, seats: readonly Seat[]): void {
  const { ctx, colours, state } = frame
  const [first] = seats
  const s = first.size
  const group = GROUPS[first.group]
  const hold = HOLDS[group.hold]
  const four = state.fours[2 * first.group + (first.player >> 2)]
  const plucks = Math.round(frame.value('way')) === PLUCKED
  const mute = clamp(frame.value('mute'), 0, 1)
  const there = plays(frame, group) ? 1 : 0.34
  const { lit, ready: up } = four
  const shines = lit * (1 - 0.55 * mute)
  const touches = Math.round(frame.value('fingers')) === 1
  const light = touches ? colours.ink : colours.accent
  const [long, wide] = [hold.half[0] * s, hold.half[1] * s]
  // The place the string is played at goes from the fingerboard to the bridge with Place.
  const reach =
    lerp(1.1, -1.1, clamp(frame.value('place'), 0, 1)) * (group.hold === 'chin' ? 1 : 1.5)
  const angle = lerp(hold.rest, hold.bow, up)
  // The left hand is further up the neck for a higher note.
  const far = 0.1 + 0.55 * four.hand

  const all = seats.map((seat) => {
    const bow = state.bows[8 * seat.group + seat.player]
    const sway = swayOf(state, seat)
    const at = ([dx, dy]: Point): Point => [seat.x + s * (dx + sway * (-dy / 14)), seat.y + s * dy]
    const [scroll, body, lap] = [at(hold.scroll), at(hold.body), at(hold.lap)]
    const lean = Math.atan2(scroll[1] - body[1], scroll[0] - body[0])
    const played = along(at(hold.contact), lean, reach * s)
    // The bow is at the string while it is up, and on the lap when nobody plays.
    const aside = (group.hold === 'chin' ? -1 : -0.7) * 2.2 * s * bow.off
    const lifted = along(played, lean + Math.PI / 2, aside)
    const middle: Point = [lerp(lap[0], lifted[0], up), lerp(lap[1], lifted[1], up)]
    const hair = lerp(0.5, bow.hair, up)
    return {
      face: at([0.25, 0.5 - hold.head]),
      scroll,
      body,
      lean,
      played,
      on: 1 - bow.off,
      hand: along(middle, angle, -hair * hold.long * s),
      tip: along(middle, angle, (1 - hair) * hold.long * s),
      finger: [lerp(scroll[0], body[0], far), lerp(scroll[1], body[1], far)] as Point,
    }
  })
  type Seen = (typeof all)[number]
  const fill = (colour: string, alpha: number, path: (one: Seen) => void) => {
    ctx.beginPath()
    all.forEach(path)
    ctx.fillStyle = colour
    ctx.globalAlpha = alpha
    ctx.fill()
  }
  const lines = (colour: string, width: number, alpha: number, ends: (one: Seen) => Point[]) => {
    ctx.beginPath()
    for (const one of all) {
      const [from, to] = ends(one)
      ctx.moveTo(...from)
      ctx.lineTo(...to)
    }
    ctx.strokeStyle = colour
    ctx.lineWidth = width
    ctx.globalAlpha = alpha
    ctx.stroke()
  }
  ctx.lineCap = 'round'

  fill(colours.accent, there * (0.5 + 0.45 * lit), ({ face }) => oval(ctx, face, 1.6 * s))

  // The instrument: a waisted body, its neck, and the light along its side.
  lines(colours.plate, 1.05 * s, there, ({ body, scroll }) => [body, scroll])
  lines(colours.accent, 0.4 * s, there * (0.4 + 0.5 * lit), ({ body, scroll }) => [body, scroll])
  /** An ellipse on the body, so far towards the scroll and so far down from its middle. */
  const bout = ({ body, lean }: Seen, up: number, down: number, half: number, broad: number) => {
    const middle = along(along(body, lean, up * long), lean + Math.PI / 2, down * wide)
    oval(ctx, middle, half * long, broad * wide, lean)
  }
  fill(colours.plate, there, (one) => {
    bout(one, -0.36, 0, 0.64, 1)
    bout(one, 0.45, 0, 0.5, 0.8)
  })
  fill(colours.accent, there * (0.2 + 0.62 * lit * (1 - 0.5 * mute)), (one) => {
    bout(one, -0.36, -0.12, 0.5, 0.72)
    bout(one, 0.45, -0.1, 0.36, 0.55)
  })

  // The mute, a dark clip on the bridge.
  if (mute > 0)
    shade(ctx, colours.plate, 3 * mute, () => {
      for (const { body, lean } of all)
        oval(ctx, along(body, lean, -0.3 * long), 0.5 * s, 0.5 * wide, lean)
    })

  const glows = all.map(({ played }) => played)
  pool(ctx, glows, [4.6 * s, 4.6 * s], light, 0.75 * shines, SMALL_SHEETS)

  // For harmonics the left hand only touches.
  fill(colours.accent, there * (touches ? 0.35 : 0.6 + 0.4 * lit), ({ finger }) =>
    oval(ctx, finger, 0.8 * s),
  )
  if (touches) {
    ctx.strokeStyle = colours.ink
    ctx.lineWidth = 1
    ctx.stroke()
  }

  const thick = (0.72 + 0.5 * clamp(frame.value('press'), 0, 1)) * Math.min(s, 1.4)
  lines(colours.ink, thick, there * lerp(0.55, 0.96, up), ({ hand, tip }) => [hand, tip])
  fill(colours.accent, there * (0.6 + 0.35 * lit), ({ hand }) => oval(ctx, hand, 0.95 * s))
  if (up > 0.05 && shines > 0.02)
    for (const { played, on } of all)
      if (on > 0.02) dot(ctx, ...played, 0.85 * s, light, { alpha: Math.min(1, 1.4 * shines) * on })
  // A finger pulls the string aside and flies off it.
  if (plucks) {
    const away = ({ played, lean }: Seen) =>
      along(played, lean - Math.PI / 2, s * (0.6 + 4.2 * four.pluck))
    fill(colours.ink, there * 0.92, (one) => oval(ctx, away(one), (0.95 + 0.5 * four.pluck) * s))
    if (four.pluck > 0.03) lines(light, 0.7 * s, 0.8 * four.pluck, (one) => [one.played, away(one)])
  }
  ctx.globalAlpha = 1
}
