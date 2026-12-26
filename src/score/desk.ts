// A whole mix laid on one desk, in one step, and lifted off again. A mixing
// desk is one device of this package (`iron-desk` and the others) that knows
// its place: a channel, a group or the sum. To put a mix through one is to give
// every track and group a strip of it and the master its sum. That takes no new
// kind of object: it is devices added to chains, so what holds for any edit of
// a score, its undo, its saving and its arbitration, holds for this one.

import { type Operation } from './operations'
import { MASTER_OWNER, type Score, type ScoreDevice } from './schema'

/** The desks there are, by the ids of their devices. */
export const DESKS = [
  'iron-desk',
  'valve-desk',
  'punch-desk',
  'glue-desk',
  'broadcast-desk',
  'cassette-desk',
  'club-mixer',
] as const

export type DeskId = (typeof DESKS)[number]

/** What the `place` of a desk is set to, by where in a mix it stands. */
export const DESK_PLACE = { channel: 0, group: 1, sum: 2 } as const

/** How many strips a desk tells apart. The one after the last sounds as the first does. */
export const DESK_STRIPS = 32

/** A desk for a whole mix. */
export interface Desk {
  readonly desk: DeskId
  /** What is set on every strip and the sum alike: `amount`, `hiss`. The place and the strip's number are given. */
  readonly params?: Readonly<Record<string, number>>
}

export const isDesk = (deviceId: string): deviceId is DeskId =>
  (DESKS as readonly string[]).includes(deviceId)

/** The id of the strip that a track or a group is given, or of the sum on the master. */
export const deskDeviceId = (owner: string): string => `desk:${owner}`

/** Somewhere a desk is laid: a track, a group or the master, with what goes through its chain. */
interface Seat {
  readonly owner: string
  readonly place: number
  readonly inserts: readonly ScoreDevice[]
  /** The strip or the sum that was laid here before. One that a person put into the chain is not it. */
  readonly laid?: ScoreDevice
}

function seatsOf({ tracks, groups, master }: Score): Seat[] {
  const seat = (owner: string, place: number, inserts: readonly ScoreDevice[]): Seat => {
    const laid = inserts.find(({ id }) => id === deskDeviceId(owner))
    return { owner, place, inserts, ...(laid && { laid }) }
  }
  return [
    ...tracks.map(({ id, strip }) => seat(id, DESK_PLACE.channel, strip.inserts)),
    ...groups.map(({ id, strip }) => seat(id, DESK_PLACE.group, strip.inserts)),
    seat(MASTER_OWNER, DESK_PLACE.sum, master.inserts),
  ]
}

/** The desk a mix is laid on. Nothing where it is on none. */
export function deskOf(score: Score): DeskId | undefined {
  const laid = seatsOf(score).flatMap((seat) => seat.laid ?? [])
  // The sum comes last, and it is the one that says what the mix is on.
  const id = laid.at(-1)?.deviceId
  return id !== undefined && isDesk(id) ? id : undefined
}

/**
 * The operations that lay a mix on a desk: a strip of it at the end of the
 * chain of every track and group, before the fader as on a desk, and its sum
 * before all else on the master. Where one is laid already it gives way to
 * another, and the same one stays with what was set on it by hand, its lanes
 * and its number, so that laying it again only seats what came since. With
 * `null` it is lifted off. A desk that a person put into a chain by themselves
 * is left alone. None are needed where nothing changes. Apply them as one
 * `batch`, and one undo takes them back.
 */
export function deskOperations(score: Score, asked: Desk | null): Operation[] {
  const seats = seatsOf(score)
  if (asked === null) {
    return seats.flatMap(({ laid }) => (laid ? [{ type: 'device.remove', id: laid.id }] : []))
  }
  if (!isDesk(asked.desk)) {
    throw new RangeError(`There is no desk "${String(asked.desk)}". There are ${DESKS.join(', ')}`)
  }
  const numberOf = stripNumbers(seats)
  return seats.flatMap((seat) => {
    const strip = numberOf(seat)
    const params = { ...asked.params, place: seat.place, strip }
    return seated(seat, { desk: asked.desk, params })
  })
}

/** What puts this strip where it belongs, with these settings. */
function seated(
  { owner, place, inserts, laid }: Seat,
  { desk, params }: { readonly desk: DeskId; readonly params: Record<string, number> },
): Operation[] {
  const isSum = place === DESK_PLACE.sum
  const id = deskDeviceId(owner)
  const fresh = { id, deviceId: desk, params, bypass: false }
  if (!laid) return [{ type: 'device.add', owner, device: fresh, ...(isSum && { index: 0 }) }]

  const operations: Operation[] = []
  const index = isSum ? 0 : inserts.length - 1
  if (inserts[index] !== laid) operations.push({ type: 'device.move', id, index })
  if (laid.deviceId !== desk) operations.push({ type: 'device.replace', id, device: fresh })
  else {
    const changed = Object.entries(params).filter(([name, value]) => laid.params[name] !== value)
    if (changed.length > 0) {
      operations.push({ type: 'device.setParams', device: id, params: Object.fromEntries(changed) })
    }
  }
  return operations
}

/**
 * Which strip each of them is: the one it was, or the first that is free. So a
 * track keeps the small faults of its strip when others come and go. The sum
 * has the first number, which its desk reads as its own.
 */
function stripNumbers(seats: readonly Seat[]): (seat: Seat) => number {
  const numbers = new Map<string, number>()
  const strips = seats.filter(({ place }) => place !== DESK_PLACE.sum)
  for (const { owner, laid } of strips) {
    const strip = laid?.params.strip
    if (strip !== undefined) numbers.set(owner, strip)
  }
  const taken = new Set(numbers.values())
  let next = 1
  for (const { owner } of strips) {
    if (numbers.has(owner)) continue
    while (next <= DESK_STRIPS && taken.has(next)) next += 1
    numbers.set(owner, ((next - 1) % DESK_STRIPS) + 1)
    next += 1
  }
  return ({ owner }) => numbers.get(owner) ?? 1
}
