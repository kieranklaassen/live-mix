// Who sits where on String Section's display, and what the device's readings mean
// for each of them: five groups from the first violins at the left to the basses
// at the right, as the sound itself has them, two to a desk and four desks deep.

import { clamp, lerp, type Box } from '../display-kit'
import { type DisplayView } from '../plate-display'

export const LONG = 0
export const EACH_BOW = 1
export const SHORT = 2
export const THROWN = 3
export const TREMOLO = 4
export const PLUCKED = 5

export interface GroupSeen {
  /** As the readings are named, and as the plate says it. */
  key: 'firsts' | 'seconds' | 'violas' | 'cellos' | 'basses'
  name: string
  /** The setting of Part that has it play alone. */
  part: number
  /** Its lowest string as a key, and how many keys above it the hand goes. */
  low: number
  reach: number
  hold: 'chin' | 'knees' | 'stands'
}

export const GROUPS: readonly GroupSeen[] = [
  { key: 'firsts', name: 'Firsts', part: 1, low: 55, reach: 40, hold: 'chin' },
  { key: 'seconds', name: 'Seconds', part: 2, low: 55, reach: 40, hold: 'chin' },
  { key: 'violas', name: 'Violas', part: 3, low: 48, reach: 38, hold: 'chin' },
  { key: 'cellos', name: 'Cellos', part: 4, low: 36, reach: 40, hold: 'knees' },
  { key: 'basses', name: 'Basses', part: 5, low: 28, reach: 34, hold: 'stands' },
]
export const WAYS = ['Joined', 'Each bow', 'Short', 'Thrown', 'Tremolo', 'Plucked'] as const

/** How many of a group play at this setting of Seats: one, four or eight. */
export const playersOf = (seats: number): number => [1, 4, 8][clamp(Math.round(seats), 0, 2)]

/** Whether a group plays at all: Part may ask for another, and the basses may rest. */
export function plays(frame: Pick<DisplayView, 'value'>, group: GroupSeen): boolean {
  const part = Math.round(frame.value('part'))
  if (part !== 0) return part === group.part
  return group.key !== 'basses' || Math.round(frame.value('basses')) !== 2
}

export interface StageView {
  /** All the picture, and the level under it. */
  field: Box
  foot: Box
  middle: number
  /** Where the feet of the nearest stand, and how far back the middle of the front row sits. */
  floor: number
  arch: number
  /** Half the way from one end of the front row to the other, as Width has it. */
  half: number
  /** How large one player is, and how far behind each other the desks are. */
  size: number
  deep: number
  /** Desks one behind the other, and players beside each other in a group. */
  desks: number
  abreast: number
}

/** How far the ends of the section stand apart, for Width: a narrow one still has five groups. */
const NARROW = 0.64
const HALF_ROOM = 5

export function stageView(frame: Pick<DisplayView, 'width' | 'height' | 'value'>): StageView {
  const { width, height } = frame
  const field = { x: 4, y: 4, w: width - 8, h: height - 15 }
  const count = playersOf(frame.value('seats'))
  const desks = count === 8 ? 4 : count === 4 ? 2 : 1
  // Wider plates have wider seats and people hardly larger, since they are no higher.
  const wide = clamp(width / 128, 0.8, 1.35) ** 0.6
  const tall = height / 100
  return {
    field,
    foot: { x: 4, y: height - 8, w: width - 8, h: 4 },
    middle: width / 2,
    floor: field.y + field.h - 3 * tall,
    arch: (count === 1 ? 14 : 17) * tall,
    half: (width / 2 - HALF_ROOM) * lerp(NARROW, 1, clamp(frame.value('width'), 0, 1)),
    size: tall * wide * (count === 8 ? 1.02 : count === 4 ? 1.36 : 2),
    deep: tall * (count === 8 ? 10.4 : 17),
    desks,
    abreast: count === 1 ? 1 : 2,
  }
}

/** The Width that puts the end of the front row at this x. */
export const widthOfX = (frame: Pick<DisplayView, 'width'>, x: number): number =>
  clamp(((x - frame.width / 2) / (frame.width / 2 - HALF_ROOM) - NARROW) / (1 - NARROW), 0, 1)

/** The front of a riser: `across` from -1 at the left to 1 at the right, and so many desks back. */
export function riser(view: StageView, across: number, desk: number): readonly [number, number] {
  const nearer = 1 - 0.05 * desk
  return [
    view.middle + across * view.half * nearer,
    view.floor - view.arch * (1 - Math.abs(across) ** 1.7) * nearer - view.deep * desk,
  ]
}

export interface Seat {
  group: number
  /** Which of the eight, as the readings count them. */
  player: number
  desk: number
  x: number
  y: number
  size: number
}

/** Everybody who plays at this setting of Seats, those at the back first. */
export function seatsOf(view: StageView): Seat[] {
  const seats: Seat[] = []
  for (let desk = view.desks - 1; desk >= 0; desk--)
    for (let group = 0; group < GROUPS.length; group++)
      for (let beside = 0; beside < view.abreast; beside++) {
        // Each second desk sits in the gaps of the one before it, and a group stands a little apart.
        const within = (beside + 0.5) / view.abreast - 0.5 + (desk % 2 === 1 ? 0.13 : -0.07)
        const across = ((group + 0.5 + 0.86 * within) / GROUPS.length) * 2 - 1
        const [x, y] = riser(view, across, desk)
        const size = view.size * (1 - 0.055 * desk)
        seats.push({ group, player: desk * 2 + beside, desk, x, y, size })
      }
  return seats
}

/**
 * Where the hair crosses the string on the picture, 0 at the hand and 1 at the
 * tip. A long bow is as the device has it. A short stroke and a tremolo take a
 * few hundredths of the hair, so they are drawn as many times larger about the
 * place they go to and fro round.
 */
export function hairSeen(way: number, reading: number): number {
  const at = Math.abs(reading)
  if (way === TREMOLO) return clamp(0.74 + 3.6 * (at - 0.78), 0.3, 0.97)
  if (way === SHORT || way === THROWN) return clamp(0.5 + 9 * (at - 0.5), 0.08, 0.92)
  return at
}

/** How brightly four who play this loud are lit, 0..1. */
export const litBy = (level: number): number => (level > 0.002 ? level / (level + 0.55) : 0)

/** How far up the neck the left hand is for a key, 0 at the scroll and 1 at the body. */
export const handAt = (group: GroupSeen, key: number): number =>
  key > 0 ? clamp((key - group.low - 8) / group.reach, 0, 1) : 0.1
