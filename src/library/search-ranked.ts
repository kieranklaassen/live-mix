// In which order what was graded is told. Most of a library meets a request no better than the
// rest of it does, and those come by their names. So the names are put in order once, and again
// only when there is a new one. And a library has thousands of sounds that are not what is asked
// for, which are not even put in order where nobody wants them.

import { type Card, type Searchable } from './search-card'
import { NOT_MET, NOT_SAID, WEIGHT, type Wish } from './search-wish'
import { type LibraryEntry } from './types'

// --- The turn of each ----------------------------------------------------------------------------

interface Order {
  /** The lists that it was read from. A list is never changed, only replaced. */
  readonly lists: readonly (readonly LibraryEntry[])[]
  /** The place of each name among the others. */
  readonly names: ReadonlyMap<string, number>
  readonly turns: readonly number[]
}
const orders = new WeakMap<Searchable, Order>()

/** The turn of every instrument of a library and then of every sound: by its name, the instruments before all sounds. */
export function turnsOf(library: Searchable): readonly number[] {
  const lists = [library.instruments(), library.sounds()]
  const known = orders.get(library)
  if (known && lists.every((list, i) => list === known.lists[i])) return known.turns
  const entries = lists.flat()
  const isSame = known !== undefined && entries.every(({ name }) => known.names.has(name))
  const names = isSame
    ? known.names
    : new Map([...new Set(entries.map(({ name }) => name))].sort().map((name, i) => [name, i]))
  const turns = entries.map(
    ({ name, type }) => (names.get(name) ?? 0) - (type === 'instrument' ? names.size : 0),
  )
  orders.set(library, { lists, names, turns })
  return turns
}

// --- What was graded -----------------------------------------------------------------------------

/** Where what is called by the words and nothing else stands. */
export const FIRST = -1

export interface Graded {
  readonly card: Card
  /**
   * How far back it comes: what is called by the words and nothing else is before all others, what is
   * away may be there again, and what is silent or was refused is of no use.
   */
  readonly back: number
  readonly score: number
  /** Its place where another ranks the same. */
  readonly turn: number
  readonly meets: number
  /** The same without what it counts for since it does not say that it is another. */
  readonly told: number
  readonly grades: readonly number[]
}

/** The best first: those that are here, the higher score, an instrument, the name. */
const byRank = (a: Graded, b: Graded): number =>
  a.back - b.back ||
  b.score - a.score ||
  a.turn - b.turn ||
  (a.card.entry.id < b.card.entry.id ? -1 : 1)

/**
 * The share of all there is to have that something has which was graded so for each wish. With
 * the `least` that each counts for once it is met at all, none counts against it.
 */
export function shareOf(
  grades: readonly number[],
  counts: readonly number[],
  all: number,
  least?: readonly number[],
): number {
  let sum = 0
  for (let i = 0; i < counts.length; i += 1) {
    const grade = grades[i]
    if (least === undefined) sum += grade * counts[i]
    else if (grade > 0) sum += Math.max(grade, least[i]) * counts[i]
  }
  return Math.max(0, sum / all)
}

export const rounded = (share: number): number => Math.round(share * 1000) / 1000

/** A number has so many bits. No request has more wishes than that which are worth a bit. */
const BITS = 31

/**
 * Reads which wishes something meets that was graded so for each, as bits of a number: all of
 * them, and those that no word names. What weighs less than what is meant though nobody says it
 * only parts two that are alike, and is none of them.
 */
export function bitsOf(
  wishes: readonly Wish[],
): (grades: readonly number[]) => { readonly met: number; readonly goes: number } {
  const counted = wishes.flatMap(({ weight, over = NOT_MET, word }, i) =>
    weight < WEIGHT.unsaid ? [] : [{ i, over, isUnsaid: word === undefined }],
  )
  const all = counted.slice(0, BITS).map((each, at) => ({ ...each, bit: 1 << at }))
  const unsaid = all.reduce((bits, { bit, isUnsaid }) => (isUnsaid ? bits | bit : bits), 0)
  return (grades) => {
    let met = 0
    for (const { i, over, bit } of all) if (grades[i] > over) met |= bit
    return { met, goes: met & unsaid }
  }
}

/** Where nothing comes near, so many say what else is called so. */
const NAMESAKES = 3

/**
 * What is to be told of all that was graded, the best first. A library has thousands of sounds
 * that are not what is asked for, and those are not even put in order where nobody wants them.
 */
export function rankedOf(graded: readonly Graded[], least: number): readonly Graded[] {
  if (least <= 0) return [...graded].sort(byRank)
  const some = (isMeant: (meets: number) => boolean): Graded[] =>
    graded.filter(({ meets }) => isMeant(rounded(meets)))
  const good = some((meets) => meets >= least)
  const near = good.length > 0 ? good : some((meets) => meets > NOT_SAID)
  if (near.length > 0) return near.sort(byRank)
  const first: Graded[] = []
  for (const each of graded) {
    const last = first.at(NAMESAKES - 1)
    if (last && byRank(last, each) < 0) continue
    first.push(each)
    first.sort(byRank).splice(NAMESAKES)
  }
  return first
}
