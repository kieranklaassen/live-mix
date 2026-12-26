// The truth of the String Section display: its bows go as the device's own bows
// do, who is lit is who sounds, and what its two points set.

import { describe, expect, it } from 'vitest'

import { STRING_SECTION_METERS, STRING_SECTION_PARAMS } from '../../dsp/devices/string-section.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { STRING_SECTION_FACES } from '../components/displays/string-section'
import { sectionAtRest } from '../components/displays/string-section-play'
import {
  EACH_BOW,
  GROUPS,
  LONG,
  PLUCKED,
  SHORT,
  THROWN,
  TREMOLO,
  WAYS,
  hairSeen,
  litBy,
  playersOf,
  plays,
  seatsOf,
  stageView,
} from '../components/displays/string-section-seats'
import { displaySize, drawDisplay, runDisplay, testSignal, viewOf } from './display-harness'

const { display } = STRING_SECTION_FACES['string-section']
const params = STRING_SECTION_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const meters = Object.keys(STRING_SECTION_METERS)
const CHORD = [43, 50, 59, 67, 76]

/** What the device says, thirty times a second, of one chord held for so long. */
async function played(values: Values, seconds: number, gain = 0.7) {
  const { device, set } = await loadWasmDevice('string-section', 48000)
  for (const [name, value] of Object.entries(values)) set(params[name as keyof Values], value)
  CHORD.forEach((key, n) => device.device_note_on?.(n + 1, 440 * 2 ** ((key - 69) / 12), gain))
  const said: Record<string, number>[] = []
  for (let frame = 0; frame < seconds * 30; frame++) {
    for (let done = 0; done < 1600; done += 32) device.device_process(32)
    said.push(Object.fromEntries(meters.map((name, n) => [name, device.device_meter?.(n) ?? 0])))
  }
  return said
}
const bowsOf = (said: Record<string, number>) =>
  GROUPS.flatMap(({ key }) => Array.from({ length: 8 }, (_, n) => said[`${key}Bow${n + 1}`]))

/** The state of a display that has been told these readings, one after another. */
function told(said: readonly Record<string, number>[], values: Values, state = sectionAtRest()) {
  // Three frames, for the first of a run takes no time: a thirtieth of a second in all.
  for (const readings of said)
    runDisplay(display, params, 1 / 20, { meters: readings, signal: testSignal(), state, values })
  return state
}

describe('the bows', () => {
  it('draws a long bow where the device has it, and no two the same', async () => {
    const said = await played({ way: LONG }, 1.5)
    const state = told(said, { way: LONG })
    const own = bowsOf(said[said.length - 1])
    for (const [n, bow] of state.bows.entries()) {
      expect(bow.off).toBeLessThan(0.05)
      expect(Math.abs(bow.hair - own[n])).toBeLessThan(0.1)
    }
    expect(new Set(own.map((at) => at.toFixed(3))).size).toBeGreaterThan(30)
  })

  it('goes one way through a long bow, and to and fro in a tremolo, as the device does', async () => {
    const turnsIn = async (way: number) => {
      const own = (await played({ way }, 1.2)).slice(12).map((one) => one.firstsBow1)
      const moves = own.slice(1).map((at, n) => Math.sign(at - own[n]))
      return moves.slice(1).filter((move, n) => move * moves[n] < 0).length
    }
    expect(await turnsIn(EACH_BOW)).toBeLessThan(2)
    expect(await turnsIn(TREMOLO)).toBeGreaterThan(5)
  })

  it.each([SHORT, THROWN])('takes the bow off the string after a stroke, way %s', async (way) => {
    const said = await played({ way }, 1)
    const on = said.map((one) => one.firstsBow1 > 0)
    expect(on.some(Boolean)).toBe(true)
    expect(on[on.length - 1]).toBe(false)
    const state = told(said, { way })
    expect(state.bows[0].off).toBeGreaterThan(0.95)
    // The stroke is drawn larger than it is, and stays on the bow.
    const seen = said.filter((_, n) => on[n]).map((one) => hairSeen(way, one.firstsBow1))
    expect(Math.max(...seen) - Math.min(...seen)).toBeGreaterThan(0.08)
    expect(Math.min(...seen)).toBeGreaterThan(0)
    expect(Math.max(...seen)).toBeLessThan(1)
  })

  it('plucks with no bow on the string', async () => {
    const said = await played({ way: PLUCKED }, 0.5)
    expect(said.every((one) => bowsOf(one).every((at) => at <= 0))).toBe(true)
    expect(told(said.slice(0, 2), { way: PLUCKED }).fours[0].pluck).toBeGreaterThan(0.3)
    expect(told(said, { way: PLUCKED }).fours.every((four) => four.ready < 0.01)).toBe(true)
  })
})

describe('who is lit', () => {
  it('is who sounds, and brighter when they are louder', async () => {
    const alone = { part: 2, seats: 1 }
    const state = told(await played(alone, 1), alone)
    const lit = state.fours.map((four) => four.lit > 0.05)
    // The front four of the second violins, and nobody else.
    expect(lit).toEqual(state.fours.map((_, n) => n === 2))
    const soft = told(await played({}, 1, 0.15), {})
    const loud = told(await played({}, 1, 1), {})
    loud.fours.forEach((four, n) => expect(four.lit).toBeGreaterThan(soft.fours[n].lit))
    expect(litBy(0)).toBe(0)
    // And when it is still, everybody comes to rest.
    told(
      Array.from({ length: 150 }, () => ({})),
      {},
      loud,
    )
    for (const four of loud.fours) {
      expect(four.lit).toBeLessThan(0.01)
      expect(four.ready).toBeLessThan(0.01)
    }
  })

  it.each([0, 1, 2])('seats as many as Players asks for, all on the picture, at %s', (seats) => {
    const frame = viewOf(display, params, { values: { seats, width: 1 } })
    const all = seatsOf(stageView(frame))
    expect(all).toHaveLength(5 * playersOf(seats))
    expect(new Set(all.map((one) => 8 * one.group + one.player)).size).toBe(all.length)
    const { width, height } = displaySize(display)
    for (const { x, y, size } of all) {
      expect(x).toBeGreaterThan(0)
      expect(x).toBeLessThan(width)
      expect(y).toBeLessThan(height)
      expect(y - 16 * size).toBeGreaterThan(14)
    }
  })

  it('lights forty with few enough marks to be drawn sixty times a second', async () => {
    const state = told(await played({}, 1), {})
    const drawn = drawDisplay(display, params, { signal: testSignal(), state })
    // With its hall, which a browser keeps as a picture.
    expect(drawn.marks()).toBeLessThan(560)
  })

  it('leaves out who Part and Basses leave out', () => {
    const asked = (values: Values) => {
      const frame = viewOf(display, params, { values })
      return GROUPS.filter((group) => plays(frame, group)).map((group) => group.key)
    }
    expect(asked({})).toHaveLength(5)
    expect(asked({ basses: 2 })).toEqual(['firsts', 'seconds', 'violas', 'cellos'])
    expect(asked({ part: 4 })).toEqual(['cellos'])
    expect(WAYS).toHaveLength(params.way.max + 1)
  })
})

it('sets Swell by the baton, Press by the wheel there, and Width by the edge', () => {
  const at = (values: Values) => display.handles?.(viewOf(display, params, { values })) ?? []
  const [baton, width] = at({})
  expect(baton.drag(0, at({ swell: 0.9 })[0].y).swell).toBeCloseTo(0.9, 6)
  expect(baton.drag(0, -50)).toEqual({ swell: 1 })
  expect(baton.wheel?.(1).press).toBeCloseTo(params.press.default + 0.04, 9)
  expect(baton.reset?.()).toEqual({ swell: params.swell.default })
  expect(width.drag(at({ width: 0.25 })[1].x, 0).width).toBeCloseTo(0.25, 6)
  expect(width.drag(0, 0)).toEqual({ width: 0 })
  expect(width.reset?.()).toEqual({ width: params.width.default })
})
