// The display of Valve Desk: the equaliser's curve as the wire of a valve that
// glows, and gives way without breaking.
//
// The thin line is the curve as the knobs set it, with a point on each band.
// The heavy line is what the desk does now. A quiet sound lifts it over the
// thin one, by what the desk gives back; a loud one lets it sink, the lows
// least and the top most, and it comes back as slowly as Recovery says. Round
// the heavy line lies its glow, in rings that follow it more loosely the
// further out they are, as heat does. The rings lean out where the sound that
// comes out is strong. When the supply gives way they drift apart and pale:
// the same light, over more room.
//
// The arithmetic is the device's own (`valve-desk-law.ts`). What moves is what
// the device reports: how far its valves and its supply are down, and how full
// the valves are.

import {
  INK,
  clamp,
  dbOfY,
  dbText,
  fillBetween,
  follow,
  gainToDb,
  ground,
  handle,
  hzOfX,
  trace,
  type Box,
  type Point,
} from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { deskCurve, drawScale, nearestPlace } from './desk-curve'
import {
  DESK_DB,
  deskLayout,
  deskX,
  deskY,
  drawLamp,
  drawPlace,
  drawReading,
  stripHandle,
} from './desk-parts'
import { followRegions, regionsDb } from './desk-regions'
import {
  VALVE_AIR_HZ,
  VALVE_LOW_HZ,
  VALVE_REGIONS,
  valveBent,
  valveChoice,
  valveCurveDb,
  valveLeftDb,
  valveLiftDb,
  valveWarmth,
} from './valve-desk-law'

// --- What can be dragged ---------------------------------------------------------

/** Low cut reaches further up than Low boost: its point stands two octaves over the marked place. */
const CUT_OVER = 4

/**
 * A point on the whole curve. The two pots of the lows hang in one circuit, so
 * what one does depends on the other: the knob is found by trying, and up and
 * down is what the curve does there.
 */
function bandHandle(
  view: DisplayView,
  key: string,
  name: string,
  at: string,
  places: readonly number[],
  over = 1,
): DisplayHandle {
  const { field } = deskLayout(view)
  const spec = view.spec(key)
  const min = spec?.min ?? 0
  const max = spec?.max ?? 0
  const hz = over * valveChoice(view, at, places)
  const y = deskY(valveCurveDb(view, hz), field)
  const seen = clamp(y, field.y, field.y + field.h)
  return {
    key,
    name,
    x: deskX(hz, field),
    y: seen,
    drag: (x, to, hold?: DisplayHold) => {
      // Past the field's edge a point waits on it: the hand moves it from where it is.
      const past = hold ? (hold.past ??= y - seen) : y - seen
      const wanted = dbOfY(to + past, field, DESK_DB, -DESK_DB)
      const rises = valveCurveDb(view, hz, { [key]: max }) > valveCurveDb(view, hz, { [key]: min })
      let low = min
      let high = max
      for (let n = 0; n < 20; n++) {
        const middle = (low + high) / 2
        if (valveCurveDb(view, hz, { [key]: middle }) < wanted === rises) low = middle
        else high = middle
      }
      return { [key]: (low + high) / 2, [at]: nearestPlace(places, hzOfX(x, field) / over) }
    },
    reset: () => ({ [key]: spec?.default ?? 0, [at]: view.spec(at)?.default ?? 0 }),
  }
}

function valveHandles(view: DisplayView): readonly DisplayHandle[] {
  return [
    bandHandle(view, 'lowBoost', 'Low boost', 'lowAt', VALVE_LOW_HZ),
    bandHandle(view, 'lowCut', 'Low cut', 'lowAt', VALVE_LOW_HZ, CUT_OVER),
    {
      ...bandHandle(view, 'air', 'Air', 'airAt', VALVE_AIR_HZ),
      wheel: (steps) => ({ airWidth: clamp(view.value('airWidth') + 0.05 * steps, 0, 1) }),
    },
    stripHandle(view),
  ]
}

// --- The glow ------------------------------------------------------------------------

/** So many lines on each side of the wire, and how far apart they are at rest, in pixels. */
const LINES = 7
const APART = 3.3
/** How thick a line can be. */
const THICK = 3
/** Where the sound is no light and where it is all there is; music falls by about so many dB an octave. */
const LEVEL_DB = 3.5
const HEARD_TOP_DB = -25
const HEARD_FOOT_DB = -78

interface ValveState {
  /** How strong the sound is over each point of the curve, 0..1. */
  heard: number[]
  softening: number
  supply: number
  lean: number
  level: number
  regions: number[]
}

/** A list of numbers, each the mean of those up to `reach` steps to its sides; the ends stay. */
function eased(values: readonly number[], reach: number): number[] {
  if (reach < 1) return [...values]
  const sums = [0]
  for (const value of values) sums.push(sums[sums.length - 1] + value)
  return values.map((_, index) => {
    const wide = Math.min(Math.round(reach), index, values.length - 1 - index)
    return (sums[index + wide + 1] - sums[index - wide]) / (2 * wide + 1)
  })
}

/** How strong what comes out is over each point, eased from its neighbours. */
function hear(frame: DisplayFrame<ValveState>, points: readonly Point[], field: Box): number[] {
  const { state, signal, dt, powered } = frame
  const bins = powered ? signal?.spectrum : null
  const binHz = signal?.binHz ?? 0
  const levels = points.map(([x]) => {
    if (!bins || binHz <= 0) return 0
    const last = clamp(Math.floor(hzOfX(x + 2, field) / binHz), 1, bins.length - 1)
    let db = -Infinity
    for (let i = clamp(Math.round(hzOfX(x - 2, field) / binHz), 1, last); i <= last; i++)
      if (bins[i] > db) db = bins[i]
    db += LEVEL_DB * Math.log2(hzOfX(x, field) / 200)
    return clamp((db - HEARD_FOOT_DB) / (HEARD_TOP_DB - HEARD_FOOT_DB), 0, 1) || 0
  })
  const even = eased(eased(levels, 5), 4)
  state.heard = even.map((level, index) => follow(state.heard[index] ?? 0, level, dt, 0.03, 0.25))
  return state.heard
}

function drawGlow(frame: DisplayFrame<ValveState>, wire: readonly Point[], field: Box): void {
  const { ctx, colours, state } = frame
  const warmth = valveWarmth(frame)
  const heard = hear(frame, wire, field)
  if (!frame.powered || warmth <= 0) return
  const apart = 1 + 0.12 * state.supply + 0.03 * state.softening
  const thick = THICK / (1 + 0.16 * state.supply)
  const light = heard.map((level) => 0.22 + (0.45 + 0.75 * warmth) * level)
  const last = wire.length - 1
  // A line thins out before the head and the rail, as it does at both ends.
  const inside = (y: number): number =>
    clamp(Math.min(y - field.y, field.y + field.h - y) / 7, 0, 1)
  for (let line = 1; line <= LINES; line++) {
    const out = line / (LINES + 1)
    const loose = eased(
      wire.map(([, y]) => y),
      out * out * 12,
    )
    for (const side of [-1, 1]) {
      const upper: Point[] = []
      const lower: Point[] = []
      wire.forEach(([x], index) => {
        const y = loose[index] + side * line * APART * apart
        const end = Math.min(1, Math.min(index, last - index) / 9)
        const half = 0.5 * thick * clamp((light[index] * end - out) * 1.5, 0, 1) * inside(y)
        upper.push([x, y - half])
        lower.push([x, y + half])
      })
      fillBetween(ctx, upper, lower, colours.accent, 1)
    }
  }
}

// --- One frame ---------------------------------------------------------------------------

/** A reading that is a height: nothing under zero, and nothing that is not a number. */
const height = (reading: number): number => (reading > 0 && Number.isFinite(reading) ? reading : 0)

function listen(frame: DisplayFrame<ValveState>): void {
  const { state, dt, powered } = frame
  const read = (name: string): number => (powered ? height(frame.meter(name)) : 0)
  state.softening = follow(state.softening, Math.min(read('softening'), 16), dt, 0.02, 0.05)
  state.supply = follow(state.supply, Math.min(read('supply'), 6), dt, 0.02, 0.05)
  state.lean = follow(state.lean, read('lean'), dt, 0.01, 0.12)
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  state.level = follow(state.level, signal?.peak ?? 0, dt, 0.005, 0.15)
}

function draw(frame: DisplayFrame<ValveState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  listen(frame)
  const layout = deskLayout(frame)
  const { field } = layout

  const rest = deskCurve(field, (hz) => valveCurveDb(frame, hz))
  const whole = frame.powered ? valveLiftDb(frame) - state.supply : 0
  const gains = followRegions(state.regions, frame, VALVE_REGIONS)
  const wire = rest.map(([x, y]): Point => {
    const hz = hzOfX(x, field)
    const db = whole + valveLeftDb(frame, hz, state.softening) + regionsDb(hz, VALVE_REGIONS, gains)
    return [x, clamp(y - (db / (2 * DESK_DB)) * field.h, field.y - 3, field.y + field.h + 2)]
  })
  drawGlow(frame, wire, field)
  drawScale(frame, field)
  trace(ctx, rest, { colour: colours.ink, width: 1, alpha: INK.text })
  trace(ctx, wire, { colour: colours.ink, width: 2.5 })

  for (const point of valveHandles(frame))
    if (point.key !== 'strip') handle(frame, point.x, point.y, { hot: frame.hot === point.key })

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(whole - state.softening))
  drawLamp(frame, layout, gainToDb(state.level), clamp(12 * valveBent(state.lean), 0, 1))
}

export const VALVE_DESK_FACES: Readonly<Record<'valve-desk', PlateFace>> = {
  'valve-desk': {
    display: plateDisplay<ValveState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'gain',
        'amount',
        'glow',
        'soften',
        'lowBoost',
        'lowCut',
        'lowAt',
        'air',
        'airAt',
        'airWidth',
      ],
      live: { meters: true, signal: true, spectrum: true },
      info: 'The curve of the equaliser as a glowing wire. What is quiet lifts it, what is loud lets it sink, the lows least. The glow leans out where the sound is, and spreads and pales as the supply sags. Drag the bands or the strip at the foot.',
      init: () => ({ heard: [], softening: 0, supply: 0, lean: 0, level: 0, regions: [] }),
      draw,
      handles: valveHandles,
    }),
    face: ['gain', 'soften', 'glow', 'sag'],
    labels: { lowBoost: 'Low boost' },
  },
}
