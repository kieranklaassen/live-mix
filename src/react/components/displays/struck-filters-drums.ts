// The drums of the Struck Filters display: how large one is and where it stands,
// which of them the floor holds, and how one is drawn.

import { INK, clamp, dot, rule, trace, type Box, type Point } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import {
  STRUCK_AS_KIT,
  STRUCK_BY_HAND,
  STRUCK_PARTS,
  ratioOf,
  struckDrum,
  struckOrbit,
  struckRest,
  struckShare,
  struckTime,
  type OrbitPoint,
  type StruckDrum,
  type StruckSettings,
} from './struck-filters-law'

/** The floor, in Hz: from the lowest a drum has to over the highest of a kit. */
const FLOOR_LOW = 26
const FLOOR_HIGH = 2000
const DRUMS = 8
/** So many drums stay standing once they are silent. */
const STANDING = 5
/** A chord that stands there before anything is played: D3 A3 F4 C5 E5. */
const FIRST_KEYS = [146.8324, 220, 349.2282, 523.2511, 659.2551]

export interface StruckLayout {
  /** Where the drums stand: its foot is the floor. */
  stage: Box
  /** The row's steps; null while the hand strikes. */
  steps: Box | null
  foot: Box
  /** The radius of the largest drum, and how high all of them stand over the floor. */
  most: number
  leg: number
}

export function struckLayout(
  size: Pick<DisplayView, 'width' | 'height'>,
  play: number,
): StruckLayout {
  const box: Box = { x: 4, y: 4, w: size.width - 8, h: size.height - 8 }
  const foot: Box = { x: box.x, y: box.y + box.h - 4, w: box.w, h: 4 }
  const steps = play === STRUCK_BY_HAND ? null : { x: box.x, y: foot.y - 22, w: box.w, h: 19 }
  const floor = (steps ? steps.y - 2 : foot.y - 4) - 10
  const stage: Box = { x: box.x, y: box.y, w: box.w, h: floor - box.y }
  const leg = steps ? 7 : 13
  return { stage, steps, foot, leg, most: Math.min((stage.h - leg - 11) / 2, 0.11 * box.w) }
}

const octaves = Math.log2(FLOOR_HIGH / FLOOR_LOW)
/** Where a pitch stands on the floor. */
export function struckX(hz: number, stage: Box): number {
  const share = Math.log2(Math.max(hz, 1) / FLOOR_LOW) / octaves
  return stage.x + 8 + clamp(share, 0, 1) * (stage.w - 16)
}
export const semitonePx = (stage: Box): number => (stage.w - 16) / (12 * octaves)
/** How large a drum is: a skin an octave higher is an eighth smaller across. */
export const struckRadius = (hz: number, most: number): number =>
  most * Math.min(1, Math.pow(60 / hz, 0.2))

/** Where drums of these pitches, low to high, stand: each over its pitch, or beside the next where they would touch. */
export function placeDrums(
  pitches: readonly number[],
  stage: Box,
  most: number,
): { x: number; radius: number }[] {
  const gap = 2
  const across = pitches.reduce((sum, hz) => sum + 2 * struckRadius(hz, most), 0)
  const fits = Math.min(1, (stage.w - 2 - gap * (pitches.length - 1)) / Math.max(across, 1))
  const drums = pitches.map((hz) => ({
    x: struckX(hz, stage),
    radius: fits * struckRadius(hz, most),
  }))
  // Neighbours that touch push each other off by halves, then the ends of the floor hold them.
  for (let pass = 0; pass < 60; pass++)
    for (let i = 1; i < drums.length; i++) {
      const [low, high] = [drums[i - 1], drums[i]]
      const near = (low.radius + high.radius + gap - (high.x - low.x)) / 2
      if (near <= 0) continue
      low.x -= near
      high.x += near
    }
  let edge = stage.x + 1 - gap
  for (const drum of drums) {
    drum.x = Math.max(drum.x, edge + gap + drum.radius)
    edge = drum.x + drum.radius
  }
  edge = stage.x + stage.w - 1 + gap
  for (const drum of [...drums].reverse()) {
    drum.x = Math.min(drum.x, edge - gap - drum.radius)
    edge = drum.x - drum.radius
  }
  return drums
}

/** A drum on the floor: sounding, or left standing with the figure of its last stroke. */
interface Standing {
  /** Where it would rest with Tune at none, Hz: a silent drum still goes with Tune. */
  base: number
  /** Its place in a kit. */
  part: number
  hz: number
  /** Which of the device's eight it is; -1 while it is silent. */
  slot: number
  swing: number
  /** Semitones off its pitch now. */
  off: number
  /** When it was struck last. */
  at: number
  /** Where it stands, once it was drawn. */
  x: number | null
  orbit: { of: string; points: readonly OrbitPoint[] } | null
}

export interface StruckState extends HeardLevel {
  standing: Standing[]
  kit: boolean | null
  said: { words: string; at: number }
}

const stand = (base: number, part: number): Standing => ({
  base,
  part,
  hz: base,
  slot: -1,
  swing: 0,
  off: 0,
  at: -100,
  x: null,
  orbit: null,
})

/** Brings the drums on the floor to what the device reports of its eight. */
export function followDrums(frame: DisplayFrame<StruckState>, set: StruckSettings): void {
  const { state, now, powered } = frame
  const kit = set.play === STRUCK_AS_KIT
  const tuned = ratioOf(set.tune)
  if (state.kit !== kit) {
    state.kit = kit
    state.standing = FIRST_KEYS.map((key, i) =>
      stand(struckRest(set, key, kit ? i : 0) / tuned, kit ? i : 0),
    )
  }
  const reported = (slot: number): number => (powered ? frame.meter(`rest${slot + 1}`) : 0)
  for (const one of state.standing) {
    if (one.slot >= 0 && !(reported(one.slot) >= 20)) one.slot = -1
    if (one.slot >= 0) continue
    one.swing = one.off = 0
    one.hz = Math.max(FLOOR_LOW, one.base * tuned)
  }
  for (let slot = 0; slot < DRUMS; slot++) {
    const hz = reported(slot)
    if (!(hz >= 20)) continue
    const near = (one: Standing, far: number): boolean => Math.abs(Math.log2(one.hz / hz)) < far
    let one =
      state.standing.find((each) => each.slot === slot && near(each, 0.1)) ??
      state.standing.find((each) => each.slot < 0 && near(each, 0.04))
    if (!one) {
      for (const each of state.standing) if (each.slot === slot) each.slot = -1
      state.standing.push((one = stand(hz, 0)))
    }
    const swing = Math.max(0, frame.meter(`swing${slot + 1}`))
    if (one.slot !== slot || swing > 1.2 * one.swing + 0.02) one.at = now
    one.slot = slot
    one.hz = hz
    one.base = hz / tuned
    one.part = clamp(Math.round(frame.meter(`part${slot + 1}`)), 0, STRUCK_PARTS.length - 1)
    one.swing = swing
    one.off = clamp(frame.meter(`off${slot + 1}`), -72, 96)
  }
  // The ones that were struck longest ago are carried off.
  const silent = state.standing.filter((one) => one.slot < 0).sort((a, b) => a.at - b.at)
  const over = new Set(silent.slice(0, Math.max(0, state.standing.length - STANDING)))
  state.standing = state.standing.filter((one) => !over.has(one)).sort((a, b) => a.hz - b.hz)
}

/** The figure of a drum, worked out again only when something it is made of has moved. */
function orbitOf(one: Standing, drum: StruckDrum, set: StruckSettings, radius: number) {
  const most = radius / 1.45
  const made = Object.values(drum) as number[]
  const of = [...made, set.bendTime, set.noiseTime, most]
    .map((value) => value.toPrecision(3))
    .join()
  if (one.orbit?.of !== of)
    one.orbit = { of, points: struckOrbit(drum, most, set.bendTime, set.noiseTime) }
  return one.orbit.points
}

/** How long a beater takes to come away from its skin again, and the flash of a stroke to go. */
const LIFT_SEC = 0.16
const FLASH_SEC = 0.11
const GLIDE_SEC = 0.07

export function drawDrum(
  frame: DisplayFrame<StruckState>,
  at: StruckLayout,
  set: StruckSettings,
  one: Standing,
  place: { x: number; radius: number },
): void {
  const { ctx, colours, now, dt } = frame
  const { radius } = place
  // A drum glides to its new place when others come or go.
  const near = one.x === null || dt === 0 ? 1 : 1 - Math.exp(-dt / GLIDE_SEC)
  const x = (one.x = (one.x ?? place.x) + near * (place.x - (one.x ?? place.x)))
  const drum = struckDrum(set, one.hz, one.part)
  const floor = at.stage.y + at.stage.h
  const y = floor - at.leg - radius
  const since = Math.max(0, now - one.at)
  const flash = Math.exp(-since / FLASH_SEC)
  const sounds = one.slot >= 0
  // Its leg goes down to the pitch it has now, so a drum that bends slides its foot home.
  const pitch = struckX(one.hz * ratioOf(one.off), at.stage)
  const leg = { colour: colours.ink, alpha: sounds ? 1 : INK.text }
  rule(ctx, x, floor - at.leg, pitch, floor, leg)
  dot(ctx, pitch, floor, 1.3, colours.ink)
  // The skin is cut out of what stands behind it, and a stroke lights it.
  dot(ctx, x, y, radius, colours.plate)
  dot(ctx, x, y, radius, colours.ink, { alpha: 0.07 })
  if (flash > 0.03) dot(ctx, x, y, radius, colours.ink, { alpha: 0.6 * flash })

  const way = orbitOf(one, drum, set, radius)
  const inner = radius - 2.2
  const spot = ([, px, py]: OrbitPoint): Point => [x + px * inner, y + py * inner]
  const from = sounds ? struckTime(drum.ring, struckShare(one.swing)) : Infinity
  const cut = way.findIndex(([t]) => t >= from)
  const done = cut < 0 ? way.length - 1 : cut
  const width = 0.85 + 0.8 * set.grit
  const rest = !sounds || cut < 0
  trace(ctx, way.slice(0, done + 1).map(spot), {
    colour: colours.ink,
    width: width * 0.8,
    alpha: rest ? 0.62 : 0.4,
  })
  if (!rest) {
    trace(ctx, way.slice(done).map(spot), { colour: colours.ink, width })
    const [px, py] = spot(way[done])
    dot(ctx, px, py, 1.7, colours.accent)
  }
  // The rim, and where on it the filters are listened to: under, around or over their pitch.
  ctx.beginPath()
  ctx.arc(x, y, radius, 0, Math.PI * 2)
  ctx.globalAlpha = sounds ? 1 : INK.text
  ctx.strokeStyle = colours.ink
  ctx.lineWidth = 1
  ctx.stroke()
  ctx.globalAlpha = 1
  const ear = Math.PI / 2 - Math.PI * Math.pow(set.tap, 0.75)
  dot(ctx, x + radius * Math.cos(ear), y + radius * Math.sin(ear), 1.6, colours.ink)
  // The beater: a large soft felt or a small hard tip, down at the stroke and up again.
  const felt = 4.4 - 2.4 * drum.hit
  const lift = 5 * (1 - Math.exp(-since / LIFT_SEC))
  dot(ctx, x, y - radius - felt - 0.5 - lift, felt, colours.accent)
}
