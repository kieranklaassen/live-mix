// What Fingertip's display keeps of the hand: where each of the ten fingers
// lies, the way it came, and the print it left. The device says all of it: a
// finger's pitch with its bend and its roll in it, its pressure (one more
// where the sostenuto holds it) and how far to the front it lies. The device
// speaks 30 times a second, and the picture goes on between.

import { clamp, follow, type Box } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { type HeardLevel } from './instrument-parts'

export const FINGERS = 10
/** How long the way of a finger stays on the glass, in seconds. */
export const TRAIL_SEC = 1.5
/** The least of the keys in view, in octaves, and the room beside the outer fingers. */
const SPAN = 2.5
const ROOM = 0.48
/** The middle of the keys while nobody has played: the F over middle C. */
export const HOME = Math.log2(349.23)

export interface Step {
  at: number
  /** The base-two logarithm of the pitch in hertz. */
  place: number
  front: number
  press: number
}

export interface Touch {
  finger: number
  /** Whether the device has a finger here, held or ringing. */
  sounds: boolean
  place: number
  front: number
  /** Its pressure as the device reports it, and the most of it since it landed. */
  press: number
  most: number
  caught: boolean
  /** Where it lies when its shaking is taken off; what is left leans it. */
  calm: number
  material: number
  /** Seconds since the finger left the glass; 0 while it presses. */
  gone: number
  /** The way it came, oldest first. */
  way: Step[]
}

export interface FingertipState extends HeardLevel {
  touches: Touch[]
  /** Prints of fingers that have since gone elsewhere. */
  left: Touch[]
  middle: number
  span: number
  /** How much of the picture at rest is shown. */
  rest: number
  still: number
}

const touchOf = (finger: number): Touch => ({
  finger,
  sounds: false,
  place: HOME,
  front: 0,
  press: 0,
  most: 0,
  caught: false,
  calm: HOME,
  material: 0,
  gone: 60,
  way: [],
})

export const fingertipAtRest = (): FingertipState => ({
  touches: Array.from({ length: FINGERS }, (_, finger) => touchOf(finger)),
  left: [],
  middle: HOME,
  span: SPAN,
  rest: 1,
  still: 60,
  heard: [],
  shown: 0,
})

/** Seconds the material rings by itself: the device's own (`touch.ring`). */
export const ringSeconds = (ring: number): number => 0.06 * 2 ** (7.6 * ring)

/** What is left to see of a print: all while the finger presses, then as long as the material rings. */
export function printLeft(touch: Touch, ring: number): number {
  const rings = Math.exp(-touch.gone / clamp(ringSeconds(ring), 0.2, 4))
  // Once the device has nothing sounding there, the glass is clean before long.
  return touch.sounds ? rings : Math.min(rings, Math.exp(-touch.gone / 0.5))
}

export interface FingertipLayout {
  /** Where the knobs' own finger stands. */
  knobs: Box
  /** The keys. */
  field: Box
  foot: Box
}

export function fingertipLayout({ width, height }: Pick<DisplayView, 'width' | 'height'>) {
  const knobs: Box = { x: 4, y: 5, w: 33, h: height - 16 }
  const field: Box = { x: knobs.x + knobs.w + 2, y: 5, w: width - knobs.w - 10, h: height - 16 }
  return { knobs, field, foot: { x: 4, y: height - 7, w: width - 8, h: 3 } }
}

/** The room over the backmost and under the foremost finger, so that a print stands on the glass. */
const EDGE = 0.2
export const yOfFront = (front: number, box: Box): number =>
  box.y + box.h * (EDGE + (1 - 2 * EDGE) * front)
export const frontOfY = (y: number, box: Box): number =>
  clamp(((y - box.y) / box.h - EDGE) / (1 - 2 * EDGE), 0, 1)

/** Read the device, and move the picture on by one frame. */
export function feelHand(frame: DisplayFrame<FingertipState>): void {
  const { state, now, dt } = frame
  let low = Infinity
  let high = -Infinity
  let pressed = false
  for (const touch of state.touches) {
    const n = touch.finger + 1
    const hz = frame.signal ? frame.meter(`hz${n}`) : 0
    const said = frame.signal ? frame.meter(`press${n}`) : 0
    const sounds = Number.isFinite(hz) && hz > 8 && said >= 0
    if (!sounds) {
      touch.sounds = false
      touch.press = follow(touch.press, 0, dt, 0, 0.05)
      touch.caught = false
      touch.gone += dt
      continue
    }
    const place = Math.log2(hz)
    const caught = said >= 1
    const press = clamp(caught ? said - 1 : said, 0, 1.1)
    // A finger that had all but left the glass and is found elsewhere came down there anew.
    const anew =
      !touch.sounds || (touch.gone > 0 && Math.abs(place - touch.place) > 0.06 && press > 0.02)
    if (anew) {
      if (touch.gone < 5 && touch.most > 0) state.left.push({ ...touch, sounds: false, way: [] })
      Object.assign(touch, { place, calm: place, press: 0, most: 0, gone: 0, way: [] })
      touch.front = clamp(frame.meter(`front${n}`), 0, 1)
      touch.material = Math.round(frame.value('material'))
      touch.sounds = true
    }
    touch.caught = caught
    touch.place += (place - touch.place) * (1 - Math.exp(-dt / 0.018))
    touch.calm += (touch.place - touch.calm) * (1 - Math.exp(-dt / 0.16))
    touch.front +=
      (clamp(frame.meter(`front${n}`), 0, 1) - touch.front) * (1 - Math.exp(-dt / 0.03))
    touch.press = follow(touch.press, press, dt, 0.025, 0.06)
    touch.gone = press > 0.03 ? 0 : touch.gone + dt
    // What the flesh covered stays as a print; pressing less takes it in again slowly.
    touch.most = Math.max(
      touch.press,
      touch.gone > 0 ? touch.most : follow(touch.most, touch.press, dt, 0, 0.8),
    )
    const last = touch.way[touch.way.length - 1]
    if (
      press > 0.03 &&
      (!last ||
        Math.abs(last.place - touch.place) > 0.02 ||
        Math.abs(last.front - touch.front) > 0.03)
    )
      touch.way.push({ at: now, place: touch.place, front: touch.front, press: touch.press })
    if (press > 0.03 || touch.caught) {
      pressed = true
      // One that goes somewhere is followed at once, one that shakes moves nothing.
      const stands = Math.abs(touch.place - touch.calm) > 0.08 ? touch.place : touch.calm
      low = Math.min(low, stands)
      high = Math.max(high, stands)
    }
    while (touch.way.length > 1 && now - touch.way[1].at > TRAIL_SEC) touch.way.shift()
  }
  for (const one of state.left) one.gone += dt
  state.left = state.left.filter((one) => one.gone < 3).slice(-FINGERS)
  // The keys come along only when a finger nears the edge.
  if (pressed) {
    const span = Math.max(SPAN, high - low + 2 * ROOM)
    const reach = span / 2 - ROOM
    const middle = clamp(state.middle, high - reach, low + reach)
    const ease = state.rest > 0.9 ? 1 : 1 - Math.exp(-dt / 0.12)
    state.middle += (middle - state.middle) * ease
    state.span += (span - state.span) * ease
  }
  state.still = pressed || state.touches.some((touch) => touch.sounds) ? 0 : state.still + dt
  state.rest = follow(state.rest, state.still > 0.8 || !frame.signal ? 1 : 0, dt, 0.7, 0.08)
}
