// Where the reels of the Two Echoes display stand, and what is round them: the
// floor from left to right with its lamps, the spring and the threads down to
// it, and the tapes that weave between the reels with Cross.

import { INK, clamp, dot, lerp, rule, text, trace, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { ROOMS, crossOf, newMachine, oldMachine, type Machine } from './two-echoes-law'
import { TURNS, widthOf, type Reel, type ReelPlace } from './two-echoes-reel'

const FAST_SEC = 0.1
const SLOW_SEC = 1.5
/** The smallest reel as a share of the largest. */
export const LEAST = 0.64
/** The core no tape is wound on, and the least room a turn needs, in pixels. */
const CORE = 5.5
const PITCH = 5.6
export const SLANT = Math.SQRT1_2

export interface TwoEchoesState {
  old: Reel
  fresh: Reel
  /** 1 while there is sound on a tape, 0 at rest. */
  alive: number
  /** The lamps on the floor: the old one's, the new one's left and right. */
  lamps: [number, number, number]
  swim: number
}

export interface TwoEchoesLayout {
  old: ReelPlace
  fresh: ReelPlace
  /** Where the tape comes in, and the line it hangs on. */
  top: Point
  floor: number
  left: number
  right: number
}

export const numbered = (view: Pick<DisplayView, 'value'>, name: string, count: number): number =>
  clamp(Math.round(view.value(name)), 0, count - 1)

/** How large a reel is for a time, 0..1 of the way from the smallest to the largest, and back. */
export const sizeOfTime = (seconds: number): number =>
  clamp(Math.log(Math.max(1e-3, seconds) / FAST_SEC) / Math.log(SLOW_SEC / FAST_SEC), 0, 1)
export const timeOfSize = (size: number): number =>
  FAST_SEC * Math.pow(SLOW_SEC / FAST_SEC, clamp(size, 0, 1))

export function largest(view: Pick<DisplayView, 'width' | 'height'>): number {
  return Math.max(10, Math.min((view.height - 29) / 2, 0.215 * view.width))
}

export function twoEchoesLayout(view: DisplayView): TwoEchoesLayout {
  const { width, height } = view
  const top: Point = [width / 2, 12]
  const most = largest(view)
  const half = width / 2
  const side = numbered(view, 'sides', ROOMS.length)
  // On a wide plate they stay near enough to be read as a pair.
  const off = Math.min(3.4 * most, side === 2 ? most + 2 : half * 0.49)
  const old = side === 1 ? half + off : half - off
  const reel = (seconds: number, x: number, way: 1 | -1): ReelPlace => {
    const radius = most * lerp(LEAST, 1, sizeOfTime(seconds))
    const turns = clamp(Math.floor((radius - CORE) / PITCH), 3, TURNS - 1)
    const pitch = (radius - CORE) / turns
    return { x, y: top[1] + radius - pitch / 2, radius, pitch, turns, way }
  }
  // The tape comes from the middle, so the reels turn against one another.
  const outward: 1 | -1 = side === 1 ? 1 : -1
  return {
    old: reel(oldMachine(view).seconds, old, outward),
    fresh: reel(newMachine(view).seconds, width - old, outward === 1 ? -1 : 1),
    top,
    floor: height - 8,
    left: 9,
    right: width - 9,
  }
}

const placeOn = (at: TwoEchoesLayout, place: number): number =>
  lerp(at.left, at.right, (place + 1) / 2)

export function drawFloor(frame: DisplayFrame<TwoEchoesState>, at: TwoEchoesLayout): void {
  const { ctx, colours } = frame
  rule(ctx, at.left - 4, at.floor, at.right + 4, at.floor, { colour: colours.ink, alpha: INK.rule })
}

/** The old one's sound goes down a spring, the new one's along two straight threads. */
export function drawWays(
  frame: DisplayFrame<TwoEchoesState>,
  at: TwoEchoesLayout,
  old: Machine,
  fresh: Machine,
): void {
  const { ctx, colours, state } = frame
  const room = ROOMS[numbered(frame, 'sides', ROOMS.length)]
  const [x, y] = [at.old.x, at.old.y + at.old.radius - at.old.pitch + 4]
  const spring = frame.value('spring')
  const lamp = placeOn(at, room.old)
  const shake = state.lamps[0] * spring * Math.sin(state.swim * 60)
  const [across, down] = [lamp - x, at.floor - y]
  const long = Math.hypot(across, down)
  const coil: Point[] = []
  const coils = Math.ceil(long / 5)
  const steps = 10 * coils
  for (let n = 0; n <= steps; n++) {
    const t = n / steps
    const loose = Math.sin(Math.PI * t)
    const off = loose * (5 * Math.sqrt(spring) * Math.sin(t * 2 * Math.PI * coils) + 2 * shake)
    coil.push([x + across * t + (off * down) / long, y + down * t - (off * across) / long])
  }
  trace(ctx, coil, { colour: colours.ink, width: 1, alpha: INK.text * old.shown })
  const reach = frame.value('newThrow')
  const middle = (room.left + room.right) / 2
  const places = [room.left, room.right]
  for (const [side, place] of places.entries()) {
    const to = placeOn(at, lerp(middle, place, reach))
    trace(
      ctx,
      [
        [
          at.fresh.x,
          at.fresh.y + at.fresh.radius - (fresh.heads[1].heard > 0 ? -4 : at.fresh.pitch - 4),
        ],
        [to, at.floor],
      ],
      { colour: colours.ink, width: 0.8, alpha: INK.back * fresh.shown },
    )
    dot(ctx, to, at.floor, 1.5 + 3.2 * state.lamps[side + 1], colours.accent, {
      alpha: fresh.shown,
    })
  }
  const lit = 2 + 3.4 * state.lamps[0]
  if (room.spread) rule(ctx, at.left, at.floor, at.right, at.floor, { colour: colours.accent })
  dot(ctx, lamp, at.floor, lit, colours.accent, { alpha: old.shown })
}

/** With Cross, two tapes that weave from reel to reel, each as wide as what goes over it. */
export function drawCross(
  frame: DisplayFrame<TwoEchoesState>,
  at: TwoEchoesLayout,
  levels: readonly [number, number],
): void {
  const { across } = crossOf(frame)
  const [near, far] = at.old.x < at.fresh.x ? [at.old, at.fresh] : [at.fresh, at.old]
  const from = near.x + near.radius + 7
  const wide = far.x - far.radius - 7 - from
  if (across <= 0 || wide < 4) return
  const weaves = Math.max(1, Math.round(wide / 34))
  const swing = Math.min(10, wide / 4) * (0.35 + 0.65 * across)
  for (const [n, side] of [-1, 1].entries()) {
    const line: Point[] = []
    for (let step = 0; step <= 24 * weaves; step++) {
      const t = step / (24 * weaves)
      const ends = Math.min(1, 5 * t, 5 * (1 - t))
      const wave = Math.sin(2 * Math.PI * (weaves * t - 0.7 * frame.state.swim))
      line.push([from + t * wide, lerp(near.y, far.y, t) + side * ends * swing * wave])
    }
    trace(frame.ctx, line, {
      colour: frame.colours.ink,
      width: 0.8 + 3.2 * across * widthOf(levels[n]),
      alpha: 0.4 + 0.6 * across,
    })
  }
}

export function drawWords(
  frame: DisplayFrame<TwoEchoesState>,
  at: TwoEchoesLayout,
  old: Machine,
  fresh: Machine,
): void {
  const { width } = frame
  const most = largest(frame)
  const say = (place: ReelPlace, name: string, machine: Machine): void => {
    const left = place.x < width / 2
    const x = left ? Math.max(5, place.x - most - 26) : Math.min(width - 5, place.x + most + 26)
    const align = left ? 'left' : 'right'
    text(frame, name, x, 12, { align })
    const time = `${Math.round(machine.seconds * 1000)}`
    if (width >= 180) text(frame, width < 360 ? time : `${time} ms`, x, 21, { align })
  }
  say(at.old, 'Old', old)
  say(at.fresh, 'New', fresh)
}
