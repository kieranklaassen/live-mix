import { describe, expect, it } from 'vitest'

import {
  type FingerPoint,
  FingerWalk,
  fingersAtTempo,
  type NoteFingers,
  thinFinger,
  thinFingers,
} from '../finger-lines'

/** The value of a line at a moment, as a render follows it. */
function at(points: readonly FingerPoint[], atSec: number): number | undefined {
  let heard: number | undefined
  new FingerWalk({ bend: points }).follow(atSec, (_axis, value) => (heard = value))
  return heard
}

/** The most a thinned line is off any point of what was sent. */
function furthest(sent: readonly FingerPoint[], kept: readonly FingerPoint[]): number {
  return Math.max(...sent.map(([sec, value]) => Math.abs((at(kept, sec) ?? NaN) - value)))
}

/** Two seconds of a hand at 200 values a second. */
const drawn = (of: (sec: number) => number): FingerPoint[] =>
  Array.from({ length: 400 }, (_, i) => [i / 200, of(i / 200)])

describe('thinFinger', () => {
  it('leaves two points of a straight slide and one of a finger that is still', () => {
    expect(
      thinFinger(
        drawn((sec) => sec * 6),
        0.02,
      ),
    ).toHaveLength(2)
    expect(
      thinFinger(
        drawn(() => 0.4),
        0.01,
      ),
    ).toEqual([[0, 0.4]])
    expect(thinFinger([], 0.01)).toEqual([])
    expect(thinFinger([[0.2, 1]], 0.01)).toEqual([[0.2, 1]])
  })

  it('stays within the tolerance of everything that was sent, with a fraction of the points', () => {
    const vibrato = drawn((sec) => 0.4 * Math.sin(2 * Math.PI * 5.5 * sec) * Math.min(1, sec * 2))
    let seed = 3
    const shaky = drawn((sec) => {
      seed = (seed * 16807) % 2147483647
      return 2 * sec + (0.018 * seed) / 2147483647
    })
    for (const [sent, most] of [
      [vibrato, 110],
      [shaky, 2],
    ] as const) {
      const kept = thinFinger(sent, 0.02)
      expect(furthest(sent, kept)).toBeLessThanOrEqual(0.02 + 1e-9)
      expect(kept.length).toBeLessThanOrEqual(most)
      expect(kept[0]).toEqual(sent[0])
      expect(kept.at(-1)).toEqual(sent.at(-1))
      // Every point it keeps is one that was sent.
      for (const point of kept) expect(sent).toContainEqual(point)
    }
  })

  it('finds the fewest, as going through every choice does', () => {
    let seed = 11
    const next = () => (seed = (seed * 16807) % 2147483647) / 2147483647
    for (let round = 0; round < 40; round += 1) {
      const sent: FingerPoint[] = Array.from({ length: 9 }, (_, i) => [i + next() / 2, next()])
      let fewest = Infinity
      for (let mask = 0; mask < 1 << 7; mask += 1) {
        const some = sent.filter((_, i) => i === 0 || i === 8 || (mask >> (i - 1)) & 1)
        if (furthest(sent, some) <= 0.25) fewest = Math.min(fewest, some.length)
      }
      const kept = thinFinger(sent, 0.25)
      expect(furthest(sent, kept)).toBeLessThanOrEqual(0.25 + 1e-9)
      expect(kept).toHaveLength(fewest)
    }
  })

  it('puts points in order, keeps the last of one moment and drops what is no number', () => {
    const points: FingerPoint[] = [
      [1, 5],
      [0, 0],
      [1, 7],
      [NaN, 1],
      [2, Infinity],
    ]
    expect(thinFinger(points, 0)).toEqual([
      [0, 0],
      [1, 7],
    ])
  })

  it('thins each axis by its own tolerance and leaves out one with nothing in it', () => {
    const wobble = drawn((sec) => 0.5 + (Math.round(sec * 200) % 2) * 0.015)
    const thinned = thinFingers({ bend: wobble, slide: wobble, press: [] })
    // Fifteen thousandths are under 2 cents, and more than a hundredth of a slide.
    expect(thinned.bend?.length).toBeLessThanOrEqual(2)
    expect(thinned.slide?.length).toBeGreaterThan(50)
    expect(thinned).not.toHaveProperty('press')
    expect(thinFingers({ slide: wobble }, { slide: 0.02 }).slide?.length).toBeLessThanOrEqual(2)
  })
})

describe('FingerWalk', () => {
  it('says nothing before the first point, goes straight between two, and stays at the last', () => {
    const fingers: NoteFingers = {
      bend: [
        [0.5, 0],
        [1.5, 12],
      ],
      press: [[1, 0.8]],
    }
    const walk = new FingerWalk(fingers)
    const said: [string, number][] = []
    const follow = (atSec: number) => walk.follow(atSec, (axis, value) => said.push([axis, value]))
    expect(follow(0.25)).toBe(true)
    expect(said).toEqual([])
    follow(0.5)
    follow(1)
    expect(said).toEqual([
      ['bend', 0],
      ['bend', 6],
      ['press', 0.8],
    ])
    expect(follow(4)).toBe(false)
    expect(follow(5)).toBe(false)
    expect(said.slice(3)).toEqual([['bend', 12]])
  })
})

describe('fingersAtTempo', () => {
  it('draws the lines over the time the note has at the other tempo', () => {
    const fingers: NoteFingers = {
      bend: [
        [0, 0],
        [0.5, 2],
      ],
      slide: [[0.25, 1]],
    }
    expect(fingersAtTempo(fingers, 2)).toEqual({
      bend: [
        [0, 0],
        [1, 2],
      ],
      slide: [[0.5, 1]],
    })
  })
})
