// The four bowed instruments as their displays draw them: one row of measures
// for each. A display is the same strings, the same hands and the same wood on
// all of them; what tells them apart is in here. The cello is seen from close
// over its bridge. The violin and the viola are held on a shoulder, one seen
// by who listens and one by who plays, and small enough to be seen nearly
// whole. The double bass stands upright and is looked up at from the floor.
//
// Lengths along the strings are shares of the open string from the bridge, and
// lengths across are pixels at the bridge.

import { type Box, type Point } from '../display-kit'

/** Where the instrument lies in its window. */
export interface Lies {
  /** The middle of the bridge, and how long the open string is drawn, in pixels. */
  bridge: Point
  long: number
  /** How far it is turned from lying with its neck to the left, clockwise, and whether the left is then the right. */
  turn: number
  mirrored: boolean
}

/** The outline of a body, as far as the neck: see `drawBody`. */
export interface Outline {
  /** Pixels across, at the bridge, for a length as long as the string. */
  broad: number
  /** Where the neck runs into it, and the ends of its curves: the shares along, and half the breadth there. */
  neck: Point
  /** The three handles by which the shoulder comes from the neck to its broadest. */
  shoulder: readonly [Point, Point, Point]
  /** How the hollow runs from one corner to the other. */
  waist: number
  /** A rest for the chin, on the side of the low string. */
  chin: boolean
  /** The box of the pegs, past the nut, where it is seen. */
  scroll: boolean
}

export type Corner = 'tl' | 'tr' | 'bl' | 'br'

export interface BowedSize {
  id: string
  /** The strings from the low one up, by their letters, and what each sounds open: the device's own. */
  letters: readonly [string, string, string, string]
  openHz: readonly [number, number, number, number]
  /** Where the bow and a plucking finger stand with Bow place at 0, and how much of that is left at 1. */
  bow: readonly [far: number, near: number]
  pluck: readonly [far: number, near: number]
  /** How thick each string is drawn, how far one swings at the most, and from one to the next. */
  thick: readonly [number, number, number, number]
  swing: number
  /** From one string to the next, the low one nearest; below 0 where the high one is. */
  apart: number
  /** How much smaller a thing is at the nut: 1 + this many times; and how far that lies above the bridge. */
  far: number
  rise: number
  /** Where the black board ends, and half its breadth. */
  boardEnd: number
  board: number
  /** How far out the grain is drawn strip by strip. */
  grain: number
  /** Half the length of the bridge, and how far behind it the mute waits. */
  bridge: number
  muteWay: number
  /** How large a fingertip and a bow are beside those on a cello. */
  hands: number
  /** The two holes beside a cello's: how far along, how far apart, how large. */
  holes: readonly [along: number, apart: number, large: number]
  /** How far up the bow, in pixels from the strings, its point is taken hold of; null for the edge of the window. */
  grip: number | null
  /** Where the note is written, and the string. */
  words: readonly [Corner, Corner]
  body: Outline | null
  lies(field: Box): Lies
}

const between = (bridge: Point, nut: Point): Pick<Lies, 'bridge' | 'long'> => ({
  bridge,
  long: Math.hypot(nut[0] - bridge[0], nut[1] - bridge[1]),
})
const at = (field: Box, across: number, down: number): Point => [
  field.x + across * field.w,
  field.y + down * field.h,
]

export const CELLO: BowedSize = {
  id: 'solo-cello',
  letters: ['C', 'G', 'D', 'A'],
  openHz: [65.186, 97.778, 146.667, 220],
  bow: [0.21, 0.135],
  pluck: [0.42, 0.14],
  thick: [2.7, 2.2, 1.8, 1.45],
  swing: 25,
  apart: 13.5,
  far: 2,
  rise: 9,
  boardEnd: 0.2,
  board: 27,
  grain: 60,
  bridge: 27,
  muteWay: 16,
  hands: 1,
  holes: [1, 1, 1],
  grip: null,
  words: ['tl', 'bl'],
  body: null,
  lies: (field) => ({
    ...between(
      [field.x + field.w - 23, field.y + field.h / 2 + 2],
      [field.x + 5, field.y + field.h / 2 + 2],
    ),
    turn: 0,
    mirrored: false,
  }),
}

/** A small body, with round shoulders. */
const SHOULDERED: Pick<Outline, 'neck' | 'shoulder' | 'waist' | 'chin'> = {
  neck: [0.585, 0.035],
  shoulder: [
    [0.61, 0.17],
    [0.52, 0.256],
    [0.4, 0.256],
  ],
  waist: 0.17,
  chin: true,
}

export const VIOLIN: BowedSize = {
  id: 'solo-violin',
  letters: ['G', 'D', 'A', 'E'],
  openHz: [195.556, 293.333, 440, 660],
  bow: [0.2, 0.11],
  pluck: [0.42, 0.14],
  thick: [1.7, 1.45, 1.25, 1],
  swing: 13,
  apart: -7,
  far: 0.4,
  rise: 2,
  boardEnd: 0.18,
  board: 13.5,
  grain: 52,
  bridge: 14.5,
  muteWay: 10,
  hands: 0.66,
  holes: [1.75, 0.66, 0.6],
  grip: 31,
  words: ['tl', 'br'],
  body: { ...SHOULDERED, broad: 150, scroll: true },
  lies(field) {
    const [bridge, nut] = [at(field, 0.42, 0.62), at(field, 0.9, 0.17)]
    const turn = Math.atan2(bridge[1] - nut[1], nut[0] - bridge[0])
    return { ...between(bridge, nut), turn, mirrored: true }
  },
}

export const VIOLA: BowedSize = {
  id: 'solo-viola',
  letters: ['C', 'G', 'D', 'A'],
  openHz: [130.37, 195.556, 293.333, 440],
  bow: [0.205, 0.12],
  pluck: [0.42, 0.14],
  thick: [2.2, 1.85, 1.55, 1.25],
  swing: 18,
  apart: 10,
  far: 1,
  rise: 5,
  boardEnd: 0.18,
  board: 19.5,
  grain: 66,
  bridge: 21,
  muteWay: 13,
  hands: 0.84,
  holes: [1.5, 0.85, 0.8],
  grip: 34,
  words: ['tr', 'bl'],
  body: { ...SHOULDERED, broad: 215, scroll: false },
  lies(field) {
    const [bridge, nut] = [at(field, 0.68, 0.6), at(field, 0.05, 0.14)]
    const turn = Math.atan2(bridge[1] - nut[1], bridge[0] - nut[0])
    return { ...between(bridge, nut), turn, mirrored: false }
  },
}

export const BASS: BowedSize = {
  id: 'double-bass',
  letters: ['E', 'A', 'D', 'G'],
  openHz: [41.25, 55, 73.333, 97.778],
  bow: [0.2, 0.15],
  pluck: [0.46, 0.4],
  thick: [3.4, 2.8, 2.3, 1.9],
  swing: 24,
  apart: 15,
  far: 1.5,
  rise: 0,
  boardEnd: 0.2,
  board: 29,
  grain: 92,
  bridge: 32,
  muteWay: 13,
  hands: 1.02,
  holes: [1.6, 1.5, 1.15],
  grip: 62,
  words: ['tl', 'tr'],
  body: {
    broad: 330,
    neck: [0.575, 0.045],
    // It slopes down from the neck, so that an arm can reach round it.
    shoulder: [
      [0.5, 0.06],
      [0.47, 0.235],
      [0.3, 0.238],
    ],
    waist: 0.18,
    chin: false,
    scroll: false,
  },
  lies(field) {
    return {
      ...between(at(field, 0.5, 0.8), at(field, 0.5, 0.05)),
      turn: Math.PI / 2,
      mirrored: false,
    }
  },
}
