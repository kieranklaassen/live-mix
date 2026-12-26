// The truth of the Two Gates display: the wave in an eye and how far its lids
// stand open against the compiled device, the rows against the lists it plays,
// what is lit and when, and its two handles.

import { readFileSync } from 'node:fs'
import { describe, expect, it } from 'vitest'

import { TWO_GATES_METERS, TWO_GATES_PARAMS } from '../../dsp/devices/two-gates.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { TWO_GATES_FACES, gatesLayout } from '../components/displays/two-gates'
import {
  RAY_AT,
  foldAcross,
  lidsOf,
  voiceOf,
  type GateNow,
} from '../components/displays/two-gates-eyes'
import {
  CYCLE_POINTS,
  GATE_ROWS,
  STEPS_A_BEAT,
  cellsAwake,
  driveOf,
  foldThatWakes,
  gateWave,
  gatesSettings,
} from '../components/displays/two-gates-law'
import { displaySize, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = TWO_GATES_FACES['two-gates']
const params = TWO_GATES_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
const meters = Object.keys(TWO_GATES_METERS)
const RATE = 48000
const BARE: Values = { level2: 0, bend: 0, spring: 0, drift: 0, chance: 0, volume: -20 }

/** The device with one key down, and a way to let it run, to hear it and to read it. */
async function played(values: Values, hz: number) {
  const { device, set, view } = await loadWasmDevice('two-gates', RATE)
  const all = { ...BARE, ...values }
  for (const [name, value] of Object.entries(all)) set(params[name as Name], value)
  device.device_note_on?.(1, hz, 0.8)
  const read = (name: string) => device.device_meter?.(meters.indexOf(name)) ?? 0
  return {
    settings: gatesSettings((name) => all[name as Name] ?? params[name as Name].default),
    read,
    run(blocks: number): number[] {
      const out: number[] = []
      for (let i = 0; i < blocks; i++) {
        device.device_process(128)
        out.push(...view(device.device_out_left(), 128))
      }
      return out
    },
    gates(): [GateNow, GateNow] {
      const one = (n: 1 | 2): GateNow => ({
        light: read(`light${n}`),
        folds: read(n === 1 ? 'folds' : 'folds2'),
        hz: read(`pitch${n}`),
        size: 1,
        rise: 0,
        phase: 0,
      })
      return [one(1), one(2)]
    },
  }
}

/** The first harmonics of a wave that goes round every `cycle` samples, as shares of the loudest. */
function harmonics(wave: ArrayLike<number>, cycle: number, cycles: number): number[] {
  const sizes = Array.from({ length: 8 }, (_, h) => {
    let re = 0
    let im = 0
    for (let i = 0; i < cycle * cycles; i++) {
      re += wave[i] * Math.cos((2 * Math.PI * (h + 1) * i) / cycle)
      im += wave[i] * Math.sin((2 * Math.PI * (h + 1) * i) / cycle)
    }
    return Math.hypot(re, im)
  })
  return sizes.map((size) => size / Math.max(...sizes))
}

describe('the wave in an eye', () => {
  const HELD: Values = { play: 1, decay: 4 }
  it.each<[string, Values]>([
    ['folded', { fold: 0.55, shape: 0, gate: 0 }],
    ['pressed to a square behind a dim gate', { wave: 1, shape: 1, gate: 1, memory: 1 }],
    ['bent by the second an octave up', { fold: 0.2, second: 0, tune2: 12, bend: 0.5, gate: 0 }],
    ['rung by it', { fold: 0.2, second: 0, tune2: 12, ring: 0.6, gate: 2 }],
  ])('has the overtones the device puts out, %s', async (_what, values) => {
    const heard = await played({ ...HELD, ...values }, 200)
    heard.run(700)
    const out = heard.run(20)
    const { wave } = gateWave(voiceOf(heard.settings, heard.gates(), 0, 0), 2)
    const drawn = harmonics(wave, CYCLE_POINTS, 2)
    harmonics(out, RATE / 200, 10).forEach((size, h) =>
      expect(Math.abs(drawn[h] - size), `harmonic ${h + 1} of ${size}`).toBeLessThan(0.03),
    )
  })

  it('and lids that close by as much as the sound does', async () => {
    const heard = await played({ fold: 0.2, foldMotion: 0, gate: 2 }, 200)
    const level = () => {
      const out = heard.run(15)
      const { passes } = gateWave(voiceOf(heard.settings, heard.gates(), 0, 0), 1)
      const rms = Math.sqrt(out.reduce((sum, x) => sum + x * x, 0) / out.length)
      return { out: 20 * Math.log10(rms), lids: 48 * (lidsOf(passes) - 1) }
    }
    heard.run(60)
    const early = level()
    heard.run(150)
    const late = level()
    expect(early.out - late.out).toBeGreaterThan(8)
    expect(Math.abs(early.out - late.out - (early.lids - late.lids))).toBeLessThan(2)
  })
})

it('has six rays that wake one after the other, each where the point for Fold passes it', () => {
  RAY_AT.forEach((at, cell) => {
    if (cell > 0) expect(at).toBeGreaterThan(RAY_AT[cell - 1])
    const fold = foldThatWakes(cell)
    expect(at).toBeCloseTo(foldAcross(fold), 5)
    expect(cellsAwake(driveOf(fold))[cell]).toBeCloseTo(0.5, 2)
  })
})

it('plays the rows and the beats the device is made of', () => {
  const file = readFileSync('cpp/devices/two-gates/two_gates.h', 'utf8')
  const table = file.slice(
    file.indexOf('kRows[6][2][kRowSteps]'),
    file.indexOf('if (play() != kInRow)'),
  )
  const steps = [...table.matchAll(/\{R::k(\w+)(?:, (\d))?(?:, ([\d.]+)f)?(?:, [\d.]+f)?\}/g)].map(
    ([, kind, key, accent]) =>
      kind === 'Play' ? [+key, +accent] : kind === 'Slide' ? [+key, 0, true] : null,
  )
  expect(GATE_ROWS.flatMap((row) => [...row.chord, ...row.alone])).toEqual(steps)
  const beats = /kABeat\[6\] = \{([^}]*)\}/.exec(file)?.[1].match(/[\d.]+(?=f)/g)
  expect(STEPS_A_BEAT).toEqual(beats?.map(Number))
})

it('opens on the light while a gate glows, and is shut in the dark', () => {
  const colours = (light: number) =>
    runDisplay(display, params, 0.4, {
      meters: { light1: light, light2: light, folds: 0.4, folds2: 0.3, pitch1: 147, pitch2: 73 },
      signal: testSignal(0, 0),
    }).calls.filter((call) => call.args[0] === PLAIN_COLOURS.accent)
  expect(colours(0.4).length).toBeGreaterThan(colours(0).length)
})

it('has Fold on the rays and Bend on the thread, and a drag moves each as far as it goes', () => {
  const [fold, bend] = display.handles?.(viewOf(display, params)) ?? []
  const { first } = gatesLayout(displaySize(display), 0, 1, 0)
  const third = (foldAcross(0.6) - foldAcross(0.3)) * first.w
  expect(fold.drag(fold.x + third, fold.y).fold).toBeCloseTo(params.fold.default + 0.3, 5)
  expect(fold.drag(900, 0).fold).toBe(1)
  const higher = display.handles?.(viewOf(display, params, { values: { bend: 0.8 } }))[1]
  expect(bend.drag(bend.x, higher?.y ?? 0).bend).toBeCloseTo(0.8, 5)
})
