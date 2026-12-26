// The arithmetic of the Broadcast Desk display, which is the device's own
// (`cpp/devices/broadcast-desk/`; the constants carry its names): the low cut
// and the three bands, what the iron adds to the lows, and what the limiter of
// the line leaves of a level that stands at it.

import { clamp, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, gripQ, highShelfDb, lowShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

export const CUT_HZ = 75
export const BASS_HZ = 110
export const TREBLE_HZ = 7000
/** The shelves are of a low q: half of the way over about two octaves. */
const SHELF_Q = 0.5
const PRESENCE_FULL_DB = 11
/** `Bloom::kLiftHz`, the lift of the lows at rest by place, and how much more of it there is at full flux. */
const LIFT_HZ = 110
const LIFTS = [0.05, 0.07, 0.08] as const
const SWELLS = 0.8
/** `LineLimiter::kKneeDb` and `kMakeUpDb`. */
const KNEE_DB = 6
const MAKE_UP_DB = -8

/** `Narrow` as a width. */
export const presenceQ = (narrow: number): number => 0.5 * 2 ** (2.6 * clamp(narrow, 0, 1))

/** Two poles at the corner with no bump, in dB at `hz`. */
export const lowCutDb = (hz: number): number => -10 * Math.log10(1 + (CUT_HZ / hz) ** 4)

/** The equaliser at one frequency, in dB; `without` leaves one band out. */
export function broadcastCurveDb(view: DisplayView, hz: number, without = ''): number {
  let sum = view.value('lowCut') >= 0.5 ? lowCutDb(hz) : 0
  if (without !== 'bass') sum += lowShelfDb(hz, BASS_HZ, view.value('bass'), SHELF_Q)
  if (without !== 'treble') sum += highShelfDb(hz, TREBLE_HZ, view.value('treble'), SHELF_Q)
  if (without !== 'presence') {
    const db = view.value('presence')
    // The kit holds half of a band's narrowing back.
    const own = presenceQ(view.value('narrow'))
    const q = (own + gripQ(own, db, PRESENCE_FULL_DB)) / 2
    sum += bellDb(hz, Math.max(20, view.value('presenceAt')), db, q)
  }
  return sum
}

/** What the winding of the iron lifts far down, as a share of the sound; `stood` is the flux that has stood there. */
export function broadcastLift(view: DisplayView, stood: number): number {
  const at = LIFTS[clamp(Math.round(view.value('place')), 0, 2)]
  const amount = clamp(view.value('amount'), 0, 1.5)
  return at * 2 * view.value('iron') * amount * (1 + SWELLS * clamp(stood, 0, 1))
}

/** That lift at one frequency, in dB. */
export function liftDb(hz: number, lift: number): number {
  const r = (hz / LIFT_HZ) ** 2
  return 10 * Math.log10(((1 + lift) ** 2 + r) / (1 + r))
}

/** The gain of the limiter's loop, one less than its ratio; at `limit` 0 and `amount` 0 there is none. */
export const limiterLoop = (view: DisplayView, limit = view.value('limit')): number =>
  (view.value('ratio') - 1) * clamp(limit / 2, 0, 1) * clamp(view.value('amount'), 0, 1)

/** What the amplifier behind the limiter gives back, in dB: half of what a loud moment at home would lose. */
export function makeUpDb(view: DisplayView, limit = view.value('limit')): number {
  const loop = limiterLoop(view, limit)
  const over = Math.max(0, MAKE_UP_DB + view.value('gain') + limit)
  return (0.5 * over * loop) / (1 + loop)
}

/** What the limiter holds of a level that stays, in dB, `over` its line: it listens to its own output. */
export function heldDb(over: number, loop: number): number {
  if (loop <= 0) return 0
  let low = 0
  let high = Math.max(0, over + KNEE_DB)
  for (let n = 0; n < 24; n++) {
    const held = (low + high) / 2
    const out = over - held
    const past =
      out >= KNEE_DB / 2 ? out : out > -KNEE_DB / 2 ? (out + KNEE_DB / 2) ** 2 / (2 * KNEE_DB) : 0
    if (loop * past > held) low = held
    else high = held
  }
  return (low + high) / 2
}

/** Where the desk has the level, and the room that is left under the limiter's line, in dB. */
export interface Hold {
  turn: number
  room: number
}

/** The room of a desk with no limiter: more than any field shows. */
export const OPEN_DB = 60

/** For a level that stays, in dBFS as it stands at the limiter. */
export function heldAt(view: DisplayView, standsDb: number, limit = view.value('limit')): Hold {
  const loop = limiterLoop(view, limit)
  const over = standsDb + limit
  const held = heldDb(over, loop)
  return {
    turn: makeUpDb(view, limit) - held,
    room: loop > 0 ? clamp(held - over, 0, OPEN_DB) : OPEN_DB,
  }
}

/** For the moment the device reports: its `turn`, its `reduction` (0 or less) and the peak that `stands` at the limiter. */
export function heldNow(view: DisplayView, turn: number, reduction: number, stands: number): Hold {
  if (limiterLoop(view) <= 0) return { turn, room: OPEN_DB }
  return { turn, room: clamp(-view.value('limit') - gainToDb(stands) - reduction, 0, OPEN_DB) }
}

// --- The balance of the whole ----------------------------------------------------------

/** `Even`: where its regions part, and `kPlaces` at rest. */
export const BROADCAST_REGIONS: DeskRegions = {
  corners: [120, 520, 4000],
  rest: [
    [-0.45, -1.85, 1.75, 0.35],
    [1.63, 0.83, 0.93, 1.23],
    [-1.78, -0.33, 1.57, 2.02],
  ],
}
