import { describe, expect, it } from 'vitest'

import { FingerTake } from '../FingerTake'
import { type FingerEvent } from '../fingers'

const down = (finger: number, note: number): FingerEvent => {
  return { type: 'down', finger, note, velocity: 0.7 }
}
const bend = (finger: number, value: number): FingerEvent => {
  return { type: 'move', finger, axis: 'bend', value }
}
const up = (finger: number): FingerEvent => ({ type: 'up', finger, velocity: 0 })

describe('FingerTake', () => {
  it('writes each note with what its own finger did, from its own start', () => {
    const take = new FingerTake()
    take.add([down(1, 60)], 2)
    take.add([down(2, 64)], 2.5)
    for (let i = 0; i <= 100; i += 1) take.add([bend(2, i / 50)], 2.5 + i / 100)
    take.add([up(1)], 3)
    take.add([up(2)], 4)
    expect(take.notes(10)).toEqual([
      { atSec: 2, durSec: 1, note: 60, gain: 0.7 },
      {
        ...{ atSec: 2.5, durSec: 1.5, note: 64, gain: 0.7 },
        fingers: {
          bend: [
            [0, 0],
            [1, 2],
          ],
        },
      },
    ])
  })

  it('holds a value through a pause in which the hand was still', () => {
    const take = new FingerTake()
    take.add([down(1, 60), bend(1, 1)], 0)
    take.add([bend(1, 3)], 2)
    take.add([up(1)], 3)
    expect(take.notes(3)[0].fingers?.bend).toEqual([
      [0, 1],
      [1.995, 1],
      [2, 3],
    ])
  })

  it('writes a held note up to now, and forgets on clear', () => {
    const take = new FingerTake()
    take.add([down(1, 60), up(1), down(2, 62)], 1)
    take.add([bend(9, 1), up(9)], 1)
    expect(take.notes(1.5).map(({ durSec }) => durSec)).toEqual([0.001, 0.5])
    take.clear()
    expect(take.notes(2)).toEqual([])
    take.add([up(2)], 2)
    expect(take.notes(2)).toEqual([])
  })
})
