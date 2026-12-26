// The display of Two Echoes against its device: what is left of a sound after
// a turn, how long a turn is and where each machine lands are held to the
// compiled device; that sound goes round, comes to rest and is dragged, to the
// drawing.

import { describe, expect, it } from 'vitest'

import { type PlanarAudio } from '../../core/render/encode'
import { compileFromDisk, toDb } from '../../dsp/__tests__/render-support'
import { renderPatch } from '../../dsp/patch-render'
import { PLAIN_COLOURS } from '../components/display-kit'
import { TWO_ECHOES_FACES } from '../components/displays/two-echoes'
import { newMachine, oldMachine, thrown, wornTo } from '../components/displays/two-echoes-law'
import { twoEchoesLayout } from '../components/displays/two-echoes-room'
import {
  drawDisplay,
  drawnPaths,
  metersOf,
  runDisplay,
  stockDescriptors,
  testSignal,
  viewOf,
} from './display-harness'

const { display } = TWO_ECHOES_FACES['two-echoes']
const descriptor = stockDescriptors().get('two-echoes')
const params = descriptor?.params ?? {}
const RATE = 48000
const AT_REST = metersOf(descriptor?.meters, 1)

const view = (values: Record<string, number>, width = 204) =>
  viewOf(display, params, { values, width, height: 100 })

/** A short tone, and what the two machines alone make of it. */
async function echoes(values: Record<string, number>): Promise<PlanarAudio> {
  const tone = new Float32Array(RATE / 10)
  for (let n = 0; n < 0.03 * RATE; n++) {
    const t = n / RATE
    tone[n] = 0.2 * Math.sin(2 * Math.PI * 700 * t) * Math.sin((Math.PI * t) / 0.03)
  }
  const plain = { mix: 1, chorus: 0, spring: 0, oldAge: 0, newAge: 0, oldInput: 0 }
  return renderPatch(
    {
      id: 'two-echoes-display',
      name: 'Two Echoes display',
      category: 'echo',
      description: 'x.',
      effects: [{ deviceId: 'two-echoes', params: { ...plain, ...values } }],
    },
    {
      durationSec: 2.6,
      sampleRate: RATE,
      input: { sampleRate: RATE, channels: [tone, tone] },
      compile: compileFromDisk,
    },
  )
}

/** The highest sample in the 30 ms in which a sound that comes at `at` seconds is heard. */
function peakAt(audio: PlanarAudio, side: number, at: number): number {
  let peak = 0
  for (let n = Math.round((at - 0.005) * RATE); n < (at + 0.035) * RATE; n++)
    peak = Math.max(peak, Math.abs(audio.channels[side][n]))
  return peak
}

describe('one turn of a reel', () => {
  it.each([
    ['the near head', { oldHeads: 0, oldRepeats: 0.6 }],
    ['the middle head', { oldHeads: 1, oldRepeats: 0.8 }],
    ['the far head', { oldHeads: 2, oldRepeats: 0.45 }],
  ])('is one repeat of the old machine from %s', async (_name, set) => {
    const values = { oldTime: 600, balance: 0, sides: 2, ...set }
    const machine = oldMachine(view(values))
    const audio = await echoes(values)
    for (const turn of [1, 2, 3]) {
      const now = peakAt(audio, 0, turn * machine.turnSeconds)
      const next = peakAt(audio, 0, (turn + 1) * machine.turnSeconds)
      expect(Math.abs(toDb(next / now) - toDb(machine.keep)), `turn ${turn}`).toBeLessThan(0.8)
    }
  })

  it('is one repeat of the new machine, which lands where the lamps are lit', async () => {
    const values = { tie: 3, oldTime: 560, newHeads: 0, newRepeats: 0.7, newThrow: 1, balance: 1 }
    const settings = view({ ...values, sides: 3 })
    const machine = newMachine(settings)
    expect(machine.seconds).toBeCloseTo(0.42, 6)
    const audio = await echoes({ ...values, sides: 3 })
    const head = machine.heads[3]
    for (const turn of [0, 1, 2]) {
      const sides = [0, 1].map((side) => peakAt(audio, side, (turn + 1) * machine.turnSeconds))
      const [left, right] = thrown(settings, head, turn)
      expect(sides[0] > 100 * sides[1], `turn ${turn} is on the left`).toBe(left > right)
      expect(sides[1] > 100 * sides[0], `turn ${turn} is on the right`).toBe(right > left)
    }
    const fall = toDb(peakAt(audio, 1, 0.84) / peakAt(audio, 0, 0.42))
    expect(Math.abs(fall - toDb(machine.keep))).toBeLessThan(1.5)
  })
})

describe('the two reels', () => {
  const ink = (drawn: ReturnType<typeof drawDisplay>) =>
    drawnPaths(drawn).filter((path) => path.colour === PLAIN_COLOURS.ink)

  it('are as large as their times are long, and alike when they are tied as equals', () => {
    const own = twoEchoesLayout(view({ oldTime: 900, newTime: 150 }))
    expect(own.old.radius).toBeGreaterThan(own.fresh.radius + 5)
    const equal = twoEchoesLayout(view({ oldTime: 900, newTime: 150, tie: 1 }))
    expect(equal.fresh.radius).toBeCloseTo(equal.old.radius, 6)
    // The other way round, they change places.
    expect(twoEchoesLayout(view({ sides: 1 })).old.x).toBeGreaterThan(102)
    expect(own.old.x).toBeLessThan(102)
  })

  it('wind up the sound at their own speeds, and stand still when it is gone', () => {
    const state = display.init?.() as { old: { along: number }; fresh: { along: number } }
    const run = (seconds: number, now: number, level: number) =>
      runDisplay(display, params, seconds, {
        state,
        now,
        meters: AT_REST,
        signal: testSignal(level, level),
      })
    run(1.8, 10, 0.4)
    expect(state.old.along).toBeCloseTo(1.77 / 0.48, 1)
    expect(state.fresh.along).toBeCloseTo(1.77 / 0.36, 1)
    run(14, 12, 0)
    const stood = state.old.along
    run(1, 27, 0)
    expect(state.old.along - stood).toBeLessThan(0.05)
  })

  it('draw a worn tape with thin places and a fresh one without', () => {
    const places = Array.from({ length: 420 }, (_, n) => n / 100)
    expect(Math.min(...places.map((along) => wornTo(along, 0)))).toBe(1)
    expect(Math.min(...places.map((along) => wornTo(along, 1)))).toBeLessThan(0.1)
    // The old one's sound is filled shapes, the new one's strokes.
    const drawn = drawDisplay(display, params, { width: 204, values: { balance: 0.5 } })
    expect(ink(drawn).filter((path) => path.kind === 'fill').length).toBeGreaterThan(2)
    expect(
      ink(drawn).filter((path) => path.kind === 'stroke' && path.points.length > 40).length,
    ).toBeGreaterThan(2)
  })

  it('take a time from the hand on their rim, and keep their share when tied', () => {
    const [old, fresh] = display.handles?.(view({})) ?? []
    expect(old.drag(old.x, old.y).oldTime).toBeCloseTo(480, 3)
    const { oldTime } = old.drag(old.x - 2, old.y + 5)
    const grown =
      twoEchoesLayout(view({ oldTime })).old.radius - twoEchoesLayout(view({})).old.radius
    expect(grown).toBeCloseTo((2 * Math.SQRT1_2 + 5 * (1 + Math.SQRT1_2)) / (2 + Math.SQRT2), 3)
    expect(fresh.drag(fresh.x, fresh.y)).toEqual({ newTime: expect.closeTo(360, 3) as number })
    const tied = display.handles?.(view({ tie: 4 }))[1]
    expect(tied?.drag(tied.x, tied.y).oldTime).toBeCloseTo(480, 3)
    // At an end of its range the new reel has not all of its share, and a still hand moves nothing.
    for (let tie = 1; tie < 6; tie++)
      for (const oldTime of [120, 150, 900, 1200]) {
        const rim = display.handles?.(view({ tie, oldTime }))[1]
        expect(rim?.drag(rim.x, rim.y, {}).oldTime, `${tie} at ${oldTime}`).toBeCloseTo(oldTime, 2)
      }
  })
})
