import { beforeEach, describe, expect, it, vi } from 'vitest'

import { fitLoop } from '../fit'
import { type judgeOf, type momentOf } from '../fit-judge'

const RATE = 48000

/** How many rings were held against the file since the last test. */
const held = vi.hoisted(() => ({ times: 0 }))

vi.mock('../fit-judge', async (original) => {
  const real = await original<{
    readonly judgeOf: typeof judgeOf
    readonly momentOf: typeof momentOf
  }>()
  return {
    ...real,
    judgeOf: (...of: Parameters<typeof judgeOf>): ReturnType<typeof judgeOf> => {
      const strays = real.judgeOf(...of)
      return (...given) => {
        held.times += 1
        return strays(...given)
      }
    },
  }
})

beforeEach(() => {
  held.times = 0
})

/** Six harmonics that go up and down by 70 cents, six times in a second, from a stroke on. */
const trembling = (t: number): number => {
  const turned = 210 * (t - (0.04 / (12 * Math.PI)) * (Math.cos(12 * Math.PI * t) - 1))
  return [1, 2, 3, 4, 5, 6].reduce((sum, k) => sum + 0.1 * Math.sin(2 * Math.PI * k * turned), 0)
}

/** A loop of `count` such tones `gap` seconds apart, moved up by 5 semitones. */
function moved(count: number, gap: number): void {
  const x = Float32Array.from({ length: Math.round(count * gap * RATE) }, (_, i) =>
    trembling((i / RATE) % gap),
  )
  fitLoop(
    [x],
    RATE,
    { beats: 8, ratio: 1, semitones: 5, how: 'cut', said: '' },
    { seconds: count * gap },
    Array.from({ length: count }, (_, i) => i * gap),
  )
}

describe('how a tone that trembles is laid after a stroke', () => {
  it('is weighed for long pieces and for short ones, in short moments and in long ones', () => {
    moved(4, 0.5)
    expect(held.times).toBe(2 * 2 * 4)
  })

  it('is not weighed where the next stroke comes so soon that no piece can be long', () => {
    moved(16, 0.12)
    expect(held.times).toBe(0)
  })
})
