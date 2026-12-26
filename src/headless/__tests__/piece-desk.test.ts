// A whole piece on one desk: what the one word in its document stands for,
// what cannot be asked of it, and what becomes of its moves with another desk.

import { afterAll, beforeAll, describe, expect, it } from 'vitest'

import { type JsonObject, type JsonValue } from '../../core/json'
import { setAssetReader } from '../../dsp/assets'
import { DESK_PLACE, DESKS } from '../../score/desk'
import { issueLine } from '../issues'
import { changePiece } from '../piece/change'
import { checkPiece, type CheckedPiece } from '../piece/check'
import { type Piece } from '../piece/format'
import { readAssetsFromSource } from './support'

beforeAll(readAssetsFromSource)
afterAll(() => setAssetReader(undefined))

const SONG: JsonObject = {
  ...{ title: 'A test', tempo: 120, seed: 1 },
  parts: {
    keys: { sound: 'felt-piano', effects: ['tape'] },
    low: { sound: 'sub-bass', group: 'floor' },
  },
  groups: { floor: {} },
  sections: { A: { bars: 1, play: { keys: 'D4:4', low: 'D2:4' } } },
}

const mixed = (mix: JsonValue, base: JsonObject = SONG): Promise<CheckedPiece> =>
  checkPiece({ ...base, mix })
const lines = ({ issues }: CheckedPiece): string[] =>
  issues.map((issue) => `${issue.kind}: ${issueLine(issue)}`)
const pieceOf = ({ piece }: CheckedPiece): Piece => {
  if (!piece) throw new Error('the piece was not taken')
  return piece
}
/** Each place of a piece with the effects on it: the device, and where on a desk it says it stands. */
const laid = ({ parts, groups, mix }: Piece): (readonly [string, ...string[]])[] => {
  const said = (effects: Piece['mix']['effects']): string[] =>
    effects.map(({ deviceId, params }) =>
      params?.place === undefined
        ? deviceId
        : `${deviceId} ${String(params.place)}/${String(params.strip)}`,
    )
  return [
    ...parts.map(({ name, effects }) => [name, ...said(effects)] as const),
    ...groups.map(({ name, effects }) => [name, ...said(effects)] as const),
    ['mix', ...said(mix.effects)],
  ]
}

describe('a piece on a desk', () => {
  it('has a strip last on each part and group, each with a number of its own, and the sum first on the mix', async () => {
    const checked = await mixed({ desk: 'iron-desk', effects: ['compressor'] })
    expect(lines(checked)).toEqual([])
    expect(laid(pieceOf(checked))).toEqual([
      ['keys', 'tape', `iron-desk ${DESK_PLACE.channel}/1`],
      ['low', `iron-desk ${DESK_PLACE.channel}/2`],
      ['floor', `iron-desk ${DESK_PLACE.group}/3`],
      ['mix', `iron-desk ${DESK_PLACE.sum}/1`, 'compressor'],
    ])
    expect(checked.document?.mix).toEqual({
      desk: 'iron-desk',
      effects: ['compressor'],
    })
  })

  it.each(DESKS)('is on %s by its name', async (desk) => {
    const checked = await mixed({ desk })
    expect(lines(checked)).toEqual([])
    expect(laid(pieceOf(checked)).map((place) => place.at(-1)?.split(' ')[0])).toEqual([
      ...[desk, desk, desk, desk],
    ])
  })

  it('hands what is set on it to every strip and to the sum', async () => {
    const piece = pieceOf(await mixed({ desk: { device: 'iron-desk', params: { amount: 0.25 } } }))
    const amounts = [...piece.parts, ...piece.groups, piece.mix].map(
      ({ effects }) => effects.find(({ deviceId }) => deviceId === 'iron-desk')?.params?.amount,
    )
    expect(amounts).toEqual([0.25, 0.25, 0.25, 0.25])
  })

  it('names the desks there are where it does not know one', async () => {
    const checked = await mixed({ desk: 'wooden-desk' })
    expect(checked.piece).toBeNull()
    const said = lines(checked).join('\n')
    expect(said).toContain('mix.desk')
    for (const desk of DESKS) expect(said).toContain(desk)
  })

  it('refuses what a strip is told by its place, and a preset, which is of one strip', async () => {
    for (const given of ['place', 'strip']) {
      const checked = await mixed({ desk: { device: 'iron-desk', params: { [given]: 1 } } })
      expect(lines(checked).join('\n')).toContain('is given to each strip by its place')
    }
    const checked = await mixed({ desk: { device: 'iron-desk', preset: 'Any' } })
    expect(lines(checked).join('\n')).toContain('a preset is of one strip')
  })
})

describe('a change to a piece on a desk', () => {
  const MOVED: JsonObject = {
    ...SONG,
    mix: { desk: 'iron-desk' },
    parts: {
      ...(SONG.parts as JsonObject),
      keys: { sound: 'felt-piano', moves: { 'iron-desk.amount': [0, 1] } },
    },
  }

  it('lets a strip be moved as any effect is', async () => {
    expect(lines(await checkPiece(MOVED))).toEqual([])
  })

  it.each<[string, JsonValue, string]>([
    ['another desk', { desk: 'valve-desk' }, 'the piece is on another desk now'],
    ['no desk', { desk: null }, 'the piece is on no desk now'],
  ])('takes the moves of the one before with it: %s', async (_, mix, why) => {
    const changed = changePiece(MOVED, { mix })
    expect(changed.issues.map(issueLine).join('\n')).toContain(why)
    expect(lines(await checkPiece(changed.document))).toEqual([])
  })

  it('takes how the strips of the one before were set with it', async () => {
    const set = {
      ...SONG,
      mix: { desk: { device: 'iron-desk', params: { amount: 0.7, iron: 0.9 } } },
    }
    const changed = changePiece(set, { mix: { desk: { device: 'valve-desk' } } })
    expect(changed.document.mix).toEqual({ desk: { device: 'valve-desk' } })
    expect(changed.issues.map(issueLine).join('\n')).toContain('"params"')
    expect(lines(await checkPiece(changed.document))).toEqual([])
    const more = changePiece(set, { mix: { desk: { params: { amount: 0.4 } } } })
    expect(more.document.mix).toEqual({
      desk: { device: 'iron-desk', params: { amount: 0.4, iron: 0.9 } },
    })
  })

  it('takes one desk for the same however it is spelled', async () => {
    const same = changePiece(MOVED, { mix: { desk: 'Iron Desk' } })
    expect(same.document.parts).toEqual(MOVED.parts)
    const spelled = { ...MOVED, mix: { desk: 'Iron Desk' } }
    const other = changePiece(spelled, { mix: { desk: 'valve-desk' } })
    expect(lines(await checkPiece(other.document))).toEqual([])
  })
})
