// What a library has nothing of. Whoever is told that there is no harp goes without one, so
// such a word is held against all that is there, also what a field of the query leaves out,
// against every word that says the same or comes near to it, and at last against the letters
// of the names and the folders themselves. To leave the sentence out where it would be true
// costs less than to say it once where it is not.

import { ALSO, LISTED } from './name-pieces'
import { type Card, calling } from './search-card'
import { type Naming, type Wish } from './search-wish'
import { meaningOf, singular, stem } from './words'

/** What nothing in a library is, or is called. */
export interface Lacks {
  /** What is asked for, by its word, where nothing is that and nothing is called so. */
  readonly thing?: string
  /** What the words are said of: `piano` for a felt piano. Undefined where the request names no thing. */
  readonly of?: string
  /** Words that nothing which is that is called by, nor by any other that is like them. */
  readonly words: readonly string[]
  /** What was asked for and nothing of that is: a recording that goes round, or one that is played once. */
  readonly going?: 'loop' | 'one-shot'
  /** Of how many sounds nothing tells what they are, where those are many and may be the thing. */
  readonly untold?: { readonly many: number; readonly all: number }
}

/** The words of a request that a sound can be called by. */
export interface AskedWords {
  /** The word for what is asked for. Undefined where no thing is named. */
  readonly thing?: string
  /** What is said of that. */
  readonly words: readonly string[]
}

type Calling = NonNullable<Wish['called']>
interface Word {
  readonly word: string
  readonly called: Calling
  /** The place of its wish among the others, and whether one that is graded 0 for that can be called so. */
  readonly at: number
  readonly isApart: boolean
}

/** An entry with what it was graded for each wish, where it was. */
export interface Read {
  readonly card: Card
  readonly grades?: readonly number[]
}

/** The words that a request is held against a library by. */
interface Held {
  readonly thing?: Naming & Word
  readonly words: readonly Word[]
  /** Whether that is to go round, or to be struck once. Undefined where nobody says. */
  readonly goesOn?: boolean
}

/** Reads out of the wishes of a request which words of it a sound can be called by. */
export function heldBy(wishes: readonly Wish[]): Held {
  const at = wishes.findIndex(({ names, called }) => names !== undefined && called !== undefined)
  const naming = at < 0 ? undefined : wishes[at]
  const words = wishes.flatMap(({ word, called, names, isApart = false }, i): Word[] =>
    word !== undefined && called && !names ? [{ word, called, at: i, isApart }] : [],
  )
  const goesOn = wishes.find((wish) => wish.goesOn !== undefined)?.goesOn
  if (!naming?.names || !naming.called) return { words, goesOn }
  const { names, called: isCalled, of } = naming
  // A reversed cymbal is one only where it is a cymbal too. A hat that is not called closed may be so.
  const its = of === 'kind' ? names.word.split(' ').map(stem) : []
  const isPart = ({ word }: Word): boolean => its.includes(stem(word))
  const parts = words.filter(isPart)
  // A piano that has the word electric behind it is an electric piano as well.
  const each = names.word.split(' ').map((word) => calling(word))
  const hasEach = (card: Card): boolean =>
    each.length > 1 && each.every((has) => has(card) !== null)
  const called: Calling = (card) => {
    const isIt = isCalled(card) === 'so' || hasEach(card)
    return isIt && parts.every((part) => part.called(card) === 'so') ? 'so' : null
  }
  const isApart = naming.isApart === true || each.length > 1
  return {
    ...{ thing: { ...names, called, at, isApart }, goesOn },
    words: words.filter((word) => !isPart(word)),
  }
}

export const askedIn = ({ thing, words }: Held): AskedWords => ({
  ...(thing && { thing: thing.word }),
  words: words.map(({ word }) => word),
})

// --- What the letters say ------------------------------------------------------------------------

/** So many letters more has one that is two words. No harp is in a harpoon, and no organ in what is organic. */
const MORE = 4
/** A word of so many letters is found in the middle of one too. There is no cat in "staccato". */
const LONG = 5

/**
 * Reads whether the letters of a word stand where an entry has its name from, though it is not
 * called so: joined to one that nobody knows, as the grand of an "aldergrandpiano", or in a
 * folder that lists several things, such as "Whisper and Laugh".
 */
function standing(word: string): (card: Card) => 'joined' | 'listed' | null {
  const all = word.toLowerCase().split(' ')
  // Most names hold none of it, and need not be read for that.
  const first = new RegExp(all[0].replace(/[^\p{L}\d]/gu, '.'), 'i')
  const isJoined = (each: string, run: string): boolean => {
    if (run.length < each.length + MORE || meaningOf(run) !== undefined) return false
    return each.length >= LONG ? run.includes(each) : run.startsWith(each) || run.endsWith(each)
  }
  const runsOf = (text: string): readonly string[] => text.match(/[\p{L}\d]+/gu) ?? []
  const isListed = (folder: string): boolean => {
    const its = runsOf(folder)
    const isList = LISTED.test(folder) || its.some((run) => ALSO.has(run))
    return isList && all.every((each) => its.map(singular).includes(singular(each)))
  }
  const read = (text: string): 'joined' | 'listed' | null => {
    if (!first.test(text)) return null
    const low = text.toLowerCase()
    const runs = runsOf(low)
    const joined = all.filter((each) => runs.some((run) => isJoined(each, run)))
    const isAll = all.every((each) => joined.includes(each) || runs.includes(each))
    if (joined.length > 0 && isAll) return 'joined'
    return low.split('/').slice(0, -1).some(isListed) ? 'listed' : null
  }
  return ({ entry }) => {
    let found = read(entry.name)
    for (const { path } of entry.places) found ??= read(path)
    return found
  }
}

/** Whether the letters of a word stand anywhere in a library, so that nobody can say that there is none. */
function isWritten(
  word: string,
  all: Iterable<Read>,
  isIt: (card: Card) => boolean = () => true,
): boolean {
  const stands = standing(word)
  for (const { card } of all) if (stands(card) !== null && isIt(card)) return true
  return false
}

/**
 * Whether the letters of a word stand nowhere. Three of them begin many a word that has nothing
 * to do with them, and count only in what is the thing that the word is said of.
 */
export function isNowhere(word: string, all: Iterable<Read>, { thing }: Held): boolean {
  const isIt = (card: Card): boolean =>
    word.length > 3 || (thing?.word !== word && thing?.called(card) === 'so')
  return !isWritten(word, all, isIt)
}

// --- What is there, and what is not --------------------------------------------------------------

/** The words of a request that an entry is called by, or by others that are like them. */
export function calledBy({ thing, words }: Held, card: Card): readonly string[] {
  const isJoined = (word: string): boolean => standing(word)(card) === 'joined'
  return [
    ...(thing && (thing.called(card) === 'so' || isJoined(thing.word)) ? [thing.word] : []),
    ...words.flatMap(({ word, called }) => (called(card) !== null || isJoined(word) ? [word] : [])),
  ]
}

/** From such a share of sounds on that nobody knows what they are, the thing may be among them. */
const UNTOLD = 0.1

/** How many sounds nothing tells of what they are, where they are that many. */
function untoldIn(all: Iterable<Read>): Pick<Lacks, 'untold'> {
  const entries = new Set([...all].map(({ card }) => card.entry))
  const sounds = [...entries].filter(({ type }) => type === 'sound')
  const many = sounds.filter(({ family }) => family.value === 'unknown').length
  return many === 0 || many < UNTOLD * sounds.length ? {} : { untold: { many, all: sounds.length } }
}

/** What a word is said of: a hat that is closed for a "closed hat", and a bass for a "sub". */
function saidOf({ word, family }: Naming, missing: readonly string[]): string | undefined {
  const without = new Set(missing.flatMap((each) => each.split(' ')).map(stem))
  const left = word.split(' ').filter((each) => !without.has(stem(each)))
  return left.length > 0 ? left.join(' ') : family
}

const goesSo = ({ entry, goes }: Card, goesOn: boolean): boolean =>
  goesOn ? goes !== null || entry.type === 'instrument' : goes !== 'round'

/**
 * What a library has nothing of, of what is asked for. `all` gives all that it has, best that
 * which meets the request first, since nothing more is read once all of it is there. `loop` is
 * what a field says of whether that goes round.
 */
export function lacksOf(all: () => Iterable<Read>, held: Held, loop: boolean | undefined): Lacks {
  const { thing } = held
  const goesOn = loop ?? held.goesOn
  const left = new Set(held.words)
  const isIt = (card: Card): boolean => thing === undefined || thing.called(card) === 'so'
  let isThere = thing === undefined
  let isGoing = goesOn === undefined
  for (const { card, grades } of all()) {
    if (isThere && isGoing && left.size === 0) break
    // What is graded 0 for a word need not be asked whether it is called so. That is most of a library.
    const isOpen = grades === undefined || card.silent || card.also.length > 0
    const mayBe = ({ at, isApart }: Word): boolean => isOpen || isApart || grades[at] !== 0
    if (thing && !mayBe(thing)) continue
    const words = [...left].filter(mayBe)
    if ((isThere && isGoing && words.length === 0) || !isIt(card)) continue
    isThere = true
    isGoing ||= goesSo(card, goesOn === true)
    for (const one of words) if (one.called(card) !== null) left.delete(one)
  }
  if (thing && !isThere) {
    return isWritten(thing.word, all())
      ? { of: thing.word, words: [] }
      : { thing: thing.word, words: [], ...untoldIn(all()) }
  }
  const words = [...left].map(({ word }) => word).filter((word) => !isWritten(word, all(), isIt))
  return {
    of: thing && saidOf(thing, words),
    words,
    ...(!isGoing && thing && { going: goesOn ? 'loop' : 'one-shot' }),
  }
}
