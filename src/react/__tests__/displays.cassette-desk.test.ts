// The truth of the Cassette Desk display, held to the compiled device at 48 kHz: the curve and
// what the tape makes of it, the wander, the hiss, the leak, and the line drawn from them.

import { describe, expect, it } from 'vitest'

import { CASSETTE_DESK_METERS, CASSETTE_DESK_PARAMS } from '../../dsp/devices/cassette-desk.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { CASSETTE_DESK_FACES } from '../components/displays/cassette-desk'
import * as law from '../components/displays/cassette-desk-law'
import { swing } from '../components/displays/cassette-desk-tape'
import { deskLayout } from '../components/displays/desk-parts'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const [RATE, BLOCK] = [48000, 128]
const { display } = CASSETTE_DESK_FACES['cassette-desk']
const params = CASSETTE_DESK_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
type Readings = Record<keyof typeof CASSETTE_DESK_METERS, number>
const view = (values: Values) => viewOf(display, params, { values })
const meters = Object.entries(CASSETTE_DESK_METERS)
const STEADY = { wow: 0, wear: 0, leak: 0, breathing: 0, hiss: 0 }

/** Both sides of the device on a sound at the left and, times `right`, at the right, and its readings all along. */
async function played(values: Values, seconds: number, sound: (n: number) => number, right = 1) {
  const loaded = await loadWasmDevice('cassette-desk', RATE)
  const { device } = loaded
  for (const name of Object.keys(values) as (keyof Values)[])
    loaded.set(params[name], values[name] ?? 0)
  const blocks = Math.ceil((seconds * RATE) / BLOCK)
  const out = [new Float64Array(blocks * BLOCK), new Float64Array(blocks * BLOCK)]
  const read: Readings[] = []
  for (let done = 0; done < blocks * BLOCK; done += BLOCK) {
    const wave = Array.from({ length: BLOCK }, (_, i) => sound(done + i))
    const ins = [device.device_in_left(), device.device_in_right()]
    ins.forEach((at, side) => loaded.view(at, BLOCK).set(wave.map((v) => (side ? right * v : v))))
    device.device_process(BLOCK)
    const outs = [device.device_out_left(), device.device_out_right()]
    outs.forEach((at, side) => out[side].set(loaded.view(at, BLOCK), done))
    const now = meters.map(([name, { id }]) => [name, device.device_meter?.(id) ?? 0])
    read.push(Object.fromEntries(now) as Readings)
  }
  return { out, read, last: read[read.length - 1] }
}

const tone = (hz: number, frame: number): number => Math.sin((2 * Math.PI * hz * frame) / RATE)
/** The level of one tone in the last half second, in dB. */
function levelAt(out: Float64Array, hz: number): number {
  const end = out.slice(-RATE / 2)
  const along = (late: number): number => end.reduce((sum, v, n) => sum + v * tone(hz, n + late), 0)
  return 20 * Math.log10(Math.hypot(along(0), along(RATE / hz / 4)) / (RATE / 4))
}

describe('cassette-desk: the figures of the device', () => {
  it.each<Values>([
    { amount: 0, low: 9, high: -7 },
    { speed: 0, bounces: 3, wear: 0.2 },
    { place: 1, bounces: 1, wear: 0.4, gain: 6 },
    { gain: 20, low: 6, high: 5 },
    { place: 2, gain: 9, low: -8 },
  ])('is what a held sound comes out as, low and high: %o', async (values) => {
    // One tone fills the desk; quiet ones beside it say what comes of each place.
    const probes = [40, 90, 250, 2000, 5000, 9000]
    const all = { ...STEADY, ...values }
    const { out, last } = await played(all, 2, (n) =>
      probes.reduce((sum, hz) => sum + 0.002 * tone(hz, n), 0.25 * tone(700, n)),
    )
    const passes = law.cassettePasses(view(all))
    let compared = 0
    for (const hz of probes) {
      const heard = levelAt(out[0], hz) - 20 * Math.log10(0.002)
      const drawn =
        last.turn +
        law.cassetteWholeDb(view(all), hz, passes, last.dull) +
        balanceDb(hz, law.CASSETTE_REGIONS, last)
      if (heard <= -30) continue
      compared += 1
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(0.8)
    }
    expect(compared).toBeGreaterThan(0)
  })
  it.each<Values>([
    { wow: 1, speed: 0 },
    { wow: 0.4, bounces: 4 },
  ])('wanders as far as the deck does: %o', async (values) => {
    const { read } = await played(values, 6, (n) => 0.1 * tone(300, n))
    const paces = read.map(({ pace }) => Math.abs(pace) / law.cassetteUneven(view(values)))
    const ahead = Array.from({ length: 6000 }, (_, i) => Math.abs(law.cassetteWheels(i / 100)))
    expect(Math.abs(Math.max(...paces) - Math.max(...ahead))).toBeLessThan(0.35)
  })
  it('shows as much hiss as is let through, more under a sound than after it', async () => {
    const hiss = async (level: number) => {
      const { out, last } = await played({ hiss: 1 }, 1.5, (n) => level * tone(60, n))
      // The tone goes when a wave is taken from the next; the hiss does not.
      const end = out[0].slice(-RATE / 2)
      const power = end.reduce((sum, v, n) => (n < 800 ? 0 : sum + (v - end[n - 800]) ** 2 / 2), 0)
      return [
        10 * Math.log10(power / (end.length - 800)),
        law.cassetteHissDb(view({ hiss: 1 }), last.through),
      ]
    }
    const [soft, loud] = [await hiss(0.0005), await hiss(0.1)]
    expect(loud[1] - soft[1]).toBeGreaterThan(8)
    expect(Math.abs(soft[0] - soft[1])).toBeLessThan(4)
  })
  it.each([0.3, 1])('closes the gap by what leaks at %s, the highs first', async (leak) => {
    for (const hz of [300, 4000]) {
      const [left, right] = (await played({ ...STEADY, leak }, 1, (n) => 0.1 * tone(hz, n), 0)).out
      const heard = levelAt(right, hz) - levelAt(left, hz)
      expect(Math.abs(heard - law.cassetteLeakDb(view({ leak }), hz)), `${hz} Hz`).toBeLessThan(2.5)
    }
  })
})

describe('cassette-desk: the picture', () => {
  const picture = (meters: Partial<Readings>, values: Values) =>
    runDisplay(display, params, 6, {
      meters: { pace: 0, flaw: 0, turn: 0, dull: 0, through: 1, ...meters },
      values: { wear: 0, ...values },
      signal: testSignal(),
    })
  const strokes = (meters: Partial<Readings>, values: Values, ink: string) =>
    drawnPaths(picture(meters, values)).filter(
      (one) => one.colour === ink && one.points.length > 99,
    )
  /** Where the two halves of the line run over the middle of the field, and how thick each is. */
  const line = (meters: Partial<Readings>, values: Values = {}) =>
    strokes(meters, values, PLAIN_COLOURS.ink).map(({ points }) => {
      const index = Math.round(points.length / 4)
      const [top, foot] = [points[index][1], points[points.length - 1 - index][1]]
      return { y: (top + foot) / 2, thick: foot - top }
    })

  it('sinks with the level and lies off its place by the pace of the tape', () => {
    const at = line({})[0].y
    expect(line({ turn: -6 })[0].y - at).toBeCloseTo(
      (6 / 30) * deskLayout({ width: 128, height: 100 }).field.h,
      1,
    )
    expect(line({ pace: 0.12 })[0].y - at).toBeCloseTo(swing(0.12), 1)
    expect(line({ pace: -0.12 })[0].y - at).toBeCloseTo(-swing(0.12), 1)
  })
  it('is bitten by a flaw, eaten by wear, and dusty with the hiss that comes through', () => {
    const whole = line({})[0].thick
    expect(line({ flaw: 0.8 })[0].thick).toBeLessThan(0.6 * whole)
    expect(line({}, { wear: 1 })[0].thick).toBeLessThan(0.9 * whole)
    const dust = (through: number) =>
      picture({ through }, { hiss: 0.6 }).calls.filter(({ name }) => name === 'arc').length
    expect(dust(1)).toBeGreaterThan(dust(0.1) + 10)
  })
  it('lies over a copy for each pass, and over none where there is no tape', () => {
    const copies = (values: Values) => strokes({}, values, PLAIN_COLOURS.accent).length
    expect([copies({}), copies({ bounces: 3 }), copies({ tape: 2 })]).toEqual([1, 4, 0])
  })
  it.each([
    ['low', 7, law.CASSETTE_LOW_HZ],
    ['high', -6, law.CASSETTE_HIGH_HZ],
  ])('has a point on %s that sets its gain', (key, gain, hz) => {
    const all = (db: number) => display.handles?.(view({ low: 3, high: 3, [key]: db }))
    const point = (db: number) => all(db)?.find((one) => one.key === key)
    const there = point(gain)
    expect(point(0)?.drag(there?.x ?? 0, there?.y ?? 0)[key]).toBeCloseTo(gain, 2)
    expect(law.cassetteCurveDb(view({ [key]: gain }), hz)).toBeCloseTo(gain / 2, 1)
  })
})
