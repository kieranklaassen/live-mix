// The truth of the Fingertip display: the finger its knobs make and the fingers
// it is told of, against the compiled device, and what its point sets.

import { describe, expect, it } from 'vitest'

import { FINGERTIP_METERS, FINGERTIP_PARAMS } from '../../dsp/devices/fingertip.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { FINGERTIP_FACES } from '../components/displays/fingertip'
import {
  fingertipAtRest,
  fingertipLayout,
  printLeft,
  ringSeconds,
  yOfFront,
  type FingertipState,
} from '../components/displays/fingertip-hand'
import { fingertipReach } from '../components/displays/fingertip-print'
import { fingertipPress, xOfPlace } from '../components/displays/fingertip-touch'
import { displaySize, drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = FINGERTIP_FACES.fingertip
const params = FINGERTIP_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const meters = Object.keys(FINGERTIP_METERS)
const size = displaySize(display)
const { field, knobs } = fingertipLayout(size)
/** A hand of stone: nothing leans, shakes, misses or wanders. */
const STONE: Values = { life: 0, swell: 0, vibrato: 0, attack: 0.003, settle: 1 }

async function played(values: Values) {
  const { device, set } = await loadWasmDevice('fingertip', 48000)
  for (const [name, value] of Object.entries({ ...STONE, ...values }))
    set(params[name as keyof typeof params], value)
  const run = (seconds: number) => {
    for (let done = 0; done < Math.round(seconds * 48000); done += 48) device.device_process(48)
  }
  const read = () =>
    Object.fromEntries(meters.map((name, index) => [name, device.device_meter?.(index) ?? 0]))
  return { device, run, read }
}

/** The state of a display that has been told these readings for so long. */
function told(readings: Record<string, number>, seconds = 1, state = fingertipAtRest()) {
  const drawn = runDisplay(display, params, seconds, {
    meters: readings,
    signal: testSignal(),
    state,
  })
  return { state, drawn }
}

describe('the finger the knobs make', () => {
  it.each([
    [0, 0.7, 0.72],
    [0.58, 0.7, 0.72],
    [1, 0.7, 0.72],
    [0.58, 0.7, 0.35],
    [0.58, 1, 1],
    [0.8, 0, 0.2],
  ])('presses as the device says, with Press %s, Touch %s and a key at %s', async (...at) => {
    const [press, touch, gain] = at
    const hand = await played({ press, touch })
    hand.device.device_note_on?.(1, 330, gain)
    hand.run(1.5)
    expect(hand.read().press1).toBeCloseTo(fingertipPress(press, touch, gain), 2)
  })

  it('lies as far to the front as Front, and one on its key goes from there to the ends', async () => {
    const hand = await played({ front: 0.3 })
    hand.device.device_note_on?.(1, 330, 0.7)
    hand.run(0.5)
    expect(hand.read().front1).toBeCloseTo(0.3, 2)
    for (const [slide, front] of [
      [0, 1],
      [0.25, 0.65],
      [0.75, 0.15],
      [1, 0],
    ]) {
      hand.device.device_note_finger?.(1, 2, slide)
      hand.run(0.3)
      expect(hand.read().front1, `slid to ${slide}`).toBeCloseTo(front, 2)
    }
  })

  it('rings as long as the device lets its material ring', () => {
    expect(ringSeconds(0)).toBeCloseTo(0.06, 9)
    expect(ringSeconds(1)).toBeCloseTo(0.06 * 2 ** 7.6, 9)
    const touch = { ...fingertipAtRest().touches[0], sounds: true, gone: 0.5 }
    expect(printLeft({ ...touch, gone: 0 }, 0.5)).toBe(1)
    expect(printLeft(touch, 0.5)).toBeCloseTo(Math.exp(-0.5 / ringSeconds(0.5)), 9)
    expect(printLeft({ ...touch, sounds: false }, 1)).toBeCloseTo(Math.exp(-1), 9)
  })
})

describe('the hand on the glass', () => {
  it('puts each finger where the device has it: its pitch with the bend, its place, its weight', async () => {
    const hand = await played({ fingers: 0, material: 3 })
    hand.device.device_note_on?.(1, 220, 0.8)
    hand.device.device_note_on?.(2, 440, 0.8)
    hand.device.device_note_finger?.(2, 0, 3)
    hand.device.device_note_finger?.(2, 1, 1)
    hand.device.device_note_finger?.(2, 2, 0)
    hand.run(1.2)
    const readings = hand.read()
    const { state } = told(readings)
    const [low, high] = state.touches
    expect(12 * Math.log2(2 ** low.place / 220)).toBeCloseTo(0, 1)
    expect(12 * Math.log2(2 ** high.place / 440)).toBeCloseTo(3, 1)
    expect(high.front).toBeCloseTo(1, 1)
    expect(high.press).toBeCloseTo(readings.press2, 2)
    expect(fingertipReach(high.press)).toBeGreaterThan(fingertipReach(low.press))
    for (const { place, front } of [low, high]) {
      expect(xOfPlace(place, state, field)).toBeGreaterThan(field.x)
      expect(xOfPlace(place, state, field)).toBeLessThan(field.x + field.w)
      expect(yOfFront(front, field)).toBeLessThan(field.y + field.h)
    }
  })

  it('knows a finger that is caught, and draws it as an outline in the ink', async () => {
    const hand = await played({})
    hand.device.device_note_on?.(1, 330, 0.7)
    hand.run(0.4)
    hand.device.device_set_param(params.hold.id, 1)
    hand.device.device_note_off?.(1)
    hand.run(0.4)
    const { state, drawn } = told(hand.read())
    expect(state.touches[0].caught).toBe(true)
    expect(state.touches[0].press).toBeGreaterThan(0.3)
    const outlines = (of: typeof drawn) =>
      drawnPaths(of).filter((path) => path.kind === 'stroke' && path.width === 1.25).length
    expect(outlines(drawn)).toBe(1)
    expect(outlines(told({ ...hand.read(), press1: 0.5 }).drawn)).toBe(0)
  })

  it('draws the way of a finger that slides, not of one that shakes, and comes to rest', () => {
    const going = (hz: (time: number) => number) => {
      const state = fingertipAtRest()
      runDisplay(display, params, 1, { signal: testSignal(), state }, (time) => ({
        meters: { hz1: hz(time), press1: 0.6, front1: 0.3 },
      }))
      return state
    }
    const way = (state: FingertipState) => {
      const places = state.touches[0].way.map((step) => step.place)
      return Math.max(...places) - Math.min(...places)
    }
    expect(way(going((time) => 220 * 2 ** Math.min(1, 2 * time)))).toBeGreaterThan(0.95)
    expect(way(going((time) => 220 * 2 ** (0.025 * Math.sin(35 * time))))).toBeLessThan(0.06)
    const state = going(() => 220)
    expect(state.rest).toBeLessThan(0.01)
    told({ hz1: 0 }, 5, state)
    expect(state.left).toEqual([])
    expect(state.rest).toBeGreaterThan(0.95)
  })
})

it('sets Front by the height of its point, and Press by the wheel over it', () => {
  const [front] = display.handles?.(viewOf(display, params, { values: { front: 0.5 } })) ?? []
  expect(front.y).toBeCloseTo(knobs.y + knobs.h / 2, 6)
  expect(front.drag(0, yOfFront(0.8, knobs)).front).toBeCloseTo(0.8, 9)
  expect(front.drag(0, -50)).toEqual({ front: 0 })
  expect(front.wheel?.(1).press).toBeCloseTo(params.press.default + 0.04, 9)
  expect(front.reset?.()).toEqual({ front: params.front.default })
})
