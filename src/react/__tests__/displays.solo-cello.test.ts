// The truth of the Solo Cello display: the string it draws moves as the device's
// own string does, its bow and its finger stand where the device has them, and
// what its two points set.

import { describe, expect, it } from 'vitest'

import { SOLO_CELLO_METERS, SOLO_CELLO_PARAMS } from '../../dsp/devices/solo-cello.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { SOLO_CELLO_FACES } from '../components/displays/solo-cello'
import {
  OPEN_HZ,
  PARTS,
  aside,
  bowStands,
  cornerAt,
  cornersOf,
  gone,
  inStep,
  oneCorner,
  partialShared,
} from '../components/displays/solo-cello-law'
import { celloAtRest } from '../components/displays/solo-cello-play'
import { celloView, muteAt } from '../components/displays/solo-cello-wood'
import { displaySize, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = SOLO_CELLO_FACES['solo-cello']
const params = SOLO_CELLO_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const meters = Object.keys(SOLO_CELLO_METERS)
const view = celloView(displaySize(display))
/** Hands that do not err, and a bow drawn evenly on the D string. */
const EVEN: Values = { hand: 0, vibrato: 0, swell: 0, touch: 0, slide: 0, attack: 0.05, string: 3 }

/** What the device reports of one key held for so long, with these settings. */
async function played(values: Values, hz: number = OPEN_HZ[2] * 1.5, seconds = 0.8) {
  const { device, set } = await loadWasmDevice('solo-cello', 48000)
  for (const [name, value] of Object.entries({ ...EVEN, ...values }))
    set(params[name as keyof typeof params], value)
  device.device_note_on?.(1, hz, 0.7)
  for (let done = 0; done < seconds * 48000; done += 48) device.device_process(48)
  return Object.fromEntries(meters.map((name, n) => [name, device.device_meter?.(n) ?? 0]))
}
const waveOf = (readings: Record<string, number>) =>
  inStep(Float32Array.from({ length: PARTS }, (_, n) => readings[`wave${n + 1}`]))

/** The state of a display that has been told these readings for so long. */
function told(readings: Record<string, number>, seconds = 1, state = celloAtRest()) {
  runDisplay(display, params, seconds, { meters: readings, signal: testSignal(), state })
  return state
}

describe('the string under the bow', () => {
  it('keeps pace with the hair for most of a period and flies back once, as the device says', async () => {
    const readings = await played({})
    const sum = gone(waveOf(readings))
    const at = (n: number) => aside(sum, readings.place, n / PARTS)
    const speeds = Array.from({ length: PARTS }, (_, n) => (at(n + 1) - at(n)) * PARTS)
    // Held, it goes as fast as the bow is drawn; the median is a moment of holding.
    const held = [...speeds].sort((a, b) => a - b)[PARTS / 2]
    expect(held / readings.draw).toBeGreaterThan(0.85)
    expect(held / readings.draw).toBeLessThan(1.15)
    const back = speeds.filter((speed) => speed * readings.draw < 0).length / PARTS
    expect(back).toBeGreaterThan(readings.place / 2)
    expect(back).toBeLessThan(0.3)
    expect(cornersOf(waveOf(readings))).toHaveLength(1)
  })

  it('shows more corners than one when the device is plucked', async () => {
    const plucked = await played({ stroke: 4, place: 0.2 }, OPEN_HZ[2], 0.12)
    expect(cornersOf(waveOf(plucked)).length).toBeGreaterThan(1)
    // Nothing lies on an open string that was plucked, and it is the one that is played.
    expect(told(plucked).strings.map((one) => one.own)).toEqual([false, false, true, false])
  })

  it('draws two straight lines with a corner that runs out to the finger and back', () => {
    const wave = oneCorner()
    const [corner, ...more] = cornersOf(wave)
    expect(more).toEqual([])
    expect(cornerAt(corner, corner.phase)).toBeCloseTo(0, 6)
    expect(cornerAt(corner, corner.phase + 0.25)).toBeCloseTo(0.5, 6)
    expect(cornerAt(corner, corner.phase + 0.5)).toBeCloseTo(1, 6)
    expect(cornerAt(corner, corner.phase + 0.75)).toBeCloseTo(0.5, 6)
    const sum = gone(wave)
    const at = (x: number) => Math.abs(aside(sum, x, corner.phase + 0.3))
    const furthest = Array.from({ length: 101 }, (_, n) => n / 100).sort((a, b) => at(b) - at(a))[0]
    expect(furthest).toBeCloseTo(0.6, 1)
    expect(at(0)).toBeCloseTo(0, 6)
    expect(at(1)).toBeCloseTo(0, 6)
    expect(at(0.3)).toBeCloseTo(at(0.6) / 2, 1)
  })

  it('lets an open string ring in the partial it shares with the note', () => {
    expect(partialShared(OPEN_HZ[1], 2 * OPEN_HZ[1])).toBe(2)
    expect(partialShared(OPEN_HZ[0], OPEN_HZ[2])).toBeNull()
    expect(partialShared(OPEN_HZ[0], OPEN_HZ[1])).toBe(3)
  })
})

describe('the two hands', () => {
  it.each([
    [0, 0],
    [0.4, 0],
    [1, 0],
    [0.35, 4],
  ])('stands where the device plays an open string, at Place %s with Stroke %s', async (...at) => {
    const [place, stroke] = at
    const readings = await played({ place, stroke }, OPEN_HZ[2], 0.3)
    expect(readings.place / bowStands(place, stroke === 4)).toBeCloseTo(1, 1)
    const resting = viewOf(display, params, { values: { place, stroke } })
    expect(display.handles?.(resting)[0].x).toBeCloseTo(view.x(bowStands(place, stroke === 4)), 6)
  })

  it('puts the finger on the string that sounds, where it stops it', async () => {
    const readings = await played({})
    const state = told(readings)
    expect(state.newest).toBe(2)
    expect(state.strings[2].lay).toBeCloseTo(1 / 1.5, 1)
    expect(state.strings[2].finger).toBeGreaterThan(0.95)
    expect(state.strings.map((one) => one.own)).toEqual([false, false, true, false])
    expect(state.stands).toBeCloseTo(readings.place * readings.stopD, 2)
    expect(state.rest).toBeLessThan(0.01)
    // And when the string is still, it comes to rest.
    told({}, 6, state)
    expect(state.rest).toBeGreaterThan(0.95)
    expect(state.strings[2].finger).toBeLessThan(0.01)
    expect(state.dust).toEqual([])
  })
})

it('sets Bow place by the point on the bow, Press by the wheel there, and Mute by the mute', () => {
  const [bow, mute] = display.handles?.(viewOf(display, params, { values: { mute: 0.3 } })) ?? []
  expect(bow.drag(view.x(bowStands(0.7, false)), 0).place).toBeCloseTo(0.7, 6)
  expect(bow.drag(-50, 0)).toEqual({ place: 0 })
  expect(bow.drag(view.x(0) + 40, 0)).toEqual({ place: 1 })
  expect(bow.wheel?.(1).press).toBeCloseTo(params.press.default + 0.04, 9)
  expect(bow.reset?.()).toEqual({ place: params.place.default })
  expect(mute.drag(muteAt(view, 0.8)[0], 0).mute).toBeCloseTo(0.8, 6)
  expect(mute.reset?.()).toEqual({ mute: 0 })
})
