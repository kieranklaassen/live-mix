// The arithmetic of the Punch Desk display, which is the device's own
// (`cpp/devices/punch-desk/`; the constants carry its names): the three bands,
// what a front is given on top and how the output iron rings with it, and how
// much of a wave the amplifier bends away.

import { clamp, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, gripQ, highShelfDb, lowShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

// --- The device's numbers ------------------------------------------------------

export const PUNCH_LOW_HZ = [50, 100, 200, 300, 400] as const
export const PUNCH_MIDDLE_HZ = [400, 800, 1500, 3000, 5000] as const
export const PUNCH_HIGH_HZ = [5000, 7000, 10000, 12500, 20000] as const
/** `kFullDb` and `kFullQ`: a bell's width at its most, and at what gain. */
const FULL_DB = 12
const FULL_Q = 1.7
/** `kFirst`: what a full supply gives a front on top. */
const FIRST = 0.55
/** `Ring::kHz` and `kQ`: where the winding rings with no step, and how broadly. */
export const RING_HZ = 8000
const RING_Q = 0.75
/** `Middle::kHz`: what is over it goes round the bend. */
export const MIDDLE_HZ = 2600
/** Where the iron is filled by a full level; the core fills with the wave's length. */
export const punchCoreHz = (iron: number): number => 17 + 40 * iron ** 2 + 15 * iron ** 4
/** The current of a hard front out of silence (`Supply::front` at its most, under a loud stroke). */
export const PUNCH_HARD_FRONT = 0.5

export const choice = (view: DisplayView, name: string, places: readonly number[]): number =>
  places[clamp(Math.round(view.value(name)), 0, places.length - 1)]

/** Where the iron rings: an octave lower with Iron at its top. */
export const punchRingHz = (iron: number): number => RING_HZ * 2 ** -clamp(iron, 0, 1)

/** What a front of a given current gets on top, in dB. */
export const punchLiftDb = (snap: number, front: number): number =>
  gainToDb(1 + FIRST * snap * front)

/** How high the ring stands for that front, as the device adds it at the middle of the ring. */
export function punchRingHeight(view: DisplayView, snap: number, front: number): number {
  const iron = view.value('iron')
  const amount = view.value('amount')
  const share = Math.min(amount, 1) * Math.min(4 * Math.min(amount, 8 * iron * iron), 1)
  const near = [1.2, 0.96, 0.6][clamp(Math.round(view.value('place')), 0, 2)]
  const free = snap * (0.66 + snap) * (0.3 + 1.4 * iron) * front
  return share * near * (iron * (0.055 + 0.15 * iron * iron) + free / (1 + 0.6 * free))
}

/** The ring's hump of a height, in dB at `hz`. */
export function punchRingDb(hz: number, at: number, height: number): number {
  const off = RING_Q * (hz / at - at / hz)
  const under = 1 + off * off
  return 10 * Math.log10((1 + height / under) ** 2 + ((height * off) / under) ** 2)
}

/** The share of a wave the amplifier bends away when it fills it to `lean` of its rail (its knee is one long slope). */
export function punchBent(lean: number): number {
  const u = clamp(lean, 0, 2) / 2
  return u * u * (1 - 0.5 * u)
}

/** The three bands at one frequency, in dB; `without` leaves one out. */
export function punchCurveDb(view: DisplayView, hz: number, without = ''): number {
  const shelves = view.value('shelves') >= 0.5
  const bell = (at: number, db: number): number => bellDb(hz, at, db, gripQ(FULL_Q, db, FULL_DB))
  let sum = 0
  if (without !== 'low') {
    const at = choice(view, 'lowAt', PUNCH_LOW_HZ)
    sum += shelves ? lowShelfDb(hz, at, view.value('low')) : bell(at, view.value('low'))
  }
  if (without !== 'middle')
    sum += bell(choice(view, 'middleAt', PUNCH_MIDDLE_HZ), view.value('middle'))
  if (without !== 'high') {
    const at = choice(view, 'highAt', PUNCH_HIGH_HZ)
    sum += shelves ? highShelfDb(hz, at, view.value('high')) : bell(at, view.value('high'))
  }
  return sum
}

// --- The balance of the whole ----------------------------------------------------------

/** `Front`: where its regions part, and `kPlaces` at rest. */
export const PUNCH_REGIONS: DeskRegions = {
  corners: [110, 600, 4000],
  rest: [
    [-2.3, -0.9, 2.1, -1.9],
    [-0.5, -0.2, -0.1, -0.5],
    [-1.6, -0.6, 0.6, 0.2],
  ],
}
