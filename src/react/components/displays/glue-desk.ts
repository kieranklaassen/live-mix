// The display of Glue Desk: the equaliser's curve on a row of threads that one
// hand draws together.
//
// The thin line is the curve as the knobs set it, with a point on each band.
// The heavy line is where the desk has it now. From the heavy line a thread
// hangs at every pitch down to the foot. While nothing is held they hang
// straight and side by side. When the compressor holds, one hand takes them
// all: every thread leans towards the middle by the same share, as a needle
// leans, and the whole curve is drawn down with them. So one sees that the
// mix moves as one, how far, and how quickly the hand lets go.
//
// Each thread goes on over the heavy line as a tip, up to where a quiet sound
// comes through. The tips are what is held, in the field's own dB, and when the
// hand lets go the line rises to them: that is the detail that comes up. In
// the hand the threads grow thick by what a long passage has left there. A
// thin bundle opens at once, a solid one only slowly.
//
// The line under the threads is the opening of the hand as the knobs set it: so
// near a loud moment of a mix at home would draw them together. At rest the
// threads stand on it in the first ink. The arithmetic is in `glue-desk-law.ts`;
// what moves is what the device reports.

import {
  INK,
  clamp,
  clipped,
  dbText,
  fillBetween,
  follow,
  gainToDb,
  ground,
  handle,
  hzOfX,
  lerp,
  trace,
  type Box,
  type Point,
} from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { bandHandles, drawScale } from './desk-curve'
import { deskLayout, deskY, drawLamp, drawPlace, drawReading, stripHandle } from './desk-parts'
import { followRegions, regionsAtRest, regionsDb } from './desk-regions'
import {
  GLUE_HOME_DB,
  GLUE_REGIONS,
  glueCurveDb,
  glueEndShare,
  glueHoldDb,
  glueMadeDb,
  glueTurnDb,
} from './glue-desk-law'

// --- What can be dragged ---------------------------------------------------------

function glueHandles(view: DisplayView): readonly DisplayHandle[] {
  const band = (gain: string, name: string, share: number) => {
    const spec = view.spec(`${gain}At`)
    const moved = (hz: number): number => clamp(hz, spec?.min ?? 20, spec?.max ?? 20000)
    return {
      gain,
      name,
      share,
      hz: view.value(`${gain}At`),
      moved,
      move: (hz: number) => ({ [`${gain}At`]: moved(hz) }),
      places: [`${gain}At`],
    }
  }
  const ends = glueEndShare(view)
  const points = bandHandles(
    view,
    [
      band('low', 'Low', ends),
      band('lowMid', 'Low mid', 1),
      band('highMid', 'High mid', 1),
      band('high', 'High', ends),
    ],
    (hz, without) => glueCurveDb(view, hz, without),
  )
  return [
    ...points.map((point): DisplayHandle => {
      const width = `${point.key}Width`
      const spec = view.spec(width)
      if (!spec) return point
      return {
        ...point,
        // A turn of the wheel is a sixth of an octave's worth of width, wider upwards.
        wheel: (steps) => ({
          [width]: clamp(view.value(width) * 2 ** (steps / 6), spec.min, spec.max),
        }),
      }
    }),
    stripHandle(view),
  ]
}

// --- The threads --------------------------------------------------------------------

/** How far apart two threads hang, in pixels. */
const APART = 7
/** So many dB held lean the threads two thirds of the way to the hand. */
const LEANS_DB = 7
/** The points of a thread under the line. */
const BENDS = 10

interface GlueState {
  /** What is given back and what is held, compressor and fader together, in dB. */
  made: number
  hold: number
  /** The share of the hold that only a long wait lets go, 0..1. */
  kept: number
  bent: number
  level: number
  regions: number[]
  /** 0 at rest and 1 while there is sound. */
  awake: number
  /** How much of the sound is at each thread, 0..1. */
  parts: number[]
}

/** How far the threads lean for so many dB held: 0 straight, 1 all in one point. */
export const glueLean = (hold: number): number => 1 - Math.exp(-Math.max(0, hold) / LEANS_DB)

const threadCount = (field: Box): number => Math.max(3, Math.floor(field.w / APART))
const threadX = (index: number, field: Box): number =>
  field.x + ((index + 0.5) / threadCount(field)) * field.w

/** How much of what comes out lies at each thread. */
function soundAt(frame: DisplayFrame<GlueState>, field: Box): number[] {
  const bins = frame.powered ? frame.signal?.spectrum : null
  const binHz = frame.signal?.binHz ?? 0
  return Array.from({ length: threadCount(field) }, (_, index) => {
    if (!bins || binHz <= 0) return 0
    const half = field.w / threadCount(field) / 2
    const x = threadX(index, field)
    const first = clamp(Math.round(hzOfX(x - half, field) / binHz), 1, bins.length - 1)
    const last = clamp(Math.round(hzOfX(x + half, field) / binHz), first, bins.length - 1)
    let most = -120
    for (let bin = first; bin <= last; bin++) if (bins[bin] > most) most = bins[bin]
    return clamp((most + 84) / 54, 0, 1)
  })
}

interface Threads {
  hold: number
  kept: number
  colour: string
  alpha: number
}

/** All the threads: `line` in dB is where the curve is, `quiet` where a quiet sound comes through. */
function drawThreads(
  frame: DisplayFrame<GlueState>,
  field: Box,
  line: (hz: number) => number,
  quiet: (hz: number) => number,
  { hold, kept, colour, alpha }: Threads,
): void {
  const foot = field.y + field.h
  const count = threadCount(field)
  const lean = glueLean(hold)
  const middle = field.x + field.w / 2
  const apart = (field.w / count) * (1 - lean)
  for (let index = 0; index < count; index++) {
    const x = threadX(index, field)
    const hz = hzOfX(x, field)
    const y = Math.max(deskY(line(hz), field), field.y - 4)
    if (y > foot - 4) continue
    const part = frame.state.parts[index] ?? 0
    const thin = lerp(0.7, 1.7, part * frame.state.awake)
    const thick = lerp(thin, Math.max(thin, 0.8 * apart), kept)
    const right: Point[] = []
    const left: Point[] = []
    const add = (at: number, to: number, wide: number): void => {
      right.push([at + wide / 2, to])
      left.push([at - wide / 2, to])
    }
    const tip = Math.max(deskY(quiet(hz), field), field.y)
    if (tip < y - 0.5) add(x, tip, 0.2)
    for (let n = 0; n <= BENDS; n++) {
      const t = n / BENDS
      add(x + (middle - x) * lean * t ** 1.5, lerp(y, foot, t), lerp(thin, thick, t * t))
    }
    fillBetween(frame.ctx, right, left, colour, alpha * lerp(0.75, 1, part))
  }
}

/** The opening of the hand for a loud moment at home: a line at the foot, turned up at its ends. */
function drawHand(frame: DisplayFrame<GlueState>, field: Box, hold: number): void {
  const half = (threadX(threadCount(field) - 1, field) - threadX(0, field)) / 2
  const middle = field.x + field.w / 2
  const reach = half * (1 - glueLean(hold)) + 2
  const foot = field.y + field.h + 0.5
  trace(
    frame.ctx,
    [
      [middle - reach, foot - 3],
      [middle - reach, foot],
      [middle + reach, foot],
      [middle + reach, foot - 3],
    ],
    { colour: frame.colours.ink, width: 1, alpha: INK.text },
  )
}

// --- One frame ---------------------------------------------------------------------------

/** A reading within what it can be, and nothing that is not a number. */
const sane = (reading: number, low: number, high: number): number =>
  Number.isFinite(reading) ? clamp(reading, low, high) : 0

function listen(frame: DisplayFrame<GlueState>, field: Box): void {
  const { state, dt, powered } = frame
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  const peak = signal?.peak ?? 0
  const sounds = powered && peak > 0.001
  // The compressor goes on letting go after the sound, and so does the hand.
  const read = (name: string, low: number, high: number): number =>
    signal ? sane(frame.meter(name), low, high) : 0
  const hold = read('give', 0, 24) - read('reduction', -60, 0)
  const made = sounds ? clamp(read('turn', -60, 40) + hold, 0, 40) : glueMadeDb(frame)
  state.level = follow(state.level, peak, dt, 0.005, 0.15)
  state.awake = follow(state.awake, sounds ? 1 : 0, dt, 0.06, 0.6)
  state.made = follow(state.made, made, dt, 0.03, 0.03)
  state.hold = follow(state.hold, hold, dt, 0.03, 0.04)
  const kept = clamp(read('kept', 0, 60) / Math.max(hold, 1.5), 0, 1)
  state.kept = follow(state.kept, kept, dt, 0.08, 0.15)
  state.bent = follow(state.bent, read('bent', 0, 1), dt, 0.01, 0.12)
  const parts = soundAt(frame, field)
  state.parts = parts.map((part, index) => follow(state.parts[index] ?? 0, part, dt, 0.03, 0.15))
}

/** A curve over the field, a point for every second pixel, on past its edges where it goes there. */
function lineOf(field: Box, db: (hz: number) => number): Point[] {
  const points: Point[] = []
  for (let x = 0; x <= field.w; x += 2)
    points.push([field.x + x, deskY(clamp(db(hzOfX(field.x + x, field)), -60, 40), field)])
  return points
}

function draw(frame: DisplayFrame<GlueState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  const layout = deskLayout(frame)
  const { field } = layout
  // A still picture stands where the knobs put it at once.
  if (frame.dt === 0 && state.awake === 0) state.made = glueMadeDb(frame)
  listen(frame, field)

  const curve = (hz: number): number => glueCurveDb(frame, hz)
  // The tips stand where the knobs let a quiet sound through, the line where the device says it is.
  const made = glueMadeDb(frame)
  const soft = regionsAtRest(frame, GLUE_REGIONS)
  const quiet = (hz: number): number => curve(hz) + made + regionsDb(hz, GLUE_REGIONS, soft)
  const gains = followRegions(state.regions, frame, GLUE_REGIONS)
  const now = (hz: number): number =>
    curve(hz) + glueTurnDb(hz, state.made, state.hold) + regionsDb(hz, GLUE_REGIONS, gains)

  const home = glueHoldDb(frame, GLUE_HOME_DB)

  drawScale(frame, field)
  clipped(ctx, { x: 0, y: field.y - 3, w: frame.width, h: field.h + 4 }, () => {
    if (state.awake < 0.98)
      drawThreads(frame, field, now, quiet, {
        hold: home,
        kept: 0,
        colour: colours.ink,
        alpha: INK.back * (1 - state.awake),
      })
    if (state.awake > 0.02)
      drawThreads(frame, field, now, quiet, {
        hold: state.hold,
        kept: state.kept,
        colour: colours.accent,
        alpha: state.awake,
      })
    trace(ctx, lineOf(field, curve), { colour: colours.ink, width: 1, alpha: INK.text })
    trace(ctx, lineOf(field, now), { colour: colours.ink, width: 2.5 })
  })

  drawHand(frame, field, home)
  for (const point of glueHandles(frame))
    if (point.key !== 'strip') handle(frame, point.x, point.y, { hot: frame.hot === point.key })

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(state.made - state.hold))
  // The light fills with what comes in, and burns through at a tenth of the wave bent away.
  drawLamp(frame, layout, gainToDb(state.level), clamp(10 * state.bent, 0, 1))
}

export const GLUE_DESK_FACES: Readonly<Record<'glue-desk', PlateFace>> = {
  'glue-desk': {
    display: plateDisplay<GlueState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'gain',
        'amount',
        'lowCut',
        'low',
        'lowAt',
        'lowMid',
        'lowMidAt',
        'lowMidWidth',
        'highMid',
        'highMidAt',
        'highMidWidth',
        'high',
        'highAt',
        'ends',
        'threshold',
        'ratio',
        'makeup',
      ],
      live: { meters: true, signal: true, spectrum: true },
      info: 'The curve of the equaliser on threads that one hand draws together. The more is held, the further they all lean and the deeper the heavy line sinks. The tips over it are what comes up when it lets go, the line at the foot is how far a loud mix would draw them. Drag the bands or the strip.',
      init: () => ({
        made: 0,
        hold: 0,
        kept: 0,
        bent: 0,
        level: 0,
        awake: 0,
        parts: [],
        regions: [],
      }),
      draw,
      handles: glueHandles,
    }),
    face: ['gain', 'threshold', 'release', 'makeup'],
  },
}
