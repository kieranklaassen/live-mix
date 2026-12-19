// Whether a stroke is on its note from its beginning. How far each is off it at
// every moment is known from its making.

import { describe, expect, it } from 'vitest'

import { hertz, noise, RATE, tone } from '../../__tests__/fixtures/made-audio'
import { startsOffIn } from '../starts'
import { pluck } from './made-plucks'

const startOf = (audio: Float32Array, note: number): number | undefined =>
  startsOffIn(audio, RATE, { from: 0, to: audio.length, note })

describe('how far a stroke begins off its note', () => {
  it('is how far it is off that in its first tenth of a second', () => {
    for (const key of [40, 57, 74]) {
      for (const glide of [-60, -30, 0, 45]) {
        // It has come so far by the middle of that time, as its making has it. The partials of a stiff string are a few cents higher than its note.
        const known = glide * Math.exp(-0.07 / 0.15)
        const off = startOf(pluck({ key, glide }, 1), key) ?? NaN
        expect(Math.abs(off - known), `${key}, ${glide} cents`).toBeLessThan(8)
      }
    }
  })

  it('counts from the note that the stroke has, and not from its key', () => {
    const audio = pluck({ key: 57, cents: 30 }, 1)
    expect((startOf(audio, 57) ?? NaN) - (startOf(audio, 57.3) ?? NaN)).toBeCloseTo(30, 0)
  })

  it('is nothing in a bar of metal, whose loud high tones at first are no partials of its note', () => {
    const bar = (key: number, [first, second]: readonly [number, number]): Float32Array => {
      const own = tone(1, hertz(key), [[1, 0.2]])
      const over = tone(1, hertz(key), [
        [first, 1],
        [second, 0.6],
      ])
      const falls = (value: number, i: number, by: number): number =>
        value * 10 ** ((-by * i) / RATE)
      return own.map((value, i) => falls(value, i, 1.5) + falls(over[i], i, 3))
    }
    for (const key of [84, 91, 96, 103]) {
      for (const tones of [
        [2.76, 5.4],
        [3.05, 5.72],
      ] as const) {
        const off = startOf(bar(key, tones), key) ?? 0
        expect(Math.abs(off), `${key}, ${tones.join(' and ')}`).toBeLessThan(5)
      }
    }
  })

  it('is not a whole wave off in a high note, of which many go by in so short a time', () => {
    for (const key of [98, 103, 107]) {
      expect(Math.abs(startOf(pluck({ key, rings: 1 }, 1), key) ?? 0), `${key}`).toBeLessThan(8)
    }
  })

  it('is not told of a noise, or of what is over too soon', () => {
    expect(startOf(noise(1), 57)).toBeUndefined()
    expect(startOf(pluck({ key: 57 }, 0.06), 57)).toBeUndefined()
  })
})
