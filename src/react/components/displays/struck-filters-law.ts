// The arithmetic of Struck Filters for its display: what a drum is made of for
// the knobs and for its place in a kit, how long it rings, and the way its two
// filters take from a stroke to silence. Every figure is the device's own
// (`cpp/devices/struck-filters/`: `struck_filters.h`, `filter_pair.h`,
// `rows.h`), and the comment at each says which.

import { clamp, dice } from '../display-kit'

/** One drum of a kit (`rows.h`, `part_of`): what it adds to the drum the knobs make. */
export interface StruckPart {
  longer: number
  bend: number
  noise: number
  hit: number
  shake: number
  level2: number
  second: number
  up: number
}

const part = (
  longer: number,
  bend: number,
  noise: number,
  hit: number,
  shake: number,
  level2: number,
  second: number,
  up: number,
): StruckPart => ({ longer, bend, noise, hit, shake, level2, second, up })

/** Bass drum, hand drum, metal, wood and drop. */
export const STRUCK_PARTS: readonly StruckPart[] = [
  part(1, 1, 0, 0, 0, 0, 0, 0),
  part(0.6, 0.6, 0.4, 0.05, 0.05, 0.2, 0, 0),
  part(0.8, 0.15, 0.25, 0.2, 0.4, 0.5, 5.3, 24),
  part(0.6, 0.1, -0.1, 0.1, 0.07, 0.5, 2.6, 24),
  part(1.3, -0.6, -0.2, -0.15, 0, 0, 4, 12),
]

/** A stroke of a row: which drum of a kit, its accent and how likely it is; null is a rest. */
export type StruckStep = { drum: number; accent: number; chance: number } | null

const row = (words: string): readonly StruckStep[] =>
  words.split(' ').map((word) => {
    if (word === '-') return null
    const [drum, accent, chance = 1] = word.split(':').map(Number)
    return { drum, accent, chance }
  })

/** `kRows`, in the order of the Row control: drum, accent and, under 1, chance of each step. */
export const STRUCK_ROWS: readonly { name: string; steps: readonly StruckStep[] }[] = [
  { name: 'Even', steps: row('0:1 - - - 1:0.5 - - -') },
  { name: 'Heartbeat', steps: row('0:1 - 0:0.35 - - - - -') },
  {
    name: 'Four square',
    steps: row(
      '0:1 - 2:0.3 - 1:0.9 - 2:0.4 0:0.3:0.7 0:0.9 - 2:0.3 3:0.2:0.6 1:1 - 2:0.4 4:0.1:0.5',
    ),
  },
  {
    name: 'Off the beat',
    steps: row('0:0.7 - - 1:0.9 - - 2:0.6 - - 1:0.3 - 0:1 - - 3:0.5 -'),
  },
  { name: 'Threes', steps: row('0:1 - - 1:0.7 - - 2:0.5 -') },
  {
    name: 'Broken',
    steps: row('0:1 - - 1:0.9 - - - 0:0.5 - - 2:0.2:0.6 - - 1:1 3:0.1:0.5 -'),
  },
  {
    name: 'Running',
    steps: row(
      '0:1 2:0 1:0.2 3:0.4 0:0.7 2:0 1:0.2 3:0.4 0:0.8 2:0 1:0.2 4:0.4 0:0.6 3:0.3 2:0.5 1:0.8',
    ),
  },
  { name: 'Slow drips', steps: row('0:0.7 - - - - - - 2:0.3:0.8 - - 4:0.9 - - - - 3:0.1:0.5') },
]

/** `Play`: by hand, all together, as a kit, upward, by chance. */
export const STRUCK_BY_HAND = 0
export const STRUCK_AS_KIT = 2

/** `kLowestHz`, `kSmallestHz`, `kRingHz`, `kRingSlope`, `kSecondRing`, `kStrokeSwing`. */
export const STRUCK_LOWEST_HZ = 26
const SMALLEST_HZ = 1300
const RING_HZ = 65.406
const RING_SLOPE = 0.6
const SECOND_RING = 0.85
export const STRUCK_SWING = 0.75
/** 20 dB in nepers, and `kShakeStop`'s 0.93. */
const TWENTY_DB = 2.302585
const SHAKE_STOP = 0.93

/** What the display reads off the knobs. */
export interface StruckSettings {
  tune: number
  ring: number
  hit: number
  noise: number
  noiseTime: number
  bend: number
  bendTime: number
  tap: number
  second: number
  secondLevel: number
  shake: number
  grit: number
  play: number
  row: number
  accent: number
  chance: number
  swing: number
}

const NAMES: readonly (keyof StruckSettings)[] = [
  'tune',
  'ring',
  'hit',
  'noise',
  'noiseTime',
  'bend',
  'bendTime',
  'tap',
  'second',
  'secondLevel',
  'shake',
  'grit',
  'play',
  'row',
  'accent',
  'chance',
  'swing',
]
/** The parameters the display reads: the names of its settings are the device's. */
export const STRUCK_PARAMS: readonly string[] = NAMES

export function struckSettings(value: (name: string) => number): StruckSettings {
  const set = Object.fromEntries(NAMES.map((name) => [name, value(name)]))
  const read = set as unknown as StruckSettings
  read.play = clamp(Math.round(read.play), 0, 4)
  read.row = clamp(Math.round(read.row), 0, STRUCK_ROWS.length - 1)
  return read
}

export const ratioOf = (semitones: number): number => Math.pow(2, semitones / 12)

/** One drum as it is struck (`land`, `update`): what the knobs give it and what its part adds. */
export interface StruckDrum {
  /** Where its first filter comes to rest, Hz. */
  hz: number
  /** Seconds each filter takes to fall 60 dB (`fall_of`). */
  ring: number
  ring2: number
  /** The second filter's pitch as a ratio of the first's, and its level beside it. */
  apart: number
  level2: number
  shake: number
  noise: number
  hit: number
  /** Semitones from its pitch at the stroke. */
  bend: number
}

/** `fall_of`, a drum that is not choked: seconds to fall 60 dB. */
export function struckRing(ring: number, hz: number, longer = 1): number {
  return clamp(ring * longer * Math.pow(RING_HZ / hz, RING_SLOPE), 0.012, 20)
}

/** Where a key's drum rests: Tune, and the octaves a small drum of a kit stands higher (`land`). */
export function struckRest(set: Pick<StruckSettings, 'tune'>, keyHz: number, number = 0): number {
  let { up } = STRUCK_PARTS[number]
  while (up > 0 && keyHz * ratioOf(set.tune + up) > SMALLEST_HZ) up -= 12
  return Math.max(STRUCK_LOWEST_HZ, keyHz * ratioOf(set.tune + up))
}

export function struckDrum(set: StruckSettings, hz: number, number = 0): StruckDrum {
  const of = STRUCK_PARTS[number]
  const apart = ratioOf(set.second + of.second)
  return {
    hz,
    ring: struckRing(set.ring, hz, of.longer),
    ring2: SECOND_RING * struckRing(set.ring, Math.max(12, hz * apart), of.longer),
    apart,
    level2: set.secondLevel + of.level2 * (1 - set.secondLevel),
    shake: set.shake + of.shake * (1 - set.shake),
    noise: clamp(set.noise + of.noise, 0, 1),
    hit: clamp(set.hit + of.hit, 0, 1),
    bend: set.bend * of.bend,
  }
}

/** How hard a stroke of a row is, 0..1 of the key's own force (`land`). */
export const struckForce = (accent: number, amount: number): number =>
  1 - amount * 0.75 * (1 - accent)

/**
 * The picture shows a swing in decibels: the rim is one ordinary stroke, the
 * middle 60 dB under it, which is where Ring says a drum has died. The outer
 * part, where most of the sound is, has the more room by this power.
 */
const ROOM = 0.68
/** How far out a swing stands in its skin, 1 at the rim. */
export const struckShare = (swing: number): number =>
  Math.pow(clamp(1 + Math.log10(Math.max(swing / STRUCK_SWING, 1e-9)) / 3, 0, 1), ROOM)
/** Seconds after a stroke that reached the rim until its ring has come to a share of it. */
export const struckTime = (ring: number, share: number): number =>
  (1 - Math.pow(clamp(share, 0, 1), 1 / ROOM)) * ring
/** The share a ring has come to after so many seconds. */
const shareAt = (seconds: number, ring: number): number =>
  Math.pow(Math.max(0, 1 - seconds / ring), ROOM)

const TURN_POINTS = 26
const POINTS_MOST = 1400
const stopped = (x: number): number => x / Math.sqrt(1 + (x * x) / (SHAKE_STOP * SHAKE_STOP))

/** One point of a drum's way: seconds after the stroke, and where the two swings together stand, 1 at the rim. */
export type OrbitPoint = readonly [seconds: number, x: number, y: number]

/**
 * The way of a stroke. A filter that rings holds two charges, and drawn
 * against each other they go round in a circle that closes in as the ring
 * dies. The second filter goes round on the first, at its own pitch and level.
 * Bend starts both faster or slower, Shake has each hurry and hold the other,
 * and Noise makes the way tremble for as long as the breath lasts. A drum goes
 * round some tens or hundreds of times: the picture goes round fewer times, at
 * most about `most`, and leaves every other proportion as it is.
 */
export function struckOrbit(
  drum: StruckDrum,
  most: number,
  bendTime: number,
  noiseTime: number,
): OrbitPoint[] {
  const end = struckTime(drum.ring, 0)
  const turns = most * (1 - Math.exp((-1.6 * Math.sqrt(end * drum.hz)) / most))
  const speed = (2 * Math.PI * turns) / end
  const hard = Math.pow(drum.shake, 1.5) * STRUCK_SWING
  const rim = 1 / (1 + drum.level2)
  let one = -Math.PI / 2
  let two = one
  let t = 0
  const points: OrbitPoint[] = []
  for (let i = 0; i < POINTS_MOST; i++) {
    const first = shareAt(t, drum.ring)
    const second = drum.level2 * shareAt(t, drum.ring2)
    const breath = 0.34 * drum.noise * shareAt(t, noiseTime)
    points.push([
      t,
      rim * (first * Math.cos(one) + second * Math.cos(two) + breath * (dice(i, 1) - 0.5)),
      rim * (first * Math.sin(one) + second * Math.sin(two) + breath * (dice(i, 2) - 0.5)),
    ])
    if (t >= end) break
    // The faster the two go round, the closer the points: a turn stays round.
    const hurry = ratioOf(drum.bend * Math.exp((-TWENTY_DB * t) / bendTime))
    const dt = end / (turns * TURN_POINTS * Math.max(1, hurry) * Math.max(1, drum.apart / 1.6))
    const go = speed * hurry * dt
    const from = one
    one += go * (1 + stopped(2 * hard * second * Math.cos(two)))
    two += go * drum.apart * (1 + stopped(6 * hard * first * Math.cos(from)))
    t = Math.min(end, t + dt)
  }
  return points
}
