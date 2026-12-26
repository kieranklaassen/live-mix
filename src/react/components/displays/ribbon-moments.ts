// What Ribbon's display keeps of the playing: a moment for every reading of the
// device, and between them the note each finger is on. With nobody playing, the
// moments of the stroke the hand would draw.

import { clamp, lerp } from '../display-kit'
import { type DisplayFrame, type DisplayNote } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import {
  RIBBON_PAST,
  RIBBON_SECONDS,
  RIBBON_TWO_FINGERS,
  pedalOctaves,
  placeOf,
  ribbonStroke,
  throughGlass,
  type RibbonLayout,
  type RibbonSettings,
} from './ribbon-law'
import { type Moment } from './ribbon-line'

/** Middle C lies in the middle until the playing goes elsewhere. */
export const RIBBON_HOME = placeOf(261.6256)
/** The stroke at rest goes up an octave to the D over it. */
const REST_NOTE = RIBBON_HOME + 2 / 12
const REST_BEFORE = 1.4
const REST_AFTER = 2.6
/** A key struck later than this after the last was let go is no slide: `kStaysSeconds`. */
const STAYS = 0.03
export interface RibbonState extends HeardLevel {
  past: Moment[]
  read: { hz: number; at: number }
  /** The note the finger is on, the one it left, and how far the glass has gone over. */
  goal: number | null
  left: number
  over: number
  note: number | null
  /** With a second finger: the held key each of the two is on. */
  fingers: [number | undefined, number | undefined]
  fresh: boolean
  middle: number
  /** How far the stroke at rest has gone for the playing, 0..1. */
  live: number
}

export const ribbonAtRest = (): RibbonState => ({
  past: [],
  read: { hz: 0, at: -1 },
  goal: null,
  left: RIBBON_HOME,
  over: 1,
  note: null,
  fingers: [undefined, undefined],
  fresh: true,
  middle: RIBBON_HOME,
  live: 0,
  heard: [],
  shown: 0,
})

// --- What the device says ---------------------------------------------------------

const newestOf = (notes: readonly DisplayNote[]): DisplayNote | null => {
  const held = notes.filter((note) => note.released === null)
  const among = held.length > 0 ? held : notes
  return among.reduce<DisplayNote | null>((a, b) => (a && a.age <= b.age ? a : b), null)
}

/** Takes up what the device says on this frame. */
export function listen(
  frame: DisplayFrame<RibbonState>,
  set: RibbonSettings,
  at: RibbonLayout,
): void {
  const { state, notes, now, dt } = frame
  const { past } = state
  while (past.length > 0 && now - past[0].at > RIBBON_PAST) past.shift()
  const hz = frame.powered && frame.signal ? frame.meter('finger') : 0
  const press = clamp(frame.meter('pressure'), 0, 1.4)
  const sounds = hz > 0 && press > 0.004
  const ease = (seconds: number) => 1 - Math.exp(-dt / seconds)
  state.live += ((sounds || past.length > 0 ? 1 : 0) - state.live) * ease(sounds ? 0.08 : 0.7)

  const newest = newestOf(notes)
  if (newest && newest.id !== state.note) {
    state.note = newest.id
    state.left = state.goal ?? placeOf(newest.frequency)
    state.over = state.goal === null ? 1 : 0
    const joined = notes.some(
      (one) => one !== newest && (one.released === null || one.released <= newest.age + STAYS),
    )
    if (!joined) state.fresh = true
  }
  if (newest) state.goal = placeOf(newest.frequency)
  if (!sounds) {
    if (past.length === 0) state.middle += (RIBBON_HOME - state.middle) * ease(1.2)
    return
  }
  state.over = Math.min(1, state.over + dt / 0.12)
  // The readings come less often than frames do; the same one twice is a hand of stone.
  if (hz === state.read.hz && now - state.read.at < 0.045) return
  state.read = { hz, at: now }
  const finger = placeOf(hz)
  const second = placeOf(frame.meter('other'))
  const through = (place: number, note: number) => note + throughGlass(1200 * (place - note)) / 1200
  let place: number | null = lerp(
    through(finger, state.left),
    through(finger, state.goal ?? finger),
    state.over,
  )
  let other = Math.abs(second - finger) > 0.02 ? place + second - finger : null
  if (Math.round(set.second) === RIBBON_TWO_FINGERS) {
    // Each finger is on the held keys that are nearer to it, and seen while it has one.
    const held = notes.filter((one) => one.released === null).map((one) => placeOf(one.frequency))
    const near = (own: number, its: number) =>
      held
        .filter((note) => Math.abs(note - own) <= Math.abs(note - its))
        .sort((a, b) => Math.abs(a - own) - Math.abs(b - own))[0]
    if (held.length > 0) state.fingers = [near(finger, second), near(second, finger)]
    const [one, two] = state.fingers
    place = one === undefined ? null : through(finger, one)
    other = two === undefined ? null : through(second, two)
  }
  const main = place ?? other ?? finger
  const pedal = main + pedalOctaves(set, clamp(frame.meter('foot'), 0, 1))
  past.push({
    at: now,
    place,
    other,
    pedal,
    press,
    fresh: state.fresh || past.length === 0,
  })
  state.fresh = false
  // The window follows a finger that comes near its edge, and what the pedal
  // makes of it when both have room, and stays where it went.
  const room = at.span * 0.38
  const thrown = set.pedalMix > 0.05 ? pedal : main
  const [low, high] = [Math.min(main, thrown), Math.max(main, thrown)]
  const both = high - low < 2 * room
  const to = clamp(state.middle, (both ? high : main) - room, (both ? low : main) + room)
  state.middle += (to - state.middle) * ease(0.18)
}

/** The stroke at rest, as moments: the hand of these settings, on the way up an octave. */
export function resting(set: RibbonSettings, now: number): Moment[] {
  const after = REST_AFTER + set.glide * 0.6
  const second = RIBBON_SECONDS[Math.round(set.second)] ?? 0
  return ribbonStroke(set, 1, REST_BEFORE, after, 1 / 40).map((one, i) => {
    const place = REST_NOTE + throughGlass(one.cents) / 1200
    return {
      at: now - after + one.at,
      place,
      other: second !== 0 ? place + second : null,
      pedal: place + pedalOctaves(set, one.foot),
      press: one.pressure,
      fresh: i === 0,
    }
  })
}
