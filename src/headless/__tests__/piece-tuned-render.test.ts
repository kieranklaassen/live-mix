// A piece in two tunings at once, measured in what comes out of it. And what is
// told and written of its notes, which stay whole keys.

import { afterAll, beforeAll, describe, expect, it, vi } from 'vitest'

import { type JsonObject } from '../../core/json'
import { type PlanarAudio } from '../../core/render/encode'
import { setAssetReader } from '../../dsp/assets'
import { liveMusic } from '../game/live'
import { renderPiece } from '../piece/render'
import { compareReports, reportText } from '../report'
import { midiOf, sheetOf } from '../sheet'
import { notesIn, readMidi } from '../sheet/__tests__/support'
import { pieceOf, STRICT } from './piece-support'
import { Reporter } from './report-support'
import { readAssetsFromSource } from './support'

vi.setConfig({ testTimeout: 60_000 })
beforeAll(readAssetsFromSource)
afterAll(() => setAssetReader(undefined))

const cents = (ratio: number): number => 1200 * Math.log2(ratio)
const D3 = 440 * 2 ** ((50 - 69) / 12)

/** The loudest tone within four hundredths of `near`, in hertz, from `fromSec` on for a second and a half. */
function toneNear({ channels: [left], sampleRate }: PlanarAudio, near: number, fromSec = 0.5) {
  const from = Math.round(fromSec * sampleRate)
  const count = Math.round(1.5 * sampleRate)
  const [best] = Array.from({ length: 321 }, (_, step) => {
    const hz = near * (0.96 + step * 0.00025)
    const turn = (2 * Math.PI * hz) / sampleRate
    let [re, im] = [0, 0]
    for (let i = 0; i < count; i += 1) {
      const value = left[from + i] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / count))
      re += value * Math.cos(turn * i)
      im += value * Math.sin(turn * i)
    }
    return { hz, power: re * re + im * im }
  }).sort((a, b) => b.power - a.power)
  return best.hz
}

/** An organ whose pitch does not waver. */
const PIPES = {
  sound: 'organ',
  params: { celeste: 0, tremulant: 0, bellows: 0, breath: 0 },
} as const

/** Low pipes on a third and high ones on a sixth over D, held for a bar of two seconds. */
const two = (low: JsonObject, high: JsonObject, more: JsonObject = {}): JsonObject => ({
  ...{ tempo: 120, key: 'D major', feel: STRICT, form: 'A' },
  parts: { low: { ...PIPES, ...low }, high: { ...PIPES, ...high } },
  sections: { A: { bars: 1, play: { low: 'F#3:4', high: 'B4:4' } } },
  ...more,
})

describe('two parts in two tunings', () => {
  it('sound each at the pitches of its own, over one root', async () => {
    const document = two({}, { tuning: 'neutral' }, { tuning: 'just' })
    const { audio } = await renderPiece(await pieceOf(document))
    const third = cents(toneNear(audio, D3 * (5 / 4)) / D3)
    const sixth = cents(toneNear(audio, 2 * D3 * (18 / 11)) / (2 * D3))
    expect(Math.abs(third - cents(5 / 4))).toBeLessThan(1)
    expect(Math.abs(sixth - cents(18 / 11))).toBeLessThan(1)
    // In no tuning they are where a piano has them, 14 and 47 cents higher.
    const plain = (await renderPiece(await pieceOf(two({}, {})))).audio
    expect(Math.abs(cents(toneNear(plain, D3 * (5 / 4)) / D3) - 400)).toBeLessThan(1)
    expect(Math.abs(cents(toneNear(plain, 2 * D3 * 1.66) / (2 * D3)) - 900)).toBeLessThan(1)
  })

  it('come out the same whether one is kept equal in a tuned piece or one tuned in an equal one', async () => {
    const of = async (document: JsonObject): Promise<PlanarAudio> =>
      (await renderPiece(await pieceOf(document))).audio
    const [kept, given] = [
      await of(two({ tuning: 'equal' }, {}, { tuning: 'pelog' })),
      await of(two({}, { tuning: 'pelog' })),
    ]
    expect(kept.channels).toEqual(given.channels)
  })
})

it('is to the last bit as it was where it says Equal', async () => {
  const [absent, equal] = [
    (await renderPiece(await pieceOf(two({}, {})))).audio,
    (await renderPiece(await pieceOf(two({ tuning: 'equal' }, {}, { tuning: 'equal' })))).audio,
  ]
  expect(equal.channels).toEqual(absent.channels)
})

describe('what is written and told of a piece in a tuning', () => {
  const tuned = two({}, { tuning: 'neutral' }, { tuning: 'just' })

  it('has whole keys in its MIDI file, the same as without one', async () => {
    const fileOf = async (document: JsonObject): Promise<Uint8Array> =>
      midiOf(await sheetOf(await pieceOf(document)))
    const file = await fileOf(tuned)
    expect([...file]).toEqual([...(await fileOf(two({}, {})))])
    expect(readMidi(file).tracks.flatMap((track) => notesIn(track).map((note) => note[2]))).toEqual(
      [54, 71],
    )
  })

  it.each(['pelog', 'sevens', 'undertones', 'seven-equal'])(
    'is told of no wrong note and none out of tune in it: %s',
    async (tuning) => {
      const chords: JsonObject = {
        ...{ tempo: 96, key: 'D major', form: 'A' },
        parts: { pad: { ...PIPES, role: 'pad' }, lead: 'clarinet', keys: 'tines-over-felt' },
        sections: {
          A: {
            ...{ bars: 4, chords: 'D | G | A | D' },
            play: {
              pad: { follow: 'chords', range: ['D3', 'D4'] },
              lead: 'F#4:2 A4:1 E4:1 | B4:2 G4:2 | C#5:2 E4:2 | D4:4',
              keys: 'D5:4 | B4:4 | E5:4 | A4:4',
            },
          },
        },
      }
      const reporter = new Reporter()
      const [plain, tuned] = [
        (await reporter.of(chords)).report,
        (await reporter.of({ ...chords, tuning })).report,
      ]
      expect(tuned.problems.map(({ said }) => said)).toEqual(plain.problems.map(({ said }) => said))
      tuned.piece?.twelve?.forEach((percent, note) => {
        expect(Math.abs(percent - (plain.piece?.twelve?.[note] ?? 0)), `${note}`).toBeLessThan(6)
      })
    },
  )

  it('says the same of its harmony, and names the tunings', async () => {
    const reporter = new Reporter()
    const [plain, { report }] = [(await reporter.of(two({}, {}))).report, await reporter.of(tuned)]
    for (const field of ['outside', 'rubbing'] as const) {
      expect(report.piece?.[field]).toEqual(plain.piece?.[field])
    }
    expect(plain.piece).not.toHaveProperty('tuning')
    expect(report.piece?.tuning).toBe('Just')
    expect(report.piece?.parts.map(({ tuning }) => tuning)).toEqual([undefined, 'Neutral'])
    const words = reportText(report)
    expect(words).toContain('D major, in the tuning "Just"')
    expect(words).toContain('  tuning: Neutral')
  })

  it('is another version of the piece without one, which says what was changed', async () => {
    const reporter = new Reporter()
    const [before, after] = [await reporter.of(two({}, {})), await reporter.of(tuned)]
    const documents = [before.document, after.document] as const
    const said = compareReports(before.report, after.report, 'since', documents).join('\n')
    expect(said).toContain('changed: "high" (tuning) and the piece (tuning)')
    // Whichever way they are tuned, the same keys are heard.
    expect(said).not.toContain('notes heard')
  })

  it('has the pitches themselves where a game plays its notes, which knows no key', async () => {
    const { phrases, parts } = await liveMusic(await pieceOf(tuned), { sliceMs: 0 })
    const [{ notes }] = phrases
    expect(notes?.low?.[0].note).toBeCloseTo(50 + cents(5 / 4) / 100, 4)
    expect(notes?.high?.[0].note).toBeCloseTo(62 + cents(18 / 11) / 100, 4)
    expect(parts.high.patch).not.toHaveProperty('tuning')
  })
})
