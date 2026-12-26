// The display of Punch Desk: the equaliser's curve as a line under tension
// that every stroke hits.
//
// The thin line is the curve as the knobs set it, with a point on each band.
// On it stands, in the second ink, the room a hard front has: what Snap gives
// it on top, and the hump where the output iron rings, lower the harder the
// iron is hit. The point on the hump sets both. The heavy line is what the
// desk does now. A front throws the second ink up over the curve; then the
// supply gives way and the heavy line sinks under it, by as many dB as the
// whole is held back. It is as thick at each place as there is sound that the
// amplifier has to carry there, from a quiet one on. And it thickens as the
// sound does: under 2.6 kHz by how far the amplifier is on its bend, and in the
// lows by how full the iron's core is. The bars at the foot are the sound that comes out, each with a cap that
// stays a moment where the last front stood.
//
// The arithmetic is the device's own (`cpp/devices/punch-desk/`: the
// constants carry its names). What moves is what the device reports: the turn
// of its supply, the lift and the ring of the last front, the lean of the
// amplifier and the core.

import {
  INK,
  clamp,
  dbText,
  fillBetween,
  fillRect,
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
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import {
  bandHandles,
  brushed,
  deskCurve,
  drawScale,
  nearestPlace,
  type DeskBand,
} from './desk-curve'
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
  MIDDLE_HZ,
  PUNCH_HARD_FRONT,
  PUNCH_HIGH_HZ,
  PUNCH_LOW_HZ,
  PUNCH_MIDDLE_HZ,
  RING_HZ,
  PUNCH_REGIONS,
  choice,
  punchBent,
  punchCoreHz,
  punchCurveDb,
  punchLiftDb,
  punchRingDb,
  punchRingHeight,
  punchRingHz,
} from './punch-desk-law'

// --- What can be dragged ---------------------------------------------------------

/** What a hard front has over the curve where the iron rings, in dB. */
export const punchRoomDb = (view: DisplayView, snap: number): number =>
  punchLiftDb(snap, PUNCH_HARD_FRONT) +
  punchRingDb(1, 1, punchRingHeight(view, snap, PUNCH_HARD_FRONT))

function bandOf(
  view: DisplayView,
  gain: string,
  name: string,
  places: readonly number[],
  share: number,
): DeskBand {
  const at = `${gain}At`
  return {
    gain,
    name,
    share,
    hz: choice(view, at, places),
    move: (hz) => ({ [at]: nearestPlace(places, hz) }),
    moved: (hz) => places[nearestPlace(places, hz)],
    places: [at],
  }
}

function frontHandle(view: DisplayView): DisplayHandle {
  const { field } = deskLayout(view)
  const at = punchRingHz(view.value('iron'))
  const rest = deskY(punchCurveDb(view, at), field)
  const y = (snap: number): number => rest - (punchRoomDb(view, snap) / (2 * DESK_DB)) * field.h
  return {
    key: 'front',
    name: 'Front',
    x: deskX(at, field),
    y: clamp(y(view.value('snap')), field.y, field.y + field.h),
    drag: (x, to) => {
      let low = 0
      let high = 1
      for (let n = 0; n < 12; n++) {
        const middle = (low + high) / 2
        if (y(middle) > to) low = middle
        else high = middle
      }
      return {
        snap: (low + high) / 2,
        iron: clamp(Math.log2(RING_HZ / hzOfX(x, field)), 0, 1),
      }
    },
    reset: () => ({
      snap: view.spec('snap')?.default ?? 0,
      iron: view.spec('iron')?.default ?? 0,
    }),
  }
}

function punchHandles(view: DisplayView): readonly DisplayHandle[] {
  const share = view.value('shelves') >= 0.5 ? 0.5 : 1
  return [
    ...bandHandles(
      view,
      [
        bandOf(view, 'low', 'Low', PUNCH_LOW_HZ, share),
        bandOf(view, 'middle', 'Middle', PUNCH_MIDDLE_HZ, 1),
        bandOf(view, 'high', 'High', PUNCH_HIGH_HZ, share),
      ],
      (hz, without) => punchCurveDb(view, hz, without),
    ),
    frontHandle(view),
    stripHandle(view),
  ]
}

// --- The bars -------------------------------------------------------------------------

/** A bar and the gap to the next, in pixels. */
const BAR = 6
const BAR_GAP = 2
const BARS_TOP_DB = -14
const BARS_FOOT_DB = -78
/** How far up the field a bar can come. */
const BARS_HIGH = 0.72
/** How long a cap stays where a front left it, and how fast it falls after, in shares of a second. */
const CAP_STAYS = 0.35
const CAP_FALLS = 1.4
/** How much thicker the heavy line is over the fullest bar, in pixels. */
const CARRIED = 5

interface PunchState {
  bars: number[]
  caps: number[]
  left: number[]
  turn: number
  lean: number
  core: number
  lift: number
  ring: number
  level: number
  regions: number[]
}

/** The sound that comes out, in bars with caps. */
function drawBars(frame: DisplayFrame<PunchState>, field: Box): void {
  const { state, signal, dt } = frame
  const bins = signal?.spectrum
  const count = Math.floor((field.w + BAR_GAP) / BAR)
  const foot = field.y + field.h
  for (let n = 0; n < count; n++) {
    let level = 0
    if (bins && signal && signal.binHz > 0) {
      const from = hzOfX(field.x + (n / count) * field.w, field) / signal.binHz
      const to = hzOfX(field.x + ((n + 1) / count) * field.w, field) / signal.binHz
      const last = clamp(Math.floor(to), 1, bins.length - 1)
      let db = -Infinity
      for (let i = clamp(Math.round(from), 1, last); i <= last; i++) if (bins[i] > db) db = bins[i]
      level = clamp((db - BARS_FOOT_DB) / (BARS_TOP_DB - BARS_FOOT_DB), 0, 1) || 0
    }
    const bar = (state.bars[n] = follow(state.bars[n] ?? 0, level, dt, 0, 0.09))
    if (bar >= (state.caps[n] ?? 0)) {
      state.caps[n] = bar
      state.left[n] = CAP_STAYS
    } else if ((state.left[n] -= dt) < 0)
      state.caps[n] = Math.max(bar, state.caps[n] - CAP_FALLS * dt)
    const x = field.x + n * BAR
    const w = BAR - BAR_GAP
    const high = field.h * BARS_HIGH
    fillRect(frame.ctx, { x, y: foot - bar * high, w, h: bar * high }, frame.colours.ink, INK.fill)
    const cap = state.caps[n]
    if (cap > 0.02)
      fillRect(frame.ctx, { x, y: foot - cap * high - 2, w, h: 1.5 }, frame.colours.ink, INK.back)
  }
}

// --- One frame ---------------------------------------------------------------------------

/** A reading that is a height: nothing under zero, and nothing that is not a number. */
const height = (reading: number): number => (reading > 0 && Number.isFinite(reading) ? reading : 0)

function listen(frame: DisplayFrame<PunchState>): void {
  const { state, dt, powered } = frame
  const read = (name: string): number => (powered ? height(frame.meter(name)) : 0)
  const turn = powered ? clamp(frame.meter('turn') || 0, -24, 6) : 0
  // Down at once, as a stroke pulls it; up as the supply lets it.
  state.turn = follow(state.turn, turn, dt, 0.05, 0.02)
  state.lean = follow(state.lean, read('lean'), dt, 0.01, 0.12)
  state.core = follow(state.core, read('core'), dt, 0.01, 0.12)
  state.lift = follow(state.lift, read('lift'), dt, 0, 0.09)
  state.ring = follow(state.ring, read('ring'), dt, 0, 0.09)
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  state.level = follow(state.level, signal?.peak ?? 0, dt, 0.005, 0.15)
}

const above = (points: readonly Point[], field: Box, db: (hz: number) => number): Point[] =>
  points.map(([x, y]) => [x, y - (db(hzOfX(x, field)) / (2 * DESK_DB)) * field.h])

function draw(frame: DisplayFrame<PunchState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  listen(frame)
  const layout = deskLayout(frame)
  const { field } = layout
  drawBars(frame, field)
  drawScale(frame, field)

  const rest = deskCurve(field, (hz) => punchCurveDb(frame, hz))
  const at = punchRingHz(frame.value('iron'))

  // The room a hard front has, and how much of it the last one took.
  const snap = frame.value('snap')
  const ring = punchRingHeight(frame, snap, PUNCH_HARD_FRONT)
  const share = Math.min(frame.value('amount'), 1)
  const lift = punchLiftDb(snap, PUNCH_HARD_FRONT) * share
  const room = above(rest, field, (hz) => lift + punchRingDb(hz, at, ring))
  fillBetween(ctx, room, rest, colours.accent, 0.3)
  if (state.lift + state.ring > 0.03) {
    const front = above(rest, field, (hz) => state.lift + punchRingDb(hz, at, state.ring))
    fillBetween(ctx, front, rest, colours.accent, 0.85)
  }

  // The curve as it is set, and as it is now: held down, and thick where it bends.
  trace(ctx, rest, { colour: colours.ink, width: 1, alpha: INK.back })
  const down = (-state.turn / (2 * DESK_DB)) * field.h
  const bent = 44 * punchBent(state.lean)
  const full = 5 * Math.min(1, state.core)
  const core = punchCoreHz(frame.value('iron'))
  const gains = followRegions(state.regions, frame, PUNCH_REGIONS)
  const now = above(rest, field, (hz) => regionsDb(hz, PUNCH_REGIONS, gains)).map(
    ([x, y]): Point => [x, Math.min(y + down, field.y + field.h + 2)],
  )
  brushed(
    frame,
    now,
    (index) => {
      const hz = hzOfX(now[index][0], field)
      const under = 1 / Math.hypot(1, hz / MIDDLE_HZ)
      const carried = CARRIED * (state.bars[Math.floor((now[index][0] - field.x) / BAR)] ?? 0)
      return 2 + Math.min(10, carried + bent * under + full * Math.min(1, core / hz))
    },
    colours.ink,
  )

  for (const point of punchHandles(frame)) {
    if (point.key === 'strip') continue
    handle(frame, point.x, point.y, {
      hot: frame.hot === point.key,
      radius: point.key === 'front' ? 2.5 : 3.5,
    })
  }

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(state.turn))
  drawLamp(frame, layout, gainToDb(state.level), clamp(12 * punchBent(state.lean), 0, 1))
}

export const PUNCH_DESK_FACES: Readonly<Record<'punch-desk', PlateFace>> = {
  'punch-desk': {
    display: plateDisplay<PunchState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'amount',
        'low',
        'lowAt',
        'middle',
        'middleAt',
        'high',
        'highAt',
        'shelves',
        'snap',
        'iron',
      ],
      live: { meters: true, signal: true, spectrum: true },
      info: 'The curve of the equaliser, which every stroke hits. The front leaps over it; then the supply gives way and the heavy line sinks by what is held back, thick where the sound is and thicker as it bends. Drag the bands, the front or the strip at the foot.',
      init: () => ({
        bars: [],
        caps: [],
        left: [],
        turn: 0,
        lean: 0,
        core: 0,
        lift: 0,
        ring: 0,
        level: 0,
        regions: [],
      }),
      draw,
      handles: punchHandles,
    }),
    face: ['gain', 'snap', 'amount', 'iron'],
    labels: { middleAt: 'Mid at', middle: 'Mid' },
  },
}
