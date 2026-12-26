// The truth of the Iron Desk display, held to the compiled device at 48 kHz:
// the curve, what a held sound has left of it, the rings, and the points that
// can be taken hold of.

import { describe, expect, it } from 'vitest'

import { IRON_DESK_PARAMS } from '../../dsp/devices/iron-desk.gen'
import { fft } from '../../dsp/__tests__/render-support'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { deskLayout, deskX } from '../components/displays/desk-parts'
import { IRON_DESK_FACES } from '../components/displays/iron-desk'
import {
  IRON_REGIONS,
  ironAtRest,
  ironCurveDb,
  ironDrive,
  ironFlux,
  ironTurnDb,
} from '../components/displays/iron-desk-law'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = IRON_DESK_FACES['iron-desk']
const params = IRON_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })
const METERS = [
  'level',
  'flux',
  'coil',
  'held',
  'forward',
  'rounded',
  'bent',
  'deepBy',
  'thickBy',
  'middleBy',
  'topBy',
] as const
type Readings = Record<(typeof METERS)[number], number>

/** The left side of the device on a sound, and its readings after the last block. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('iron-desk', RATE)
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
  const now = Object.fromEntries(
    METERS.map((name, index) => [name, device.device_meter?.(index) ?? 0]),
  ) as Readings
  return { out, now }
}
const tone = (hz: number, frame: number): number => Math.sin((2 * Math.PI * hz * frame) / RATE)

describe('iron-desk: the curve', () => {
  it.each<Values>([
    { lowCut: 2, low: 9, lowAt: 2, middle: -8, middleAt: 1, high: 7 },
    { low: -10, lowAt: 3, middle: 13, middleAt: 2, high: -12 },
    { lowCut: 4, low: 5, lowAt: 0, middle: 5, middleAt: 4, high: 3 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its equaliser, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.7, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 32768).map((value) => value * 2)
    const im = new Float64Array(32768)
    fft(re, im)
    for (const hz of [40, 80, 160, 360, 700, 1600, 3200, 6000, 12000]) {
      const bin = Math.round((hz * 32768) / RATE)
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn = ironCurveDb(view(values), (bin * RATE) / 32768)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.7)
    }
  })
})

describe('iron-desk: the heavy line', () => {
  it.each<[Values, number]>([
    [{ gain: 10 }, 400],
    [{ gain: 6, middle: 12, middleAt: 2 }, 1600],
    [{ place: 2, gain: 6, iron: 0.8 }, 50],
  ])('is what a loud tone leaves of the quiet ones beside it: %o', async (values, loud) => {
    const probes = [90, 300, 3000, 9000]
    const { out, now } = await played(values, 2.5, (n) =>
      probes.reduce((sum, hz) => sum + 0.002 * tone(hz, n), 0.25 * tone(loud, n)),
    )
    const from = out.length - RATE
    for (const hz of probes) {
      let [a, b] = [0, 0]
      for (let n = 0; n < RATE; n++) {
        a += out[from + n] * tone(hz, n)
        b += out[from + n] * tone(hz, n + RATE / hz / 4)
      }
      const heard = 20 * Math.log10(Math.hypot(a, b) / (RATE / 2) / 0.002)
      const drawn =
        ironCurveDb(view(values), hz, '', now.coil) +
        ironTurnDb(view(values), hz, now) +
        balanceDb(hz, IRON_REGIONS, now)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(1.2)
    }
  })
  it('stands before a sound where a quiet one comes through', async () => {
    for (const values of [{ gain: 0 }, { gain: 16 }, { gain: 12, place: 1 }] as Values[]) {
      const { out, now } = await played(values, 0.5, (n) => 0.002 * tone(1000, n))
      const heard = 20 * Math.log10(Math.max(...out.slice(-4800)) / 0.002)
      const drawn =
        ironTurnDb(view(values), 1000, ironAtRest(view(values))) +
        balanceDb(1000, IRON_REGIONS, now)
      expect(Math.abs(heard - drawn), `${heard} drawn ${drawn}`).toBeLessThan(0.3)
    }
  })
})

describe('iron-desk: the rings', () => {
  const rings = (meters: Partial<Readings>, values: Values = {}) =>
    drawnPaths(runDisplay(display, params, 1.5, { meters, values, signal: testSignal() }))
      .filter(
        ({ kind, colour, points }) =>
          kind === 'fill' && colour === PLAIN_COLOURS.accent && points.length > 20,
      )
      .map(({ points }) => {
        const ys = points.map(([, y]) => y)
        return Math.max(...ys) - Math.min(...ys)
      })
  it('are told the flux of the core, twice as full an octave down', async () => {
    const values = { place: 2, iron: 0.5 }
    const flux = async (hz: number) => (await played(values, 2, (n) => 0.12 * tone(hz, n))).now.flux
    const [low, high] = [await flux(60), await flux(120)]
    expect(low / high).toBeGreaterThan(1.7)
    expect(low / ironFlux(60, 0.12, ironDrive(view(values)))).toBeGreaterThan(0.8)
    expect(low / ironFlux(60, 0.12, ironDrive(view(values)))).toBeLessThan(1.3)
  })
  it('grow with the flux and close as the core fills', () => {
    const calm = rings({ flux: 0.05 })
    const full = rings({ flux: 0.5 })
    expect(Math.max(...full)).toBeGreaterThan(2 * Math.max(...calm))
    // A closed ring has a second half, behind the wire.
    expect(full.length).toBeGreaterThan(calm.length)
    expect(rings({ flux: 0 })).toEqual([])
  })
  it('stand in fine turns where the sound is, from a quiet one on, taller as it grows', () => {
    // A tone at 500 Hz alone, at home and 40 dB under it, and nothing the iron would tell of.
    const turns = (db: number) => {
      const spectrum = new Float32Array(1024).fill(-120)
      for (let bin = 19; bin < 24; bin++) spectrum[bin] = db
      const signal = { ...testSignal(0.01, 0.01), spectrum }
      return drawnPaths(runDisplay(display, params, 1.5, { signal }))
        .filter(
          ({ kind, colour, points }) =>
            kind === 'fill' && colour === PLAIN_COLOURS.ink && points.length > 20,
        )
        .map(({ points }) => {
          const ys = points.map(([, y]) => y)
          return { x: points[0][0], tall: Math.max(...ys) - Math.min(...ys) }
        })
    }
    const [home, quiet, none] = [turns(-18), turns(-58), turns(-120)]
    const most = (all: { tall: number }[]) => Math.max(...all.map(({ tall }) => tall))
    expect(most(quiet)).toBeGreaterThan(3)
    expect(most(home)).toBeGreaterThan(most(quiet) + 5)
    expect(none).toEqual([])
    const { field } = deskLayout({ width: 128, height: 100 })
    for (const { x } of home) expect(Math.abs(x - deskX(500, field))).toBeLessThan(25)
  })
  it('open round the band of the middle as its coil gives way', () => {
    expect(rings({ coil: 0.5 }, { middle: 12 }).length).toBeGreaterThan(4)
    expect(rings({ coil: 0.5 }, { middle: 0 })).toEqual([])
  })
})

describe('iron-desk: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it.each<[string, number]>([
    ['low', 9],
    ['middle', -7],
    ['high', 6],
  ])('sets %s to what puts the curve under the hand', (key, wanted) => {
    const values = { low: 3, middle: 4, high: -2, [key]: wanted }
    const there = at(key, values)
    expect(at(key, { ...values, [key]: 0 }).drag(there.x, there.y)[key]).toBeCloseTo(wanted, 2)
  })
  it('moves the lows and the middle from place to place', () => {
    expect(at('low').drag(at('low', { lowAt: 3 }).x, 50).lowAt).toBe(3)
    expect(at('middle').drag(at('middle', { middleAt: 5 }).x, 50).middleAt).toBe(5)
    expect(at('strip').drag(500, 90).strip).toBe(32)
  })
})
