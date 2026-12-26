// What String Section's display keeps from one frame to the next. The device
// says 30 times a second how loud each four are, their note, and where each bow
// is; between that the picture goes on, and what has ended comes to rest.

import { clamp, follow } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import { type HallSeen } from './string-section-hall'
import {
  GROUPS,
  LONG,
  PLUCKED,
  hairSeen,
  handAt,
  litBy,
  playersOf,
  plays,
} from './string-section-seats'

export interface FourSeen {
  level: number
  /** How brightly they are lit, 0..1, and the same slower, for the hall about them. */
  lit: number
  warm: number
  /** Where the left hand is on the neck. */
  hand: number
  /** 1 as a string is plucked, and gone soon after. */
  pluck: number
  /** Seconds since they last sounded. */
  quiet: number
  /** Whether the bows are up, 0..1. */
  ready: number
}
export interface BowSeen {
  hair: number
  /** How far off the string, 0..1. */
  off: number
}
export interface SectionState extends HeardLevel {
  /** The front four and the back four of each group, in the order they sit. */
  fours: FourSeen[]
  bows: BowSeen[]
  /** The hall as it was drawn last; null before the first time. */
  hall: HallSeen | null
}

export const sectionAtRest = (): SectionState => ({
  heard: [],
  shown: 0,
  fours: GROUPS.flatMap(() =>
    [0, 1].map(() => ({
      level: 0,
      lit: 0,
      warm: 0,
      hand: 0.1,
      pluck: 0,
      quiet: 9,
      ready: 0,
    })),
  ),
  bows: Array.from({ length: 8 * GROUPS.length }, () => ({ hair: 0.5, off: 1 })),
  hall: null,
})

/** How long the bows stay up after the last sound, for a next stroke may come. */
const WAITS_SEC = 1.1

export function feelSection(frame: DisplayFrame<SectionState>): void {
  const { state, dt } = frame
  const way = Math.round(frame.value('way'))
  const count = playersOf(frame.value('seats'))
  GROUPS.forEach((group, g) => {
    const asked = frame.powered && plays(frame, group)
    for (const [half, side] of (['Front', 'Back'] as const).entries()) {
      const four = state.fours[2 * g + half]
      const there = asked && (half === 0 || count === 8)
      const level = there ? Math.max(0, frame.meter(`${group.key}${side}Level`)) : 0
      const key = there ? frame.meter(`${group.key}${side}Note`) : 0
      if (way === PLUCKED && level > 1.5 * four.level + 0.02) four.pluck = 1
      else four.pluck = follow(four.pluck, 0, dt, 0, 0.09)
      four.level = level
      const lit = litBy(level)
      four.lit = follow(four.lit, lit, dt, 0.03, 0.14)
      four.warm = follow(four.warm, lit, dt, 0.1, 0.45)
      if (key > 0) four.hand = follow(four.hand, handAt(group, key), dt, 0.05, 0.05)
      four.quiet = level > 0.004 || key > 0 ? 0 : four.quiet + dt
      const up = there && four.quiet < WAITS_SEC && way !== PLUCKED
      four.ready = follow(four.ready, up ? 1 : 0, dt, 0.05, 0.3)
      for (let one = 0; one < 4; one++) {
        const player = 4 * half + one
        const bow = state.bows[8 * g + player]
        const reading = there && player < count ? frame.meter(`${group.key}Bow${player + 1}`) : 0
        const on = reading > 0 && way !== PLUCKED
        // A bow is where it is said to be; a new one is set down at its own place while it is up.
        const hair = reading === 0 ? 0.5 : hairSeen(way, reading)
        const takes = on && way !== LONG ? 0.022 : 0.05
        bow.hair = clamp(follow(bow.hair, hair, dt, takes, takes), 0, 1)
        bow.off = follow(bow.off, on ? 0 : 1, dt, 0.05, 0.02)
      }
    }
  })
}
