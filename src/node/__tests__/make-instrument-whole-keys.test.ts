// Keys out of a take in which somebody plays: notes that a hand stopped soon,
// notes that another one still sounds in, and notes that slide into place. A
// whole one near to such a key is played on it, and one that has none near to
// it is told by its name. And keys out of a take of long notes that a bow holds,
// one of which begins softly out of quiet while the bow turns in another.

import { readFile } from 'node:fs/promises'
import { join } from 'node:path'
import { afterAll, beforeAll, describe, expect, it, vi } from 'vitest'

import { setAssetReader } from '../../dsp/assets'
import { RATE } from '../../headless/__tests__/context-support'
import { readAssetsFromSource } from '../../headless/__tests__/support'
import {
  hertz,
  laid,
  noise,
  RATE as MADE_AT,
  shaped,
} from '../../library/__tests__/fixtures/made-audio'
import { centsHeard, pluck } from '../../library/instruments/__tests__/made-plucks'
import { heard, madeBy } from './instrument-heard'
import { type Attic, atticOf } from './instrument-kit'

// Much else can be going on at the machine.
vi.setConfig({ testTimeout: 60_000, hookTimeout: 60_000 })

beforeAll(readAssetsFromSource)
afterAll(() => setAssetReader(undefined))

const EVERY = 1.6
/** What is played, one after another: how long each is held, and how far under its note it begins, in cents. */
const PLAYED = [
  { key: 45, held: 1.4 },
  { key: 52, held: 1.4 },
  // The one before it is a half step under it, and rings.
  { key: 53, held: 0.2 },
  // No other is near to this one.
  { key: 60, held: 0.2 },
  { key: 64, held: 1.4 },
  { key: 69, held: 1.4, under: 110 },
  // It goes on under the last one: it falls by 60 dB in 8 s, and its higher partials faster.
  { key: 76, held: 9 },
  { key: 83, held: 1.4 },
]

/** A string that a finger falls on after so many seconds. It is gone a tenth of a second later. */
const string = ({ key, held, under = 0 }: (typeof PLAYED)[number]): Float32Array =>
  shaped(pluck({ key, rings: 8, glide: -under }, held + 0.1), (at) =>
    at < held ? 1 : 10 ** (-30 * (at - held)),
  )

/** A bow on a string, with the vibrato of a hand and a gain drawn over it by the second. It is there after so many seconds. */
function bowed(key: number, seconds: number, gainAt: (sec: number) => number, comes = 0.04) {
  let phase = 0
  return Float32Array.from({ length: Math.round(seconds * MADE_AT) }, (_, i) => {
    const at = i / MADE_AT
    phase +=
      ((2 * Math.PI * hertz(key)) / MADE_AT) * 2 ** ((8 * Math.sin(2 * Math.PI * 5 * at)) / 1200)
    const ends = Math.min(1, at / comes, (seconds - at) / 0.06)
    const wave = [1, 2, 3, 4, 5].reduce((sum, n) => sum + Math.sin(n * phase + n) / n, 0)
    return 0.12 * ends * gainAt(at) * wave
  })
}

/** A bow that turns after two and a half seconds: it gets 12 dB softer over a quarter of a second, and louder again over another. */
const turns = (at: number): number => {
  const near = Math.max(0, 1 - Math.abs(at - 2.5) / 0.25)
  return 10 ** ((-12 * Math.sin((Math.PI / 2) * near) ** 2) / 20)
}

let attic: Attic
let told: readonly string[]
beforeAll(async () => {
  attic = await atticOf({
    'Takes/evening take.wav': () =>
      laid(
        EVERY * PLAYED.length + 0.1,
        PLAYED.map((one, i) => [0.1 + EVERY * i, string(one)]),
      ),
    'Takes/long bows.wav': () =>
      laid(16, [
        [0, noise(16, 0.0003)],
        // The first one is there at once and is the loudest, as a string is that is plucked.
        [0.5, bowed(57, 2.5, () => 2.6, 0.003)],
        // Two seconds of quiet, and then a note that comes on over a second.
        [5, bowed(62, 4.5, (at) => Math.sin((Math.PI / 2) * Math.min(1, at)) ** 2)],
        // No stroke is found where this one turns, so slowly does it.
        [10, bowed(66, 5, turns)],
      ]),
  })
  const said = await madeBy(attic, { name: 'evening guitar', of: 'evening take' })
  told = said.split('\n')
})
afterAll(() => attic.close())

const weak = (begin: string): readonly string[] =>
  told.filter((line) => line.startsWith(`- weak: ${begin}`))

describe('a key of a take', () => {
  it('is left to a whole one a half step away where it was stopped soon', async () => {
    expect(told).toContain('- keys: A2, E3, C4, E4, A4, E5, B5. It is played from A1 to B6')
    expect(weak('1 of')).toEqual([
      '- weak: 1 of the 8 strokes of "evening take" is left out: 1 is over too soon (at 3.3 s).',
    ])
    const { guitar } = await heard(attic, {
      tempo: 60,
      parts: { guitar: { sound: 'evening guitar' } },
      sections: { A: { bars: 1, play: { guitar: { notes: 'F3:2 r:2' } } } },
    })
    // It was held for a fifth of a second, and is as long now as it is written.
    const part = guitar.slice(1.2 * RATE, 1.3 * RATE)
    expect(part.reduce((most, value) => Math.max(most, Math.abs(value)), 0)).toBeGreaterThan(0.01)
  })

  it('is told with how long it lasts where nothing near to it rings', () => {
    expect(weak('On C4')).toEqual([
      '- weak: On C4 (0.2 s) the note was let go while it rang, and a longer one is over there. Write it short, or hold it longer in another recording.',
    ])
  })

  it('is told with how loud another note is in it that was never over before', () => {
    expect(weak('On B5')).toEqual([
      '- weak: On B5 (14 dB under it) another note still sounds: it was never struck alone, so what is played on it has notes in it that nobody wrote. Struck by itself in another recording, it would be clean.',
    ])
  })

  it('is told with how far off it begins where it slides into its note', () => {
    expect(weak('A4')).toEqual([
      expect.stringMatching(
        /^- weak: A4 \(\d+ cents low\) slides into its note, each time that it is played\.$/,
      ),
    ])
    // In the middle of its first tenth of a second it is still so far under its key, as its making has it. The stroke as a whole lies a little under that key too.
    const under = 110 * Math.exp(-0.07 / 0.15)
    const cents = Number(/\d+(?= cents)/.exec(weak('A4')[0]))
    expect(cents).toBeLessThan(under)
    expect(cents).toBeGreaterThan(under + centsHeard({ key: 69, rings: 8, glide: -110 }))
  })
})

describe('a key of a note that is held', () => {
  it('begins where the note comes up, and has both strokes of a bow that turns', async () => {
    const said = await attic.said({ name: 'evening viola', of: 'long bows' })
    const lines = said.split('\n')
    expect(lines).toContain('- keys: A3, D4, F#4 (2 in turn). It is played from A2 to F#5')
    expect(lines.filter((line) => line.includes('left out'))).toEqual([])
    const file = await readFile(join(attic.base, 'home/instruments/evening viola@1.sfz'), 'utf8')
    const begins = [...file.matchAll(/\/\/ long bows at ([\d.]+) s$/gm)].map(([, at]) => Number(at))
    expect(begins).toHaveLength(4)
    // The second is 40 dB under its level until 6 hundredths of a second are over.
    begins.forEach((at, i) => {
      expect(Math.abs(at - [0.5, 5, 10, 12.5][i]), `${at} s`).toBeLessThan(0.1)
    })
    // Each goes round for as long as somebody holds it.
    expect(file.match(/loop_start=/g)).toHaveLength(4)
  })
})
