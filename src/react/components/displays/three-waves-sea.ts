// What is drawn in the display of Three Waves: where everything stands, how it
// follows the note from frame to frame, the sun, and the waves in front of it.

import { clamp, dice, dot, follow, type Box } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import {
  threeCorner,
  threeFilter,
  threeRatio,
  threeShape,
  threeShare,
  type ThreeSettings,
} from './three-waves-law'

type Size = Pick<DisplayView, 'width' | 'height'>

/** The scale the sun rises on. */
export const LOW_HZ = 30
export const HIGH_HZ = 14000
/** How high the middle of each oscillator stands, as a share of the sea: the first is in front, the third far out. */
const DEEP = [0.32, 0.56, 0.82] as const
/** Points of a wave for each pixel, and how many of them it runs before it is seen, so that a ripple is there from the left edge on. */
const FINE = 2
const RUN_IN = 240
/** How fast the whole sea goes by while a note is held, turns a second. */
const FLOW = 0.1

export interface ThreeState extends HeardLevel {
  /** Where each oscillator is in its turn at the middle of the picture. */
  turns: [number, number, number]
  /** The pitch of the last note, its light and where its sun is. */
  hz: number
  light: number
  heat: number
  corner: number
  waves: Float32Array[]
}

export interface ThreeLayout {
  stage: Box
  sea: Box
  foot: Box
}

export function threeLayout(size: Size): ThreeLayout {
  const stage: Box = { x: 4, y: 4, w: size.width - 8, h: size.height - 13 }
  const top = stage.y + 0.42 * stage.h
  return {
    stage,
    sea: { x: 1, y: top, w: size.width - 2, h: stage.y + stage.h - top },
    foot: { x: 4, y: size.height - 8, w: size.width - 8, h: 4 },
  }
}

const octaves = Math.log2(HIGH_HZ / LOW_HZ)
/** Where the sun stands with the filter at `hz`. */
export function threeSunY(hz: number, stage: Box): number {
  const share = clamp(Math.log2(Math.max(hz, 1) / LOW_HZ) / octaves, 0, 1)
  return stage.y + 14 + (1 - share) * (stage.h - 27)
}
export const octavePx = (stage: Box): number => (stage.h - 27) / octaves
export const threeSunX = (resonance: number, stage: Box): number =>
  stage.x + (0.3 + 0.55 * clamp(resonance, 0, 1)) * stage.w

/** How many turns of the first oscillator the picture is wide: more for a higher key. */
export const threeTurns = (hz: number): number => 2.3 * clamp(hz / 147, 0.05, 80) ** 0.3

/** One wave as it is drawn: how far it is off its middle at each half pixel, the first oscillator's one level being 1. */
export function threeTrace(
  into: Float32Array,
  n: 0 | 1 | 2,
  set: ThreeSettings,
  turns: readonly [number, number, number],
  /** Turns of the first oscillator a pixel, and turns of the cutoff. */
  key: number,
  corner: number,
): void {
  const ratios = [1, threeRatio(set.tune2), threeRatio(set.tune3)]
  const waves = [set.wave1, set.wave2, set.wave3]
  const step = (key * ratios[n]) / FINE
  const bends = n < 2 && set.third < 0.5 && set.modTo !== 1 ? 3 * set.modDepth ** 2 : 0
  const middle = RUN_IN + (into.length - RUN_IN) / 2
  // The third bends the others as they go, and the middle of what it does is taken out again.
  let mean = 1
  const bent = new Float64Array(bends > 0 ? into.length : 0)
  if (bends > 0) {
    mean = 0
    for (let i = 0; i < into.length; i += 1) {
      bent[i] =
        2 ** (bends * threeShape(2, set.wave3, turns[2] + ((i - middle) * key * ratios[2]) / FINE))
      mean += bent[i] / into.length
    }
  }
  let at = turns[n] - middle * step
  for (let i = 0; i < into.length; i += 1) {
    into[i] = threeShape(n, waves[n], at)
    at += bends > 0 ? (step * bent[i]) / mean : step
  }
  threeFilter(into, corner / FINE, set.resonance)
}

/** Follows the note from frame to frame; at rest everything stands. */
export function followThree(frame: DisplayFrame<ThreeState>, set: ThreeSettings): void {
  const { state, dt } = frame
  const live = frame.powered && frame.signal !== null
  const loud = live ? frame.meter('loudness') : 0
  const newest = frame.notes.at(-1)
  const pitch = live ? frame.meter('pitch') : 0
  if (pitch > 1) state.hz = pitch
  else if (newest) state.hz = newest.frequency
  state.light = follow(state.light, clamp(loud, 0, 1), dt, 0.012, 0.09)
  state.heat = follow(state.heat, live ? clamp(frame.meter('growl'), 0, 4) : 0, dt, 0.03, 0.2)
  const meant =
    live && frame.meter('corner') > 1 ? frame.meter('corner') : threeCorner(set, state.hz, 0)
  const slow = set.third > 0.5 && set.modTo !== 0 ? 3.2 * set.modDepth * frame.meter('third') : 0
  const to = Math.log2(meant) + (live ? clamp(slow, -8, 8) : 0)
  state.corner = dt > 0 ? follow(state.corner, to, dt, 0.015, 0.03) : to
  if (!live || !(dt > 0) || !(loud > 0)) return
  const flow = FLOW * dt
  state.turns[0] += flow
  state.turns[1] += flow * threeRatio(set.tune2) + clamp(frame.meter('apart2'), -60, 60) * dt
  state.turns[2] +=
    set.third > 0.5
      ? 5.2 * 2 ** (set.tune3 / 6) * dt
      : flow * threeRatio(set.tune3) + clamp(frame.meter('apart3'), -60, 60) * dt
}

/** A round light that has gone at its rim. */
export function glow(
  frame: DisplayFrame<ThreeState>,
  x: number,
  y: number,
  wide: number,
  alpha: number,
): void {
  const { ctx, colours } = frame
  const light = ctx.createRadialGradient(x, y, 0, x, y, wide)
  light.addColorStop(0, colours.accent)
  light.addColorStop(1, 'transparent')
  ctx.globalAlpha = alpha
  ctx.fillStyle = light
  ctx.fillRect(0, 0, frame.width, frame.height)
  ctx.globalAlpha = 1
}

export function drawSun(
  frame: DisplayFrame<ThreeState>,
  at: ThreeLayout,
  set: ThreeSettings,
): void {
  const { ctx, colours, state } = frame
  const { x, y, lit } = sunOf(state, at, set)
  const sings = clamp((set.resonance - 0.72) * 6, 0, 1)
  glow(frame, x, y, 22 + 60 * set.resonance, lit * (0.3 + 0.55 * set.resonance))
  const size = 11 - 3 * sings
  if (set.modTo !== 0 && set.modDepth > 0) {
    // As far as the third oscillator moves the filter, the sun is a pillar of light.
    const reach = 3.2 * set.modDepth * octavePx(at.stage)
    ctx.globalAlpha = 0.4 * lit
    ctx.fillStyle = colours.accent
    ctx.beginPath()
    ctx.ellipse(x, y, 3.5, reach + 2, 0, 0, Math.PI * 2)
    ctx.fill()
    ctx.globalAlpha = 1
  }
  const disc = ctx.createRadialGradient(x, y + size * 0.2, size * 0.1, x, y, size)
  disc.addColorStop(0, colours.ink)
  disc.addColorStop(1, colours.accent)
  dot(ctx, x, y, size, colours.plate)
  ctx.beginPath()
  ctx.arc(x, y, size, 0, Math.PI * 2)
  ctx.globalAlpha = lit
  ctx.fillStyle = disc
  ctx.fill()
  ctx.globalAlpha = 1
}

export function sunOf(
  state: ThreeState,
  at: ThreeLayout,
  set: ThreeSettings,
): { x: number; y: number; lit: number } {
  return {
    x: threeSunX(set.resonance, at.stage),
    y: threeSunY(2 ** state.corner, at.stage),
    lit: 0.6 + 0.4 * Math.sqrt(state.light),
  }
}

export function drawWave(
  frame: DisplayFrame<ThreeState>,
  at: ThreeLayout,
  set: ThreeSettings,
  n: 0 | 1 | 2,
): void {
  const { ctx, colours, state } = frame
  const { sea } = at
  const slow = n === 2 && set.third > 0.5
  const share = slow ? 0 : n === 0 ? 1 : threeShare(n === 1 ? set.level2 : set.level3)
  if (share < 0.004 && !(n === 2 && set.modDepth > 0)) return
  const count = RUN_IN + Math.ceil(sea.w) * FINE + 1
  if (state.waves[n]?.length !== count) state.waves[n] = new Float32Array(count)
  const wave = state.waves[n]
  const key = threeTurns(state.hz) / 196
  threeTrace(wave, n, set, state.turns, key, (key * 2 ** state.corner) / state.hz)
  const middle = sea.y + (1 - DEEP[n]) * sea.h
  const size = share < 0.004 ? 0.3 : Math.sqrt(Math.min(share, 2))
  const high = (sea.h / 52) * 14 * size * (0.4 + 0.6 * state.light ** 0.6)
  const thick = 4 + 10 * set.push * (0.5 + 0.5 * Math.min(state.heat, 1.5))
  const colour = n === 0 ? colours.ink : colours.accent
  const strong = [1, 0.95, 0.62][n] * (0.4 + 0.6 * Math.sqrt(state.light))
  const last = count - RUN_IN - 1
  // A wave that rings high leans over rather than leaving the picture.
  const y = (i: number): number => middle - high * 1.3 * Math.tanh(wave[RUN_IN + i] / 1.3)
  const along = (down: number, back = false): void => {
    for (let k = 0; k <= last; k += 1) {
      const i = back ? last - k : k
      ctx.lineTo(sea.x + i / FINE, y(i) + down)
    }
  }
  if (share >= 0.004) {
    // Its body dims what lies behind it, and has its own light under the crest.
    ctx.beginPath()
    ctx.moveTo(sea.x, frame.height - 1)
    along(0)
    ctx.lineTo(sea.x + sea.w, frame.height - 1)
    ctx.closePath()
    ctx.globalAlpha = 0.45
    ctx.fillStyle = colours.plate
    ctx.fill()
    const body = ctx.createLinearGradient(0, middle - high, 0, middle + 26)
    body.addColorStop(0, colour)
    body.addColorStop(1, 'transparent')
    ctx.globalAlpha = 0.34 * strong
    ctx.fillStyle = body
    ctx.fill()
    ctx.beginPath()
    ctx.moveTo(sea.x, y(0))
    along(0)
    along(thick, true)
    ctx.closePath()
    const band = ctx.createLinearGradient(0, middle - high, 0, middle + high + thick)
    band.addColorStop(0, colour)
    band.addColorStop(1, colours.accent)
    ctx.globalCompositeOperation = 'lighter'
    ctx.globalAlpha = 0.6 * strong
    ctx.fillStyle = band
    ctx.fill()
    ctx.globalCompositeOperation = 'source-over'
  }
  ctx.beginPath()
  ctx.moveTo(sea.x, y(0))
  along(0)
  ctx.globalAlpha = share < 0.004 ? 0.5 * strong : strong
  ctx.strokeStyle = colour
  ctx.lineWidth = share < 0.004 ? 1 : 1.5
  ctx.lineJoin = 'round'
  ctx.stroke()
  ctx.globalAlpha = 1
}

export function drawSpray(
  frame: DisplayFrame<ThreeState>,
  at: ThreeLayout,
  set: ThreeSettings,
): void {
  const { sea } = at
  const wave = frame.state.waves[0]
  if (!(set.noise > 0) || !wave) return
  const beat = frame.state.light > 0 ? Math.floor(frame.now * 10) : 0
  for (let i = 0; i < 90 * set.noise; i += 1) {
    const x = dice(i, beat % 997)
    const up = dice(i, 1000 + (beat % 997)) ** 2
    const y = sea.y + (1 - DEEP[0]) * sea.h - 15 * wave[RUN_IN + Math.floor(x * sea.w) * FINE]
    dot(frame.ctx, sea.x + x * sea.w, y - 26 * up, 0.6, frame.colours.ink, {
      alpha: 0.9 - 0.6 * up,
    })
  }
}
