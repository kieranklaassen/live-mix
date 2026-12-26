// The Three Waves display: its arithmetic against the compiled device, its drawing against both.

import { describe, expect, it } from 'vitest'

import { THREE_WAVES_METERS, THREE_WAVES_PARAMS } from '../../dsp/devices/three-waves.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { THREE_WAVES_FACES } from '../components/displays/three-waves'
import {
  threeCorner,
  threeFilter,
  threePass,
  threeShape,
} from '../components/displays/three-waves-law'
import { threeLayout, threeSunX, threeSunY } from '../components/displays/three-waves-sea'
import { displaySize, drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const params = THREE_WAVES_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
const { display } = THREE_WAVES_FACES['three-waves']
const { stage } = threeLayout(displaySize(display))
const hz = (key: number): number => 440 * 2 ** ((key - 69) / 12)
/** `control`: the hertz the second is over its interval at a key and the third under it, with no life in them. */
const apart = ({ beat = 0.7, tune2 = 0, tune3 = -12 }: Values, key: number) => {
  const wide = beat * Math.sqrt(hz(key) / 220)
  return [wide * Math.min(2 ** (tune2 / 12), 1), -0.62 * wide * Math.min(2 ** (tune3 / 12), 1)]
}

/** A key held for `seconds` at 0.7: the device's sound from there on and what it says of itself. */
async function played(values: Values, key: number, seconds: number) {
  const loaded = await loadWasmDevice('three-waves', RATE)
  for (const [name, value] of Object.entries(values)) loaded.set(params[name as Name], value)
  loaded.device.device_note_on?.(1, hz(key), 0.7)
  loaded.renderSilence(seconds)
  const { device } = loaded
  const readings = Object.fromEntries(
    Object.entries(THREE_WAVES_METERS).map(([name, { id }]) => [
      name,
      device.device_meter?.(id) ?? NaN,
    ]),
  )
  const listen = (samples: number): number[] => {
    const heard: number[] = []
    while (heard.length < samples) {
      device.device_process(128)
      heard.push(...loaded.view(device.device_out_left(), 128))
    }
    return heard
  }
  return { listen, readings }
}
const dot = (a: number[], b: number[]): number => a.reduce((sum, one, i) => sum + one * b[i], 0)
const STILL: Values = { life: 0, attack: 0.001, filterSustain: 1, sustain: 1 }

describe('the arithmetic of the Three Waves display', () => {
  it('puts the sun where the filter of the device stands, at every key and setting', async () => {
    for (const set of [
      { cutoff: 520, resonance: 0.35, contour: 0.52 },
      { cutoff: 90, resonance: 0, contour: 0.2 },
      { cutoff: 523, resonance: 1, contour: 0 },
    ])
      for (const key of [38, 60, 79]) {
        const { readings } = await played({ ...STILL, ...set }, key, 0.5)
        const meant = threeCorner(set, hz(key), readings.opening)
        expect(1200 * Math.log2(readings.corner / meant)).toBeCloseTo(0, -1)
      }
  })

  it('drifts the waves by the hertz the device has them apart', async () => {
    for (const set of [{ beat: 0.7 }, { beat: 3, tune2: 7, tune3: -24 }])
      for (const key of [38, 57, 76]) {
        const { readings } = await played({ ...STILL, ...set }, key, 0.3)
        const [second, third] = apart(set, key)
        expect(Math.abs(readings.apart2 - second)).toBeLessThan(0.02 * Math.abs(second) + 0.001)
        expect(Math.abs(readings.apart3 - third)).toBeLessThan(0.02 * Math.abs(third) + 0.001)
      }
    // What is alive in it wanders from there, and the reading says so.
    const alive = await played({ life: 1 }, 57, 1.1)
    expect(Math.abs(alive.readings.apart2 - apart({}, 57)[0])).toBeGreaterThan(0.01)
  })

  it('draws each wave in the shape that comes out of the device', async () => {
    const open: Values = { ...STILL, level2: 0, level3: 0, push: 0, cutoff: 14000, resonance: 0 }
    const waves = [0, 1, 2, 3, 4, 5]
    // High up, where the mixer's own tone is not in the way.
    const period = RATE / hz(76)
    /** How alike what is heard and a drawn wave are; its turn is not known, so the best of a hundred is taken. */
    const alike = (sound: number[], wave: number): number => {
      let best = 0
      for (let turn = 0; turn < 1; turn += 0.01) {
        const drawn = sound.map((_, i) => threeShape(0, wave, turn + i / period))
        best = Math.max(best, dot(drawn, sound) / Math.sqrt(dot(drawn, drawn) * dot(sound, sound)))
      }
      return best
    }
    for (const wave of waves) {
      const sound = (await played({ ...open, wave1: wave, contour: 1 }, 76, 0.6)).listen(4 * period)
      const likeness = waves.map((other) => alike(sound, other))
      expect(likeness[wave], `wave ${wave}`).toBeGreaterThan(0.94)
      expect(likeness.indexOf(Math.max(...likeness)), `wave ${wave}`).toBe(wave)
    }
  })

  it('rounds a wave as four poles do, and brings out what stands at the cutoff', () => {
    const through = (turns: number, corner: number, resonance: number): number => {
      const wave = Float32Array.from({ length: 6000 }, (_, i) => Math.sin(2 * Math.PI * turns * i))
      threeFilter(wave, corner, resonance)
      return Math.max(...wave.subarray(4000))
    }
    for (const ratio of [0.25, 1, 2, 4])
      expect(through(0.004 * ratio, 0.004, 0)).toBeCloseTo(threePass(ratio, 0), 2)
    // The picture has three quarters of the loop, and gives back the bass it takes.
    const bass = (r: number): number => 1 + 0.6 * 3.3 * r
    for (const ratio of [0.25, 1, 2])
      expect(through(0.004 * ratio, 0.004, 0.8)).toBeCloseTo(threePass(ratio, 0.6) * bass(0.8), 1)
  })
})

describe('the picture of Three Waves', () => {
  const run = (values: Values, meters: Record<string, number>, seconds = 0.4) =>
    runDisplay(display, params, seconds, { values, meters, signal: testSignal() })
  const sounding = { loudness: 1, corner: 1600, pitch: 147, growl: 0.5, apart2: 0.7, apart3: -0.2 }

  it('has the sun at the reported cutoff, across by the resonance', () => {
    for (const [corner, resonance] of [
      [300, 0.1],
      [6000, 0.8],
    ]) {
      const drawn = run({ resonance }, { ...sounding, corner })
      const suns = drawn.calls.filter(({ name, args }) => name === 'arc' && Number(args[2]) > 7)
      expect(suns.length).toBeGreaterThan(0)
      expect(suns[0].args[0]).toBeCloseTo(threeSunX(resonance, stage), 3)
      expect(suns[0].args[1]).toBeCloseTo(threeSunY(corner, stage), 1)
      expect(drawn.words()[0]).toBe('D3')
    }
  })

  it('leaves out an oscillator that is turned down, and stands still with no note', () => {
    const crests = (values: Values): number =>
      drawnPaths(run(values, sounding)).filter(
        (path) => path.kind === 'stroke' && path.points.length > 200,
      ).length
    expect(crests({})).toBe(3)
    expect(crests({ level2: 0 })).toBe(2)
    expect(crests({ level2: 0, level3: 0 })).toBe(1)
    const rest = { ...sounding, loudness: 0, pitch: 0, corner: 0 }
    expect(run({}, rest, 2).print()).toBe(run({}, rest, 3).print())
    expect(run({}, sounding, 2).print()).not.toBe(run({}, sounding, 2.2).print())
  })

  it('sets the cutoff and the contour by its two points', () => {
    const [cutoff, contour] = display.handles?.(viewOf(display, params)) ?? []
    const octave = threeSunY(500, stage) - threeSunY(1000, stage)
    expect(cutoff.drag(cutoff.x, cutoff.y - octave).cutoff).toBeCloseTo(1040, 0)
    expect(contour.drag(contour.x, contour.y - octave, {}).contour).toBeCloseTo(0.52 + 1 / 7, 3)
    expect(cutoff.wheel?.(2).resonance).toBeCloseTo(0.41, 5)
  })
})
