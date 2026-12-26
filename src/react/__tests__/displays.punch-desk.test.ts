// The truth of the Punch Desk display, held to the compiled device at 48 kHz:
// the equaliser's curve against the sound of one click, the room a hard front
// has against what a hard stroke is given, what is drawn from the readings,
// and the points that can be taken hold of. The parts all desks share are
// tested here with it.

import { describe, expect, it } from 'vitest'

import { PUNCH_DESK_PARAMS } from '../../dsp/devices/punch-desk.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { fft } from '../../dsp/__tests__/render-support'
import { PLAIN_COLOURS } from '../components/display-kit'
import { deskLayout, deskReach, deskY } from '../components/displays/desk-parts'
import { PUNCH_DESK_FACES } from '../components/displays/punch-desk'
import {
  PUNCH_HARD_FRONT,
  punchBent,
  punchCurveDb,
  punchLiftDb,
  punchRingHeight,
} from '../components/displays/punch-desk-law'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = PUNCH_DESK_FACES['punch-desk']
const params = PUNCH_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })
const REST = { reserve: 0, core: 0, turn: 0, lean: 0, lift: 0, ring: 0 }

/** The left side of the device on a sound, and the readings after each block. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('punch-desk', RATE)
  const { device } = loaded
  for (const [name, value] of Object.entries(values))
    loaded.set(params[name as keyof typeof params], value)
  const out = new Float64Array(Math.ceil((seconds * RATE) / BLOCK) * BLOCK)
  const meters: Record<string, number>[] = []
  for (let done = 0; done < out.length; done += BLOCK) {
    for (const side of [device.device_in_left(), device.device_in_right()])
      loaded.view(side, BLOCK).set(Array.from({ length: BLOCK }, (_, i) => sound(done + i)))
    device.device_process(BLOCK)
    out.set(loaded.view(device.device_out_left(), BLOCK), done)
    meters.push(
      Object.fromEntries(
        Object.keys(REST).map((name, index) => [name, device.device_meter?.(index) ?? 0]),
      ),
    )
  }
  return { out, meters }
}

/** Strokes of a drum, two a second: a tone that starts at full size and dies. */
const strokes = (frame: number): number => {
  const t = (frame / RATE) % 0.5
  return 0.8 * Math.exp(-t * 6) * Math.sin(2 * Math.PI * 90 * t + 1)
}
const most = (meters: Record<string, number>[], name: string): number =>
  Math.max(...meters.map((reading) => reading[name]))

describe('punch-desk: the curve', () => {
  it.each<Values>([
    { low: 7, lowAt: 0, middle: -8, middleAt: 0, high: 5, highAt: 0 },
    { low: -12, lowAt: 4, middle: 12, middleAt: 2, high: 3, highAt: 2 },
    { low: 6, lowAt: 2, middle: 2, middleAt: 4, high: -9, highAt: 1, shelves: 1 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its equaliser, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.34, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 16384).map((value) => value * 2)
    const im = new Float64Array(16384)
    fft(re, im)
    for (const hz of [40, 100, 200, 400, 800, 1500, 3000, 5000, 8000, 12000]) {
      const bin = Math.round((hz * 16384) / RATE)
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn = punchCurveDb(view(values), (bin * RATE) / 16384)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.6)
    }
  })
})

describe('punch-desk: the front', () => {
  it.each([0.3, 0.5, 1])('has the room that is drawn for it, at Snap %f', async (snap) => {
    const { meters } = await played({ snap, gain: 6 }, 2, strokes)
    const lift = punchLiftDb(snap, PUNCH_HARD_FRONT)
    const ring = punchRingHeight(view({ snap }), snap, PUNCH_HARD_FRONT)
    expect(most(meters, 'lift') / lift).toBeGreaterThan(0.75)
    expect(most(meters, 'lift') / lift).toBeLessThan(1.25)
    expect(most(meters, 'ring') / ring).toBeGreaterThan(0.75)
    expect(most(meters, 'ring') / ring).toBeLessThan(1.25)
  })

  it('stands in the second ink over the curve when one was heard, and not without', () => {
    const front = (meters: Record<string, number>) =>
      drawnPaths(runDisplay(display, params, 0.2, { meters, signal: testSignal() })).filter(
        ({ colour, alpha }) => colour === PLAIN_COLOURS.accent && alpha > 0.6 && alpha < 1,
      ).length
    expect(front(REST)).toBe(0)
    expect(front({ ...REST, lift: 1.5, ring: 0.6 })).toBe(1)
  })
})

describe('punch-desk: the heavy line', () => {
  /** Its upper edge and its width at a place across the field. */
  const line = (meters: Record<string, number>, part: number) => {
    const drawn = runDisplay(display, params, 1, { meters, signal: testSignal() })
    const { field } = deskLayout({ width: 128, height: 100 })
    const heavy = drawnPaths(drawn).find(
      ({ kind, colour, alpha }) => kind === 'fill' && colour === PLAIN_COLOURS.ink && alpha === 1,
    )
    const points = heavy?.points ?? []
    const index = Math.round(part * (points.length / 2 - 1))
    const [upper, lower] = [points[index][1], points[points.length - 1 - index][1]]
    return { y: upper + 1, wide: lower - upper, field }
  }
  it('sinks by what the supply takes and thickens where the desk bends', async () => {
    const { meters } = await played({ snap: 0.75, gain: 12, place: 1 }, 2, strokes)
    const held = meters.reduce((a, b) => (b.turn < a.turn ? b : a))
    expect(held.turn).toBeLessThan(-1.5)
    const { y, wide, field } = line(held, 0.4)
    expect(y).toBeCloseTo(deskY(held.turn, field), 0)
    expect(wide).toBeGreaterThan(line(REST, 0.4).wide + 0.5)
    expect(wide).toBeGreaterThan(line(held, 1).wide)
  })
  it('is as thick at a place as there is sound to carry, from a quiet one on', () => {
    // The sound of the bench falls off from 20 dB down at the foot to 80 at the top.
    expect(line(REST, 0.4).wide).toBeGreaterThan(line(REST, 0.9).wide + 1)
  })
  it('follows the amplifier: nothing at rest, a fifth of the wave at its rail', () => {
    expect(punchBent(0)).toBe(0)
    expect(punchBent(1)).toBeCloseTo(0.1875, 4)
  })
})

describe('punch-desk: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it('sets a band up and down and from place to place', () => {
    const { field } = deskLayout(view({}))
    const low = at('low')
    expect(low.drag(low.x, deskY(6, field), {}).low).toBeCloseTo(6, 5)
    expect(low.drag(at('low', { lowAt: 4 }).x, low.y, {}).lowAt).toBe(4)
    const shelf = at('high', { shelves: 1, high: 8 })
    expect(shelf.y).toBeCloseTo(deskY(4, field), 1)
    expect(shelf.drag(shelf.x, shelf.y, {}).high).toBeCloseTo(8, 5)
  })
  it('sets Snap by the height of the front and Iron by where it rings', () => {
    const wanted = at('front', { snap: 0.9, iron: 0.5 })
    expect(at('front').drag(wanted.x, wanted.y).snap).toBeCloseTo(0.9, 2)
    expect(at('front').drag(at('front', { iron: 0.8 }).x, 0).iron).toBeCloseTo(0.8, 2)
  })
  it('sets the strip along the rail, which says the place', () => {
    expect(at('strip').drag(at('strip', { strip: 23 }).x, 0).strip).toBe(23)
    expect([0, 1, 2].map((place) => deskReach(place, 12))).toEqual([
      [12, 12],
      [9, 16],
      [1, 32],
    ])
  })
})
