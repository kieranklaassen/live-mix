// The truth of the Glue Desk display, held to the compiled device at 48 kHz:
// the curve, what the compressor holds, where a loud sound has the curve, the
// threads, and the points that can be taken hold of.

import { describe, expect, it } from 'vitest'

import { GLUE_DESK_PARAMS } from '../../dsp/devices/glue-desk.gen'
import { fft } from '../../dsp/__tests__/render-support'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { GLUE_DESK_FACES, glueLean } from '../components/displays/glue-desk'
import { REGION_METERS } from '../components/displays/desk-regions'
import * as law from '../components/displays/glue-desk-law'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = GLUE_DESK_FACES['glue-desk']
const params = GLUE_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })
const METERS = [
  'reduction',
  'give',
  'level',
  'turn',
  'kept',
  'bent',
  'deepBy',
  'thickBy',
  'middleBy',
  'topBy',
] as const
type Readings = Record<(typeof METERS)[number], number>

/** The left side of the device on a sound, and its readings after the last block. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('glue-desk', RATE)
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

describe('glue-desk: the curve', () => {
  it.each<Values>([
    { lowCut: 60, low: 9, lowAt: 120, lowMid: -8, lowMidAt: 500, high: 7, highAt: 6000 },
    { ends: 1, low: -10, highMid: 13, highMidAt: 2500, highMidWidth: 0.6, high: 12 },
    { lowCut: 18, lowMid: 6, lowMidWidth: 3, highMid: -12, highMidWidth: 2 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its equaliser, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.7, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 32768).map((value) => value * 2)
    const im = new Float64Array(32768)
    fft(re, im)
    for (const hz of [30, 60, 120, 250, 500, 1200, 2500, 6000, 12000]) {
      const bin = Math.round((hz * 32768) / RATE)
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn = law.glueCurveDb(view(values), (bin * RATE) / 32768)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.7)
    }
  })
})

describe('glue-desk: the hand', () => {
  it.each<[Values, number]>([
    [{ threshold: -14, ratio: 3 }, -8],
    [{ gain: 8, threshold: -10, ratio: 6 }, -12],
    [{ place: 1, threshold: -16, ratio: 2 }, -8],
    [{ place: 2, gain: 6, threshold: -12, ratio: 4 }, -12],
  ])('holds a level that stays by what the threads at rest lean by: %o', async (values, db) => {
    const { now } = await played(values, 3, (n) => 10 ** (db / 20) * tone(500, n))
    const drawn = law.glueHoldDb(view(values), db)
    expect(drawn).toBeGreaterThan(2)
    expect(Math.abs(-now.reduction - drawn), `${now.reduction} drawn ${drawn}`).toBeLessThan(0.6)
  })
  it.each<[Values, number]>([
    [{ threshold: -20, ratio: 4 }, 400],
    [{ threshold: -18, ratio: 8, highMid: 6 }, 1000],
    [{ place: 2, gain: 8, threshold: -12, ratio: 4 }, 150],
  ])('has every pitch where the heavy line is: %o', async (values, loud) => {
    const probes = [90, 300, 3000, 12000]
    const { out, now } = await played(values, 2.5, (n) =>
      probes.reduce((sum, hz) => sum + 0.002 * tone(hz, n), 0.25 * tone(loud, n)),
    )
    const from = out.length - RATE
    const hold = now.give - now.reduction
    expect(hold).toBeGreaterThan(4)
    for (const hz of probes) {
      let [a, b] = [0, 0]
      for (let n = 0; n < RATE; n++) {
        a += out[from + n] * tone(hz, n)
        b += out[from + n] * tone(hz, n + RATE / hz / 4)
      }
      const heard = 20 * Math.log10(Math.hypot(a, b) / (RATE / 2) / 0.002)
      const drawn =
        law.glueCurveDb(view(values), hz) +
        law.glueTurnDb(hz, now.turn + hold, hold) +
        balanceDb(hz, law.GLUE_REGIONS, now)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(1.2)
    }
  })
  it('lets a quiet sound come through where the tips end', async () => {
    const pushed: Values = { gain: 9, threshold: -12, ratio: 4 }
    const all = [pushed, { amount: 0.5, makeup: 6, threshold: -24 }, { place: 2, gain: -6 }]
    for (const values of all) {
      const { out, now } = await played(values, 0.5, (n) => 0.002 * tone(1000, n))
      const heard = 20 * Math.log10(Math.max(...out.slice(-4800)) / 0.002)
      const drawn = law.glueMadeDb(view(values)) + balanceDb(1000, law.GLUE_REGIONS, now)
      expect(Math.abs(heard - drawn)).toBeLessThan(0.3)
    }
  })
})

describe('glue-desk: the threads', () => {
  /** The balance as it is read while a channel hears a sound at home. */
  const REST = Object.fromEntries(
    REGION_METERS.map((name, region) => [name, law.GLUE_REGIONS.rest[0][region]]),
  )
  /** Each thread as its top, its foot and how thick it is there. */
  const threads = (meters: Partial<Readings>) =>
    drawnPaths(
      runDisplay(display, params, 2, { meters: { ...REST, ...meters }, signal: testSignal() }),
    )
      .filter(({ colour, points }) => colour === PLAIN_COLOURS.accent && points.length > 15)
      .map(({ points }) => {
        const [right, left] = points.slice(points.length / 2 - 1)
        const [[x, top], foot] = [points[0], (right[0] + left[0]) / 2]
        return { x, top, foot, thick: right[0] - left[0] }
      })
  it('all lean by one share, which grows with what is held', () => {
    for (const held of [2, 6, 12]) {
      const drawn = threads({ reduction: -held, turn: -held })
      const middle = (drawn[0].x + drawn[drawn.length - 1].x) / 2
      for (const { x, foot } of drawn)
        expect(foot - middle).toBeCloseTo((x - middle) * (1 - glueLean(held)), 0)
    }
    expect(glueLean(12)).toBeGreaterThan(glueLean(6))
  })
  it('stand still where a quiet sound comes through, and thicken with what a passage has left', () => {
    const [light, deep] = [threads({}), threads({ reduction: -9, turn: -9 })]
    deep.forEach(({ top }, index) => expect(Math.abs(top - light[index].top)).toBeLessThan(0.2))
    const kept = threads({ reduction: -9, turn: -9, kept: 8 })
    kept.forEach(({ thick }, index) => expect(thick).toBeGreaterThanOrEqual(deep[index].thick))
    expect(threads({ reduction: -3, turn: -3, kept: 3 })[0].thick).toBeGreaterThan(2)
  })
})

describe('glue-desk: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it('sets each gain to what puts the curve under the hand', () => {
    for (const ends of [0, 1])
      for (const [key, wanted] of Object.entries({ low: 9, lowMid: -7, highMid: 6, high: -8 })) {
        const values = { low: 3, lowMid: 4, high: -2, ends, [key]: wanted }
        const there = at(key, values)
        const set = at(key, { ...values, [key]: 0 }).drag(there.x, there.y)
        expect(set[key], key).toBeCloseTo(wanted, 2)
      }
  })
  it('moves a band to its place, widens it with the wheel, and picks a strip', () => {
    expect(at('low').drag(at('low', { lowAt: 300 }).x, 50).lowAt).toBeCloseTo(300, 0)
    expect(at('high').drag(0, 50).highAt).toBe(params.highAt.min)
    expect(at('highMid').wheel?.(6)).toEqual({ highMidWidth: 2.4 })
    expect(at('strip').drag(500, 90).strip).toBe(32)
  })
})
