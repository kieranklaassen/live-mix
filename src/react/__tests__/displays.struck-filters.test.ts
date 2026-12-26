// The truth of the Struck Filters display: where its drums rest and how long
// they ring against the compiled device, the kit and the rows against the lists
// it plays, what a stroke draws, and its two handles.

import { readFileSync } from 'node:fs'
import { describe, expect, it } from 'vitest'

import { STRUCK_FILTERS_METERS, STRUCK_FILTERS_PARAMS } from '../../dsp/devices/struck-filters.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import {
  STRUCK_FILTERS_FACES,
  STRUCK_HOME_HZ,
  struckStepX,
} from '../components/displays/struck-filters'
import { placeDrums, struckLayout, struckX } from '../components/displays/struck-filters-drums'
import {
  STRUCK_PARTS,
  STRUCK_ROWS,
  STRUCK_SWING,
  struckDrum,
  struckOrbit,
  struckRest,
  struckRing,
  struckSettings,
  struckShare,
  struckTime,
} from '../components/displays/struck-filters-law'
import { displaySize, drawDisplay, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = STRUCK_FILTERS_FACES['struck-filters']
const params = STRUCK_FILTERS_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
const settings = (values: Values = {}) =>
  struckSettings((name) => values[name as Name] ?? params[name as Name].default)
const meters = Object.keys(STRUCK_FILTERS_METERS)
const { stage, most } = struckLayout(displaySize(display), 0)

/** The device with these keys down, and a way to let it run and to read it. */
async function played(values: Values, keys: readonly number[]) {
  const loaded = await loadWasmDevice('struck-filters', 48000)
  const { device } = loaded
  for (const [name, value] of Object.entries(values)) loaded.set(params[name as Name], value)
  keys.forEach((hz, id) => device.device_note_on?.(id + 1, hz, 0.7))
  return {
    run: (seconds: number) => {
      for (let done = 0; done < seconds * 48000; done += 128) device.device_process(128)
    },
    read: (name: string) => device.device_meter?.(meters.indexOf(name)) ?? 0,
  }
}

describe('the drums on the floor', () => {
  it('rest and ring as the device says they do', async () => {
    const values: Values = { drift: 0, shake: 0, noise: 0, bend: 0, ring: 2 }
    for (const key of [65.406, 130.81, 440]) {
      const drum = await played(values, [key])
      drum.run(0.25)
      const hz = drum.read('rest1')
      expect(hz / struckRest(settings(values), key)).toBeCloseTo(1, 4)
      const before = drum.read('swing1')
      drum.run(0.25)
      const fallen = -20 * Math.log10(drum.read('swing1') / before)
      expect(fallen / ((60 * 0.25) / struckRing(2, hz)), `${key} Hz`).toBeCloseTo(1, 1)
    }
  })

  it('stand where a kit moves them, each struck as the row says', async () => {
    const values: Values = { play: 2, row: 6, rate: 240, drift: 0 }
    const keys = [146.83, 220, 349.23, 523.25, 659.26]
    const kit = await played(values, keys)
    const seen = new Map<number, number>()
    for (let i = 0; i < 60; i++) {
      kit.run(0.02)
      for (let d = 1; d <= 8; d++)
        if (kit.read(`rest${d}`) > 0) seen.set(kit.read(`part${d}`), kit.read(`rest${d}`))
    }
    expect([...seen.keys()].sort()).toEqual([0, 1, 2, 3, 4])
    for (const [part, hz] of seen)
      expect(hz / struckRest(settings(values), keys[part], part)).toBeCloseTo(1, 3)
  })

  it('and are made of the lists the device is made of', () => {
    const file = readFileSync('cpp/devices/struck-filters/rows.h', 'utf8')
    const source = file.slice(file.indexOf('part_of'))
    const numbers = (words: string) => [...words.matchAll(/-?[\d.]+(?=f)/g)].map(Number)
    const parts = [...source.matchAll(/return \{([^}]*\d[^}]*)\};/g)].map((m) => numbers(m[1]))
    STRUCK_PARTS.slice(1).forEach((part, i) => {
      const { longer, bend, noise, hit, shake, level2, second, up } = part
      const [a, b, , ...rest] = parts[i]
      expect([a, b, ...rest]).toEqual([longer, bend, noise, hit, shake, level2, second, up])
    })
    const rows = source
      .slice(source.indexOf('kRows[kNumRows]'))
      .split(/\n {4}\/\/ /)
      .slice(1)
    expect(rows).toHaveLength(STRUCK_ROWS.length)
    rows.forEach((words, i) => {
      const steps = [...words.matchAll(/rest\(\)|hit\((\d), ([\d.]+)f(?:, ([\d.]+)f)?\)/g)]
      const read = steps.map(([, drum, accent, chance]) =>
        drum ? { drum: +drum, accent: +accent, chance: +(chance ?? 1) } : null,
      )
      expect(STRUCK_ROWS[i].steps, STRUCK_ROWS[i].name).toEqual(read)
      expect(words.startsWith(STRUCK_ROWS[i].name)).toBe(true)
    })
  })
})

it('stand side by side in the order of their pitches, none over another', () => {
  const drums = placeDrums([40, 50, 60, 61, 62, 90, 990, 1900], stage, most)
  const edges = drums.flatMap(({ x, radius }) => [x - radius, x + radius])
  expect([stage.x, ...edges, stage.x + stage.w].every((x, i, all) => !(x < all[i - 1]))).toBe(true)
})

it('draws a figure that goes from the rim to the middle in the time of the ring', () => {
  const set = settings({ noise: 0 })
  const way = struckOrbit(struckDrum(set, 65.406), 20, set.bendTime, set.noiseTime)
  expect(Math.hypot(way[0][1], way[0][2])).toBeCloseTo(1, 5)
  const [time, x, y] = way[way.length - 1]
  expect(time).toBeCloseTo(set.ring, 5)
  expect(Math.hypot(x, y)).toBeLessThan(0.02)
  // A swing 20 dB down is a third of the way through a ring of 60.
  expect(struckTime(3, struckShare(STRUCK_SWING / 10))).toBeCloseTo(1, 5)
})

it('draws a drum bright from where it rings now, and leaves it standing when it is silent', () => {
  const state = display.init?.()
  const sounding = { rest1: 65.406, swing1: 0.3, off1: 0, part1: 0 }
  const run = (readings: Record<string, number>) =>
    runDisplay(display, params, 0.4, { state, meters: readings, signal: testSignal() })
  const dots = (readings: Record<string, number>) =>
    run(readings).calls.flatMap(({ name, args }) => (name === 'arc' ? [args.slice(0, 2)] : []))
  for (const readings of [sounding, {}])
    expect(dots(readings)).toContainEqual([struckX(65.406, stage), stage.y + stage.h])
  expect(run(sounding).print()).not.toBe(run({}).print())
})

it('lights the step the row is on', () => {
  const at = (step: number) => {
    const heard = { values: { play: 2 }, meters: { step }, signal: testSignal() }
    const drawn = drawDisplay(display, params, heard)
    const { steps } = struckLayout(displaySize(display), 2)
    const x = steps && struckStepX(4, 16, 0, steps)
    const here = drawn.calls.findIndex((call) => call.name === 'arc' && call.args[0] === x)
    return drawn.calls.slice(here).find((call) => call.name === 'set fillStyle')?.args[0]
  }
  expect(at(4)).toBe(PLAIN_COLOURS.accent)
  expect(at(5)).toBe(PLAIN_COLOURS.ink)
})

it('has Tune and Bend on the floor, and a drag moves them by semitones', () => {
  const [tune, bend] = display.handles?.(viewOf(display, params)) ?? []
  expect(tune.x).toBeCloseTo(struckX(STRUCK_HOME_HZ / 2, stage), 5)
  const octave = struckX(400, stage) - struckX(200, stage)
  expect(tune.drag(tune.x + octave, tune.y).tune).toBeCloseTo(0, 5)
  expect(bend.drag(bend.x - octave, bend.y).bend).toBeCloseTo(5, 5)
  expect(tune.drag(-900, 0).tune).toBe(-24)
})
