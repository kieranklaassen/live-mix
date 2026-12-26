// The truth of the Valve Desk display, held to the compiled device at 48 kHz:
// the curve, what a held sound has left of it, the glow, and the points that
// can be taken hold of.

import { describe, expect, it } from 'vitest'

import { VALVE_DESK_PARAMS } from '../../dsp/devices/valve-desk.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { fft } from '../../dsp/__tests__/render-support'
import { PLAIN_COLOURS } from '../components/display-kit'
import { deskLayout, deskY } from '../components/displays/desk-parts'
import { REGION_METERS } from '../components/displays/desk-regions'
import { VALVE_DESK_FACES } from '../components/displays/valve-desk'
import {
  VALVE_REGIONS,
  valveBent,
  valveCurveDb,
  valveLeftDb,
  valveLiftDb,
} from '../components/displays/valve-desk-law'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = VALVE_DESK_FACES['valve-desk']
const params = VALVE_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })
const METERS = ['softening', 'supply', 'lean', ...REGION_METERS]
const REST = { softening: 0, supply: 0, lean: 0 }

/** The left side of the device on a sound, and its readings after the last block. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('valve-desk', RATE)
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
  const now: Record<string, number> = Object.fromEntries(
    METERS.map((name, index) => [name, device.device_meter?.(index) ?? 0]),
  )
  const { softening, supply, lean } = now
  return { out, softening, supply, lean, now }
}

const tone = (hz: number, frame: number): number => Math.sin((2 * Math.PI * hz * frame) / RATE)

describe('valve-desk: the curve', () => {
  it.each<Values>([
    { lowBoost: 14, lowCut: 10, lowAt: 2, air: 4, airAt: 2 },
    { lowBoost: 0, lowCut: 12, lowAt: 0, air: 11, airAt: 0, airWidth: 0.2 },
    { lowBoost: 8, lowCut: 0, lowAt: 1, air: -12, airAt: 1 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its equaliser, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.7, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 32768).map((value) => value * 2)
    const im = new Float64Array(32768)
    fft(re, im)
    for (const hz of [30, 60, 120, 240, 500, 1500, 4000, 8000, 12000, 16000]) {
      const bin = Math.round((hz * 32768) / RATE)
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn = valveCurveDb(view(values), (bin * RATE) / 32768)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.6)
    }
  })
})

describe('valve-desk: the heavy line', () => {
  it.each<Values>([
    { gain: 8, soften: 0.6 },
    { gain: 6, soften: 0.5, place: 1, glow: 0.8 },
  ])('is what a held sound has left, low and high: %o', async (values) => {
    // A loud tone holds the desk down; quiet ones beside it say what each place has left.
    const probes = [50, 300, 3000, 9000]
    const { out, softening, supply, now } = await played(values, 2, (n) =>
      probes.reduce((sum, hz) => sum + 0.004 * tone(hz, n), 0.35 * tone(700, n)),
    )
    expect(softening).toBeGreaterThan(3)
    for (const hz of probes) {
      let [a, b] = [0, 0]
      const from = out.length - RATE / 2
      for (let n = 0; n < RATE / 2; n++) {
        a += out[from + n] * tone(hz, n)
        b += out[from + n] * tone(hz, n + RATE / hz / 4)
      }
      const heard = 20 * Math.log10(Math.hypot(a, b) / (RATE / 4) / 0.004)
      const drawn =
        valveLiftDb(view(values)) -
        supply +
        valveLeftDb(view(values), hz, softening) +
        balanceDb(hz, VALVE_REGIONS, now)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(1)
    }
  })

  const drawn = (meters: Record<string, number>, values: Values = {}) =>
    drawnPaths(runDisplay(display, params, 1, { meters, values, signal: testSignal() }))
  it('sinks by what the valves and the supply take, less in the lows than on top', () => {
    const wire = drawn({ softening: 6, supply: 1, lean: 0 }).find(({ width }) => width === 2.5)
    const points = wire?.points ?? []
    const { field } = deskLayout({ width: 128, height: 100 })
    const at = (hz: number) =>
      deskY(valveLiftDb(view({})) - 1 + valveLeftDb(view({}), hz, 6), field)
    expect(points[0][1]).toBeCloseTo(at(20), 0)
    expect(points[points.length - 1][1]).toBeCloseTo(at(20000), 0)
    expect(points[0][1]).toBeLessThan(points[points.length - 1][1] - 3)
  })
  it('glows in lines that go further apart and thinner as the supply sags', () => {
    const glow = (meters: Record<string, number>, values?: Values) => {
      const lines = drawn(meters, values).filter(
        ({ kind, colour, points }) =>
          kind === 'fill' && colour === PLAIN_COLOURS.accent && points.length > 20,
      )
      const middle = lines.map(({ points }) => {
        const index = Math.round(points.length / 5)
        return [points[index][1], points[points.length - 1 - index][1]]
      })
      const thick = middle.map(([upper, lower]) => lower - upper)
      const apart = middle.length > 1 ? middle[1][0] - middle[0][0] : 0
      return { count: lines.length, apart, thick: Math.max(...thick) }
    }
    const calm = glow(REST)
    const sagged = glow({ ...REST, supply: 4 })
    expect(sagged.apart).toBeGreaterThan(calm.apart * 1.3)
    expect(sagged.thick).toBeLessThan(calm.thick * 0.8)
    expect(glow(REST, { amount: 0 }).count).toBe(0)
  })
})

describe('valve-desk: the light', () => {
  it('is told how full the valves are: more with Gain, nothing of a tone over them', async () => {
    const lean = async (gain: number, hz: number) =>
      (await played({ gain, soften: 0 }, 0.3, (n) => 0.5 * tone(hz, n))).lean
    const low = await lean(6, 200)
    expect(low).toBeGreaterThan(0.3)
    expect(low).toBeLessThan(0.5)
    expect(await lean(12, 200)).toBeGreaterThan(1.7 * low)
    expect(await lean(6, 9000)).toBeLessThan(0.25 * low)
    expect(valveBent(1)).toBeCloseTo(0.1875, 4)
  })
})

describe('valve-desk: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it.each<[string, Values, number]>([
    ['lowBoost', { lowBoost: 9, lowCut: 7 }, 9],
    ['lowCut', { lowBoost: 9, lowCut: 7 }, 7],
    ['air', { air: -8 }, -8],
    ['air', { air: 6, airAt: 0 }, 6],
  ])('sets %s to what puts the curve under the hand', (key, values, wanted) => {
    const there = at(key, values)
    expect(at(key, { ...values, [key]: 0 }).drag(there.x, there.y)[key]).toBeCloseTo(wanted, 2)
  })
  it('moves the lows and the air from place to place, and widens the air by the wheel', () => {
    const low = at('lowCut')
    expect(low.drag(at('lowCut', { lowAt: 2 }).x, low.y).lowAt).toBe(2)
    expect(at('air').drag(at('air', { airAt: 0 }).x, 0).airAt).toBe(0)
    expect(at('air').wheel?.(2).airWidth).toBeCloseTo(0.75, 5)
  })
})
