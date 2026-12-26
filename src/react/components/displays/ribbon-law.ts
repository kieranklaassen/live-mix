// What the display of Ribbon works out: where a place on the ribbon and a
// moment of the past lie in the window, how far the pedal's foot has gone, and
// the stroke the hand would draw at these settings, which the window shows
// while nobody plays.
//
// The arithmetic is the device's own (`cpp/devices/ribbon/ribbon_hand.h` and
// `ribbon.h`; the names in back quotes are theirs), with the hand of stone that
// `hand` at none has: every slide, turn and swell in its middle size.

import { clamp, type Box } from '../display-kit'
import { type DisplayView } from '../plate-display'

/** Places are octaves over 1 Hz, as the device counts them. */
export const placeOf = (hz: number): number => Math.log2(Math.max(hz, 1))
const smooth = (t: number): number => t * t * (3 - 2 * t)
/** `Reach`: how much of its way an arm has done after a share of its time. */
export const leastJerk = (u: number): number => {
  const t = clamp(u, 0, 1)
  return t * t * t * (10 + t * (6 * t - 15))
}

// --- The knobs -------------------------------------------------------------------

export const RIBBON_PARAMS = [
  'glide',
  'settle',
  'vibrato',
  'vibratoRate',
  'swell',
  'second',
  'secondLevel',
  'pedal',
  'pedalFoot',
  'pedalMove',
  'footTime',
  'pedalMix',
  'strings',
] as const
export type RibbonSettings = Record<(typeof RIBBON_PARAMS)[number], number>
export const ribbonSettings = (value: (name: string) => number): RibbonSettings =>
  Object.fromEntries(RIBBON_PARAMS.map((name) => [name, value(name)])) as RibbonSettings

const FIFTH = 0.5849625007211562
/** `kOctaves`: where the pedal goes with the foot all the way down. */
export const RIBBON_PEDALS = [1, 2, FIFTH, -2 / 12, -5 / 12, -1, -3] as const
/** `aim_second`: where the second oscillator stands; the last two are elsewhere. */
export const RIBBON_SECONDS = [0, -1, FIFTH, 0, 0] as const
export const RIBBON_TWO_FINGERS = 4
/** `ratio`: octaves the pedal shifts by with the foot at `foot`. */
export const pedalOctaves = (set: RibbonSettings, foot: number): number =>
  (RIBBON_PEDALS[Math.round(set.pedal)] ?? 1) * foot * set.pedalFoot
/** `equal_power`: how much of the ribbon itself is heard, and how much of the pedal. */
export const pedalShares = (mix: number): [dry: number, wet: number] => [
  Math.cos((mix * Math.PI) / 2),
  Math.sin((mix * Math.PI) / 2),
]

// --- The window ------------------------------------------------------------------

/** The stretch of the ribbon that is in view. */
export interface RibbonLayout {
  /** Where the past is drawn, its foot at the ribbon. */
  field: Box
  /** The ribbon, at rest. */
  band: Box
  /** The baseline of the names of the octaves. */
  names: number
  foot: Box
  /** Octaves across the ribbon. */
  span: number
}

export function ribbonLayout({ width, height }: Pick<DisplayView, 'width' | 'height'>) {
  const foot: Box = { x: 4, y: height - 7, w: width - 8, h: 3 }
  const band: Box = { x: 9, y: foot.y - 23, w: width - 18, h: 8 }
  const field: Box = { x: band.x, y: 6, w: band.w, h: Math.max(8, band.y - 6) }
  return { field, band, names: foot.y - 2.5, foot, span: clamp(band.w / 45, 3, 6) }
}

/** Where a place lies across the ribbon, when `middle` is in its middle. */
export const ribbonX = (place: number, middle: number, at: RibbonLayout): number =>
  at.band.x + at.band.w * (0.5 + (place - middle) / at.span)

/** The window shows this many seconds of the past. */
export const RIBBON_PAST = 8
const NEAR = 1.6
/**
 * How high over the ribbon a moment lies that is `age` seconds gone: the last
 * second takes nearly half of the height, and what is older draws together,
 * as a road does that runs away from the eye.
 */
export const ribbonRise = (age: number, height: number): number =>
  (height * (1 + NEAR / RIBBON_PAST) * age) / (age + NEAR)
export const ribbonAge = (rise: number, height: number): number => {
  const share = clamp(rise / (height * (1 + NEAR / RIBBON_PAST)), 0, 0.999)
  return (NEAR * share) / (1 - share)
}

const LENS = 5
const LENS_CENTS = 50
/**
 * A hand moves by cents where it stands and by octaves where it goes. So a
 * glass lies over the note it is on: a few cents beside it are drawn six times
 * as wide, a semitone twice, and a slide as it is. It never turns back.
 */
export const throughGlass = (cents: number): number =>
  cents * (1 + LENS / (1 + (cents / LENS_CENTS) ** 2))

// --- The stroke at rest ----------------------------------------------------------

export interface RibbonMoment {
  /** Seconds from the start of the slide. */
  at: number
  /** Cents from the note it goes to, with the roll. */
  cents: number
  /** The other hand's pressure, and the foot, 0..1. */
  pressure: number
  foot: number
}

const TOUCH = 0.75
/** `reach_seconds`: how long the arm takes for so many octaves. */
export const slideSeconds = (octaves: number, glide: number): number =>
  glide * Math.pow(Math.abs(octaves), Math.abs(octaves) < 1 ? 0.62 : 0.48)

/** `slide` and `advance` of `Finger`: cents from its note, `t` seconds after it left one `octaves` under it. */
function armCents(set: RibbonSettings, octaves: number, t: number): number {
  const seconds = Math.max(0.009, slideSeconds(octaves, set.glide))
  const error = (1 - set.settle) * (4 + 34 * Math.sqrt(Math.min(1, octaves)))
  if (t < seconds) return -1200 * octaves + (1200 * octaves + error) * leastJerk(t / seconds)
  const kept = 1 - smooth(clamp(set.settle * 4, 0, 1))
  const wait = 0.17 - 0.13 * set.settle
  const home = leastJerk((t - seconds - wait) / (0.62 - 0.5 * set.settle))
  return error * (1 - (1 - kept) * home)
}

/** `tread`: where the foot is, `t` seconds after a note began. */
function footAt(set: RibbonSettings, t: number): number {
  const time = set.footTime
  const gone = (t - 0.03) / time
  switch (Math.round(set.pedalMove)) {
    case 1:
      return leastJerk(gone)
    case 2:
      return 1 - leastJerk(gone)
    case 3: {
      const turn = (((t / time) % 2) + 2) % 2
      return turn < 1 ? leastJerk(turn) : leastJerk(2 - turn)
    }
    default:
      return 1
  }
}

/**
 * The hand at these settings: a note pressed `before` seconds ahead, a slide
 * of so many octaves up to the next, and `after` seconds on it, in steps.
 */
export function ribbonStroke(
  set: RibbonSettings,
  octaves: number,
  before: number,
  after: number,
  step = 1 / 60,
): RibbonMoment[] {
  const out: RibbonMoment[] = []
  const landed = Math.max(0.009, slideSeconds(octaves, set.glide))
  const rise = set.swell * (1.45 - 0.65 * TOUCH)
  let phase = 0
  for (let n = 0; n <= Math.round((before + after) / step); n++) {
    const at = n * step - before
    // `Restlessness`: first a little, then, if the note goes on, all of it.
    const rest = at - landed
    const first = smooth(clamp((rest - 0.24) / 0.7, 0, 1))
    const depth = 0.55 * first + 0.45 * smooth(clamp((rest - 0.7) / 1.5, 0, 1))
    if (depth > 0) phase += set.vibratoRate * (0.84 + 0.16 * depth) * step
    const turn = Math.sin(2 * Math.PI * phase)
    const roll = set.vibrato * depth * (turn + 0.1 * (1 - 2 * turn * turn))
    // `ExpressionKey`: three equal lags.
    const x = (5.32 * (at + before)) / rise
    // `start_foot`: back where it begins 30 ms into a note, but for a foot that rocks on.
    const back = at < 0 || Math.round(set.pedalMove) === 3 ? 0 : leastJerk(at / 0.03)
    const foot = (1 - back) * footAt(set, at + before) + back * footAt(set, at)
    out.push({
      at,
      cents: armCents(set, octaves, Math.max(0, at)) + roll,
      pressure: (0.28 + 0.72 * TOUCH) * (1 - Math.exp(-x) * (1 + x + (x * x) / 2)),
      foot,
    })
  }
  return out
}
