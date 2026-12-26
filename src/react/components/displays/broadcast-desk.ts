// The display of Broadcast Desk: an even line under a limit it never passes.
//
// The thin line is the equaliser's curve as the knobs set it, with a point on
// each band. The heavy line is what the desk makes of the sound now: the same
// curve, a little higher in the lows by what the iron gives them, and turned
// up or down as a whole by the supply and the limiter. Straight over it lies
// the limit. How far it is from the highest hill of the line is the room that
// is left before the limiter works, so it comes down as the sound grows; when
// it touches, the line gives way under it and stays under it, and comes back
// when there is room again. What of the set curve stands out over the limit
// cannot pass: it is in the second ink. Between the two the air is drawn as a few even lines, flat under the
// limit and shaped like the curve over the curve. They are wide apart while
// there is room and close together where there is none.
//
// At rest it shows a sound that peaks 12 dB under full scale. The arithmetic
// is in `broadcast-desk-law.ts`; what moves is what the device reports.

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
  lerp,
  rule,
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
  BASS_HZ,
  BROADCAST_REGIONS,
  TREBLE_HZ,
  broadcastCurveDb,
  broadcastLift,
  heldAt,
  heldNow,
  liftDb,
} from './broadcast-desk-law'
import { bandHandles, deskCurve, drawScale } from './desk-curve'
import {
  deskLayout,
  deskY,
  drawLamp,
  drawPlace,
  drawReading,
  sane,
  stripHandle,
} from './desk-parts'
import { followRegions, regionsAtRest, regionsDb, type RegionGains } from './desk-regions'

/** The peak of the sound a desk at rest is drawn for, in dBFS. */
export const REST_PEAK_DB = -12
/** The lines of air between the curve and the limit. */
const AIR = 5

/** The highest hill of the curve, in dB, with what the iron gives the lows: that is what comes to the limiter. */
export function hillDb(
  view: DisplayView,
  lift = broadcastLift(view, 0),
  gains?: RegionGains,
): number {
  let top = -Infinity
  for (let hz = 20; hz < 20001; hz *= 1.12)
    top = Math.max(
      top,
      broadcastCurveDb(view, hz) +
        liftDb(hz, lift) +
        (gains ? regionsDb(hz, BROADCAST_REGIONS, gains) : 0),
    )
  return top
}

/** What the desk does with the sound a display at rest is drawn for. */
const restHold = (view: DisplayView, hill: number, limit?: number) =>
  heldAt(view, REST_PEAK_DB + view.value('gain') + hill, limit)

const standingDb = (view: DisplayView): number =>
  hillDb(view, undefined, regionsAtRest(view, BROADCAST_REGIONS))

/** Where the limit lies at rest, in the field's dB. */
export function restLimitDb(
  view: DisplayView,
  limit?: number,
  hill = hillDb(view),
  stands = standingDb(view),
): number {
  const { turn, room } = restHold(view, hill, limit)
  // The balance comes behind the limiter: it moves the line and what stands under it as one.
  return stands + turn + room
}

// --- What can be dragged ---------------------------------------------------------

function limitHandle(view: DisplayView): DisplayHandle {
  const { field } = deskLayout(view)
  const spec = view.spec('limit')
  const hill = hillDb(view)
  const stands = standingDb(view)
  // With no limiter there is no line: its point waits where the limiter would begin.
  const y = (limit: number): number =>
    deskY(restLimitDb(view, Math.max(limit, 1e-3), hill, stands), field)
  const at = y(view.value('limit'))
  const seen = clamp(at, field.y, field.y + field.h)
  return {
    key: 'limit',
    name: 'Limit',
    x: field.x + field.w - 3,
    y: seen,
    drag: (_, to, hold) => {
      let low = spec?.min ?? 0
      let high = spec?.max ?? 30
      // With nothing of the desk heard no setting moves the line: the hand goes along the field.
      if (Math.abs(y(high) - y(1)) < 1) {
        const from = hold ? (hold.from ??= view.value('limit')) : view.value('limit')
        return { limit: clamp(from + ((to - seen) / field.h) * (high - low), low, high) }
      }
      const past = hold ? (hold.past ??= at - seen) : at - seen
      for (let n = 0; n < 14; n++) {
        const middle = (low + high) / 2
        if (y(middle) < to + past) low = middle
        else high = middle
      }
      return { limit: (low + high) / 2 }
    },
    reset: () => ({ limit: spec?.default ?? 0 }),
  }
}

function broadcastHandles(view: DisplayView): readonly DisplayHandle[] {
  const at = view.spec('presenceAt')
  const near = (hz: number): number => clamp(hz, at?.min ?? 150, at?.max ?? 7000)
  const bands = bandHandles(
    view,
    [
      { gain: 'bass', name: 'Bass', hz: BASS_HZ, share: 0.5 },
      {
        gain: 'presence',
        name: 'Presence',
        hz: near(view.value('presenceAt')),
        share: 1,
        move: (hz) => ({ presenceAt: near(hz) }),
        moved: near,
        places: ['presenceAt', 'narrow'],
      },
      { gain: 'treble', name: 'Treble', hz: TREBLE_HZ, share: 0.5 },
    ],
    (hz, without) => broadcastCurveDb(view, hz, without),
  ).map((band): DisplayHandle =>
    band.key === 'presence'
      ? {
          ...band,
          wheel: (steps) => ({ narrow: clamp(view.value('narrow') + steps * 0.05, 0, 1) }),
        }
      : band,
  )
  return [...bands, limitHandle(view), stripHandle(view)]
}

// --- One frame ---------------------------------------------------------------------------

interface BroadcastState {
  /** 0 at rest and 1 while there is sound: which of the two is drawn. */
  awake: number
  turn: number
  room: number
  flux: number
  stood: number
  level: number
  regions: number[]
}

/** What the desk does now, or would do at rest, or something between the two as a sound comes and goes. */
function listen(frame: DisplayFrame<BroadcastState>, hill: number): void {
  const { state, dt, powered } = frame
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  const peak = signal?.peak ?? 0
  state.level = follow(state.level, peak, dt, 0.005, 0.15)
  state.awake = follow(state.awake, peak > 0.001 ? 1 : 0, dt, 0.08, 0.6)
  const rest = restHold(frame, hill)
  const now =
    powered && peak > 0.001
      ? heldNow(
          frame,
          sane(frame.meter('turn'), -48, 24),
          sane(frame.meter('reduction'), -48, 0),
          sane(frame.meter('stands'), 0, 100),
        )
      : rest
  // The limit comes down with the sound and goes up as one breathes out.
  state.turn = follow(state.turn, now.turn, dt, 0.12, 0.03)
  state.room = follow(state.room, Math.min(now.room, 24), dt, 0.35, 0.03)
  const flux = powered ? sane(frame.meter('flux'), 0, 4) : 0
  state.flux = follow(state.flux, flux, dt, 0.01, 0.15)
  state.stood = follow(state.stood, Math.min(flux, 1), dt, 0.04, 0.4)
}

/** A curve over the field, one point for every second pixel, on past its foot where it falls away. */
const lineOf = (field: Box, db: (hz: number) => number): Point[] =>
  deskCurve(field, db, -60, Infinity)

function draw(frame: DisplayFrame<BroadcastState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  const rest = hillDb(frame)
  if (frame.dt === 0 && state.awake === 0) Object.assign(state, restHold(frame, rest))
  listen(frame, rest)
  const layout = deskLayout(frame)
  const { field } = layout
  drawScale(frame, field)

  const lift = broadcastLift(frame, state.stood)
  const set = lineOf(field, (hz) => broadcastCurveDb(frame, hz))
  const gains = followRegions(state.regions, frame, BROADCAST_REGIONS)
  const now = lineOf(
    field,
    (hz) =>
      broadcastCurveDb(frame, hz) +
      liftDb(hz, lift) +
      regionsDb(hz, BROADCAST_REGIONS, gains) +
      state.turn,
  )
  const limitY = deskY(hillDb(frame, lift, gains) + state.turn + state.room, field)

  const sky: Box = { x: 0, y: field.y - 1, w: frame.width, h: field.h + 3 }
  clipped(ctx, sky, () => {
    // What is held back: the part of the set curve that stands out over the limit.
    const over = set.map(([x, y]): Point => [x, Math.min(y, limitY)])
    const flat = set.map(([x]): Point => [x, limitY])
    if (state.awake > 0.02 && over.some(([, y]) => y < limitY - 0.2))
      fillBetween(ctx, over, flat, colours.accent, 0.9 * state.awake)

    for (let n = 1; n < AIR; n++) {
      const line = now.map(([x, y]): Point => [x, lerp(y, limitY, n / AIR)])
      trace(ctx, line, { colour: colours.ink, width: 0.75, alpha: 0.72 - 0.4 * (n / AIR) })
    }
    trace(ctx, set, { colour: colours.ink, width: 1, alpha: INK.back })
    trace(ctx, now, { colour: colours.ink, width: 2.25 })
  })
  if (limitY > field.y - 1)
    rule(ctx, field.x, limitY, field.x + field.w, limitY, { colour: colours.ink, width: 1.25 })

  for (const point of broadcastHandles(frame)) {
    if (point.key === 'strip') continue
    // The limit's point stays where the knob is; a thread goes from it to where the limit is now.
    if (point.key === 'limit')
      rule(ctx, point.x, Math.max(limitY, field.y), point.x, point.y, {
        colour: colours.ink,
        alpha: INK.back,
      })
    handle(frame, point.x, point.y, {
      hot: frame.hot === point.key,
      radius: point.key === 'limit' ? 2.5 : 3.5,
    })
  }

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(state.turn))
  drawLamp(frame, layout, gainToDb(state.level), clamp(state.flux ** 2, 0, 1))
}

export const BROADCAST_DESK_FACES: Readonly<Record<'broadcast-desk', PlateFace>> = {
  'broadcast-desk': {
    display: plateDisplay<BroadcastState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'gain',
        'amount',
        'iron',
        'lowCut',
        'bass',
        'presence',
        'presenceAt',
        'narrow',
        'treble',
        'limit',
        'ratio',
      ],
      live: { meters: true, signal: true },
      info: 'The curve of the equaliser under the limit. The limit comes down as the sound grows; when it touches, the heavy line gives way and what is held back stands out over it. Drag the bands, the limit at the right or the strip at the foot.',
      init: () => ({ awake: 0, turn: 0, room: 0, flux: 0, stood: 0, level: 0, regions: [] }),
      draw,
      handles: broadcastHandles,
    }),
    face: ['gain', 'limit', 'iron', 'lean'],
    labels: { presenceAt: 'Centre' },
  },
}
