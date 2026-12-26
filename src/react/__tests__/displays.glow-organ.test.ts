// The truth of the Glow Organ display: its tubes against the compiled device's
// own readings, how their light comes up and dies, how fast two keys beat.

import { describe, expect, it } from 'vitest'

import { GLOW_ORGAN_METERS, GLOW_ORGAN_PARAMS } from '../../dsp/devices/glow-organ.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { GLOW_ORGAN_FACES } from '../components/displays/glow-organ'
import { glowLayout, tubeLength, tubeX } from '../components/displays/glow-organ-case'
import { shine } from '../components/displays/glow-organ-lamps'
import * as law from '../components/displays/glow-organ-law'
import { stopHeight } from '../components/displays/glow-organ-stops'
import { hzOfKey } from '../components/displays/instrument-parts'
import { PLATE_PALETTES } from '../components/plate-palettes'
import { type DisplayNote } from '../components/plate-display'
import { contrast } from '../components/studio-face'
import {
  displaySize,
  drawDisplay,
  drawnPaths,
  runDisplay,
  testSignal,
  viewOf,
} from './display-harness'

const { GLOW_READ, beatOf, filled, glowSettings, noteFill, tonesOf } = law
const { display } = GLOW_ORGAN_FACES['glow-organ']
const params = GLOW_ORGAN_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
type Notes = readonly (readonly [number, number])[]
const settings = (values: Values = {}) =>
  glowSettings({ value: (name) => values[name as Name] ?? params[name as Name].default })
const meters = Object.keys(GLOW_ORGAN_METERS)
const SIZE = displaySize(display)

async function played(values: Values, notes: Notes) {
  const loaded = await loadWasmDevice('glow-organ', 48000)
  const { device } = loaded
  for (const [name, value] of Object.entries(values)) loaded.set(params[name as Name], value)
  notes.forEach(([key, touch], id) => device.device_note_on?.(id + 1, hzOfKey(key), touch))
  const run = (seconds: number) => {
    for (let done = 0; done < seconds * 48000; done += 128) device.device_process(128)
  }
  const read = () => meters.slice(1).map((_, i) => device.device_meter?.(i + 1) ?? 0)
  return { device, run, read }
}

/** What the display makes of the same keys, before it takes the device's reading. */
function twelve(values: Values, notes: Notes): number[] {
  const passed = new Map<number, number>()
  for (const [key, touch] of notes)
    for (const tone of tonesOf(hzOfKey(key), touch, settings(values)))
      passed.set(tone.key, (passed.get(tone.key) ?? 0) + tone.passed)
  const sums = new Array<number>(12).fill(0)
  for (const [key, gain] of passed) sums[key % 12] += Math.abs(gain)
  return sums.map((sum) => Math.min(1, GLOW_READ * sum))
}

describe('the light in the tubes', () => {
  it('is what the device passes on, for every tab, touch and age', async () => {
    const chord = [50, 57, 65, 69].map((key, i) => [key, 1 - 0.25 * i] as const)
    const cases: Values[] = [0, 1, 2, 3, 4].map((tab) => ({ tab, age: tab / 4, click: 0 }))
    for (const chordKind of [0, 1, 2])
      cases.push({ lower: 2, chord: chordKind, age: 0.6, lowerLevel: 0.9 }, { lower: 1 })
    for (const values of cases) {
      const notes = values.lower ? [...chord, [43, 0.7] as const] : chord
      const organ = await played(values, notes)
      organ.run(0.6)
      const read = organ.read()
      twelve(values, notes).forEach((want, i) =>
        expect(read[i], `${JSON.stringify(values)}, ${i}`).toBeCloseTo(want, 3),
      )
    }
  })

  it('comes up in the time of Attack and dies in the time of Release', async () => {
    const values: Values = { attack: 1, release: 1.5, click: 0 }
    const organ = await played(values, [[60, 0.8]])
    const [full] = twelve(values, [[60, 0.8]])
    for (const at of [0.25, 0.5, 0.75]) {
      organ.run(0.25)
      expect(organ.read()[0] / full, `${at} s`).toBeCloseTo(filled(at, 1), 1)
    }
    organ.run(0.4)
    organ.device.device_note_off?.(1)
    organ.run(0.3)
    const note = { id: 1, frequency: 261.63, gain: 0.8, age: 1.45, released: 0.3 }
    expect(organ.read()[0] / full).toBeCloseTo(noteFill(note, settings(values)), 2)
  })
})

it('beats a fifth as its tuning says, two neighbours at their difference, and an octave not at all', () => {
  const [d, a] = [hzOfKey(50), hzOfKey(57)]
  expect(beatOf(d, a, 0)?.rate).toBeCloseTo(3 * d - 2 * a, 6)
  expect(beatOf(d, 1.5 * d, 1)?.rate).toBeGreaterThan(0.5)
  expect(beatOf(440, 466.16, 0)?.rate).toBeCloseTo(26.16, 6)
  expect(beatOf(220, 880, 1)).toBeNull()
})

const held = (...keys: number[]): DisplayNote[] =>
  keys.map((key, id) => ({ id, frequency: hzOfKey(key), gain: 0.8, age: 1, released: null }))
const full = Object.fromEntries(meters.map((name) => [name, 0.3]))
const run = (notes: DisplayNote[], values: Values = {}) =>
  drawnPaths(
    runDisplay(display, params, 0.5, { values, notes, signal: testSignal(), meters: full }),
  )

it('lights the tube over a key and those one and two octaves up, and none where the stops are in', () => {
  const at = glowLayout(SIZE, 0)
  const lit = (values: Values) =>
    [55, 67, 79].map((key) =>
      run(held(55), { vibrato: 0, swell: 1, ...values }).some(
        ({ kind, points, colour, alpha }) =>
          colour === 'Highlight' &&
          alpha === 1 &&
          kind === 'stroke' &&
          points[0]?.[0] === tubeX(key, at),
      ),
    )
  expect(lit({})).toEqual([true, true, true])
  expect(lit({ eight: 0, four: 0 })).toEqual([false, false, true])
})

it('raises an arch between two keys that rub, and none with Rub down', () => {
  const at = glowLayout(SIZE, 0)
  const arches = (rub: number) =>
    run(held(60, 66), { rub }).filter(({ kind, colour, points: [from] }) => {
      const drawn = kind === 'stroke' && colour === 'Canvas'
      return drawn && from?.[0] === tubeX(60, at) && from[1] === at.foot
    }).length
  expect([arches(0), arches(0.5)]).toEqual([0, 1])
})

it('burns bright in the dark of its case, though both its colours are dark', () => {
  const rgb = (hex: string) =>
    [1, 3, 5].map((at) => parseInt(hex.slice(at, at + 2), 16)) as [number, number, number]
  const colours = PLATE_PALETTES['glow-organ']
  const ink = rgb(colours.ink)
  let sum = ink
  shine({ ctx: {} as CanvasRenderingContext2D, colours }, 1, (colour, alpha) => {
    const [r, g, b] = rgb(colour)
    sum = [Math.min(255, sum[0] + alpha * r), sum[1] + alpha * g, sum[2] + alpha * b]
  })
  expect(contrast(sum, ink)).toBeGreaterThan(10)
})

it('has the three stops on the tubes of middle C, and the tabs as a row', () => {
  const [eight, , two, tab] = display.handles?.(viewOf(display, params, SIZE)) ?? []
  const at = glowLayout(SIZE, 0)
  expect(at.foot - eight.y).toBeCloseTo(stopHeight(0, 0.85) * tubeLength(60, at), 6)
  expect(two.x).toBe(tubeX(84, at))
  const up = at.foot - stopHeight(0, 0.6) * tubeLength(60, at)
  expect(eight.drag(0, up).eight).toBeCloseTo(0.6, 5)
  expect(eight.drag(0, 500).eight).toBe(0)
  const to = (dx: number) => tab.drag(tab.x + dx, 0).tab
  expect([to(-99), to(3), to(9), to(27), to(99)]).toEqual([0, 1, 2, 4, 4])
  expect(drawDisplay(display, params, SIZE).words()).toContain('Hollow')
})
