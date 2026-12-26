// The tape of the Cassette Desk display: a strip that runs from the left of the
// field to the right, and what is written on it as it passes the head: how
// wrongly the deck pulled at that moment, and the flaws. What has not run yet
// is drawn as the knobs would have it, so a desk at rest shows its tape too.

import { clamp, dice, follow, hzOfX, lerp, type Box } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import {
  FLAW_SLOT,
  cassetteFast,
  cassetteFlaws,
  cassetteUneven,
  cassetteWheels,
  tapeShare,
} from './cassette-desk-law'

/** So many pixels of tape pass in a second at the slow speed. */
const RUN = 44
/** So many pixels of tape are remembered. */
const KEPT = 512
const JOIN = 16

export interface TapeState {
  /** How far the tape has run, in pixels, and how fast it runs, 0..1 of its speed. */
  run: number
  rolling: number
  /** What was read as each pixel of the tape passed: the pace for an unevenness of 1, and the flaws. */
  pace: Float32Array
  flaw: Float32Array
  lastPace: number
  lastFlaw: number
}

export const freshTape = (): TapeState => ({
  run: 0,
  rolling: 0,
  pace: new Float32Array(KEPT),
  flaw: new Float32Array(KEPT),
  lastPace: 0,
  lastFlaw: 0,
})

/** A reading, or none where it is not a number. */
export const sane = (reading: number): number => (Number.isFinite(reading) ? reading : 0)

/** A flaw on a piece of tape that has not run yet: where the knobs would have one. */
function flawAhead(view: DisplayView, at: number, chance: number, depth: number): number {
  const slot = FLAW_SLOT * RUN * (cassetteFast(view) ? 2 : 1)
  const n = Math.floor(at / slot)
  if (dice(n & 1023, 3) >= chance) return 0
  const how = dice(n & 1023, 4)
  const off = (at / slot - n - 0.5) / (0.12 + 0.2 * how)
  return Math.abs(off) < 1 ? depth * (1 - off * off) ** 2 * (0.3 + 0.7 * how * how) : 0
}

/** The tape runs on, and what the device says now is written where it passes the head. */
export function roll(frame: DisplayFrame<TapeState>, sounding: boolean): void {
  const { state, dt } = frame
  const uneven = cassetteUneven(frame)
  const pace = uneven > 0.001 ? clamp(sane(frame.meter('pace')) / uneven, -2.5, 2.5) : 0
  const flaw = clamp(sane(frame.meter('flaw')), 0, 1)
  state.rolling = follow(state.rolling, sounding ? 1 : 0, dt, 0.08, 0.5)
  if (state.rolling < 0.01) state.rolling = 0
  const from = state.run
  state.run += Math.min(dt, 0.2) * RUN * (cassetteFast(frame) ? 2 : 1) * state.rolling
  for (let n = Math.floor(from) + 1; n <= state.run; n++) {
    const t = (n - from) / (state.run - from)
    const own = uneven > 0.001 ? lerp(state.lastPace, pace, t) : cassetteWheels(n / RUN)
    state.pace[n % KEPT] = own
    state.flaw[n % KEPT] = lerp(state.lastFlaw, flaw, t)
  }
  state.lastPace = pace
  state.lastFlaw = flaw
}

/** How far the line is off its place for a tape so many percent too fast, in pixels; it never leaves the field. */
export const swing = (percent: number): number => (11 * percent) / (Math.abs(percent) + 0.6)

/** Two edges of the line are never eaten alike: a grain for each pixel of tape, coarse and fine. */
export function grain(at: number, edge: number): number {
  const part = (size: number, draw: number): number => {
    const n = Math.floor(at / size)
    const t = at / size - n
    return lerp(dice(n & 4095, draw), dice((n + 1) & 4095, draw), t)
  }
  return 0.55 * part(4.7, 11 + edge) + 0.45 * part(1.3, 21 + edge)
}

/** What lies over one pixel of the field: the piece of tape there. */
export interface Piece {
  x: number
  hz: number
  /** Its place along the tape, in pixels. */
  at: number
  pace: number
  flaw: number
  /** How far its edges are eaten, 0..1. */
  worn: number
}

export function tapeOver(frame: DisplayFrame<TapeState>, field: Box, dull: number): Piece[] {
  const { state } = frame
  const uneven = cassetteUneven(frame)
  const { chance, depth } = cassetteFlaws(frame)
  const wear = tapeShare(frame) * frame.value('wear')
  const pieces: Piece[] = []
  for (let across = 0; across <= field.w; across++) {
    const at = state.run - across
    const n = Math.floor(at)
    // Where the tape was at rest and where it ran since, one goes over into the other.
    const written = state.run - n < KEPT ? clamp(n / JOIN, 0, 1) : 0
    const slot = Math.max(n, 0) % KEPT
    const high = across / field.w
    pieces.push({
      x: field.x + across,
      hz: hzOfX(field.x + across, field),
      at: at + 100000,
      pace: uneven * lerp(cassetteWheels(at / RUN), state.pace[slot], written),
      flaw: lerp(flawAhead(frame, at + 100000, chance, depth), state.flaw[slot], written),
      worn: clamp(wear * (0.45 + 0.55 * high) + 0.12 * dull * high, 0, 1),
    })
  }
  return pieces
}
