// The display of Cassette Desk: the equaliser's curve as a line that was put on
// a tape and copied.
//
// The thin line is the curve as the knobs set it, with a point on each band.
// The heavy line is what comes off the tape now: the same curve with the bump
// and the lost top of each pass, sunk or lifted by what the desk makes of the
// level, and closed further on top by the highs the sound rubs off. It is
// drawn as a tape carries it. It runs from the left to the right, twice as
// fast at the fast speed, and lies as far off its place as the deck pulled
// wrongly when that piece passed the head. Wear eats at its edges, the highs
// first, and a flaw bites through it and travels on with the tape. Its two
// halves are the left and the right side, and what leaks closes the gap
// between them.
//
// Under it, in the second ink, lies the copy it was made from, which is where
// a steady deck would have put it: it shows where the line is off its place or
// bitten. Each bounce lays one more under it. The hiss is dust round the line,
// as much as comes through at the moment.
//
// The arithmetic is the device's own (`cassette-desk-law.ts`). What moves is
// what the device reports: the pace of its tape, its flaws, what it makes of
// the level and of the highs, and how much hiss it lets through.

import {
  INK,
  clamp,
  dbText,
  dice,
  dot,
  fillBetween,
  follow,
  gainToDb,
  ground,
  handle,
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
  CASSETTE_HIGH_HZ,
  CASSETTE_LOW_HZ,
  CASSETTE_REGIONS,
  cassetteCurveDb,
  cassetteCut,
  cassetteHissDb,
  cassetteLeakDb,
  cassettePasses,
  cassetteThrough,
  cassetteWholeDb,
  tapeShare,
} from './cassette-desk-law'
import {
  freshTape,
  grain,
  roll,
  sane,
  swing,
  tapeOver,
  type Piece,
  type TapeState,
} from './cassette-desk-tape'
import { bandHandles, deskCurve, drawScale } from './desk-curve'
import {
  DESK_DB,
  deskLayout,
  deskY,
  drawLamp,
  drawPlace,
  drawReading,
  stripHandle,
} from './desk-parts'
import { followRegions, regionsDb, type RegionGains } from './desk-regions'

// --- What can be dragged ---------------------------------------------------------

const cassetteHandles = (view: DisplayView): readonly DisplayHandle[] => [
  ...bandHandles(
    view,
    [
      { gain: 'low', name: 'Low', hz: CASSETTE_LOW_HZ, share: 0.5 },
      { gain: 'high', name: 'High', hz: CASSETTE_HIGH_HZ, share: 0.5 },
    ],
    (hz, without) => cassetteCurveDb(view, hz, without),
  ),
  stripHandle(view),
]

/** The tape, and the readings on their way to where the device has them now. */
interface CassetteState extends TapeState {
  turn: number
  dull: number
  through: number
  level: number
  regions: number[]
}

// --- The line ---------------------------------------------------------------------------

/** How thick each half of the line is, how far apart the two are, and a copy under them, in pixels. */
const HALF = 2.6
const GAP = 1.4
const COPY = 1.7

/** Where the line would run over each piece on an even deck. */
function placed(
  frame: DisplayFrame<CassetteState>,
  field: Box,
  pieces: readonly Piece[],
  passes: number,
  dull: number,
): number[] {
  const { turn, regions } = frame.state
  const gains = regions as unknown as RegionGains
  return pieces.map(({ hz }) => {
    const db =
      turn + cassetteWholeDb(frame, hz, passes, dull) + regionsDb(hz, CASSETTE_REGIONS, gains)
    return deskY(Math.max(db, -2 * DESK_DB), field)
  })
}

/** A stroke between two edges that are eaten, and that ends where it leaves the field. */
function stroke(
  frame: DisplayFrame<CassetteState>,
  field: Box,
  pieces: readonly Piece[],
  edges: (piece: Piece, index: number) => readonly [number, number],
  colour: string,
): void {
  const last = pieces.length - 1
  const upper: Point[] = []
  const lower: Point[] = []
  pieces.forEach((piece, index) => {
    const [top, foot] = edges(piece, index)
    const middle = (top + foot) / 2
    const room = clamp(Math.min(middle - field.y + 2, field.y + field.h - middle) / 4, 0, 1)
    const end = clamp((Math.min(index, last - index) + 0.4) / 2, 0, 1)
    const half = Math.max(0, (foot - top) / 2) * room * end
    upper.push([piece.x, middle - half])
    lower.push([piece.x, middle + half])
  })
  fillBetween(frame.ctx, upper, lower, colour, 1)
}

/**
 * The copies the line was made from, the oldest first: the line of a steady deck, then
 * one for each time the sound was copied on, off its place by more and with less of its top.
 */
function drawCopies(
  frame: DisplayFrame<CassetteState>,
  field: Box,
  pieces: readonly Piece[],
): void {
  const passes = cassettePasses(frame)
  let places: number[] = []
  for (let copy = 0; copy < passes; copy++) {
    if (copy !== 1) places = placed(frame, field, pieces, Math.max(copy, 1), 0)
    // Wandering adds up as chance does.
    const off = Math.sqrt(copy / passes)
    stroke(
      frame,
      field,
      pieces,
      ({ pace, at, worn }, index) => {
        const y = places[index] + swing(pace * off)
        const half = COPY * (1 - 0.5 * worn * grain(at + 40 * copy, 5))
        return [y - half, y + half]
      },
      frame.colours.accent,
    )
  }
}

/** The line as it is now, in two halves; `places` is where a steady deck would have it. */
function drawLine(
  frame: DisplayFrame<CassetteState>,
  field: Box,
  pieces: readonly Piece[],
  places: readonly number[],
): void {
  for (const side of [-1, 1]) {
    stroke(
      frame,
      field,
      pieces,
      ({ hz, at, pace, flaw, worn }, index) => {
        const y = places[index] + swing(pace)
        const apart = 0.5 * GAP * clamp((-12 - cassetteLeakDb(frame, hz)) / 30, 0, 1)
        const eaten = (edge: number): number => {
          const rough = grain(at, edge)
          return HALF * clamp(2.6 * worn * (rough - 0.34) + flaw * (0.5 + 1.2 * rough), 0, 1)
        }
        const inner = y + side * apart
        const outer = inner + side * (HALF - eaten(side))
        return side < 0 ? [outer, inner] : [inner, outer]
      },
      frame.colours.ink,
    )
  }
}

/** The hiss, as dust that lies round the line and thins out away from it. */
function drawDust(
  frame: DisplayFrame<CassetteState>,
  field: Box,
  pieces: readonly Piece[],
  places: readonly number[],
): void {
  const { ctx, colours } = frame
  const much = clamp((cassetteHissDb(frame, frame.state.through) + 92) / 48, 0, 1)
  if (much <= 0) return
  pieces.forEach(({ x, at }, index) => {
    const n = Math.floor(at)
    for (let grainOf = 0; grainOf < 2; grainOf++) {
      const seen = much - dice(n & 4095, 31 + grainOf)
      if (seen <= 0) continue
      const away = (dice(n & 4095, 41 + grainOf) * 2 - 1) * (6 + 22 * dice(n & 4095, 51 + grainOf))
      const y = places[index] + away
      if (y < field.y || y > field.y + field.h) continue
      dot(
        ctx,
        x,
        y,
        0.3 + 0.5 * clamp(3 * seen, 0, 1) * dice(n & 4095, 61 + grainOf),
        colours.accent,
      )
    }
  })
}

// --- One frame ---------------------------------------------------------------------------

function listen(frame: DisplayFrame<CassetteState>): void {
  const { state, dt, powered } = frame
  const signal = powered ? (frame.signal?.input ?? frame.signal?.output) : undefined
  const peak = signal?.peak ?? 0
  const sounding = peak > 0.0003
  state.level = follow(state.level, peak, dt, 0.005, 0.15)
  const read = (name: string): number => (sounding ? sane(frame.meter(name)) : 0)
  state.turn = follow(state.turn, clamp(read('turn'), -24, 24), dt, 0.04, 0.06)
  state.dull = follow(state.dull, clamp(read('dull'), 0, 8), dt, 0.03, 0.08)
  // At rest the dust lies as a sound at home level would let it through.
  const through = sounding ? clamp(sane(frame.meter('through')), 0, 4) : cassetteThrough(frame)
  state.through = dt === 0 && !sounding ? through : follow(state.through, through, dt, 0.03, 0.12)
  roll(frame, sounding)
}

function draw(frame: DisplayFrame<CassetteState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  listen(frame)
  followRegions(state.regions, frame, CASSETTE_REGIONS)
  const layout = deskLayout(frame)
  const { field } = layout
  drawScale(frame, field)

  const pieces = tapeOver(frame, field, state.dull)
  const places = placed(frame, field, pieces, cassettePasses(frame), state.dull)
  drawDust(frame, field, pieces, places)
  if (tapeShare(frame) > 0) drawCopies(frame, field, pieces)
  const set = deskCurve(field, (hz) => cassetteCurveDb(frame, hz))
  trace(ctx, set, { colour: colours.ink, width: 1, alpha: INK.text })
  drawLine(frame, field, pieces, places)

  for (const point of cassetteHandles(frame))
    if (point.key !== 'strip') handle(frame, point.x, point.y, { hot: frame.hot === point.key })

  drawPlace(frame, layout)
  if (frame.signal && frame.powered) drawReading(frame, layout, dbText(state.turn))
  drawLamp(frame, layout, gainToDb(state.level), clamp(10 * cassetteCut(frame, state.level), 0, 1))
}

export const CASSETTE_DESK_FACES: Readonly<Record<'cassette-desk', PlateFace>> = {
  'cassette-desk': {
    display: plateDisplay<CassetteState>({
      place: 'window',
      columns: 2,
      params: [
        'place',
        'strip',
        'gain',
        'amount',
        'low',
        'high',
        'tape',
        'speed',
        'wow',
        'wear',
        'bounces',
        'leak',
        'hiss',
      ],
      live: { meters: true, signal: true },
      info: 'The curve of the equaliser as it comes off the tape. It wanders as the deck pulls, wear and flaws bite into it, and every bounce lays an older copy under it. The dust is the hiss that comes through now. Drag the two bands, or the strip at the foot.',
      init: () => ({ ...freshTape(), turn: 0, dull: 0, through: 1, level: 0, regions: [] }),
      draw,
      handles: cassetteHandles,
    }),
    face: ['gain', 'wow', 'wear', 'bounces'],
  },
}
