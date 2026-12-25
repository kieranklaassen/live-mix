import { describe, expect, it } from 'vitest'
import {
  DESK_PLACE,
  DESK_STRIPS,
  type Desk,
  deskDeviceId,
  deskOf,
  deskOperations,
  DESKS,
} from '../desk'
import { apply, invert } from '../operations'
import { defaultStrip, masterDestination, type Score, type ScoreDevice } from '../schema'
import { demoScore } from './fixtures'

const laid = (score: Score, desk: Desk | null): Score =>
  apply(score, { type: 'batch', ops: deskOperations(score, desk) })

const chains = (score: Score): [string, ScoreDevice[]][] => [
  ...[...score.tracks, ...score.groups].map(({ id, strip }): [string, ScoreDevice[]] => [
    id,
    strip.inserts,
  ]),
  ['master', score.master.inserts],
]

function withTracks(score: Score, count: number): Score {
  const more = Array.from({ length: count }, (_, n) => ({
    ...{ id: `more-${n}`, name: `More ${n}`, kind: 'live' as const },
    ...{ destination: masterDestination(), strip: defaultStrip() },
  }))
  return { ...score, tracks: [...score.tracks, ...more] }
}

describe('a mix on a desk', () => {
  const score = demoScore()

  it('gives every track and group a strip at the end of its chain and the master the sum first', () => {
    const on = laid(score, { desk: 'iron-desk', params: { amount: 0.6 } })
    for (const [owner, inserts] of chains(on)) {
      const isSum = owner === 'master'
      const desk = isSum ? inserts[0] : inserts.at(-1)
      expect(desk).toMatchObject({ id: deskDeviceId(owner), deviceId: 'iron-desk', bypass: false })
      expect(desk?.params.amount).toBe(0.6)
      const isGroup = on.groups.some(({ id }) => id === owner)
      const place = isSum ? 'sum' : isGroup ? 'group' : 'channel'
      expect(desk?.params.place).toBe(DESK_PLACE[place])
    }
    const numbers = chains(on)
      .filter(([owner]) => owner !== 'master')
      .map(([, inserts]) => inserts.at(-1)?.params.strip)
    expect(numbers).toEqual(numbers.map((_, n) => n + 1))
    expect(deskOf(on)).toBe('iron-desk')
    expect(on.returns).toBe(score.returns)
  })

  it('is lifted off, and undone, to the very score it was', () => {
    const on = laid(score, { desk: 'valve-desk' })
    expect(laid(on, null)).toEqual(score)
    expect(deskOf(laid(on, null))).toBeUndefined()
    const lay = { type: 'batch' as const, ops: deskOperations(score, { desk: 'valve-desk' }) }
    expect(apply(on, invert(score, lay))).toEqual(score)
  })

  it('gives way to another, which takes over the numbers and none of the settings', () => {
    const first = laid(score, { desk: 'iron-desk', params: { amount: 0.2 } })
    const second = laid(first, { desk: 'club-mixer' })
    expect(second).toEqual(laid(score, { desk: 'club-mixer' }))
  })

  it('needs nothing done where it lies already', () => {
    const on = laid(score, { desk: 'glue-desk', params: { amount: 0.5 } })
    expect(deskOperations(on, { desk: 'glue-desk', params: { amount: 0.5 } })).toEqual([])
    expect(deskOperations(on, { desk: 'glue-desk' })).toEqual([])
    expect(deskOperations(score, null)).toEqual([])
  })

  it('laid again keeps what a hand has set, and seats what came since', () => {
    const [{ id: owner }] = score.tracks
    const device = deskDeviceId(owner)
    const set = apply(laid(score, { desk: 'iron-desk' }), {
      ...{ type: 'device.setParam', device, param: 'low', value: 4 },
    })
    const after = apply(set, {
      ...{ type: 'device.add', owner },
      device: { id: 'later', deviceId: 'filter', params: {}, bypass: false },
    })
    const again = laid(withTracks(after, 2), { desk: 'iron-desk', params: { amount: 0.4 } })
    const chain = again.tracks[0].strip.inserts
    expect(chain.at(-1)).toMatchObject({ id: device, params: { low: 4, amount: 0.4, strip: 1 } })
    expect(chain.at(-2)?.id).toBe('later')
    const strips = [...again.tracks, ...again.groups].map(
      ({ strip }) => strip.inserts.at(-1)?.params.strip,
    )
    expect(new Set(strips).size).toBe(strips.length)
  })

  it('gives a number that is free again to the next track, and begins again after the last', () => {
    const on = laid(withTracks(score, 3), { desk: 'iron-desk' })
    const less = { ...on, tracks: on.tracks.slice(1) }
    const [added] = withTracks(score, 1).tracks.slice(-1)
    const again = laid(
      { ...less, tracks: [...less.tracks, { ...added, id: 'new' }] },
      { desk: 'iron-desk' },
    )
    expect(again.tracks.at(-1)?.strip.inserts.at(-1)?.params.strip).toBe(1)

    const many = laid(withTracks(score, 40), { desk: 'iron-desk' })
    const numbers = many.tracks.map(({ strip }) => strip.inserts.at(-1)?.params.strip ?? 0)
    expect(Math.max(...numbers)).toBe(DESK_STRIPS)
    expect(Math.min(...numbers)).toBe(1)
    expect(numbers.every(Number.isInteger)).toBe(true)
  })

  it('leaves a desk alone that a person put into a chain', () => {
    const own = { id: 'mine', deviceId: 'iron-desk', params: { place: 0 }, bypass: false }
    const with_ = apply(score, { type: 'device.add', owner: score.tracks[0].id, device: own })
    expect(deskOf(with_)).toBeUndefined()
    const on = laid(with_, { desk: 'punch-desk' })
    expect(on.tracks[0].strip.inserts).toContainEqual(own)
    expect(laid(on, null)).toEqual(with_)
  })

  it('refuses one that is none, and says which there are', () => {
    const none = { desk: 'kitchen' } as unknown as Desk
    expect(() => deskOperations(score, none)).toThrow(new RegExp(DESKS.join(', ')))
  })
})
