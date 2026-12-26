// The arithmetic of the Club Mixer display, which is the device's own
// (`cpp/devices/club-mixer/`; the constants carry its names): the law of the
// three big knobs, the curve of the isolator, of the sweep and of the coil
// the lows go through, and what the desk makes of them while it is leaned on.

import { clamp, dbToGain, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { type DeskRegions } from './desk-regions'

const ROOM_DB = -90

/** `knob_gain`: gone at the bottom, as it came in the middle, 9 dB up at the top. */
export function clubGain(place: number): number {
  if (place > 0) return 2 ** (place * 1.4948500216800942)
  return Math.max(0, 1 + place) ** 2
}

/** Where a big knob stands for so many dB. */
export function clubPlace(db: number): number {
  const place = db > 0 ? (db / 20) * (Math.log2(10) / 1.4948500216800942) : 10 ** (db / 40) - 1
  return clamp(place, -1, 1)
}

/** The three parts' gains as the curve takes them: lows, middle, highs. */
export type ClubParts = readonly [number, number, number]

export const clubParts = (view: DisplayView): ClubParts => [
  clubGain(view.value('lows')),
  clubGain(view.value('middle')),
  clubGain(view.value('highs')),
]

/** The level of the three parts added, in dB at `hz` (`Isolator`): 24 dB an octave at both corners. */
export function isolatorDb(hz: number, low: number, high: number, parts: ClubParts): number {
  const f = (hz / 1000) ** 4
  const a = (low / 1000) ** 4
  const b = (high / 1000) ** 4
  const [l, m, h] = parts
  const level = (h * f * f + (l * a + m * b) * f + l * a * b) / ((f + a) * (f + b))
  return Math.max(ROOM_DB, gainToDb(level))
}

// --- The sweep ----------------------------------------------------------------------

/** `low_pass_hz` and `high_pass_hz`: where the corner stands for a turn out of the middle. */
export const closeHz = (turned: number): number => 20000 * 2 ** (-7.38 * turned)
export const emptyHz = (turned: number): number => 20 * 2 ** (7.97 * turned)
export const closeTurn = (hz: number): number => clamp(Math.log2(20000 / hz) / 7.38, 0, 1)
export const emptyTurn = (hz: number): number => clamp(Math.log2(hz / 20) / 7.97, 0, 1)

/** `kIn`: how far out of the middle the filter is whole. */
const WHOLE = 0.07

/** The damping for a place of the peak's knob; how high it stands at the corner is one over it. */
export const sweepDamp = (peak: number): number => 2 ** (0.5 - 2.75 * peak)
export const peakDb = (peak: number, lamp = 0): number => -gainToDb(sweepDamp(peak) + lamp)
/** The peak that stands so many dB over the corner. */
export const peakOf = (db: number): number => clamp((0.5 + Math.log2(dbToGain(db))) / 2.75, 0, 1)

/** The sweep, in dB at `hz`; `lamp` is what the loud sound adds to its damping. */
export function sweepDb(hz: number, sweep: number, peak: number, lamp = 0): number {
  if (sweep === 0) return 0
  const there = Math.min(1, Math.abs(sweep) / WHOLE)
  const rest = 1 - there
  const s = hz / (sweep < 0 ? closeHz(-sweep) : emptyHz(sweep))
  const damp = sweepDamp(peak) + lamp
  const [far, near] = sweep < 0 ? [rest, 1] : [1, rest]
  const over = (near - far * s * s) ** 2 + (rest * damp * s) ** 2
  const under = (1 - s * s) ** 2 + (damp * s) ** 2
  return Math.max(ROOM_DB, 10 * Math.log10(over / under + 1e-12))
}

// --- The coil ------------------------------------------------------------------------

/** `Coil::kHz` and `kWidth`: where the lows ring, and how broadly. */
const COIL_HZ = 72
const COIL_DAMP = 1 / 0.6

/** The lows' swell, in dB at `hz`, when the coil rings up by `db`. */
export function swellDb(hz: number, db: number): number {
  if (db <= 0) return 0
  const s = hz / COIL_HZ
  const wide = (1 - s * s) ** 2
  const damp = COIL_DAMP * s
  return 10 * Math.log10((wide + (damp * dbToGain(db)) ** 2) / (wide + damp ** 2))
}

// --- The whole ----------------------------------------------------------------------

/** The curve as the knobs set it, in dB at `hz`. */
export function clubCurveDb(view: DisplayView, hz: number): number {
  const isolator = isolatorDb(
    hz,
    view.value('lowCorner'),
    view.value('highCorner'),
    clubParts(view),
  )
  return isolator + sweepDb(hz, view.value('sweep'), view.value('sweepPeak'))
}

/** What the desk does to the curve at a moment, from its readings. */
export interface ClubLean {
  /** By how many dB the lows, the middle and the highs are held. */
  held: readonly [number, number, number]
  /** What the whole is turned by, how far the lows swell, in dB, and what the sweep is damped by. */
  turn: number
  swell: number
  damped: number
}

/** The curve as the desk has it now. */
export function clubNowDb(view: DisplayView, hz: number, lean: ClubLean): number {
  const share = Math.min(view.value('amount'), 1)
  const parts = clubParts(view).map(
    (gain, part) => gain * dbToGain(-share * lean.held[part]),
  ) as unknown as ClubParts
  return (
    isolatorDb(hz, view.value('lowCorner'), view.value('highCorner'), parts) +
    sweepDb(hz, view.value('sweep'), view.value('sweepPeak'), lean.damped) +
    swellDb(hz, lean.swell) +
    lean.turn
  )
}

// --- The balance of the whole ----------------------------------------------------------

/** `Crowd`: where its regions part, and `kPlaces` at rest. */
export const CLUB_REGIONS: DeskRegions = {
  corners: [120, 500, 4200],
  rest: [
    [-0.1, 0, -0.1, 2.3],
    [0.6, 0.4, -0.4, 0.1],
    [2.6, -0.7, -0.9, 1.7],
  ],
}
