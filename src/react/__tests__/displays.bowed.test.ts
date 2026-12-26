// The truth of the displays of Solo Violin, Solo Viola and Double Bass: each
// draws its own strings, its bow and its finger stand where the device has
// them, and its two points set what they stand for however it is turned.

import { describe, expect, it } from 'vitest'

import { DOUBLE_BASS_METERS, DOUBLE_BASS_PARAMS } from '../../dsp/devices/double-bass.gen'
import { SOLO_CELLO_PARAMS } from '../../dsp/devices/solo-cello.gen'
import { SOLO_VIOLA_METERS, SOLO_VIOLA_PARAMS } from '../../dsp/devices/solo-viola.gen'
import { SOLO_VIOLIN_METERS, SOLO_VIOLIN_PARAMS } from '../../dsp/devices/solo-violin.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { inkIsLight, rgbOf } from '../components/displays/bowed-paint'
import { BASS, CELLO, VIOLA, VIOLIN, type BowedSize } from '../components/displays/bowed-sizes'
import { DOUBLE_BASS_FACES } from '../components/displays/double-bass'
import {
  PARTS,
  bowStands,
  cornersOf,
  inStep,
  touchedAt,
} from '../components/displays/solo-cello-law'
import { bowedAtRest } from '../components/displays/solo-cello-play'
import { SOLO_VIOLA_FACES } from '../components/displays/solo-viola'
import { SOLO_VIOLIN_FACES } from '../components/displays/solo-violin'
import { SOLO_CELLO_FACES } from '../components/displays/solo-cello'
import { swung } from '../components/displays/solo-cello-strings'
import { bowedView, muteAt } from '../components/displays/solo-cello-wood'
import { type PlateDisplay } from '../components/plate-display'
import { PLATE_PALETTES } from '../components/plate-palettes'
import { displaySize, drawDisplay, runDisplay, testSignal, viewOf } from './display-harness'

const FAMILY = [
  [VIOLIN, SOLO_VIOLIN_FACES, SOLO_VIOLIN_PARAMS, SOLO_VIOLIN_METERS],
  [VIOLA, SOLO_VIOLA_FACES, SOLO_VIOLA_PARAMS, SOLO_VIOLA_METERS],
  [BASS, DOUBLE_BASS_FACES, DOUBLE_BASS_PARAMS, DOUBLE_BASS_METERS],
] as const
const EVEN = { hand: 0, vibrato: 0, swell: 0, touch: 0, slide: 0, attack: 0.05 }

describe.each(FAMILY.map((row) => [row[0].id, ...row] as const))(
  'the display of %s',
  (id, of: BowedSize, faces, params, meterSpecs) => {
    const { display } = faces[id]
    const size = displaySize(display)
    const view = bowedView(size, of)
    const meters = Object.keys(meterSpecs)

    /** What the device reports of one key held for so long, with these settings. */
    async function played(values: Record<string, number>, hz: number, seconds = 0.8) {
      const { device, set } = await loadWasmDevice(id, 48000)
      for (const [name, value] of Object.entries({ ...EVEN, ...values }))
        set((params as Record<string, Parameters<typeof set>[0]>)[name], value)
      device.device_note_on?.(1, hz, 0.7)
      for (let done = 0; done < seconds * 48000; done += 48) device.device_process(48)
      return Object.fromEntries(meters.map((name, n) => [name, device.device_meter?.(n) ?? 0]))
    }
    const told = (readings: Record<string, number>, seconds = 1, state = bowedAtRest(of)) => {
      runDisplay(display, params, seconds, { meters: readings, signal: testSignal(), state })
      return state
    }

    it.each([0, 1, 2, 3])('knows string %i by its letter and by how high it is open', async (n) => {
      const hz = of.openHz[n] * 1.5
      const readings = await played({ string: n + 1 }, hz, 0.4)
      expect(readings.string).toBe(n)
      expect(readings[`stop${of.letters[n]}`]).toBeCloseTo(1 / 1.5, 2)
      expect(params.string.choices?.[n + 1]).toBe(`${of.letters[n]} string`)
      const state = told(readings)
      expect(state.newest).toBe(n)
      expect(state.strings[n].finger).toBeGreaterThan(0.95)
      expect(state.stands).toBeCloseTo(readings.place * readings[`stop${of.letters[n]}`], 2)
      told({}, 6, state)
      expect(state.rest).toBeGreaterThan(0.95)
    })

    it('has one corner running round the string while the bow sings', async () => {
      const readings = await played({ string: 3 }, of.openHz[2] * 1.5)
      const wave = Float32Array.from({ length: PARTS }, (_, n) => readings[`wave${n + 1}`])
      expect(cornersOf(inStep(wave))).toHaveLength(1)
    })

    it.each([
      [0, 0],
      [0.4, 0],
      [1, 0],
      [0.35, 4],
    ])('stands where the device plays, at Place %s with Stroke %s', async (place, stroke) => {
      const readings = await played({ place, stroke, string: 3 }, of.openHz[2], 0.3)
      expect(readings.place / bowStands(place, stroke === 4, of)).toBeCloseTo(1, 1)
    })

    it('takes hold of the bow and of the mute where they are seen', () => {
      const values = { place: 0.7, mute: 0.3 }
      const [bow, mute] = display.handles?.(viewOf(display, params, { values })) ?? []
      expect(bow.drag(bow.x, bow.y).place).toBeCloseTo(0.7, 6)
      expect(mute.drag(mute.x, mute.y).mute).toBeCloseTo(0.3, 6)
      const [x, y] = view.onWindow(muteAt(view, 0.8))
      expect(mute.drag(x, y).mute).toBeCloseTo(0.8, 6)
      expect(bow.wheel?.(1).press).toBeCloseTo(params.press.default + 0.04, 9)
      for (const { x: across, y: down } of [bow, mute]) {
        expect(across).toBeGreaterThan(5)
        expect(across).toBeLessThan(size.width - 5)
        expect(down).toBeGreaterThan(5)
        expect(down).toBeLessThan(size.height - 5)
      }
      const [backX, backY] = view.ofWindow(view.onWindow([31, 17]))
      expect(backX).toBeCloseTo(31, 6)
      expect(backY).toBeCloseTo(17, 6)
    })

    it('shows the whole of the open string, and writes nothing smaller than 11 pixels', () => {
      for (const along of [0, 0.5, 1]) {
        const [x, y] = view.onWindow([view.x(along), view.y(along, 0)])
        expect(x).toBeGreaterThan(view.window.x)
        expect(x).toBeLessThan(view.window.x + view.window.w)
        expect(y).toBeGreaterThan(view.window.y)
        expect(y).toBeLessThan(view.window.y + view.window.h)
      }
      const fonts = drawDisplay(display, params, { values: {}, meters: {} })
        .calls.filter((call) => call.name === 'set font')
        .map((call) => parseFloat(String(call.args[0])))
      expect(fonts.length).toBeGreaterThan(0)
      expect(Math.min(...fonts)).toBeGreaterThanOrEqual(11)
    })
  },
)

describe('the words and the fingers', () => {
  const faces = { ...SOLO_VIOLIN_FACES, ...DOUBLE_BASS_FACES }
  const hzOf = (key: number) => 440 * 2 ** ((key - 69) / 12)
  const all = { 'solo-violin': SOLO_VIOLIN_METERS, 'double-bass': DOUBLE_BASS_METERS }

  /** The display after it was told of these keys, the last the newest, as the device answers them. */
  async function after(id: keyof typeof all, keys: number[], values: Record<string, number> = {}) {
    const { display } = faces[id]
    const params = id === 'double-bass' ? DOUBLE_BASS_PARAMS : SOLO_VIOLIN_PARAMS
    const { device, set } = await loadWasmDevice(id, 48000)
    for (const [name, value] of Object.entries({ ...EVEN, ...values }))
      set(params[name as keyof typeof params], value)
    keys.forEach((key, n) => device.device_note_on?.(n + 1, hzOf(key), 0.7))
    for (let done = 0; done < 24000; done += 48) device.device_process(48)
    const meters = Object.fromEntries(
      Object.keys(all[id]).map((name, n) => [name, device.device_meter?.(n) ?? 0]),
    )
    const notes = keys.map((key, n) => ({
      id: n + 1,
      frequency: hzOf(key),
      gain: 0.7,
      age: 0.5 + 0.01 * (keys.length - n),
      released: null,
    }))
    const state = bowedAtRest(id === 'double-bass' ? BASS : VIOLIN)
    const options = { values, meters, notes, signal: testSignal(), state }
    runDisplay(display, params, 1, options)
    return { state, words: drawDisplay(display, params, { ...options, dt: 1 / 60 }).words() }
  }

  it.each([
    ['double-bass', 24, 'C1', 'E string'],
    ['double-bass', 26, 'D1', 'E string'],
    ['double-bass', 28, 'E1', 'E string'],
    ['double-bass', 35, 'B1', 'A string'],
    ['solo-violin', 50, 'D3', 'G string'],
  ] as const)(
    'names on %s the key %i as %s, also under the open string',
    async (id, key, ...said) => {
      const { state, words } = await after(id, [key])
      expect(words).toEqual(said)
      const cents = 1200 * Math.log2(state.strings[state.newest].hz / hzOf(key))
      expect(Math.abs(cents)).toBeLessThan(20)
    },
  )

  it('touches the string for a harmonic, and lets all of it swing', async () => {
    const touched = await after('solo-violin', [74], { leftHand: 3, string: 1 })
    const [low] = touched.state.strings
    expect(touched.words[0]).toBe('D5')
    expect([low.light, low.end, low.touch]).toEqual([1, 1, 0])
    expect(low.lay).toBeCloseTo(1 / 3, 1)
    const view = bowedView({ width: 204, height: 100 }, VIOLIN)
    const most = (along: number) =>
      Math.max(...Array.from({ length: 24 }, (_, n) => Math.abs(swung(view, low, along, n / 24))))
    // Three like parts, still at the two places between them.
    for (const part of [0.5, 1.5, 2.5]) expect(most(part * low.stop)).toBeGreaterThan(1)
    for (const still of [1, 2]) expect(most(still * low.stop)).toBeLessThan(1e-6)
    // The same key without it is pressed, and the string swings as far as the finger.
    const [pressed] = (await after('solo-violin', [74], { string: 1 })).state.strings
    expect([pressed.light, pressed.touch, pressed.end]).toEqual([0, 0, pressed.stop])
    expect(swung(view, pressed, 0.6, 0.2)).toBe(0)
  })

  it('stops the string two octaves under a high harmonic that no open string has', async () => {
    const [low] = (await after('solo-violin', [82], { leftHand: 3, string: 1 })).state.strings
    expect(low.light).toBe(0)
    expect(low.lay).toBeCloseTo(4 * low.stop, 2)
    expect(low.touch / low.lay).toBeCloseTo(0.75, 2)
    expect(touchedAt(0.7)).toBeNull()
  })
})

it('keeps both points inside the window on a plate of any shape', () => {
  for (const of of [CELLO, VIOLIN, VIOLA, BASS]) {
    const [display, params] =
      of === CELLO
        ? [SOLO_CELLO_FACES[of.id].display, SOLO_CELLO_PARAMS]
        : FAMILY.flatMap(([one, faces, specs]) => (one === of ? [faces[of.id].display, specs] : []))
    for (const [width, height] of [
      [80, 200],
      [80, 100],
      [128, 100],
      [204, 100],
      [420, 200],
    ])
      for (const at of [0, 0.3, 0.65, 0.8, 1])
        for (const stroke of [0, 4]) {
          const values = { place: at, mute: at, stroke }
          const view = viewOf(display as PlateDisplay, params as never, { values, width, height })
          for (const point of (display as PlateDisplay).handles?.(view) ?? []) {
            const where = `${of.id} ${point.key} at ${at} on ${width} by ${height}`
            expect(point.x, where).toBeGreaterThanOrEqual(5)
            expect(point.x, where).toBeLessThanOrEqual(width - 5)
            expect(point.y, where).toBeGreaterThanOrEqual(5)
            expect(point.y, where).toBeLessThanOrEqual(height - 5)
            const back = Object.values(point.drag(point.x, point.y))[0]
            expect(back, where).toBeCloseTo(at, 4)
          }
        }
  }
})

it('has the low string where who looks sees it, and each instrument lying its own way', () => {
  const lies = [CELLO, VIOLIN, VIOLA, BASS].map((of) => {
    const view = bowedView({ width: 204, height: 100 }, of)
    const place = (along: number, off: number) => view.onWindow([view.x(along), view.y(along, off)])
    const [bridge, nut] = [place(0, 0), place(1, 0)]
    const [low, high] = [place(0, view.off(0)), place(0, view.off(3))]
    const way = (a: readonly number[], b: readonly number[], n: number) => Math.sign(b[n] - a[n])
    return [way(bridge, nut, 0), way(high, low, 1), Math.abs(nut[0] - bridge[0]) < 1]
  })
  // The neck to the left or the right, the low string below or above, and upright or not.
  expect(lies[0]).toEqual([-1, 1, false])
  expect(lies[1]).toEqual([1, -1, false])
  expect(lies[2]).toEqual([-1, 1, false])
  expect(lies[3][2]).toBe(true)
})

it('finds the dark of a plate in its ink, or in the plate itself where the ink is light', () => {
  expect(rgbOf('rgb(255, 0, 51)')).toEqual([1, 0, 0.2])
  expect(rgbOf('CanvasText')).toBeNull()
  expect(inkIsLight(PLATE_PALETTES['solo-violin'])).toBe(false)
  expect(inkIsLight(PLATE_PALETTES['solo-viola'])).toBe(true)
  expect(inkIsLight(PLATE_PALETTES['double-bass'])).toBe(true)
})
