// The arithmetic behind the display of Two Echoes: the device's own
// (`cpp/devices/two-echoes/two_echoes.h`; the constants carry its names).
//
// The picture unrolls a machine by the way round: one turn of a reel is the
// time in which a sound comes back to the record head. So a turn further in
// is one repeat later, and a head stands at a fixed angle.

import { clamp } from '../display-kit'
import { type DisplayView } from '../plate-display'

/** One playback head: how far round it stands (1 is a whole turn), how loud it is heard. */
export interface EchoHead {
  at: number
  heard: number
  /** The new machine's heads that play to the other side. */
  turned: boolean
}

export interface Machine {
  /** The knob's time, in seconds: to the last head. */
  seconds: number
  /** The time of one turn: to the head that is recorded again. */
  turnSeconds: number
  /** What is left of a sound after each turn, 0..1. */
  keep: number
  heads: readonly EchoHead[]
  age: number
  /** How loud Balance lets it be, 0..1. */
  shown: number
}

/** `old_build`: near, middle, far. */
const OLD_AT = [1 / 3.4, 2.1 / 3.4, 1]
/** `kOldHeadSets`: heard, and recorded again. */
const OLD_SETS: readonly (readonly [readonly number[], readonly number[]])[] = [
  [
    [1, 0, 0],
    [1, 0, 0],
  ],
  [
    [0, 1, 0],
    [0, 1, 0],
  ],
  [
    [0, 0, 1],
    [0, 0, 1],
  ],
  [
    [0.8, 0, 0.74],
    [0, 0, 1],
  ],
  [
    [0, 0.84, 0.68],
    [0, 0, 1],
  ],
  [
    [0.5, 0.55, 0.6],
    [0.42, 0.36, 0.36],
  ],
  [
    [0, 0, 0],
    [0, 0, 0],
  ],
]
/** `kNewHeadSets`: heard, and thrown to the other side; the last head alone goes round again. */
const NEW_SETS: readonly (readonly [readonly number[], readonly number[]])[] = [
  [
    [0, 0, 0, 1],
    [0, 0, 0, 0],
  ],
  [
    [0, 0.9, 0, 0.75],
    [0, 0, 0, 1],
  ],
  [
    [0, 0, 0.9, 0.75],
    [0, 0, 0, 1],
  ],
  [
    [0.75, 0.62, 0.55, 0.5],
    [0, 1, 0, 1],
  ],
]
/** `kNewCrossed`: whether the repeats change sides too. */
const NEW_CROSSED = [1, 0, 1, 0]
/** `kTied`: the new machine's time in times of the old one's; 0 is its own. */
export const TIED = [0, 1, 2 / 3, 0.75, 0.5, 1.5]
/** `kPlacesOf`: where the old one stands, the new one's two throws, and whether the old one is spread. */
export const ROOMS = [
  { old: -0.75, left: -0.05, right: 1, spread: false },
  { old: 0.75, left: -1, right: 0.05, spread: false },
  { old: 0, left: -0.35, right: 0.35, spread: false },
  { old: 0, left: -1, right: 1, spread: true },
]

type Settings = Pick<DisplayView, 'value'>
const choice = (value: number, count: number): number => clamp(Math.round(value), 0, count - 1)

/** What Cross takes from a machine's own repeats, and what it sends to the other. */
export function crossOf(view: Settings): { own: number; across: number } {
  const amount = view.value('cross') * (1.4 - 0.4 * view.value('cross'))
  return { own: 1 - 0.55 * amount, across: 0.82 * amount }
}

/**
 * What is left after a turn of 1 when several heads are recorded again: the
 * loss at which their shares together make up the sound once.
 */
function togetherKeep(gains: readonly number[]): number {
  let low = 0
  let high = 1.2
  for (let step = 0; step < 30; step++) {
    const keep = (low + high) / 2
    const sum = gains.reduce((all, gain, h) => all + gain * Math.pow(keep, -OLD_AT[h]), 0)
    if (sum > 1) low = keep
    else high = keep
  }
  return low
}

export function oldMachine(view: Settings): Machine {
  const seconds = view.value('oldTime') / 1000
  const [heard, again] = OLD_SETS[choice(view.value('oldHeads'), OLD_SETS.length)]
  const round = view.value('oldRepeats') * crossOf(view).own
  const looped = again.filter((gain) => gain > 0).length
  const turn = looped === 1 ? OLD_AT[again.findIndex((gain) => gain > 0)] : 1
  const keep = looped > 1 ? togetherKeep(again.map((gain) => gain * round)) : looped * round
  return {
    seconds,
    turnSeconds: seconds * turn,
    keep: clamp(keep, 0, 1),
    heads: OLD_AT.map((at, h) => ({ at: at / turn, heard: heard[h], turned: false })).filter(
      (head) => head.at <= 1.001,
    ),
    age: view.value('oldAge'),
    shown: Math.min(1, Math.SQRT2 * Math.cos((view.value('balance') * Math.PI) / 2)),
  }
}

export function newMachine(view: Settings): Machine {
  const share = TIED[choice(view.value('tie'), TIED.length)]
  const seconds = (share > 0 ? share * view.value('oldTime') : view.value('newTime')) / 1000
  const [heard, turned] = NEW_SETS[choice(view.value('newHeads'), NEW_SETS.length)]
  return {
    seconds,
    turnSeconds: seconds,
    keep: clamp(view.value('newRepeats') * crossOf(view).own, 0, 1),
    heads: heard.map((loud, h) => ({ at: (h + 1) / 4, heard: loud, turned: turned[h] === 1 })),
    age: view.value('newAge'),
    shown: Math.min(1, Math.SQRT2 * Math.sin((view.value('balance') * Math.PI) / 2)),
  }
}

/**
 * How much of a head of the new machine lands at its left place and at its
 * right one (as levels, 1 for both together), for a sound that has been round
 * `turns` times: Throw empties the second track, and heads and repeats change
 * sides.
 */
export function thrown(view: Settings, head: EchoHead, turns: number): [number, number] {
  const amount = view.value('newThrow')
  const second = 1 - amount
  let left = Math.sqrt(2 - second * second)
  let right = second
  if (NEW_CROSSED[choice(view.value('newHeads'), NEW_SETS.length)]) {
    for (let turn = 0; turn < turns; turn++) {
      const was = left
      left += amount * (right - left)
      right += amount * (was - right)
    }
  }
  const scale = Math.SQRT1_2
  return head.turned ? [right * scale, left * scale] : [left * scale, right * scale]
}

/** The length of the loop of tape (`Wheels::loop`), in ways to the last head. */
const LOOP = 4.2
/** `Wear::init`: six thin places a loop, one in each sixth: where, half how wide, how deep. */
const SPOTS: readonly (readonly [number, number, number])[] = [
  [0.31, 0.06, 0.8],
  [1.08, 0.04, 0.55],
  [1.62, 0.075, 1],
  [2.51, 0.05, 0.6],
  [2.98, 0.065, 0.9],
  [3.72, 0.045, 0.7],
]

/** What wear leaves of the sound at a place of the tape, 0..1: the thin places and the join come round. */
export function wornTo(along: number, age: number): number {
  const at = along - LOOP * Math.floor(along / LOOP)
  let left = at < 0.024 ? 1 - Math.min(1, 1.4 * age) : 1
  for (const [place, half, depth] of SPOTS) {
    const far = Math.abs(at - place) / half
    if (far < 1) left *= 1 - Math.min(0.95, 1.3 * age) * depth * (1 - far * far) ** 2
  }
  return left
}

/** How far the tape sways at a place, -1..1: the roller and the capstan, whose turns never meet. */
export const swayAt = (along: number): number =>
  0.62 * Math.sin(2 * Math.PI * 0.53 * along) +
  0.23 * Math.sin(2 * Math.PI * (1.06 * along + 0.2)) +
  0.15 * Math.sin(2 * Math.PI * 4.37 * along)
