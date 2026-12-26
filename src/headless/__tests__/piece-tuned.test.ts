// A piece in a tuning, and parts in others: what is read, what each note sounds
// at, and what stays as it was written.

import { afterAll, beforeAll, describe, expect, it, vi } from 'vitest'

import { type JsonObject } from '../../core/json'
import { KEY_TUNING_LABELS, KEY_TUNINGS, tuneKey } from '../../core/music/tuning'
import { setAssetReader } from '../../dsp/assets'
import { issueLine } from '../issues'
import { checkPiece } from '../piece/check'
import { type PartSound } from '../piece/format'
import { type PlayedPart } from '../piece/perform'
import { bowed, finderOf, pieceOf, played, recording } from './piece-support'
import { readAssetsFromSource } from './support'

vi.setConfig({ testTimeout: 30_000 })
beforeAll(readAssetsFromSource)
afterAll(() => setAssetReader(undefined))

const ORGAN = { sound: 'organ' }
/** One part and one section of one bar. */
const one = (play: unknown, more: JsonObject = {}, part: JsonObject = ORGAN): JsonObject => ({
  parts: { a: part },
  sections: { A: { bars: 1, play: { a: play } } as JsonObject },
  ...more,
})

const said = async (document: JsonObject, ...sounds: PartSound[]) => {
  const { piece, issues } = await checkPiece(
    { title: 'A test', tempo: 120, ...document },
    { finder: finderOf(...sounds) },
  )
  return { piece, lines: issues.map(issueLine) }
}

/** How far each note sounds from the key that is written, in cents. */
const moved = ({ notes, held }: PlayedPart): number[] =>
  [...notes, ...held].map(({ note, tuned = note }) => Math.round(100 * (tuned - note)))

describe('the tuning of a piece', () => {
  it('goes by its id or by its name in a menu, however it is spelled', async () => {
    for (const id of KEY_TUNINGS) {
      for (const asked of [id, KEY_TUNING_LABELS[id], KEY_TUNING_LABELS[id].toUpperCase()]) {
        const { piece, lines } = await said(one('C4:4', { key: 'C major', tuning: asked }))
        expect(piece?.tuning, asked).toBe(id)
        expect(lines, asked).toEqual([])
      }
    }
  })

  it('is refused where there is none of that name, with those that are near', async () => {
    const wrong = await said(one('C4:4', { key: 'C major', tuning: 'pelok' }))
    expect(wrong.piece).toBeNull()
    expect(wrong.lines).toHaveLength(1)
    expect(wrong.lines[0]).toMatch(/there is no tuning "pelok".*Pelog/)
    const part = await said(one('C4:4', {}, { ...ORGAN, tuning: 'third coma' }))
    expect(part.lines[0]).toMatch(/parts\.a\.tuning.*there is no tuning "third coma".*Third comma/)
  })

  it('stands on the root of the key, and in a section with a key of its own on that', async () => {
    const { a } = await played({
      ...{ key: 'D minor', tuning: 'just', parts: { a: ORGAN }, form: 'A B' },
      sections: {
        A: { bars: 1, play: { a: 'D4:1 F4 A4 E4' } },
        B: { bars: 1, key: 'F major', play: { a: 'F4:1 A4 C5 G4' } },
      },
    })
    // 1/1, 6/5, 3/2 and 9/8 on D, and 1/1, 5/4, 3/2 and 9/8 on F.
    expect(moved(a)).toEqual([0, 16, 2, 4, 0, -14, 2, 4])
  })

  it('stands on C where no key is said, which is told once', async () => {
    const { a } = await played(one('C4:2 E4', { tuning: 'just' }))
    expect(moved(a)).toEqual([0, -14])
    const { lines } = await said(one('C4:2 E4', { tuning: 'just' }))
    expect(lines).toHaveLength(1)
    expect(lines[0]).toMatch(/^tuning.*stands on C.*"key": "D minor"/)
    // Nothing of it where every section has a key.
    const keyed = await said({
      ...one('C4:4', { tuning: 'just' }),
      sections: { A: { bars: 1, key: 'E minor', play: { a: 'E4:4' } } },
    })
    expect(keyed.lines).toEqual([])
  })

  it('leaves everything as it was where it is Equal', async () => {
    for (const tuning of [undefined, 'equal']) {
      const { a } = await played(one('C4:1 E4 G4:2', { key: 'D major', ...(tuning && { tuning }) }))
      for (const note of a.notes) expect(note).not.toHaveProperty('tuned')
    }
  })
})

describe('By ear', () => {
  const over = (chords: string, play: unknown): JsonObject => ({
    ...{ key: 'C major', tuning: 'by-ear', parts: { a: ORGAN } },
    sections: { A: { bars: 2, chords, play: { a: play } } as JsonObject },
  })

  it('takes the root of the chord that stands when a note begins', async () => {
    const { a } = await played(over('C | Dm', 'E4:2 A4 | A4:2 F4'))
    const at = (note: number, chordRoot: number): number =>
      Math.round(100 * (tuneKey(note, { tuning: 'by-ear', root: 0, chordRoot }) - note))
    expect(moved(a)).toEqual([at(64, 0), at(69, 0), at(69, 2), at(65, 2)])
    // The A is a pure fifth over the D and a pure sixth over the C, a comma apart.
    expect(at(69, 2) - at(69, 0)).toBe(22)
  })

  it('lets a note that is held keep the pitch it began with', async () => {
    const { a } = await played(over('C | Dm', 'A4:6 A4:2'))
    expect(a.notes).toHaveLength(2)
    expect(moved(a)).toEqual([-16, 6])
    const { a: hold } = await played(over('C | Dm', { hold: ['A4'] }))
    expect(hold.held.length + hold.notes.length).toBe(1)
    expect(moved(hold)).toEqual([-16])
  })

  it('stays on the key where no chord is written', async () => {
    const { a } = await played({ ...one('A4:4'), key: 'C major', tuning: 'by-ear' })
    expect(moved(a)).toEqual([-16])
  })
})

describe('the tuning of a part', () => {
  const own: PartSound = (() => {
    const sound = bowed()
    if (sound.plays.kind !== 'instrument') throw new Error('it is an instrument')
    const { plays } = sound
    return { ...sound, plays: { ...plays, patch: { ...plays.patch, tuning: 'pelog' } } }
  })()

  it('goes over that of its sound, which goes over that of the piece', async () => {
    const two = {
      ...{ key: 'C major', tuning: 'just', form: 'A' },
      parts: { bare: ORGAN, own: 'my-bow', said: { sound: 'my-bow', tuning: 'Neutral' } },
      sections: { A: { bars: 1, play: { bare: 'E4:4', own: 'E4:4', said: 'E4:4' } } },
    }
    const parts = await played(two, own)
    const at = (tuning: 'just' | 'pelog' | 'neutral'): number[] => [
      Math.round(100 * (tuneKey(64, { tuning, root: 0 }) - 64)),
    ]
    expect(moved(parts.bare)).toEqual(at('just'))
    expect(moved(parts.own)).toEqual(at('pelog'))
    expect(moved(parts.said)).toEqual(at('neutral'))
  })

  it('keeps a part equal in a piece that is tuned, and tunes one in a piece that is not', async () => {
    const parts = await played({
      ...{ key: 'C major', tuning: 'just', form: 'A' },
      parts: { a: { ...ORGAN, tuning: 'equal' }, b: ORGAN },
      sections: { A: { bars: 1, play: { a: 'E4:4', b: 'E4:4' } } },
    })
    expect([moved(parts.a), moved(parts.b)]).toEqual([[0], [-14]])
    const { a } = await played(one('E4:4', { key: 'C major' }, { ...ORGAN, tuning: 'just' }))
    expect(moved(a)).toEqual([-14])
  })

  it('leaves drums and loops at the pitch they have, and says so where they are given one', async () => {
    const parts = await played({
      ...{ key: 'C major', tuning: 'slendro', form: 'A' },
      parts: { kit: 'drum-kit' },
      sections: { A: { bars: 1, play: { kit: 'E2:1 F#2' } } },
    })
    expect(moved(parts.kit)).toEqual([0, 0])
    const { lines } = await said(one('E2:4', {}, { sound: 'drum-kit', tuning: 'just' }))
    expect(lines).toEqual([expect.stringMatching(/^parts\.a\.tuning.*its keys are drums/)])
    const noise = recording('sea', { seconds: 4 })
    const { lines: sea } = await said(one('C4:4', {}, { sound: 'sea', tuning: 'just' }), noise)
    expect(sea).toEqual([expect.stringMatching(/^parts\.a\.tuning.*no key to go by/)])
  })

  it('tunes a recording that is played by its notes, but for one that is a drum', async () => {
    const pipe = recording('pipe', { seconds: 1, note: 60 })
    const document = one('E4:4', { key: 'C major', tuning: 'just' }, { sound: 'pipe' })
    const { a } = await played(document, pipe)
    expect(moved(a)).toEqual([-14])
    const drum = await played(
      one('E4:4', { key: 'C major', tuning: 'just' }, { sound: 'pipe', role: 'kick' }),
      pipe,
    )
    expect(moved(drum.a)).toEqual([0])
  })

  it('tells of a piano that has whole keys alone', async () => {
    const { lines } = await said(
      one('E4:4', { key: 'C major', tuning: 'just' }, { sound: 'felt-piano' }),
    )
    expect(lines).toEqual([
      expect.stringMatching(/^parts\.a\.tuning.*"felt-piano".*in Just each of its notes/),
    ])
  })

  it('tells of one that plays with an instrument that is tuned', async () => {
    const { lines } = await said(
      one('E4:4', { key: 'C major', tuning: 'pelog' }, { sound: 'tines-over-felt' }),
    )
    expect(lines).toEqual([
      expect.stringMatching(/^parts\.a\.tuning.*"felt-piano", which plays with it, .*in Pelog/),
    ])
  })
})

it('leaves a loop at the pitch it is fitted to', async () => {
  const C_MINOR = { root: 0, mode: 'minor' } as const
  const loop = { seconds: 4, tempo: 120, beats: 8, key: C_MINOR, hits: false }
  const riff = recording('riff', { seconds: 4, note: 60, loop })
  const document = one({ hold: true }, { key: 'C minor', tuning: 'just' }, { sound: 'riff' })
  expect(moved((await played(document, riff)).a).filter((cents) => cents !== 0)).toEqual([])
})

it('tunes what a note maker writes, and not what it is given', async () => {
  const { a } = await played({
    ...{ key: 'C major', tuning: 'by-ear', parts: { a: 'tines-over-felt' }, form: 'A B' },
    sections: {
      A: { bars: 2, chords: 'C | F', play: { a: 'E4:4 | A4:4' } },
      B: { bars: 1, key: 'D major', play: { a: 'F#4:4' } },
    },
  })
  expect(moved(a)).toEqual([0, 0, 0])
  expect(a.tunings).toEqual([
    { tuning: 'by-ear', root: 0, chordRoot: 0, fromSec: 0 },
    { tuning: 'by-ear', root: 0, chordRoot: 5, fromSec: 2 },
    { tuning: 'by-ear', root: 2, fromSec: 4 },
  ])
})

it('is kept in the piece as it was read', async () => {
  const piece = await pieceOf(one('C4:4', { key: 'C major', tuning: 'Old organ' }))
  expect(piece.tuning).toBe('well')
})
