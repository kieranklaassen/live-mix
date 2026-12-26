// The display of Iron Desk: the equaliser's curve as a wire through a row of
// rings, which are the flux in the iron.
//
// The thin line is the curve as the knobs set it, with a point on each band.
// The heavy line is what the desk makes of the sound now: the transistors hold
// a loud sound down as a whole and let its middle forward, and the iron
// lifts the lows. Round that line stand the rings. A ring holds the flux at
// its place, so its size goes by the root of it: large in the lows, where one
// level fills a core twice as far an octave down, and hardly there in the
// highs. While the core has room a ring is a thin bow before the wire; the
// fuller the core, the further it reaches round behind, and it closes where
// the core begins to bend. The coil of the middle has a small core of its own, and its
// rings open round its band as it gives way.
//
// Behind them, fine and in the first ink, stand the turns the sound runs
// through: at every place as tall as the sound is there, from a quiet one on,
// and the taller the more Gain drives it, for a winding carries all of it long
// before the iron is full.
//
// At rest thin bows in the first ink show how far a sound at home would fill
// the iron. The arithmetic is in `iron-desk-law.ts`; what moves is what the
// device reports.

import {
  INK,
  clamp,
  clipped,
  dbText,
  dbToGain,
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
import { bandHandles, drawScale, nearestPlace } from './desk-curve'
import { deskLayout, deskY, drawLamp, drawPlace, drawReading, stripHandle } from './desk-parts'
import { followRegions, regionsDb } from './desk-regions'
import {
  IRON_HIGH_HZ,
  IRON_LOW_HZ,
  IRON_MIDDLE_HZ,
  IRON_REGIONS,
  ironAtRest,
  ironCurveDb,
  ironDrive,
  ironFlux,
  ironMiddleShare,
  ironPlace,
  ironTurnDb,
  type IronNow,
} from './iron-desk-law'

// --- What can be dragged ---------------------------------------------------------

function ironHandles(view: DisplayView): readonly DisplayHandle[] {
  const placed = (name: string, places: readonly number[]) => ({
    hz: ironPlace(view, name, places),
    move: (hz: number) => ({ [name]: nearestPlace(places, hz) }),
    moved: (hz: number) => places[nearestPlace(places, hz)],
    places: [name],
  })
  return [
    ...bandHandles(
      view,
      [
        { gain: 'low', name: 'Low', share: 0.5, ...placed('lowAt', IRON_LOW_HZ) },
        { gain: 'middle', name: 'Middle', share: 1, ...placed('middleAt', IRON_MIDDLE_HZ) },
        { gain: 'high', name: 'High', share: 0.5, hz: IRON_HIGH_HZ },
      ],
      (hz, without) => ironCurveDb(view, hz, without),
    ),
    stripHandle(view),
  ]
}

// --- The rings ------------------------------------------------------------------------

/** How far apart two rings stand, and how tall one round a full core is, from the wire, in pixels. */
const APART = 6.5
const TALL = 32
/** How far a ring is turned towards the eye: its half width by its half height. */
const TURNED = 0.34
/** The flux at which the core begins to bend: there a ring closes. */
const BENDS = 0.37
/** The points of half a ring. */
const BOW = 18

interface IronState extends IronNow {
  /** 0 at rest and 1 while there is sound. */
  awake: number
  /** How full the iron is at each ring's place. */
  rings: number[]
  /** How much sound runs through each turn, 0 to 1 over the range of the sound. */
  turns: number[]
  bent: number
  level: number
  regions: number[]
}

/** The first ring stands so far in that a full one keeps to the field. */
const INSET = 9

const ringCount = (field: Box): number => Math.max(2, Math.floor((field.w - 2 * INSET) / APART) + 1)
const ringX = (index: number, field: Box): number => field.x + INSET + index * APART

/** A list of numbers, each eased by its neighbours. */
const eased = (values: readonly number[]): number[] =>
  values.map(
    (value, index) =>
      0.5 * value +
      0.25 * (values[Math.max(0, index - 1)] + values[Math.min(values.length - 1, index + 1)]),
  )

/** The level the sound has at a place, in dB, and a silence where nothing is told. */
function levelAt(frame: DisplayFrame<IronState>, hz: number): number {
  const { signal } = frame
  const bins = frame.powered ? signal?.spectrum : null
  if (!bins || !signal || !(signal.binHz > 0)) return -160
  const at = clamp(hz / signal.binHz, 1, bins.length - 1)
  const below = Math.floor(at)
  const db = lerp(bins[below], bins[Math.min(below + 1, bins.length - 1)], at - below)
  return Number.isFinite(db) ? Math.max(db, -160) : -160
}

/** The levels between which a turn grows, in dB, and how tall it is at the upper one, in pixels. */
const TURN_FROM = -84
const TURN_TO = -6
const TURN_TALL = 20

/** How much of the sound runs through each turn: what comes out, as loud as Gain has it inside. */
export const turnsNow = (frame: DisplayFrame<IronState>, field: Box): number[] =>
  eased(
    Array.from({ length: ringCount(field) }, (_, index) => {
      const level = levelAt(frame, hzOfX(ringX(index, field), field)) + frame.value('gain')
      return clamp((level - TURN_FROM) / (TURN_TO - TURN_FROM), 0, 1)
    }),
  )

/**
 * How full the iron is at each ring: the core's flux, shared out by what the
 * sound has at that place over its frequency, and the coil of the middle over
 * its own band.
 */
export function ringFlux(frame: DisplayFrame<IronState>, field: Box): number[] {
  const { state } = frame
  const count = ringCount(field)
  const lows: number[] = []
  for (let index = 0; index < count; index++) {
    const hz = hzOfX(ringX(index, field), field)
    const level = levelAt(frame, hz)
    lows.push((level > -160 ? dbToGain(level) : 0) / Math.max(hz, 40))
  }
  // By the root, as they are drawn, and eased twice, so the rings are one body.
  const roots = eased(eased(lows.map(Math.sqrt)))
  const most = Math.max(...roots, 1e-6)
  const at = ironPlace(frame, 'middleAt', IRON_MIDDLE_HZ)
  const coil = 1 - 1 / (1 + 2 * state.coil)
  return roots.map((root, index) => {
    const hz = hzOfX(ringX(index, field), field)
    const own = coil * ironMiddleShare(hz, at, frame.value('middle'), state.coil) ** 2
    return state.flux * (root / most) ** 2 + own
  })
}

/** Half a ring as a blade: thick at its middle and nothing at its ends. `way` 1 is before the wire, -1 behind it. */
function bow(
  frame: DisplayFrame<IronState>,
  [x, y]: Point,
  [up, down]: readonly [number, number],
  way: number,
  part: number,
  thick: number,
  colour: string,
  alpha = 1,
): void {
  const outer: Point[] = []
  const inner: Point[] = []
  for (let n = 0; n <= BOW; n++) {
    const angle = (n / BOW - 0.5) * Math.PI * part
    const tall = angle < 0 ? up : down
    const wide = TURNED * Math.max(up, down)
    const px = x + way * Math.cos(angle) * wide
    const py = y + Math.sin(angle) * tall
    const half = 0.5 * thick * (0.5 + 0.5 * Math.cos(angle / part))
    outer.push([px + half, py])
    inner.push([px - half, py])
  }
  fillBetween(frame.ctx, outer, inner, colour, alpha)
}

/** The rings' halves before the wire (`way` 1) or behind it. */
function drawRings(
  frame: DisplayFrame<IronState>,
  wire: readonly Point[],
  field: Box,
  way: number,
): void {
  const { colours, state } = frame
  const drive = ironDrive(frame)
  const count = ringCount(field)
  for (let index = 0; index < count; index++) {
    const x = ringX(index, field)
    const at = clamp(Math.round((x - field.x) / 2), 0, wire.length - 1)
    const y = wire[at][1]
    const rest = ironFlux(hzOfX(x, field), 0.15 * dbToGain(frame.value('gain')), drive)
    const full = lerp(rest, state.rings[index] ?? 0, state.awake)
    const tall = TALL * Math.sqrt(clamp(full, 0, 1.2))
    if (tall < 2 || y > field.y + field.h) continue
    const reach: [number, number] = [
      Math.min(tall, Math.max(2, y - field.y + 1)),
      Math.min(tall, Math.max(2, field.y + field.h - y + 1)),
    ]
    const shut = clamp(full / BENDS, 0, 1)
    // A small ring is a fine one, or a row of them would be thorns.
    const thick = (0.9 + 1.3 * clamp(full, 0, 1)) * clamp(tall / 9, 0.3, 1)
    if (way < 0) {
      const part = shut * shut * (3 - 2 * shut)
      if (part > 0.1) bow(frame, [x, y], reach, way, part, 0.7 * thick, colours.accent, state.awake)
      continue
    }
    if (state.awake < 1)
      bow(frame, [x, y], reach, way, 0.9, 1, colours.ink, INK.back * (1 - state.awake))
    if (state.awake > 0.02)
      bow(frame, [x, y], reach, way, 0.8 + 0.2 * shut, 1.6 * thick, colours.accent, state.awake)
  }
}

/** The turns' halves before the wire or behind it: all of the sound, in fine bows. */
function drawTurns(
  frame: DisplayFrame<IronState>,
  wire: readonly Point[],
  field: Box,
  way: number,
): void {
  const { colours, state } = frame
  state.turns.forEach((part, index) => {
    const tall = TURN_TALL * part * state.awake
    if (tall < 1.5) return
    const x = ringX(index, field)
    const y = wire[clamp(Math.round((x - field.x) / 2), 0, wire.length - 1)][1]
    if (y > field.y + field.h) return
    const reach: [number, number] = [
      Math.min(tall, Math.max(1.5, y - field.y + 1)),
      Math.min(tall, Math.max(1.5, field.y + field.h - y + 1)),
    ]
    bow(frame, [x, y], reach, way, 1, 1.5, colours.ink, way > 0 ? INK.text : INK.back)
  })
}

// --- One frame ---------------------------------------------------------------------------

/** A reading within what it can be, and nothing that is not a number. */
const sane = (reading: number, low: number, high: number): number =>
  Number.isFinite(reading) ? clamp(reading, low, high) : 0

function listen(frame: DisplayFrame<IronState>, field: Box): void {
  const { state, dt, powered } = frame
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  const peak = signal?.peak ?? 0
  const sounds = powered && peak > 0.001
  const read = (name: string, low: number, high: number): number =>
    sounds ? sane(frame.meter(name), low, high) : 0
  state.level = follow(state.level, peak, dt, 0.005, 0.15)
  state.awake = follow(state.awake, sounds ? 1 : 0, dt, 0.06, 0.5)
  const rest = ironAtRest(frame)
  state.held = follow(state.held, sounds ? read('held', -40, 20) : rest.held, dt, 0.03, 0.02)
  state.forward = follow(state.forward, read('forward', 0, 1), dt, 0.03, 0.05)
  state.rounded = follow(
    state.rounded,
    sounds ? read('rounded', 0, 1) : rest.rounded,
    dt,
    0.01,
    0.1,
  )
  state.flux = follow(state.flux, read('flux', 0, 2), dt, 0.02, 0.06)
  state.coil = follow(state.coil, read('coil', 0, 3), dt, 0.02, 0.06)
  state.bent = follow(state.bent, read('bent', 0, 1), dt, 0.01, 0.12)
  const turns = turnsNow(frame, field)
  state.turns = turns.map((part, index) => follow(state.turns[index] ?? 0, part, dt, 0.02, 0.15))
  const rings = ringFlux(frame, field)
  state.rings = rings.map((full, index) => follow(state.rings[index] ?? 0, full, dt, 0.02, 0.12))
}

/** A curve over the field, a point for every second pixel, on past its edges where it goes there. */
function lineOf(field: Box, db: (hz: number) => number): Point[] {
  const points: Point[] = []
  for (let x = 0; x <= field.w; x += 2)
    points.push([field.x + x, deskY(clamp(db(hzOfX(field.x + x, field)), -60, 30), field)])
  return points
}

function draw(frame: DisplayFrame<IronState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  const layout = deskLayout(frame)
  const { field } = layout
  if (frame.dt === 0 && state.awake === 0) Object.assign(state, ironAtRest(frame))
  listen(frame, field)

  const set = lineOf(field, (hz) => ironCurveDb(frame, hz))
  const gains = followRegions(state.regions, frame, IRON_REGIONS)
  const wire = lineOf(
    field,
    (hz) =>
      ironCurveDb(frame, hz, '', state.coil) +
      ironTurnDb(frame, hz, state) +
      regionsDb(hz, IRON_REGIONS, gains),
  )

  drawScale(frame, field)
  clipped(ctx, { x: 0, y: field.y - 3, w: frame.width, h: field.h + 5 }, () => {
    drawTurns(frame, wire, field, -1)
    drawRings(frame, wire, field, -1)
    trace(ctx, set, { colour: colours.ink, width: 1, alpha: INK.text })
    trace(ctx, wire, { colour: colours.ink, width: 2.5 })
    drawTurns(frame, wire, field, 1)
    drawRings(frame, wire, field, 1)
  })

  for (const point of ironHandles(frame))
    if (point.key !== 'strip') handle(frame, point.x, point.y, { hot: frame.hot === point.key })

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(state.held))
  // The light fills with what comes in. It burns through at a tenth of the wave bent away, or a full core.
  drawLamp(
    frame,
    layout,
    gainToDb(state.level),
    clamp(Math.max(10 * state.bent, (state.flux - BENDS) / (1 - BENDS)), 0, 1),
  )
}

export const IRON_DESK_FACES: Readonly<Record<'iron-desk', PlateFace>> = {
  'iron-desk': {
    display: plateDisplay<IronState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'gain',
        'amount',
        'iron',
        'lowCut',
        'low',
        'lowAt',
        'middle',
        'middleAt',
        'high',
      ],
      live: { meters: true, signal: true, spectrum: true },
      info: 'The curve of the equaliser as a wire in a coil. The fine turns stand where the sound is, the bright rings are the flux: they swell where the lows fill the iron and close where it begins to bend. The heavy line is what the desk makes of the sound now. Drag the bands or the strip at the foot.',
      init: () => ({
        held: 0,
        forward: 0,
        rounded: 0,
        flux: 0,
        coil: 0,
        awake: 0,
        rings: [],
        turns: [],
        bent: 0,
        level: 0,
        regions: [],
      }),
      draw,
      handles: ironHandles,
    }),
    face: ['gain', 'iron', 'low', 'middle'],
  },
}
