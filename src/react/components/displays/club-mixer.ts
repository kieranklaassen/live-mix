// The display of Club Mixer: three blocks for the hands, and a curtain that
// passes over them.
//
// The curve of the isolator, cut at its two corners, stands on the floor of
// the field as three blocks: the lows, the middle and the highs. Up, a block
// towers; thrown down it is gone, and only its place on the floor is left.
// The sweep is a curtain at either side. It is drawn over the blocks from the
// right as the filter closes and from the left as it empties, and its hem
// rides on the peak the filter sings with.
//
// The thin line is where the knobs put the curve. The heavy caps of the
// blocks are where the desk has it now: each sinks by what its own amplifier
// holds back, and the lows ring up as the supply gives way. They are as heavy
// as there is circuit, which is what Amount says. The second ink fills what
// lies between. Inside a block stands the sound that comes out of its part of
// the band.
//
// The arithmetic is in `club-mixer-law.ts` and is the device's own.

import {
  INK,
  clamp,
  clipped,
  crisp,
  dbOfY,
  dbText,
  fillBetween,
  fillRect,
  fillTo,
  follow,
  gainToDb,
  ground,
  handle,
  hzOfX,
  rule,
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
import {
  CLUB_REGIONS,
  closeHz,
  closeTurn,
  clubCurveDb,
  clubGain,
  clubNowDb,
  clubParts,
  clubPlace,
  emptyHz,
  emptyTurn,
  isolatorDb,
  peakDb,
  peakOf,
  type ClubLean,
} from './club-mixer-law'
import { deskCurve, drawScale } from './desk-curve'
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

// --- What can be dragged ---------------------------------------------------------

/** From here down a block goes to the floor over what is left of the field: the last half of its knob. */
const THROWN = -0.5
/** Within so many dB of the middle a knob falls into it, as its notch does. */
const NOTCH_DB = 0.7
/** So many pixels across before a hand that throws a block also moves its corner. */
const FIRM = 7

/** Where a block's top stands for a place of its knob. */
export function clubBlockY(place: number, field: Box): number {
  if (place >= THROWN) return deskY(gainToDb(clubGain(place)), field)
  const from = deskY(gainToDb(clubGain(THROWN)), field)
  return from + ((THROWN - place) / (1 + THROWN)) * (field.y + field.h - from)
}

export function clubBlockPlace(y: number, field: Box): number {
  const from = clubBlockY(THROWN, field)
  if (y > from)
    return Math.max(-1, THROWN - ((y - from) / (field.y + field.h - from)) * (1 + THROWN))
  const db = dbOfY(y, field, DESK_DB, -DESK_DB)
  return Math.abs(db) < NOTCH_DB ? 0 : clubPlace(db)
}

/** The middle of a stretch of the scale, by octaves. */
const between = (from: number, to: number): number => Math.sqrt(from * to)

function blockHandle(
  view: DisplayView,
  key: string,
  name: string,
  hz: number,
  corner?: { param: string; at(hz: number): number },
): DisplayHandle {
  const { field } = deskLayout(view)
  const x = deskX(hz, field)
  return {
    key,
    name,
    x,
    y: clubBlockY(view.value(key), field),
    drag: (to, y, hold?: DisplayHold) => {
      const set: Record<string, number> = { [key]: clubBlockPlace(y, field) }
      if (!corner) return set
      // A throw is up and down: the corner goes along only once the hand means it.
      let at = to
      if (hold) {
        const from = (hold.from ??= x)
        if (Math.abs(to - from) > FIRM) hold.free ??= Math.sign(to - from) * FIRM
        if (hold.free === undefined) return set
        at = to - hold.free
      }
      const spec = view.spec(corner.param)
      set[corner.param] = clamp(corner.at(hzOfX(at, field)), spec?.min ?? 20, spec?.max ?? 20000)
      return set
    },
    reset: () => ({
      [key]: 0,
      ...(corner && { [corner.param]: view.spec(corner.param)?.default ?? 1000 }),
    }),
  }
}

/** The hem of a curtain: across is how far it is drawn, up and down how the filter sings. */
function hemHandle(view: DisplayView, closes: boolean): DisplayHandle {
  const { field } = deskLayout(view)
  const sweep = view.value('sweep')
  const hz = closes ? closeHz(Math.max(0, -sweep)) : emptyHz(Math.max(0, sweep))
  const under = (at: number): number =>
    isolatorDb(at, view.value('lowCorner'), view.value('highCorner'), clubParts(view))
  const y = deskY(under(hz) + peakDb(view.value('sweepPeak')), field)
  const seen = clamp(y, field.y, field.y + field.h)
  return {
    key: closes ? 'close' : 'empty',
    name: closes ? 'Close' : 'Empty',
    x: deskX(hz, field),
    y: seen,
    drag: (x, to, hold?: DisplayHold) => {
      const past = hold ? (hold.past ??= y - seen) : y - seen
      const at = hzOfX(x, field)
      const turn = closes ? closeTurn(at) : emptyTurn(at)
      return {
        sweep: turn < 0.01 ? 0 : closes ? -turn : turn,
        sweepPeak: peakOf(dbOfY(to + past, field, DESK_DB, -DESK_DB) - under(at)),
      }
    },
    reset: () => ({ sweep: 0, sweepPeak: view.spec('sweepPeak')?.default ?? 0.5 }),
  }
}

function clubHandles(view: DisplayView): readonly DisplayHandle[] {
  const low = view.value('lowCorner')
  const high = view.value('highCorner')
  const sweep = view.value('sweep')
  return [
    blockHandle(view, 'lows', 'Lows', between(20, low), {
      param: 'lowCorner',
      at: (hz) => (hz * hz) / 20,
    }),
    blockHandle(view, 'middle', 'Middle', between(low, high)),
    blockHandle(view, 'highs', 'Highs', between(high, 20000), {
      param: 'highCorner',
      at: (hz) => (hz * hz) / 20000,
    }),
    // One knob draws both: while one curtain is out, the other has no hem to take.
    ...(sweep <= 0 ? [hemHandle(view, true)] : []),
    ...(sweep >= 0 ? [hemHandle(view, false)] : []),
    stripHandle(view),
  ]
}

// --- The state, and what is heard ---------------------------------------------------

interface ClubState extends ClubLean {
  held: [number, number, number]
  bent: number
  level: number
  regions: number[]
  /** How full each block is, 0 to 1. */
  full: [number, number, number]
}

/** From where to where the sound of a part fills its block, in dB: a mix has less in it the higher it goes. */
const FULL_DB = [-12, -16, -28] as const
const RANGE_DB = 42
const SILENT_DB = -120

/** The sound between two frequencies, in dB, from the spectrum of what comes out. */
function bandDb(frame: DisplayFrame<ClubState>, from: number, to: number): number {
  const bins = frame.signal?.spectrum
  const binHz = frame.signal?.binHz ?? 0
  if (!bins || binHz <= 0) return SILENT_DB
  let power = 0
  const last = Math.min(bins.length - 1, Math.floor(to / binHz))
  for (let n = Math.max(1, Math.round(from / binHz)); n <= last; n++) power += 10 ** (bins[n] / 10)
  return power > 0 && Number.isFinite(power) ? 10 * Math.log10(power) : SILENT_DB
}

const PARTS = ['lowsHeld', 'middleHeld', 'highsHeld'] as const

function listen(frame: DisplayFrame<ClubState>, edges: readonly number[]): void {
  const { state, dt, powered } = frame
  const read = (name: string, most: number): number =>
    powered ? clamp(frame.meter(name) || 0, 0, most) : 0
  PARTS.forEach((name, part) => {
    state.held[part] = follow(state.held[part], read(name, 30), dt, 0.012, 0.05)
    const level = powered ? bandDb(frame, edges[part], edges[part + 1]) : SILENT_DB
    const full = clamp(1 + (level - FULL_DB[part]) / RANGE_DB, 0, 1)
    state.full[part] = follow(state.full[part], full, dt, 0.01, 0.16)
  })
  const turn = powered ? clamp(frame.meter('turn') || 0, -12, 12) : 0
  state.turn = follow(state.turn, turn, dt, 0.12, 0.12)
  state.swell = follow(state.swell, read('swell', 12), dt, 0.012, 0.05)
  state.damped = follow(state.damped, read('damped', 4), dt, 0.02, 0.06)
  state.bent = follow(state.bent, read('bent', 1), dt, 0, 0.06)
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  state.level = follow(state.level, signal?.peak ?? 0, dt, 0.005, 0.15)
}

// --- One frame ----------------------------------------------------------------------

/** The part of a curve from one place to another, with a point on both. */
function piece(curve: readonly Point[], from: number, to: number): Point[] {
  const at = (x: number): Point => {
    const next = curve.findIndex((point) => point[0] >= x)
    if (next <= 0) return [x, curve[next === 0 ? 0 : curve.length - 1][1]]
    const [ax, ay] = curve[next - 1]
    const [bx, by] = curve[next]
    return [x, ay + ((by - ay) * (x - ax)) / (bx - ax)]
  }
  return [at(from), ...curve.filter(([x]) => x > from && x < to), at(to)]
}

/** The folds of a curtain, and how near they come to one another. */
const FOLDS = 9
const FOLD = 4

/** A curtain from the field's edge to its hem: upright folds, which open as it is drawn. */
function drawCurtain(
  frame: DisplayFrame<ClubState>,
  field: Box,
  hem: number,
  closes: boolean,
): void {
  const edge = closes ? field.x + field.w : field.x
  const way = closes ? -1 : 1
  const wide = Math.abs(hem - edge)
  const folds = Math.min(FOLDS, 1 + Math.floor(wide / FOLD))
  for (let fold = 0; fold < folds; fold++) {
    const x = edge + way * wide * (folds > 1 ? (fold / (folds - 1)) ** 0.8 : 1)
    rule(frame.ctx, x, field.y, x, field.y + field.h, {
      colour: frame.colours.ink,
      alpha: fold === folds - 1 ? INK.text : INK.rule,
    })
  }
}

/** Half of the gap between two blocks, in pixels. */
const GAP = 1.5

function draw(frame: DisplayFrame<ClubState>): void {
  const { ctx, colours, state } = frame
  const layout = deskLayout(frame)
  const { field } = layout
  const foot = field.y + field.h
  const edges = [20, frame.value('lowCorner'), frame.value('highCorner'), 20000]
  ground(frame)
  listen(frame, edges)
  drawScale(frame, field)

  const set = deskCurve(field, (hz) => clubCurveDb(frame, hz))
  const gains = followRegions(state.regions, frame, CLUB_REGIONS)
  const now = deskCurve(
    field,
    (hz) => clubNowDb(frame, hz, state) + regionsDb(hz, CLUB_REGIONS, gains),
  )
  const sweep = frame.value('sweep')

  clipped(ctx, { x: field.x, y: field.y - 2, w: field.w, h: field.h + 2 }, () => {
    for (let part = 0; part < 3; part++) {
      const from = deskX(edges[part], field) + (part > 0 ? GAP : 0)
      const to = deskX(edges[part + 1], field) - (part < 2 ? GAP : 0)
      const top = piece(now, from, to)
      fillRect(ctx, { x: from, y: foot - 1, w: to - from, h: 1 }, colours.ink, INK.back)
      fillTo(ctx, top, foot + 8, colours.ink, INK.fill)
      const high = Math.min(...top.map(([, y]) => y))
      if (high < foot && state.full[part] > 0.01) {
        const fill = foot - state.full[part] * (foot - high)
        fillTo(
          ctx,
          top.map(([x, y]): Point => [x, Math.max(y, fill)]),
          foot + 8,
          colours.ink,
          1,
        )
      }
      fillBetween(ctx, piece(set, from, to), top, colours.accent, 1)
      trace(ctx, top, { colour: colours.ink, width: 1 + 1.5 * frame.value('amount') })
    }
    trace(ctx, set, { colour: colours.ink, width: 1, alpha: INK.back })
    // What the curtain hides is still where the hands left it.
    if (sweep !== 0) {
      const parts = clubParts(frame)
      const behind = deskCurve(field, (hz) => isolatorDb(hz, edges[1], edges[2], parts))
      trace(ctx, behind, { colour: colours.ink, width: 1, dash: [1.5, 3] })
    }
  })
  drawCurtain(frame, field, deskX(closeHz(Math.max(0, -sweep)), field), true)
  drawCurtain(frame, field, deskX(emptyHz(Math.max(0, sweep)), field), false)

  for (const point of clubHandles(frame)) {
    if (point.key === 'strip') continue
    const hem = point.key === 'close' || point.key === 'empty'
    handle(frame, crisp(point.x), point.y, {
      hot: frame.hot === point.key,
      radius: hem ? 2.5 : 3.5,
    })
  }

  drawPlace(frame, layout)
  const share = Math.min(frame.value('amount'), 1)
  if (frame.signal && frame.powered)
    drawReading(frame, layout, dbText(state.turn - share * Math.max(...state.held)))
  drawLamp(frame, layout, gainToDb(state.level), clamp(10 * state.bent, 0, 1))
}

export const CLUB_MIXER_FACES: Readonly<Record<'club-mixer', PlateFace>> = {
  'club-mixer': {
    display: plateDisplay<ClubState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'amount',
        'lows',
        'middle',
        'highs',
        'lowCorner',
        'highCorner',
        'sweep',
        'sweepPeak',
      ],
      live: { meters: true, signal: true, spectrum: true },
      info: 'Three blocks: the lows, the middle and the highs. Throw one down and it is gone. A curtain from either side is the sweep, its hem as high as it sings. The caps sink by what the amplifiers hold back. Drag a block, a hem or the strip at the foot.',
      init: () => ({
        held: [0, 0, 0],
        full: [0, 0, 0],
        turn: 0,
        swell: 0,
        damped: 0,
        bent: 0,
        level: 0,
        regions: [],
      }),
      draw,
      handles: clubHandles,
    }),
    face: ['gain', 'lows', 'middle', 'highs'],
    labels: { lowCorner: 'Low at', highCorner: 'High at', sweepPeak: 'Peak' },
  },
}
