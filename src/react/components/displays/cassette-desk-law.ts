// The arithmetic of the Cassette Desk display, which is the device's own
// (`cpp/devices/cassette-desk/`; the constants carry its names): the two
// slopes of the equaliser, the corners of the small input amplifier, what a
// pass over the tape takes and adds, how unevenly the deck pulls, how far a
// worn tape lies off the head, how much of its hiss is heard and how much one
// side hears of the other. The drawing takes every figure from here.

import { clamp, dbToGain, dice, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, highShelfDb, lowShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

// --- The device's numbers ------------------------------------------------------

/** `CassetteDesk`: where the two slopes stand, and how wide they are. */
export const CASSETTE_LOW_HZ = 100
export const CASSETTE_HIGH_HZ = 10000
const LOW_Q = 0.6
const HIGH_Q = 0.55
/** `SmallAmp`: the input's own two corners with no gain, and where its amplifiers are cut off. */
const UNDER_HZ = 3.5
const OVER_HZ = 320000
const RAIL = 2
/** `Band`: the bump, and where 3 dB are gone after one pass. */
const BUMP_HZ = 45
const BUMP_DB = 1.8
const BUMP_Q = 0.85
const FOOT_HZ = 28
const FOOT_Q = 0.8
const TOP_HZ = 8200
const FASTER_TOP = 0.96
/** `Contact`: one unit off the head is 3 dB down at 4 kHz. */
const CONTACT_HZ = 6500
const FARTHEST = 14
/** `Motor`: what turns in the deck, in hertz at the slow speed, and by how much each swings it. */
const WHEEL_HZ = [0.29, 0.53, 0.86, 1.31, 7.2, 14.4] as const
const WHEEL_SWING = [0.0008, 0.0024, 0.0024, 0.0045, 0.0016, 0.0004] as const
const FASTER_SWING = 0.55
/** `Motor`: a flaw may fall in each slot of so many seconds. */
export const FLAW_SLOT = 0.2

// --- What the knobs say -----------------------------------------------------------

export const cassetteFast = (view: DisplayView): boolean => view.value('speed') > 0.5

/** How much of the desk there is, 0..1. */
const deskShare = (view: DisplayView): number => Math.min(view.value('amount'), 1)

/** How much of the tape there is: none where the sound does not go over it. */
export function tapeShare(view: DisplayView): number {
  const tape = Math.round(view.value('tape'))
  const runs = tape === 1 || (tape !== 2 && Math.round(view.value('place')) !== 2)
  return runs ? deskShare(view) : 0
}

/** How often the sound went over a tape: once, and once more for each bounce. */
export const cassettePasses = (view: DisplayView): number =>
  tapeShare(view) > 0 ? 1 + clamp(Math.round(view.value('bounces')), 0, 4) : 1

/** The outer two of the four tracks on a cassette lie at the edge of the tape. */
const atEdge = (view: DisplayView): number => (Math.round(view.value('strip')) % 4 <= 1 ? 1 : 0)

// --- The curve ----------------------------------------------------------------------

/** The equaliser as the knobs set it, in dB; `without` leaves one band out. */
export function cassetteCurveDb(view: DisplayView, hz: number, without = ''): number {
  const low = without === 'low' ? 0 : view.value('low')
  const high = without === 'high' ? 0 : view.value('high')
  return (
    lowShelfDb(hz, CASSETTE_LOW_HZ, low, LOW_Q) + highShelfDb(hz, CASSETTE_HIGH_HZ, high, HIGH_Q)
  )
}

/** One real corner: what `share` of a low pass at `corner` changes, as a level at `hz`. */
function throughCorner(hz: number, corner: number, kept: number, passed: number): number {
  const f = hz / corner
  const part = 1 / (1 + f * f)
  return Math.hypot(kept + passed * part, passed * part * f)
}

/** What the input amplifier takes at both ends as its gain is turned up, in dB. Only a channel has it. */
export function cassetteInputDb(view: DisplayView, hz: number): number {
  const up = Math.max(1, view.value('amount') * dbToGain(view.value('gain')))
  if (Math.round(view.value('place')) !== 0 || up === 1) return 0
  const share = deskShare(view)
  const slowed = share * clamp((up - 2) / 4, 0, 1)
  return (
    gainToDb(throughCorner(hz, UNDER_HZ * up, 1, -share * (1 - 1 / up))) +
    gainToDb(throughCorner(hz, OVER_HZ / up, 1 - slowed, slowed))
  )
}

/** What so many passes over the tape do to the level at `hz`, in dB. */
export function cassetteBandDb(view: DisplayView, hz: number, passes: number): number {
  const times = tapeShare(view) * passes
  if (times <= 0) return 0
  const fast = cassetteFast(view)
  const bump = (fast ? 0.8 : 1) * BUMP_DB * Math.sqrt(times) * Math.min(1, Math.sqrt(times))
  const foot = (hz / (FOOT_HZ * times ** 0.25)) ** 2
  const lost = 10 ** (0.15 * times * (1 + (fast ? 0.07 : 0.02) * Math.max(times - 1, 0))) - 1
  const top = (TOP_HZ * (fast ? 2 ** FASTER_TOP : 1)) / lost ** 0.25
  return (
    bellDb(hz, BUMP_HZ * (fast ? 2 : 1), bump, BUMP_Q) +
    10 * Math.log10((foot * foot) / ((1 - foot) ** 2 + foot / (FOOT_Q * FOOT_Q))) -
    20 * Math.log10(1 + (hz / top) ** 4)
  )
}

/** How far off the head the tape lies, before any sound has rubbed at it. */
export function cassetteNear(view: DisplayView, passes: number): number {
  const slow = cassetteFast(view) ? 1 : 2
  return (
    tapeShare(view) *
    slow *
    passes *
    (0.02 * (0.5 + atEdge(view)) + 0.9 * view.value('wear') ** 1.25)
  )
}

/** What a tape so far off the head loses at `hz`, in dB: the highs first. */
export const cassetteContactDb = (hz: number, distance: number): number =>
  -20 * Math.log10(1 + (Math.min(distance, FARTHEST) * (hz / CONTACT_HZ)) ** 2)

/** All that lies between the desk's input and its output at `hz` but the level: `dull` is what the sound rubbed off. */
export function cassetteWholeDb(view: DisplayView, hz: number, passes: number, dull = 0): number {
  return (
    cassetteCurveDb(view, hz) +
    cassetteInputDb(view, hz) +
    cassetteBandDb(view, hz, passes) +
    cassetteContactDb(hz, cassetteNear(view, passes) + dull)
  )
}

// --- What moves -----------------------------------------------------------------------

/** How unevenly the deck pulls: what Wow comes to with the speed and the bounces in it. */
export const cassetteUneven = (view: DisplayView): number =>
  tapeShare(view) *
  view.value('wow') ** 1.4 *
  Math.sqrt(cassettePasses(view)) *
  (cassetteFast(view) ? FASTER_SWING : 1)

/**
 * How much too fast the tape ran where it lies `seconds` along (at the slow
 * speed), in percent for an unevenness of 1: the same wheels as the deck's,
 * for a tape that has not run yet.
 */
export function cassetteWheels(seconds: number): number {
  return WHEEL_HZ.reduce(
    (sum, hz, wheel) =>
      sum - 100 * WHEEL_SWING[wheel] * Math.sin(2 * Math.PI * (seconds * hz + dice(wheel, 7))),
    0,
  )
}

/** How likely a flaw is in each slot of the tape, and how deep the deepest is. */
export function cassetteFlaws(view: DisplayView): { chance: number; depth: number } {
  const wear = view.value('wear')
  const chance = 0.35 * wear * wear * cassettePasses(view) * (0.7 + 0.6 * atEdge(view))
  return {
    chance: tapeShare(view) > 0 ? Math.min(1, chance) : 0,
    depth: tapeShare(view) * (0.25 + 0.75 * wear),
  }
}

/** How much of the tape's hiss is let through under a sound at home level: more with each copy. */
export const cassetteThrough = (view: DisplayView): number =>
  deskShare(view) * Math.sqrt(cassettePasses(view))

/** The hiss in dB: the knob, and how much of it is let through. */
export function cassetteHissDb(view: DisplayView, through: number): number {
  const hiss = view.value('hiss')
  return hiss > 0 && through > 0 ? -48 + 40 * Math.log10(hiss) + gainToDb(through) : -120
}

/** `SmallBox`: how much less a channel, a group and the sum keep of what tells the sides apart, in dB. */
const SMALL = [0.4, 1.2, 3] as const

/** What one side hears of the other at `hz`, in dB: what leaks, the highs first, and what the small box draws together. */
export function cassetteLeakDb(view: DisplayView, hz: number): number {
  const leak = view.value('leak')
  const passes = cassettePasses(view)
  const across = Math.min(-60 + 43 * Math.sqrt(leak) + 10 * Math.log10(passes), -12)
  const heard = leak > 0 ? Math.min(dbToGain(across) * Math.hypot(1, hz / 3500), 0.5) : 0
  const small = dbToGain(-SMALL[clamp(Math.round(view.value('place')), 0, 2)])
  return gainToDb(Math.max(deskShare(view) * (heard + (1 - small) / (1 + small)), 1e-6))
}

/** The share of a wave the small amplifiers cut off when a sound of this peak comes in. */
export function cassetteCut(view: DisplayView, peak: number): number {
  const over = (peak * view.value('amount') * dbToGain(view.value('gain'))) / RAIL
  return deskShare(view) * (1 - 1 / Math.sqrt(1 + 0.7 * over * over))
}

// --- The balance of the whole ----------------------------------------------------------

/** `SmallBox`: where its regions part, and `kPlaces` at rest. */
export const CASSETTE_REGIONS: DeskRegions = {
  corners: [90, 600, 3800],
  rest: [
    [-1, 0.6, 2.1, 2.1],
    [0.2, 0.9, 1, 1.9],
    [-1.8, 0.7, 2, 0.2],
  ],
}
