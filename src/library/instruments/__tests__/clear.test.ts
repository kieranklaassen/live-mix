// How far all else in a stroke is under its own note. How loud each of the two is
// is known from their making.

import { describe, expect, it } from 'vitest'

import { hertz, laid, RATE, shaped, tone } from '../../__tests__/fixtures/made-audio'
import { levelsOf } from '../../hear/level'
import { restIn } from '../clear'

/** When the stroke begins that is looked at, in seconds, and the note of it. */
const AT = 1
const NOTE = 69

const PARTIALS = [
  [1, 0.3],
  [2, 0.15],
  [3, 0.1],
] as const

/** What sounds in a tone at 69 from a second on, beside another one that begins with the recording. */
function restOf(note: number, gainAt: (sec: number) => number, before: readonly number[] = [note]) {
  const mix = laid(2, [
    [0, shaped(tone(2, hertz(note), PARTIALS), gainAt)],
    [AT, tone(1, hertz(NOTE), PARTIALS)],
  ])
  const [from, to] = [AT * RATE, mix.length]
  const own = mix.subarray(from, to)
  return restIn(
    mix,
    RATE,
    { from, to, note: NOTE, levels: levelsOf([own], own.length, RATE) },
    before,
  )
}

const DB = (power: number): number => 10 * Math.log10(power)

describe('what sounds in a stroke beside its note', () => {
  it('is as loud as a note is that rings on in it', () => {
    for (const note of [64, 67, 70, 74]) {
      for (const db of [-6, -12, -20]) {
        const { all } = restOf(note, () => 10 ** (db / 20))
        expect(Math.abs(all - db), `${note}, ${db} dB`).toBeLessThan(3)
      }
    }
  })

  it('is as loud as what is left of a note that was stopped as it was struck', () => {
    // It is 60 dB down after so many seconds: what is left of it is added up, over the half second that counts.
    for (const seconds of [0.2, 0.6]) {
      const falls = (at: number): number => (at < AT ? 1 : 10 ** ((-3 * (at - AT)) / seconds))
      const left = Array.from({ length: 550 }, (_, ms) => falls(AT + ms / 1000) ** 2)
      const known = DB(left.reduce((sum, one) => sum + one, 0) / left.length)
      const { before } = restOf(66, falls)
      expect(Math.abs(before - known), `${seconds} s`).toBeLessThan(3)
    }
  })

  it('is next to nothing where nothing sounds, and where a note before it was over', () => {
    expect(restOf(66, () => 0).all).toBeLessThan(-40)
    expect(restOf(66, (at) => (at < 0.9 ? 1 : 0)).all).toBeLessThan(-40)
  })

  it('is no less where the note was not known before, or begins with the stroke', () => {
    const { before, beside } = restOf(66, (at) => (at < AT ? 0 : 0.25), [])
    expect(before).toBeLessThan(-40)
    expect(Math.abs(beside + 12)).toBeLessThan(3)
  })

  it('is no other note where it is soon far softer than the note: a bar of metal has such tones of its own', () => {
    // As loud as the note at first, and 40 dB under it after a second.
    const bar = (at: number): number => (at < AT ? 0 : 10 ** (-2 * (at - AT)))
    expect(restOf(66, bar, []).beside).toBeLessThan(-40)
    // Another string gets softer beside it as well, but not by so much.
    const string = (at: number): number => (at < AT ? 0 : 10 ** (-0.5 * (at - AT)))
    expect(restOf(66, string, []).beside).toBeGreaterThan(-8)
  })
})
