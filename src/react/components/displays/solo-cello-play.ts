// What Solo Cello's display keeps of the playing from one frame to the next,
// and how it follows the device. The device speaks 30 times a second, and the
// picture goes on between: every string goes round in its own slowed time,
// the hair goes by, and what has ended comes to rest.

import { clamp, dice, follow } from '../display-kit'
import { type DisplayFrame, type DisplayNote } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import { heavyAtRest, heavyOf, type Dust } from './solo-cello-hands'
import { CELLO, type BowedSize } from './bowed-sizes'
import {
  PARTS,
  STRINGS,
  bowStands,
  gone,
  inStep,
  oneCorner,
  partialShared,
  roundSeconds,
  speedAt,
  swingShare,
  touchedAt,
  widest,
  wrap,
} from './solo-cello-law'
import { WOODS, woodLight, type CelloView } from './solo-cello-wood'

/** How long the way of a finger is seen, in seconds. */
export const WAY_SEC = 0.9

export interface StringSeen {
  /** Its wave, its first partial in step, and the running sum of it. */
  wave: Float32Array
  sum: Float32Array
  /** Pixels at the bridge's size for one of that sum. */
  scale: number
  /** How wide it swings, 0..1. */
  wide: number
  /** How much of it sounds, and the same with the rolling of the finger taken off. */
  stop: number
  calm: number
  /** How far the finger is rolled, -1 to 1, and how surely it is there. */
  roll: number
  finger: number
  /** Where the string that swings ends: at the finger that presses it, or at the nut. */
  end: number
  /** Where the finger lies, or lay before it was taken off, and how lightly, 0..1. */
  lay: number
  light: number
  /** Where a second finger touches it over the first one, for a harmonic; 0 for none. */
  touch: number
  /** How high it sounds, or sounded last. */
  hz: number
  /** The bow's weight on it, in newtons. */
  lies: number
  phase: number
  /** Whether it is played or rings from being played; one that is not rings along in so many halves of a wave. */
  own: boolean
  halves: number
  free: number
  way: { at: number; stop: number }[]
}

export interface CelloState extends HeardLevel {
  strings: StringSeen[]
  newest: number
  /** The bow: from the bridge as a share of the open string, its weight, whether it is down, its hair. */
  stands: number
  heavy: number
  there: number
  gone: number
  hair: number
  /** The string it lies on, from 0 for the low one, on its way from one to the other. */
  roll: number
  /** Metres a second. */
  draw: number
  pluck: number
  dust: Dust[]
  thrown: number
  owed: number
  wood: Float32Array
  sway: number
  gives: number
  rest: number
  still: number
}

/** In how many like parts it swings: one from the bridge to a finger that presses, more under one that touches. */
export const partsOf = (one: Pick<StringSeen, 'end' | 'stop'>): number =>
  Math.max(1, Math.round(one.end / one.stop))

const stringAtRest = (n: number, hz: number): StringSeen => {
  const wave = oneCorner()
  const sum = gone(wave)
  return {
    wave,
    sum,
    scale: 0,
    wide: 0,
    stop: 1,
    calm: 1,
    roll: 0,
    finger: 0,
    end: 1,
    lay: 1,
    light: 0,
    touch: 0,
    hz,
    lies: 0,
    phase: 0.31 * n,
    own: false,
    halves: 2,
    free: 60,
    way: [],
  }
}

/** An instrument nobody plays: the bow waits over its strings. */
export const bowedAtRest = (of: BowedSize): CelloState => ({
  strings: Array.from({ length: STRINGS }, (_, n) => stringAtRest(n, of.openHz[n])),
  newest: 2,
  stands: bowStands(0.4, false, of),
  heavy: 0.5,
  there: 0,
  gone: 0,
  hair: 0.3,
  roll: 1.5,
  draw: 0,
  pluck: 0,
  dust: [],
  thrown: 0,
  owed: 0,
  wood: new Float32Array(WOODS),
  sway: 0,
  gives: 0,
  rest: 1,
  still: 60,
  heard: [],
  shown: 0,
})
export const celloAtRest = (): CelloState => bowedAtRest(CELLO)

const ease = (dt: number, seconds: number): number => 1 - Math.exp(-dt / seconds)

/** Puts the wave the device reports into the string it is of; false while it reports none. */
function takeWave(frame: DisplayFrame<CelloState>, one: StringSeen): boolean {
  const said = new Float32Array(PARTS)
  let square = 0
  for (let n = 0; n < PARTS; n++) {
    said[n] = frame.meter(`wave${n + 1}`)
    square += said[n] ** 2
  }
  if (!(square > 1e-8) || !Number.isFinite(square)) return false
  const now = inStep(said)
  const share = ease(frame.dt, 0.05)
  for (let n = 0; n < PARTS; n++) one.wave[n] += (now[n] - one.wave[n]) * share
  one.sum = gone(one.wave)
  return true
}

/** From this much of the string on it counts as open. */
const OPEN = 0.985
/** The setting of Left hand at which the finger only touches the string. */
export const TOUCHES = 3

/**
 * How high a string is that sounds in all its length. The device tunes one down
 * for a key under it and has no word for that, so the key says it: the newest
 * that lies so low, or for the other strings of a chord the one nearest to it.
 */
function tunedTo(notes: readonly DisplayNote[], openHz: number, newest: boolean): number {
  let found: DisplayNote | null = null
  for (const note of notes) {
    if (note.frequency > openHz * 1.021) continue
    const held = Number(note.released === null)
    const was = Number(found?.released === null)
    const nearer = newest ? note.age <= (found?.age ?? 0) : note.frequency > (found?.frequency ?? 0)
    if (!found || held > was || (held === was && nearer)) found = note
  }
  return found?.frequency ?? openHz
}

function feelString(
  frame: DisplayFrame<CelloState>,
  of: BowedSize,
  n: number,
  live: boolean,
): void {
  const { state, dt } = frame
  const one = state.strings[n]
  const said = (name: string) => (live ? Math.max(0, frame.meter(`${name}${of.letters[n]}`)) : 0)
  const wide = swingShare(said('ring'))
  const stop = clamp(said('stop') || 1, 0.02, 1)
  one.lies = said('lies')
  const played = live && (one.lies > 0.01 || stop < OPEN)
  // An open string that was plucked has neither a finger nor the bow on it to know it by.
  const newest = n === state.newest
  if (!one.own && (played || (live && newest && wide > 0.3))) {
    // A finger that comes down stands where it stands; it did not slide there.
    Object.assign(one, { own: true, stop, calm: stop, way: [], phase: 0 })
  }
  one.free = played ? 0 : one.free + dt
  if (one.own && !played && ((wide < 0.2 && one.wide < 0.2) || (one.free > 4 && !newest)))
    one.own = false
  // A finger that has left the string lets the picture of it stand until it is gone.
  const to = played || !one.own || one.wide < 0.25 ? stop : one.stop
  one.stop += (to - one.stop) * ease(dt, 0.016)
  one.calm += (one.stop - one.calm) * ease(dt, 0.2)
  one.roll = clamp((1200 * Math.log2(one.calm / one.stop)) / 40, -1, 1)
  one.finger = follow(one.finger, played && stop < OPEN ? 1 : 0, dt, 0.03, 0.16)
  const touches = Math.round(frame.value('leftHand')) === TOUCHES
  if (!one.own) Object.assign(one, { end: 1, touch: 0 })
  else if (played || (newest && wide > 0.3)) {
    one.hz = one.stop < OPEN ? of.openHz[n] / one.stop : tunedTo(frame.notes, of.openHz[n], newest)
    const touched = touches ? touchedAt(one.stop) : null
    const pressed = touched !== null && touched.end < OPEN
    one.end = touched?.end ?? one.stop
    one.touch = pressed ? touched.at : 0
    if (stop < OPEN) {
      one.lay = pressed ? touched.end : one.stop
      one.light = touched && !pressed ? 1 : 0
    }
  }
  one.wide = follow(one.wide, one.own ? wide : 0.55 * wide, dt, 0.05, 0.12)
  if (played) {
    const last = one.way[one.way.length - 1]
    if (!last || Math.abs(Math.log2(last.stop / one.stop)) > 0.015)
      one.way.push({ at: frame.now, stop: one.stop })
  }
  while (one.way.length > 1 && frame.now - one.way[1].at > WAY_SEC) one.way.shift()
}

/** Read the device, and move the picture on by one frame. */
export function feelCello(
  frame: DisplayFrame<CelloState>,
  view: CelloView,
  plucked: boolean,
): void {
  const { state, dt } = frame
  const { of } = view
  const live = frame.powered && frame.signal !== null
  if (live) state.newest = clamp(Math.round(frame.meter('string')), 0, STRINGS - 1)
  for (let n = 0; n < STRINGS; n++) feelString(frame, of, n, live)
  const newest = state.strings[state.newest]
  const heard = live && takeWave(frame, newest)
  const { hz } = newest
  let sounds = false
  let down = false
  state.strings.forEach((one, n) => {
    if (n !== state.newest && heard && one.own && one.lies > 0.01) {
      // The other strings of a chord lie under the same bow, and move as this one does.
      for (let k = 0; k < PARTS; k++) one.wave[k] += (newest.wave[k] - one.wave[k]) * ease(dt, 0.08)
      one.sum = gone(one.wave)
    }
    if (!one.own) one.halves = partialShared(of.openHz[n], hz) ?? 2
    // The shorter the parts it swings in, the less far aside each of them goes.
    one.scale = (of.swing * one.wide) / Math.max(1e-6, widest(one.sum)) / Math.sqrt(partsOf(one))
    one.phase = wrap(one.phase + dt / roundSeconds(one.own ? one.hz : of.openHz[n]))
    sounds ||= one.own && one.wide > 0.12
    down ||= one.lies > 0.01
  })
  state.still = sounds || down ? 0 : state.still + dt
  state.rest = follow(state.rest, state.still > 0.35 || !live ? 1 : 0, dt, 0.5, 0.05)
  feelBow(frame, view, newest, plucked, down)
  const body = frame.value('body')
  for (let n = 0; n < WOODS; n++) {
    const rings = live ? frame.meter(`wood${n + 1}`) * body ** 1.5 : 0
    // With nothing played it is as light as Body has it ready to answer.
    const light = Math.max(woodLight(rings), 0.34 * body * state.rest)
    state.wood[n] = follow(state.wood[n], light, dt, 0.05, 0.3)
  }
  state.sway = wrap(state.sway + 0.55 * dt * (1 - state.rest))
  // The bridge gives way to what comes along the string.
  const most = Math.max(1e-6, ...newest.wave.map(Math.abs))
  const now = newest.wave[Math.floor(wrap(newest.phase) * PARTS) % PARTS]
  state.gives = 1.1 * newest.wide * (now / most) * (newest.own ? 1 : 0)
}

function feelBow(
  frame: DisplayFrame<CelloState>,
  view: CelloView,
  newest: StringSeen,
  plucked: boolean,
  down: boolean,
): void {
  const { state, dt } = frame
  const { of } = view
  const live = 1 - state.rest
  const place = clamp(frame.meter('place'), 0, 0.5)
  if (live > 0.05 && place > 0)
    state.stands += (place * newest.stop - state.stands) * (state.rest > 0.8 ? 1 : ease(dt, 0.06))
  if (live <= 0.05) state.stands = bowStands(frame.value('place'), plucked, of)
  state.there = follow(state.there, down ? 1 : 0.5, dt, 0.03, 0.14)
  const heavy = down ? heavyOf(newest.lies) : heavyAtRest(frame.value('press'))
  state.heavy = follow(state.heavy, heavy, dt, 0.06, 0.12)
  state.roll += (state.newest - state.roll) * ease(dt, 0.09)
  if (down) {
    state.hair += (clamp(frame.meter('bow'), 0, 1) - state.hair) * ease(dt, 0.08)
    state.draw += (clamp(frame.meter('draw'), -2, 2) - state.draw) * ease(dt, 0.03)
  } else state.draw = follow(Math.abs(state.draw), 0, dt, 0.05, 0.05) * Math.sign(state.draw)
  // The hair and the string it holds go together: metres a second in the measure of the string's own swing.
  const size = view.size(state.stands)
  const speed = (newest.scale * size * state.draw) / roundSeconds(newest.hz)
  if (down) state.gone = (state.gone + clamp(speed, -60, 60) * dt) % 12000
  const struck = frame.notes.reduce((most, note) => Math.max(most, Math.exp(-note.age / 0.13)), 0)
  state.pluck = plucked && frame.signal ? struck : 0
  // Where it lets go, rosin flies.
  const share = state.stands / newest.stop
  const slips = down && speedAt(newest.wave, share, newest.phase) * state.draw < 0
  state.owed = slips ? state.owed + dt * (8 + 90 * frame.value('rosin')) * newest.wide : 0.6
  while (state.owed >= 1 && state.dust.length < 48) {
    state.owed -= 1
    const n = (state.thrown = (state.thrown + 1) % 4096)
    state.dust.push({
      x: view.x(state.stands) + 7 * (dice(n, 1) - 0.5),
      y: view.y(state.stands, view.off(state.newest)) + 4 * (dice(n, 2) - 0.5),
      vx: 34 * (dice(n, 3) - 0.5),
      vy: -Math.sign(state.draw) * (8 + 30 * dice(n, 4)),
      age: 0,
    })
  }
  for (const grain of state.dust) {
    grain.x += grain.vx * dt
    grain.y += grain.vy * dt
    grain.age += dt / 0.75
  }
  state.dust = state.dust.filter((grain) => grain.age < 1)
}
