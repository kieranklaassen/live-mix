// The arithmetic of the Iron Desk display, which is the device's own
// (`cpp/devices/iron-desk/`; the constants carry its names): the equaliser of
// coils, what the transistors hold of a loud sound, what the iron gives the
// lows, and how full a core gets.

import { clamp, dbToGain, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { highShelfDb, lowShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

// --- The device's numbers ------------------------------------------------------

/** `coils.h` */
export const IRON_LOW_HZ = [35, 60, 110, 220] as const
export const IRON_MIDDLE_HZ = [360, 700, 1600, 3200, 4800, 7200] as const
export const IRON_CUT_HZ = [0, 50, 80, 160, 300] as const
export const IRON_HIGH_HZ = 12000
/** `CoilBell`: how much of what the coil loses turns into resistance. */
const LOSS = 0.6
/** `WorkingPoint`: the middle that comes forward, and where and how the pair gives way. */
const FROM_HZ = 250
const TO_HZ = 3200
const GIVES = 0.6
const HOLDS = 0.26
const LOST = 0.03
/** `OutputIron`: its corner, its inductance and its bloom. */
const CORNER_HZ = 14
const CORNER_Q = 0.75
const BEST_FLUX = 0.33
const BLOOM_HZ = 130
const WARM = 0.02
const BLOOM = 0.52
const HALF = 0.158
/** `steel_iron(0.9)`: where a sine at full scale fills the core. */
const FULL_HZ = 90 * 2 ** (-2 * 0.9)
/** `IronDesk`: the peak of a sound at home by which the gain is given back, and how much of it is. */
const SET_BY = 0.15
const GIVEN_BACK = 0.6

const choice = (view: DisplayView, name: string, most: number): number =>
  clamp(Math.round(view.value(name)), 0, most)
export const ironPlace = (view: DisplayView, name: string, places: readonly number[]): number =>
  places[choice(view, name, places.length - 1)]

// --- Complex numbers, as pairs ------------------------------------------------------

type Turn = readonly [number, number]
const times = (a: Turn, b: Turn): Turn => [a[0] * b[0] - a[1] * b[1], a[0] * b[1] + a[1] * b[0]]
const over = (a: number, b: Turn): Turn => {
  const size = b[0] * b[0] + b[1] * b[1]
  return [(a * b[0]) / size, (-a * b[1]) / size]
}
const plus = (a: Turn, b: Turn, much = 1): Turn => [a[0] + much * b[0], a[1] + much * b[1]]
const dbOf = (a: Turn): number => gainToDb(Math.hypot(a[0], a[1]))
const ONE: Turn = [1, 0]
/** What a pole of the first order at `corner` lets through under it. */
const under = (hz: number, corner: number): Turn => over(1, [1, hz / corner])
/** What a pair of poles at `corner` lets through over it. */
const above = (hz: number, corner: number, q: number): Turn => {
  const f = hz / corner
  return times([-f * f, 0], over(1, [1 - f * f, f / q]))
}

// --- The equaliser ----------------------------------------------------------------

/** The coil of the middle at `hz`: what it adds, as the current through it, and how much of that is there, 0..1. */
function coilAt(hz: number, at: number, db: number, given: number): { gain: Turn; share: number } {
  const root = dbToGain(Math.abs(db) / 2)
  // `middle_q`: a coil for a high note is narrower, and a small move is wider than a large one.
  const q = 0.95 * (at / 1000) ** 0.28 * (0.6 + 0.4 * clamp(Math.abs(db) / 18, 0, 1))
  const wide = 1 / (q * root)
  const gain = root * root
  const resist = db < 0 ? wide * gain : wide
  const add = (db < 0 ? 1 / gain - 1 : gain - 1) * resist
  const f = hz / at
  const current = over(1, [resist * (1 + LOSS * given), f / (1 + given) - 1 / f])
  return { gain: plus(ONE, current, add), share: Math.hypot(current[0], current[1]) * resist }
}

/** The middle alone, in dB; `given` is how much of its inductance the coil has lost. */
export const ironMiddleDb = (hz: number, at: number, db: number, given = 0): number =>
  db === 0 ? 0 : dbOf(coilAt(hz, at, db, given).gain)
/** How much of the middle's coil works at `hz`, 0..1. */
export const ironMiddleShare = (hz: number, at: number, db: number, given = 0): number =>
  db === 0 ? 0 : clamp(coilAt(hz, at, db, given).share, 0, 1)

/** The low cut: 18 dB an octave under its corner, 3 dB at it. */
export function ironCutDb(hz: number, at: number): number {
  return at > 0 ? dbOf(above(hz, at, 1)) - 10 * Math.log10(1 + (at / hz) ** 2) : 0
}

/** The whole equaliser at `hz`, in dB, less the band named in `without`. */
export function ironCurveDb(view: DisplayView, hz: number, without = '', given = 0): number {
  const db = (name: string): number => (name === without ? 0 : view.value(name))
  return (
    ironCutDb(hz, ironPlace(view, 'lowCut', IRON_CUT_HZ)) +
    lowShelfDb(hz, ironPlace(view, 'lowAt', IRON_LOW_HZ), db('low'), 1.05) +
    ironMiddleDb(hz, ironPlace(view, 'middleAt', IRON_MIDDLE_HZ), db('middle'), given) +
    highShelfDb(hz, IRON_HIGH_HZ, db('high'), 0.6)
  )
}

// --- What the desk does with it ------------------------------------------------------

/** `parts_of`: how much of each part a place has. */
const PARTS = [
  { input: 1, strip: 1, sum: 0, output: 0.5 },
  { input: 0, strip: 1, sum: 1, output: 0.7 },
  { input: 0, strip: 0, sum: 1, output: 1 },
] as const
const partsOf = (view: DisplayView) => PARTS[choice(view, 'place', 2)]
const shareOf = (heat: number): number => clamp(heat, 0, 1)

/** How hard the iron at the output is driven: 1 is the sum's, as it was built. */
export function ironDrive(view: DisplayView): number {
  const knob = view.value('iron')
  const drive = knob <= 0.5 ? 2 * knob : 2 ** (4 * (knob - 0.5))
  return view.value('amount') * (0.4 + 0.6 * partsOf(view).output) * drive
}

/** How full a sine of `level` (1 is full scale) behind the pair makes the core: twice as full an octave lower. */
export const ironFlux = (hz: number, level: number, drive: number): number =>
  (level * drive * FULL_HZ) / Math.max(hz, CORNER_HZ)

/** The share of the lows that is given on top when the core is filled to `flux`. */
export function ironBloom(flux: number): number {
  const part = (flux / HALF) ** 6
  return WARM + (BLOOM - WARM) * (part / (part + 1))
}

/** What the pair leaves of a swing, in full scale. */
const leaves = (swing: number): number => (1 + (swing / GIVES) ** 2) ** -HOLDS

/** What the desk is doing: `held` in dB, `forward` and `rounded` as shares, `flux` 1 at a full core. */
export interface IronNow {
  held: number
  forward: number
  rounded: number
  flux: number
  /** How much of its inductance the middle's coil has lost. */
  coil: number
}

/** The desk before a sound: what is quiet comes through a little louder, by what is given back. */
export function ironAtRest(view: DisplayView): IronNow {
  const { strip, sum } = partsOf(view)
  const amount = view.value('amount')
  const swing = SET_BY * Math.min(amount * (1 - sum * (0.2 - 0.1 * strip)), 1)
  const left = leaves(swing * dbToGain(view.value('gain'))) / leaves(swing)
  const most = GIVEN_BACK * (1 - 0.7 * sum)
  const stage = Math.max(strip * (1 - 0.65 * sum), sum * (0.7 - 0.25 * strip))
  return {
    held: -most * gainToDb(1 + shareOf(amount) * (left - 1)),
    forward: 0,
    rounded: LOST * shareOf(amount * stage),
    flux: 0,
    coil: 0,
  }
}

/** What the desk makes of `hz` now, in dB, behind its equaliser. */
export function ironTurnDb(view: DisplayView, hz: number, now: IronNow): number {
  // The pair: the middle forward, a little of the top lost.
  const low = under(hz, TO_HZ)
  const middle = plus(low, times(low, under(hz, FROM_HZ)), -1)
  const top = plus(ONE, low, -1)
  const pair = plus(plus(ONE, middle, now.forward), top, -now.rounded)
  // The iron: its corner, which sinks as the grains let go, and its bloom.
  const amount = view.value('amount')
  const drive = ironDrive(view)
  if (drive <= 0) return now.held + dbOf(pair)
  const output = shareOf(amount) * Math.min(1, (2 * drive) / amount)
  const grain = (now.flux / BEST_FLUX) ** 2
  const more = Math.sqrt(1 + grain * Math.exp(1 - grain))
  const bloom = plus(ONE, under(hz, BLOOM_HZ), ironBloom(now.flux) * output)
  const corner = above(hz, CORNER_HZ / more, CORNER_Q * more)
  const last = plus([1 - output, 0], corner, output)
  return now.held + dbOf(pair) + dbOf(bloom) + dbOf(last)
}

// --- The balance of the whole ----------------------------------------------------------

/** `Weight`: where its regions part, and `kPlaces` at rest. */
export const IRON_REGIONS: DeskRegions = {
  corners: [130, 520, 3600],
  rest: [
    [-0.4, 2.3, 0.9, 0.9],
    [0.2, 1.4, 0, 0.6],
    [2.4, 1.6, -0.6, 1],
  ],
}
