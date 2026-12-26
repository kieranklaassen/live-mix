// The two gates of Two Gates, drawn as two eyes: a black leaf each, whose lids
// a stroke throws open on yellow light and which close as softly as the light
// goes. In the opening is the wave the gate lets through, and inside it, fainter
// and simpler, the waves it will let through as it closes.

import { clamp, follow, lerp, trace, type Point } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import {
  OWN_KEY,
  SLOW,
  bendIndex,
  cellsAwake,
  driveOf,
  foldThatWakes,
  gateWave,
  type GateVoice,
  type GatesSettings,
} from './two-gates-law'

/** One eye: its middle, half its width, and half the height it opens to. */
export interface Eye {
  x: number
  y: number
  w: number
  h: number
}

/** What the picture keeps of one oscillator from frame to frame. */
export interface GateNow {
  light: number
  folds: number
  hz: number
  /** How large the eye is: how loud its oscillator stands beside the other. */
  size: number
  /** How far it lies above its middle place, in octaves of the other. */
  rise: number
  phase: number
}

/** How far under full light a gate is all but shut, in dB. */
const DARK_DB = 48
/** The loudness a gate lets through as the opening of its lids. */
export const lidsOf = (passes: number): number =>
  passes > 1e-6 ? clamp(1 + (20 * Math.log10(passes)) / DARK_DB, 0, 1) : 0

/** The fold a stroke of middle touch has when its lamp is at `voltage`. */
export const strokeFolds = (set: GatesSettings, voltage: number, o: number): number =>
  clamp((set.fold + set.foldMotion * voltage) * (o === 0 ? 1 : 0.75), 0, 1)

/** The pitch of the second against the first, in semitones, under one key. */
export const tunedApart = (set: GatesSettings, hz: number): number =>
  set.second < 2 ? set.tune2 : set.second === 2 ? 12 * Math.log2(261.6256 / hz) + set.tune2 : -24

/** How often a slow second goes round in a second. */
export const slowHz = (set: GatesSettings): number => 2 * Math.pow(2, set.tune2 / 8)

/** The wave in one gate, as the core has it now. */
export function voiceOf(
  set: GatesSettings,
  now: readonly [GateNow, GateNow],
  o: number,
  apart: number,
): GateVoice {
  const one = now[o]
  const other = now[1 - o]
  const slow = set.second === SLOW
  const between = set.second === OWN_KEY ? lerp(1, 0.15, apart) : 1
  const first = o === 0
  const index = slow ? 0 : first ? bendIndex(set.bend, one.hz, other.hz) : 1.6 * set.back
  return {
    hz: one.hz,
    otherHz: other.hz,
    folds: slow && !first ? 0 : one.folds,
    share: slow && !first ? 0 : set.shape * (first ? 1 : lerp(0.5, 1, apart)),
    wave: set.wave,
    index: between * index,
    ring: first ? set.ring : 0,
    slow: slow && first ? 0.5 * Math.pow(set.bend, 1.5) : 0,
    light: one.light,
    gate: set.gate,
    phase: one.phase,
    otherPhase: other.phase,
  }
}

/** The leaf between two lids, `up` over and `down` under the line from corner to corner. */
export function leaf(ctx: CanvasRenderingContext2D, eye: Eye, up: number, down = up): void {
  ctx.beginPath()
  ctx.moveTo(eye.x - eye.w, eye.y)
  // The top of such a curve is half as high as the point that pulls it.
  ctx.quadraticCurveTo(eye.x, eye.y - 2 * up, eye.x + eye.w, eye.y)
  ctx.quadraticCurveTo(eye.x, eye.y + 2 * down, eye.x - eye.w, eye.y)
  ctx.closePath()
}
/** How high a lid is over the line from corner to corner, at -1..1 across, for 1 at the middle. */
export const lidAt = (u: number): number => Math.max(0, 1 - u * u)

/** How many cycles of a note an eye shows: more for a high one, as in one stretch of time. */
export const cyclesOf = (hz: number, w: number): number =>
  clamp(1.2 * Math.sqrt(hz / 147) * (w / 42), 1, 4)

/** The light in the waves drawn inside the one that sounds: what it falls to. */
const LATER = [1, 0.62, 0.38, 0.23, 0.14, 0.085, 0.05]

/** How much of the leaf the lids can uncover: a rim of them always stands. */
const UNCOVERS = 0.93

/** A wave as an eye shows it: its points, and how far the lids stand open for it. */
export interface Shown {
  wave: Float32Array
  peak: number
  open: number
}

/** The wave in the gate now, and after it the ones it will be as the light goes. */
export function wavesOf(
  eye: Eye,
  voice: GateVoice,
  motion: number,
  shares: readonly number[] = LATER,
): Shown[] {
  const cycles = cyclesOf(voice.hz, eye.w)
  const lamp = Math.sqrt(voice.light)
  return shares.map((share) => {
    const light = voice.light * share
    const folds = clamp(voice.folds - motion * (lamp - Math.sqrt(light)), 0, 1)
    const { wave, peak, passes } = gateWave({ ...voice, light, folds }, cycles)
    return { wave, peak, open: lidsOf(passes) }
  })
}

function drawWaves(
  ctx: CanvasRenderingContext2D,
  eye: Eye,
  waves: readonly Shown[],
  folds: number,
  colour: string,
  strength: number,
): void {
  for (let k = waves.length - 1; k >= 0; k--) {
    const { wave, peak, open } = waves[k]
    const height = 0.95 * UNCOVERS * eye.h * open
    if (!(peak > 0) || height < 0.6) continue
    const points: Point[] = []
    for (let i = 0; i < wave.length; i++) {
      const u = (2 * i) / (wave.length - 1) - 1
      points.push([eye.x + u * eye.w, eye.y - (wave[i] / peak) * height * lidAt(u)])
    }
    trace(ctx, points, {
      colour,
      width: k === 0 ? lerp(1.9, 1.2, folds) : 0.7,
      alpha: strength * (k === 0 ? 1 : lerp(0.6, 0.3, folds) - 0.03 * k),
    })
  }
}

/** The six cells of a folder, as six rays over the lid: each grows as its cell wakes. */
export function rayPlace(eye: Eye, u: number, away: number): readonly [number, number] {
  // Square to the lid: its slope at u is 2u·h/w.
  const slope = (2 * u * eye.h) / eye.w
  const long = Math.hypot(1, slope)
  return [eye.x + u * eye.w + (away * slope) / long, eye.y - eye.h * lidAt(u) - away / long]
}
/** How far across the lid a fold of 0..1 stands. */
export const RAYS_WIDE = 0.68
export const foldAcross = (fold: number): number => (2 * fold - 1) * RAYS_WIDE
export const RAY_AT = [0, 1, 2, 3, 4, 5].map((cell) => foldAcross(foldThatWakes(cell)))
/** How far from the lid the rays begin. */
export const RAY_FROM = 4.6

function drawRays(frame: DisplayFrame<unknown>, eye: Eye, folds: number, flip: boolean): void {
  const awake = cellsAwake(driveOf(folds))
  awake.forEach((much, cell) => {
    const u = (flip ? -1 : 1) * RAY_AT[cell]
    trace(frame.ctx, [rayPlace(eye, u, RAY_FROM), rayPlace(eye, u, RAY_FROM + 0.3 + 4.9 * much)], {
      colour: frame.colours.ink,
      width: 1.6,
      alpha: 0.55 + 0.45 * much,
    })
  })
}

/** An eye with its lids as far open as its gate lets the wave through; `dream` is how much of the next wave a shut one shows. */
export function drawEye(
  frame: DisplayFrame<unknown>,
  eye: Eye,
  voice: GateVoice,
  motion: number,
  o: number,
  dream: number,
): void {
  const { ctx, colours } = frame
  leaf(ctx, eye, eye.h)
  ctx.globalAlpha = 1
  ctx.fillStyle = colours.ink
  ctx.fill()
  drawRays(frame, eye, voice.folds, o === 1)
  const [now] = wavesOf(eye, voice, motion, LATER.slice(0, 1))
  const { open } = now
  // Where the lids meet.
  const line = { colour: colours.plate, width: 1, alpha: 0.7 * (1 - dream) }
  trace(ctx, [[eye.x - eye.w, eye.y], [eye.x + eye.w, eye.y]], line) // prettier-ignore
  // Behind closed lids is the wave the next stroke will show.
  if (dream > 0.01)
    drawWaves(
      ctx,
      eye,
      wavesOf(eye, { ...voice, light: 0.8 }, motion),
      voice.folds,
      colours.plate,
      dream,
    )
  if (open > 0.01) {
    leaf(ctx, eye, UNCOVERS * eye.h * open)
    ctx.fillStyle = colours.plate
    ctx.fill()
    // Bright as it opens, and near the plate's own colour as it shuts: light as an eye sees it, by its logarithm.
    ctx.globalAlpha = clamp(0.1 + 1.2 * open, 0, 1)
    ctx.fillStyle = colours.accent
    ctx.fill()
    ctx.globalAlpha = 1
    const waves = [now, ...wavesOf(eye, voice, motion, LATER.slice(1))]
    drawWaves(ctx, eye, waves, voice.folds, colours.ink, 1)
  }
}

/** A reading brought into the range a gate has, and on its way there: up at once, down a little after. */
export function followGate(now: GateNow, reads: Partial<GateNow>, dt: number): void {
  const at = (value: number | undefined, or: number): number =>
    value !== undefined && Number.isFinite(value) ? value : or
  now.light = follow(now.light, clamp(at(reads.light, 0), 0, 1), dt, 0.012, 0.04)
  now.folds = follow(now.folds, clamp(at(reads.folds, 0), 0, 1), dt, 0.03, 0.05)
  now.size = follow(now.size, clamp(at(reads.size, 1), 0, 1), dt, 0.07, 0.12)
  now.rise = follow(now.rise, clamp(at(reads.rise, 0), -2, 2), dt, 0.05, 0.05)
  now.hz = clamp(at(reads.hz, now.hz), 8, 12000)
}
