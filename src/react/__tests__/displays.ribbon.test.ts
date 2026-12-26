// The truth of the Ribbon display: its stroke at rest against the hand of the compiled
// device, its marks against the device's readings, and what the two points set.

import { describe, expect, it } from 'vitest'

import { RIBBON_METERS, RIBBON_PARAMS } from '../../dsp/devices/ribbon.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { RIBBON_FACES } from '../components/displays/ribbon'
import {
  RIBBON_PEDALS,
  pedalOctaves,
  placeOf,
  ribbonAge,
  ribbonLayout,
  ribbonRise,
  ribbonSettings,
  ribbonStroke,
  ribbonX,
  slideSeconds,
  throughGlass,
} from '../components/displays/ribbon-law'
import { displaySize, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = RIBBON_FACES.ribbon
const params = RIBBON_PARAMS
type Name = keyof typeof params
type Values = Partial<Record<Name, number>>
const settings = (values: Values = {}) =>
  ribbonSettings((name) => values[name as Name] ?? params[name as Name].default)
const meters = Object.keys(RIBBON_METERS)
const D4 = 293.6648

/** The device after a key at D3, and another at D4 pressed `before` seconds later while it is held. */
async function played(values: Values, before: number) {
  const { device, set } = await loadWasmDevice('ribbon', 48000)
  for (const [name, value] of Object.entries(values)) set(params[name as Name], value)
  const run = (seconds: number) => {
    for (let done = 0; done < Math.round(seconds * 48000); done += 48) device.device_process(48)
  }
  const read = (name: string) => device.device_meter?.(meters.indexOf(name)) ?? 0
  device.device_note_on?.(1, D4 / 2, 0.75)
  run(before)
  device.device_note_on?.(2, D4, 0.75)
  return { run, read }
}

describe('the stroke of the ribbon at rest', () => {
  it.each<[string, Values]>([
    ['at the defaults', {}],
    ['with a slow arm that misses', { glide: 1.2, settle: 0.1, pedalMove: 3 }],
    ['with a quick one', { glide: 0.08, settle: 0.4, swell: 0.6, pedalMove: 2 }],
  ])('goes, lands and is pressed as the device does it, %s', async (_what, values) => {
    // A hand of stone, and no roll, whose turns are never of one size.
    const all: Values = { pedalMove: 1, ...values, vibrato: 0, hand: 0, footTime: 0.9 }
    const hand = await played(all, 0.8)
    for (const one of ribbonStroke(settings(all), 1, 0.8, 2, 0.02).filter(({ at }) => at > 1e-6)) {
      hand.run(0.02)
      const now = 1200 * Math.log2(hand.read('finger') / D4)
      // On the way a third of a millisecond is up to ten cents; where it stands there is no difference.
      const near = one.at < slideSeconds(1, settings(all).glide) ? 15 : 0.5
      expect(Math.abs(now - one.cents), `at ${one.at}`).toBeLessThan(near)
      expect(hand.read('pressure'), `pressed at ${one.at}`).toBeCloseTo(one.pressure, 1)
      expect(hand.read('foot'), `the foot at ${one.at}`).toBeCloseTo(one.foot, 1)
    }
  })

  it('rolls late, as wide and as fast as the device', async () => {
    const values: Values = { vibrato: 40, hand: 0, glide: 0.1, settle: 1 }
    const hand = await played(values, 0.3)
    const turns = (rolls: readonly number[]) =>
      rolls.filter((roll, i) => i > 0 && roll >= 0 && rolls[i - 1] < 0).length
    const device: number[] = []
    for (let i = 0; i < 1000; i++) {
      hand.run(0.004)
      device.push(hand.read('roll'))
    }
    const drawn = ribbonStroke(settings(values), 1, 0.3, 4, 0.004)
      .filter(({ at }) => at > 0)
      .map(({ cents, at }) => (at > 0.3 ? cents : 0))
    const most = (rolls: readonly number[]) => Math.max(...rolls.map(Math.abs))
    // Nothing for the first third of a second, a little in the next, all of it later.
    for (const rolls of [device, drawn]) {
      expect(most(rolls.slice(20, 80))).toBeLessThan(8)
      expect(most(rolls.slice(100, 180))).toBeLessThan(most(rolls.slice(600)))
    }
    expect(most(drawn.slice(600)) / most(device.slice(600))).toBeCloseTo(1, 0)
    expect(Math.abs(turns(drawn) - turns(device))).toBeLessThanOrEqual(3)
  })

  it('takes Glide for an octave, and the pedals go to their intervals', () => {
    expect(slideSeconds(1, 0.36)).toBeCloseTo(0.36, 6)
    expect(slideSeconds(1 / 12, 1)).toBeCloseTo(0.214, 2)
    const cents = RIBBON_PEDALS.map((_, pedal) => 1200 * pedalOctaves(settings({ pedal }), 1))
    expect(cents.map(Math.round)).toEqual([1200, 2400, 702, -200, -500, -1200, -3600])
    expect(pedalOctaves(settings({ pedal: 6, pedalFoot: 0.5 }), 0.5)).toBeCloseTo(-0.75, 6)
  })
})

describe('the playing of the ribbon', () => {
  const size = displaySize(display)
  const at = ribbonLayout(size)
  const middle = placeOf(261.6256)
  const notes = [{ id: 1, frequency: D4, gain: 0.8, age: 0.6, released: null }]
  const marks = (readings: Record<string, number>, values: Values = {}) =>
    runDisplay(display, params, 0.5, {
      values,
      meters: { pressure: 1, foot: 1, roll: 0, other: 1, ...readings },
      signal: testSignal(),
      notes,
    })

  it('has the finger where the device has it, through the glass, and the pedal at its interval', () => {
    const drawn = marks(
      { finger: D4 * 2 ** (20 / 1200), other: D4 / 2 },
      { pedal: 2, pedalMix: 0.5 },
    )
    const x = ribbonX(placeOf(D4) + throughGlass(20) / 1200, middle, at)
    const finger = drawn.calls.filter(({ name }) => name === 'ellipse')
    expect(finger).toHaveLength(1)
    expect(finger[0].args[0]).toBeCloseTo(x, 3)
    const fifth = x + (Math.log2(1.5) * at.band.w) / at.span
    const studs = drawn.calls.filter(({ name, args }) => name === 'arc' && args[2] === 2)
    expect(studs.map(({ args }) => args[0])).toEqual([expect.closeTo(fifth, 3)])
    expect(drawn.words()).toContain('D4')
  })

  it('has two fingers when two keys have one each, and none when the sound is gone', () => {
    const two = (held: typeof notes, readings: Record<string, number>) =>
      runDisplay(display, params, 0.4, {
        values: { second: 4 },
        meters: { pressure: 1, ...readings },
        signal: testSignal(),
        notes: held,
      }).calls.filter(({ name }) => name === 'ellipse').length
    const pair = [...notes, { ...notes[0], id: 2, frequency: D4 * 1.5 }]
    expect(two(pair, { finger: D4, other: D4 * 1.5 })).toBe(2)
    expect(two(notes, { finger: D4, other: 256 })).toBe(1)
    expect(two(notes, { finger: 0, other: 0, pressure: 0 })).toBe(0)
  })

  it('never turns the glass back, and leaves a slide where it is', () => {
    for (let cents = -1200; cents < 1200; cents++)
      expect(throughGlass(cents + 1)).toBeGreaterThan(throughGlass(cents))
    expect(throughGlass(5) / 5).toBeCloseTo(5.95, 1)
    expect(throughGlass(1200) / 1200).toBeCloseTo(1, 1)
  })
})

it('the ribbon has Glide on one post at the height of its slide, and Foot on the other', () => {
  const view = viewOf(display, params)
  const [glide, foot] = display.handles?.(view) ?? []
  const { band, field } = ribbonLayout(view)
  expect(band.y - glide.y).toBeCloseTo(ribbonRise(params.glide.default, field.h), 6)
  expect(ribbonAge(ribbonRise(2.2, field.h), field.h)).toBeCloseTo(2.2, 6)
  expect(glide.drag(0, band.y - ribbonRise(1.5, field.h)).glide).toBeCloseTo(1.5, 6)
  expect(glide.drag(0, 999).glide).toBe(params.glide.min)
  expect(foot.drag(0, band.y - field.h / 4).pedalFoot).toBeCloseTo(0.25, 6)
  expect(foot.drag(0, -99).pedalFoot).toBe(1)
})
