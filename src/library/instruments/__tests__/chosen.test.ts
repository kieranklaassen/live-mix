// Which strokes of a take an instrument is made of. What was measured of each is
// plain data here, so no sound is needed.

import { describe, expect, it } from 'vitest'

import { chosen } from '../chosen'
import { type FoundStroke } from '../strokes'
import { heard, RATE } from './made-strokes'

interface Played {
  readonly key: number
  /** How long it rings, in seconds, and when a hand stopped it. */
  readonly rings?: number
  readonly stopped?: number
  /** How loud another note is in it, in dB, and how many cents it begins off its own. */
  readonly rest?: number
  readonly off?: number
  /** Whether it was cut while it sounded, and whether it sounded then as one that is held does. */
  readonly cut?: boolean
  readonly held?: boolean
  readonly db?: number
}

/** A stroke for each, a second apart. */
const strokesOf = (played: readonly Played[]): FoundStroke[] =>
  played.map(({ key, rings = 2, stopped, rest = -40, off, cut = false, held, db = -20 }, atSec) => {
    const from = atSec * RATE
    const at = from + (stopped ?? 0) * RATE
    const { stroke } = heard(String(atSec), {
      ...{ from, to: from + RATE, ringsSec: rings, note: { value: key, sure: 0.9 }, db },
      ...(stopped !== undefined && { letGo: { at, goneAt: at + 0.1 * RATE, ringsOn: true } }),
      ...(cut && { ringsOn: false, held }),
    })
    if (!stroke) throw new Error('no stroke was made')
    return {
      atSec,
      kept: {
        ...{ key, isSure: true, isBare: false, stroke, rung: rest > -20 },
        rest: { before: rest, beside: -90, all: rest },
        ...(off !== undefined && { startsOff: off }),
      },
    }
  })

/** The key of each that is taken, or why it is not. */
const takenOf = (played: readonly Played[], ending = {}): (number | string)[] =>
  chosen(strokesOf(played), RATE, ending).map(({ kept, left }) => left ?? kept?.key ?? '')

describe('a stroke that a hand stopped soon after it was struck', () => {
  it('gives way to one of its key that rings, and to a longer one where none does', () => {
    expect(takenOf([{ key: 60, stopped: 0.2 }, { key: 60 }])).toEqual(['short', 60])
    expect(
      takenOf([
        { key: 60, stopped: 0.15 },
        { key: 60, stopped: 0.35 },
      ]),
    ).toEqual(['short', 60])
  })

  it('leaves its key to one that rings a half step or two away, and stays where that is further', () => {
    for (const beside of [58, 59, 61, 62]) {
      expect(takenOf([{ key: 60, stopped: 0.2 }, { key: beside }])).toEqual(['short', beside])
    }
    expect(takenOf([{ key: 57 }, { key: 60, stopped: 0.2 }, { key: 63 }])).toEqual([57, 60, 63])
    // One that is no better cannot stand in for it.
    const both = [
      { key: 60, stopped: 0.2 },
      { key: 61, stopped: 0.2 },
    ]
    expect(takenOf(both)).toEqual([60, 61])
  })

  it('leaves it to none that is far softer, as the hum of a room is that was taken for a note', () => {
    const stopped = { key: 60, stopped: 0.2, db: -12 }
    expect(takenOf([stopped, { key: 61, db: -20 }])).toEqual(['short', 61])
    expect(takenOf([stopped, { key: 61, db: -24 }])).toEqual([60, 61])
    // The loudest of its strokes counts.
    const those = [stopped, { key: 61, db: -24 }, { key: 61, db: -14 }]
    expect(takenOf(those)).toEqual(['short', 61, 61])
  })

  it('is none that rang for long enough before: it rings on from there', () => {
    expect(takenOf([{ key: 60, stopped: 0.5 }, { key: 61 }])).toEqual([60, 61])
  })
})

describe('a stroke that another note sounds in', () => {
  it('gives way to one of its key that is alone, however much longer it is itself', () => {
    expect(
      takenOf([
        { key: 60, rest: -15 },
        { key: 60, rings: 0.8 },
      ]),
    ).toEqual(['rung', 60])
  })

  it('leaves its key to one that is alone, from further away the louder that is', () => {
    const leaves = (rest: number, away: number): boolean =>
      takenOf([{ key: 60, rest }, { key: 60 + away }])[0] === 'rung'
    expect([1, 2, 3, 4].map((away) => leaves(-15, away))).toEqual([true, true, true, false])
    expect([3, 4, 5].map((away) => leaves(-9, away))).toEqual([true, true, false])
  })

  it('comes in turn only with those that it is nearly as loud in: the clean one is played then', () => {
    const taken = (rests: readonly number[]) => takenOf(rests.map((rest) => ({ key: 60, rest })))
    expect(taken([-13, -19])).toEqual(['rung', 60])
    expect(taken([-19, -17, -15])).toEqual([60, 60, 'rung'])
    // So far under the note, it makes no difference.
    expect(taken([-40, -21])).toEqual([60, 60])
  })
})

describe('a stroke that slides into its note', () => {
  it('gives way as one that is not alone does', () => {
    expect(takenOf([{ key: 60, off: -49 }, { key: 60 }])).toEqual(['slides', 60])
    expect(takenOf([{ key: 60, off: 30 }, { key: 63 }])).toEqual(['slides', 63])
    expect(takenOf([{ key: 60, off: 30 }, { key: 64 }])).toEqual([60, 64])
    expect(takenOf([{ key: 60, off: -20 }, { key: 61 }])).toEqual([60, 61])
  })
})

describe('a stroke with several faults', () => {
  it('gives way from as far as all of them together reach, and is told by the worst', () => {
    const one = { key: 60, stopped: 0.2, rest: -15 }
    expect(takenOf([one, { key: 65 }])).toEqual(['rung', 65])
    expect(takenOf([one, { key: 66 }])).toEqual([60, 66])
    // One with a single fault stands in for it as well, for what is left of the way.
    expect(takenOf([one, { key: 63, stopped: 0.2 }])).toEqual(['rung', 63])
    expect(takenOf([one, { key: 64, stopped: 0.2 }])).toEqual([60, 64])
  })
})

describe('a stroke that was cut while it rang', () => {
  const played = [
    { key: 60, rings: 1.8, cut: true },
    { key: 60, rings: 0.8 },
  ]
  it('is worth less than one that ends by itself, since nobody knows how it goes on', () => {
    expect(takenOf(played)).toEqual(['short', 60])
  })
  it('is as good for as long as it is where it is known to be struck and only seems to be held: it rings on', () => {
    expect(takenOf(played, { isStruck: true })).toEqual(['short', 60])
    const seems = [{ key: 60, rings: 1.8, cut: true, held: true }, played[1]]
    expect(takenOf(seems, { isStruck: true })).toEqual([60, 'short'])
    expect(takenOf(seems)).toEqual(['short', 60])
  })
})

describe('a stroke of a note that is held', () => {
  const turned = [
    { key: 60, rings: 5, cut: true },
    { key: 60, rings: 1.8 },
  ]
  it('goes by how long it is, however it ends: what goes round needs no end', () => {
    expect(takenOf(turned, { isHeld: true })).toEqual([60, 60])
    expect(takenOf(turned)).toEqual(['short', 60])
  })
  it('is over too soon where it is far shorter than the longest', () => {
    expect(
      takenOf(
        [
          { key: 60, rings: 5 },
          { key: 60, rings: 1 },
        ],
        { isHeld: true },
      ),
    ).toEqual([60, 'short'])
  })
  it('is one of the four longest of its key where there are more', () => {
    const all = [2.1, 6, 3, 2.5, 4].map((rings) => ({ key: 60, rings }))
    expect(takenOf(all, { isHeld: true })).toEqual(['more', 60, 60, 60, 60])
    // Of what is struck, those that come first are as good.
    expect(takenOf(all)).toEqual([60, 60, 60, 60, 'more'])
  })
})
