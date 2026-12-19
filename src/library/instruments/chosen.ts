// Which strokes of a take an instrument is made of. In a melody or in chords
// few are whole: many are stopped before they rang, still have in them what was
// struck before, or slide into their note. The best ones of each key are taken,
// and a key that has no whole one is left to the key beside it: a whole one that
// is played a few half steps away from where it was recorded is less of a fault
// than one that stops short, or has another note in it, each time.

import { LEAST_HELD_SEC } from './let-go'
import { type Ending } from './struck'
import { type FoundStroke, type KeptStroke, type LeftOut } from './strokes'

/** The most strokes of one key that are taken: they are played in turn. */
const TAKES = 4
/** One that lasts longer than this is no better for it, in seconds. */
const LONG_SEC = 2
/** What comes in turn lasts for this share of the longest at least: every other note would stop short. */
const EVEN = 0.6
/** With all else in it no further under it than this, in dB, most such strokes are read as two notes. */
const TWO_NOTES_DB = -12
/** Of those that others sound in, one comes in turn with the cleanest where they are no louder in it than this beside that, in dB. */
const NEARLY_DB = 3
/** So far from its note in its first tenth of a second a stroke counts as one that slides, in cents. */
const SLIDES_CENTS = 25
/** What is wrong with a stroke, by how many half steps a whole one may be away and still be the better one. */
const STOPS_SHORT = 2
const SLIDES = 3
const [NOT_ALONE, TWO_NOTES] = [3, 4]
/** One that is so many dB softer stands in for none: so far under the others, the hum of a room can be taken for a note. */
const FAR_SOFTER_DB = 10

/**
 * The strokes with the best of each key kept, and with those keys left out that
 * another one is better for. `sampleRate` is that of the recording.
 */
export function chosen(
  strokes: readonly FoundStroke[],
  sampleRate: number,
  ending: Ending = {},
): readonly FoundStroke[] {
  const off = outOfTune(strokes)
  const keys = new Map<number, Of[]>()
  for (const { atSec, kept } of strokes) {
    if (!kept) continue
    const key = Math.round((kept.stroke.note?.value ?? kept.key) - off)
    const faults = faultsOf(kept, sampleRate)
    const one = { atSec, kept: { ...kept, key }, faults, costs: costsOf(faults) }
    keys.set(key, [...(keys.get(key) ?? []), one])
  }
  const all = [...keys].map(([key, its]) => ({ key, its, ...leastOf(its) }))
  const sorted = new Map<number, FoundStroke>()
  for (const { key, its, costs, those, db } of all) {
    const isLeft = all.some((other) => {
      const reaches = other.key !== key && other.costs + Math.abs(other.key - key) <= costs
      return reaches && other.db > db - FAR_SOFTER_DB
    })
    const best = isLeft ? [] : those
    const cleanest = Math.min(...best.map(({ kept }) => kept.rest.all))
    const whole = best.filter(({ kept: { rung, rest } }) => {
      return !rung || rest.all <= cleanest + NEARLY_DB
    })
    for (const one of its) if (!whole.includes(one)) sorted.set(one.atSec, leftFor(one))
    for (const one of inTurn(whole, sampleRate, ending)) sorted.set(one.atSec, one)
  }
  return strokes.map((one) => sorted.get(one.atSec) ?? one)
}

/** A stroke of a key, with what is wrong with it. */
interface Of extends FoundStroke {
  readonly kept: KeptStroke
  readonly faults: readonly Fault[]
  readonly costs: number
}

/** Those strokes of a key that have the least wrong with them, what that costs, and how loud the loudest of them is, in dB. */
function leastOf(its: readonly Of[]): {
  readonly costs: number
  readonly those: readonly Of[]
  readonly db: number
} {
  const costs = Math.min(...its.map((one) => one.costs))
  const those = its.filter((one) => one.costs === costs)
  return { costs, those, db: Math.max(...those.map(({ kept }) => kept.stroke.db)) }
}

/** What is wrong with a stroke, and what that costs, in half steps. */
type Fault = readonly [why: LeftOut, costs: number]

const costsOf = (faults: readonly Fault[]): number => faults.reduce((sum, [, one]) => sum + one, 0)

function faultsOf(kept: KeptStroke, sampleRate: number): readonly Fault[] {
  const { rung, rest, startsOff = 0 } = kept
  const isOver = kept.stroke.letGo !== undefined && rings(kept, sampleRate) < LEAST_HELD_SEC
  return [
    ...(rung
      ? [
          [
            rest.beside > rest.before ? 'beside' : 'rung',
            rest.all > TWO_NOTES_DB ? TWO_NOTES : NOT_ALONE,
          ] as const,
        ]
      : []),
    ...(Math.abs(startsOff) > SLIDES_CENTS ? [['slides', SLIDES] as const] : []),
    ...(isOver ? [['short', STOPS_SHORT] as const] : []),
  ]
}

/** One that is left out for what is the most wrong with it. */
const leftFor = ({ atSec, faults }: Of): FoundStroke => ({
  atSec,
  left: [...faults].sort(([, a], [, b]) => b - a).at(0)?.[0] ?? 'more',
})

/**
 * The strokes of a key that are played in turn: the longest, and those that last
 * nearly as long. One that was cut while it sounds stops dead there, and one that
 * is over by itself goes before that, unless it only seems to be held and is known
 * to be struck, so that it rings on, or is held: what goes round for as long as
 * somebody holds it needs no end.
 */
function inTurn(
  those: readonly Of[],
  sampleRate: number,
  { isStruck = false, isHeld = false }: Ending,
): readonly FoundStroke[] {
  const ends = ({ kept: { stroke } }: Of): boolean =>
    isHeld ||
    (isStruck && stroke.held === true) ||
    stroke.ringsOn !== false ||
    stroke.letGo !== undefined
  const isEnded = those.some(ends)
  const lasts = (one: Of): number => (isEnded && !ends(one) ? 0 : rings(one.kept, sampleRate))
  const worth = (one: Of): number => Math.min(LONG_SEC, lasts(one))
  // The longer one is that is held, the better the place that it can go round in.
  const best = [...those].sort((a, b) => (isHeld ? lasts(b) - lasts(a) : worth(b) - worth(a)))
  return best.map((one, i) => {
    const { atSec, kept } = one
    if (worth(one) < EVEN * worth(best[0])) return { atSec, left: 'short' }
    return i < TAKES ? { atSec, kept } : { atSec, left: 'more' }
  })
}

/** How long a stroke rings, in seconds. What is heard after it was let go is none of it. */
function rings({ stroke: { from, letGo, ringsSec } }: KeptStroke, sampleRate: number): number {
  return letGo ? Math.min(ringsSec, (letGo.at - from) / sampleRate) : ringsSec
}

/**
 * How far all of it is out of tune, in half steps, from -0.5 to 0.5: an
 * instrument that is a quarter tone flat has its notes half way between two
 * keys, and each of them is to go the same way.
 */
function outOfTune(strokes: readonly FoundStroke[]): number {
  let [x, y] = [0, 0]
  for (const { kept } of strokes) {
    const turn = 2 * Math.PI * (kept?.stroke.note?.value ?? NaN)
    if (Number.isNaN(turn)) continue
    x += Math.cos(turn)
    y += Math.sin(turn)
  }
  return Math.atan2(y, x) / (2 * Math.PI)
}
