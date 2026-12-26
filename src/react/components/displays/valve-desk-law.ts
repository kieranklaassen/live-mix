// The arithmetic of the Valve Desk display, which is the device's own
// (`cpp/devices/valve-desk/`; the constants carry its names): the passive
// circuit of the lows, the hill and the slope of the air, what the desk gives
// back for what its valves hold down, and what is left of each frequency once
// a valve has slid down by so many dB.

import { clamp, dbToGain, gainToDb, lerp } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, highShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

// --- The device's numbers ------------------------------------------------------

export const VALVE_LOW_HZ = [30, 60, 100] as const
export const VALVE_AIR_HZ = [8000, 12000, 16000] as const
/** `PassiveLows`: what the divider loses, and where each capacitor lets go, in marked frequencies. */
const LOSS = 5.6
const BOOST_REACH = 4.5
const CUT_REACH = 8
/** `SlidingValve`: from where the grid conducts, and the least it leaves of the gain. */
const CONDUCT = 0.2
const LEAST = 0.16
/** Under the first the cathode's feedback holds the lows; over the second a shut valve loses the top. */
const DEEP_HZ = 170
const ROUND_HZ = 5000
/** `ValveDesk`: how far Soften slides, the most that is given back, and where music at home holds the grid. */
const SLIDE_MOST = 12
const LIFT_MOST = 2.8
const MUSIC = 0.22
const GLOW_WARMS = 2.2
const GLOW_ROUNDS = 1.2
/** `Lean::feedback` and `Lean::edge` of a channel, a group and the sum. */
const FEEDBACK = [0.7, 0.6, 0.8] as const
const EDGE = [0.4, 0.45, 0.25] as const

export const valveChoice = (view: DisplayView, name: string, places: readonly number[]): number =>
  places[clamp(Math.round(view.value(name)), 0, places.length - 1)]

// --- The equaliser ----------------------------------------------------------------

/** The two pots of the lows in their one divider, in dB at `hz`; `at` is the marked frequency. */
export function valveLowsDb(hz: number, boostDb: number, cutDb: number, at: number): number {
  const up = dbToGain(clamp(boostDb, 0, 14))
  // Each arm: a pot with its capacitor across it, as a real and an imaginary part.
  const arm = (pot: number, farads: number): readonly [number, number] => {
    const turn = (hz / at) * pot * farads
    const under = pot / (1 + turn * turn)
    return [under, -turn * under]
  }
  const boost = arm((LOSS * (up - 1)) / (LOSS - up), 1 / BOOST_REACH)
  const cut = arm(LOSS * (dbToGain(clamp(cutDb, 0, 24)) - 1), 1 / (CUT_REACH * LOSS))
  const whole = Math.hypot(LOSS + boost[0] + cut[0], boost[1] + cut[1])
  return gainToDb((LOSS * Math.hypot(1 + boost[0], boost[1])) / whole)
}

/** The air: a hill as broad as Air width has it, or, turned down, a slope half down an octave lower. */
export function valveAirDb(hz: number, db: number, at: number, wide: number): number {
  return db < 0 ? highShelfDb(hz, 0.5 * at, db, 0.5) : bellDb(hz, at, db, 1.8 * 2 ** (-2.6 * wide))
}

/** The whole equaliser at one frequency, in dB; `set` puts other values in the knobs' place. */
export function valveCurveDb(
  view: DisplayView,
  hz: number,
  set: Readonly<Record<string, number>> = {},
): number {
  const value = (name: string): number => set[name] ?? view.value(name)
  return (
    valveLowsDb(hz, value('lowBoost'), value('lowCut'), valveChoice(view, 'lowAt', VALVE_LOW_HZ)) +
    valveAirDb(hz, value('air'), valveChoice(view, 'airAt', VALVE_AIR_HZ), view.value('airWidth'))
  )
}

// --- What gives way -----------------------------------------------------------------

/** What the desk gives back for what its valves hold down: a quiet sound comes forward by this, in dB. */
export function valveLiftDb(view: DisplayView): number {
  const amount = view.value('amount')
  const drive = (amount > 1 ? amount * amount : amount) * dbToGain(view.value('gain'))
  const bias = SLIDE_MOST * view.value('soften') ** 2 * Math.max(0, MUSIC * drive - CONDUCT)
  const lift = Math.min((1 + bias) / (1 + LEAST * bias), LIFT_MOST)
  return gainToDb(1 + Math.min(amount, 1) * (lift - 1))
}

/**
 * What is left of `hz`, in dB, when the valves are down by `softened`: the
 * lows lose less than the middle, because the feedback that held them goes
 * with the gain, and the top loses more.
 */
export function valveLeftDb(view: DisplayView, hz: number, softened: number): number {
  const gain = dbToGain(-softened)
  const place = clamp(Math.round(view.value('place')), 0, 2)
  const warm = view.value('glow') - 0.4
  const feedback = FEEDBACK[place] * (1 + GLOW_WARMS * warm)
  const shut = EDGE[place] * (1 + GLOW_ROUNDS * warm) * (1 - gain)
  const deep = (gain * (1 + feedback)) / (1 + feedback * gain)
  const low = hz / DEEP_HZ
  const under = (deep - gain) / (1 + low * low)
  const high = hz / ROUND_HZ
  const over = (shut * high) / (1 + high * high)
  return (
    gainToDb(Math.hypot(gain + under, low * under)) + gainToDb(Math.hypot(1 - over * high, over))
  )
}

/** The share of a wave a valve bends away when it is filled to `lean` of its rail; its knee is one long slope. */
export function valveBent(lean: number): number {
  const u = clamp(lean, 0, 2) / 2
  return u * u * (1 - 0.5 * u)
}

/** How bright the valves glow, 0..1: the knob, and none where there is no desk. */
export const valveWarmth = (view: DisplayView): number =>
  Math.min(view.value('amount'), 1) * lerp(0.45, 1, view.value('glow'))

// --- The balance of the whole ----------------------------------------------------------

/** `Breath`: where its regions part, and `kPlaces` at rest. */
export const VALVE_REGIONS: DeskRegions = {
  corners: [90, 480, 4500],
  rest: [
    [-1.5, 2.6, 0.6, 0.2],
    [1.2, 1, 0, 2.1],
    [-0.5, 1, 0.1, 2],
  ],
}
