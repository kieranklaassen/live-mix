// The truth of the Broadcast Desk display, held to the compiled device at
// 48 kHz: the equaliser's curve against the sound of one click, the line and
// its limit at rest against what a tone comes out with, what is drawn from the
// readings, and the points that can be taken hold of.

import { describe, expect, it } from 'vitest'

import { BROADCAST_DESK_PARAMS } from '../../dsp/devices/broadcast-desk.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { fft } from '../../dsp/__tests__/render-support'
import { PLAIN_COLOURS } from '../components/display-kit'
import { BROADCAST_DESK_FACES, restLimitDb } from '../components/displays/broadcast-desk'
import {
  BROADCAST_REGIONS,
  broadcastCurveDb,
  broadcastLift,
  heldAt,
  liftDb,
} from '../components/displays/broadcast-desk-law'
import { deskLayout, deskY } from '../components/displays/desk-parts'
import { regionsAtRest, regionsDb } from '../components/displays/desk-regions'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = BROADCAST_DESK_FACES['broadcast-desk']
const params = BROADCAST_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })
const METERS = [
  'reduction',
  'lean',
  'flux',
  'turn',
  'stands',
  'deepBy',
  'thickBy',
  'middleBy',
  'topBy',
] as const
type Readings = Record<(typeof METERS)[number], number>
const STILL = Object.fromEntries(METERS.map((name) => [name, 0])) as Readings
const { field } = deskLayout(view({}))

/** The left side of the device on a sound, and its readings at the end. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('broadcast-desk', RATE)
  const { device } = loaded
  for (const [name, value] of Object.entries(values))
    loaded.set(params[name as keyof typeof params], value)
  const out = new Float64Array(Math.ceil((seconds * RATE) / BLOCK) * BLOCK)
  for (let done = 0; done < out.length; done += BLOCK) {
    for (const side of [device.device_in_left(), device.device_in_right()])
      loaded.view(side, BLOCK).set(Array.from({ length: BLOCK }, (_, i) => sound(done + i)))
    device.device_process(BLOCK)
    out.set(loaded.view(device.device_out_left(), BLOCK), done)
  }
  const meters = Object.fromEntries(
    METERS.map((name, index) => [name, device.device_meter?.(index) ?? 0]),
  ) as Readings
  return { out, meters }
}
const tone = (hz: number, db: number) => (frame: number) =>
  10 ** (db / 20) * Math.sin((2 * Math.PI * hz * frame) / RATE)
const peakDb = (out: Float64Array): number =>
  20 * Math.log10(out.slice(-9600).reduce((most, x) => Math.max(most, Math.abs(x)), 0))

describe('broadcast-desk: the curve', () => {
  it.each<Values>([
    { bass: 7, presence: -8, presenceAt: 600, narrow: 0.8, treble: 5 },
    { bass: -12, presence: 11, presenceAt: 3000, treble: -9, lowCut: 1 },
    { presence: 3, presenceAt: 5000, narrow: 0, treble: 14 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its equaliser, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.34, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 16384).map((value) => value * 2)
    const im = new Float64Array(16384)
    fft(re, im)
    for (const hz of [30, 60, 110, 250, 600, 1500, 3000, 5000, 8000, 12000]) {
      const bin = Math.round((hz * 16384) / RATE)
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn = broadcastCurveDb(view(values), (bin * RATE) / 16384)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.6)
    }
  })
  it('is lifted in the lows by the iron', async () => {
    const values = { place: 2, lean: 0, limit: 0 }
    const [low, middle] = await Promise.all(
      [45, 1000].map(async (hz) => {
        const { out, meters } = await played(values, 1.5, tone(hz, -24))
        return peakDb(out) - balanceDb(hz, BROADCAST_REGIONS, meters)
      }),
    )
    const lift = broadcastLift(view(values), 0)
    expect(low - middle).toBeCloseTo(liftDb(45, lift) - liftDb(1000, lift), 0)
  })
})

describe('broadcast-desk: the limit', () => {
  it.each<Values>([
    { limit: 20, ratio: 20, gain: 6 },
    { limit: 14, ratio: 3 },
    { limit: 24, ratio: 8, gain: -6 },
    { limit: 2 },
  ])('at rest lies where a tone comes to: %o', async (values) => {
    const own = { ...values, lean: 0, iron: 0 }
    const { out, meters } = await played(own, 3, tone(1000, -12))
    const { turn, room } = heldAt(view(own), -12 + (values.gain ?? 0))
    const held = peakDb(out) + 12 - balanceDb(1000, BROADCAST_REGIONS, meters)
    expect(Math.abs(held - turn), `${held} drawn ${turn}`).toBeLessThan(0.7)
    expect(Math.abs(meters.turn - turn)).toBeLessThan(0.7)
    // With no band turned the limit lies over the highest place of the balance.
    const gains = regionsAtRest(view(own), BROADCAST_REGIONS)
    const heights = Array.from({ length: 400 }, (_, i) =>
      regionsDb(20 * 1000 ** (i / 399), BROADCAST_REGIONS, gains),
    )
    expect(restLimitDb(view(own))).toBeCloseTo(turn + room + Math.max(...heights), 1)
  })

  const drawn = (values: Values, meters: Readings) => {
    const paths = drawnPaths(
      runDisplay(display, params, 2, { values, meters, signal: testSignal() }),
    )
    const heavy = paths.find(({ width, kind }) => kind === 'stroke' && width === 2.25)?.points ?? []
    const limit = paths.find(({ width, kind }) => kind === 'stroke' && width === 1.25)?.points ?? []
    const gold = paths.filter(({ kind, colour, alpha }) => {
      return kind === 'fill' && colour === PLAIN_COLOURS.accent && alpha > 0.5 && alpha < 1
    })
    return { hill: Math.min(...heavy.map(([, y]) => y)), limit: limit[0]?.[1], gold: gold.length }
  }
  it('comes down on the line as the sound grows, and what stands over it is held back', async () => {
    const values = { limit: 18, ratio: 12, gain: 6, iron: 0 }
    const loud = drawn(values, (await played(values, 2, tone(2800, -3))).meters)
    const soft = drawn(values, (await played(values, 2, tone(2800, -30))).meters)
    expect(loud.limit).toBeCloseTo(loud.hill, 0)
    expect(loud.limit).toBeGreaterThan(deskY(0, field))
    expect(loud.gold).toBe(1)
    expect(soft.hill - soft.limit).toBeGreaterThan(8)
    expect(soft.gold).toBe(0)
  })
  it('is never passed by the line, whatever is read', () => {
    let shown = 0
    for (const turn of [-20, 0, 9])
      for (const stands of [0, 0.1, 3]) {
        const { hill, limit } = drawn({}, { ...STILL, reduction: -4, flux: 1, turn, stands })
        if (limit === undefined) continue
        shown += 1
        expect(limit).toBeLessThanOrEqual(hill + 1)
      }
    expect(shown).toBeGreaterThan(0)
  })
})

describe('broadcast-desk: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it('sets a band up and down, and Presence across too', () => {
    const wanted = at('presence', { presence: 6, presenceAt: 900 })
    const set = at('presence').drag(wanted.x, wanted.y, {})
    expect(set.presence).toBeCloseTo(6, 3)
    expect(set.presenceAt / 900).toBeCloseTo(1, 2)
    expect(at('bass').drag(0, at('bass', { bass: 8 }).y, {}).bass).toBeCloseTo(8, 3)
    expect(at('presence').wheel?.(2).narrow).toBeCloseTo(0.35, 5)
  })
  it('sets the limit by where it lies at rest', () => {
    for (const limit of [6, 14, 22]) {
      const wanted = at('limit', { limit })
      expect(at('limit').drag(0, wanted.y, {}).limit).toBeCloseTo(limit, 1)
    }
  })
  it('takes the limit from nothing, and from where nothing of the desk is heard, by a hand that goes a little way', () => {
    for (const values of [{ limit: 0 }, { limit: 12, amount: 0 }, { limit: 0, amount: 0 }]) {
      const point = at('limit', values)
      const said = JSON.stringify(values)
      const still = point.drag(0, point.y, {}).limit
      expect(Math.abs(still - values.limit), said).toBeLessThan(0.05)
      const moved = point.drag(0, point.y + 12, {}).limit
      expect(moved, said).toBeGreaterThan(values.limit + 0.3)
      expect(moved, said).toBeLessThan(values.limit + 12)
    }
  })
})
