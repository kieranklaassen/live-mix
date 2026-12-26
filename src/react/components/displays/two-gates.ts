// The display of Two Gates: two eyes in the dark, and what ties them together.
//
// Each gate is a black leaf. A stroke throws its lids open on yellow light and
// they close as softly as the real gate does, as far as the loudness has gone
// down. In the opening is the wave itself, worked out as the core works it out
// (`two-gates-law.ts`): its folds multiply with the stroke and come undone as
// it dies, and the finer lines inside it are the ones that are still to come.
// Over each lid stand six rays, one for each cell of the folder, which grow as
// the cells wake. At rest the lids are shut on the wave of the next stroke.
//
// The second eye is as large as its oscillator is loud, and lies as much over
// or under the first as its note does. From it a thread runs to the first: it
// waves as far as Bend goes, a second one runs back for Bend Back, and beads
// on it are Ring. Under the two, when the pulse or the row strikes both, are
// its strokes.
//
// Two points can be dragged: the one that walks over the rays (Fold) and the
// one on the thread (Bend).

import {
  INK,
  clamp,
  dot,
  follow,
  ground,
  handle,
  rule,
  text,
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
import { levelFoot, meanOutShare, pitchName, type HeardLevel } from './instrument-parts'
import {
  drawEye,
  foldAcross,
  followGate,
  leaf,
  lidAt,
  rayPlace,
  RAYS_WIDE,
  slowHz,
  strokeFolds,
  tunedApart,
  voiceOf,
  type Eye,
  type GateNow,
} from './two-gates-eyes'
import {
  GATES_PARAMS,
  GATE_ROWS,
  OWN_KEY,
  PULSE,
  SLOW,
  STEPS_A_BEAT,
  gatesSettings,
  type GatesSettings,
} from './two-gates-law'

const PLAYS = ['Struck', 'Held']
const SECONDS = ['Together', 'Own key', 'Fixed', 'Slow']
/** The note the eyes dream of before one is played: D3. */
const HOME_HZ = 146.83

interface GatesState extends HeardLevel {
  gates: [GateNow, GateNow]
  apart: number
  /** Seconds the waves have been moving, and since the gates were last struck. */
  ran: number
  since: number
  sounding: boolean
  /** How much of the next wave the shut lids show: all of it once the gates have rested. */
  dream: number
}
const asleep = (): GateNow => ({ light: 0, folds: 0, hz: HOME_HZ, size: 1, rise: 0, phase: 0 })

export interface GatesLayout {
  first: Eye
  second: Eye
  /** Where the strokes of the pulse and of the row stand; null by hand. */
  strokes: Box | null
  foot: Box
}

/** Where everything stands: `size` and `rise` (octaves) are the second eye's against the first's. */
export function gatesLayout(
  view: Pick<DisplayView, 'width' | 'height'>,
  play: number,
  size: number,
  rise: number,
): GatesLayout {
  const box: Box = { x: 4, y: 4, w: view.width - 8, h: view.height - 8 }
  const foot = { x: box.x, y: box.y + box.h - 3, w: box.w, h: 3 }
  const struck = play >= PULSE
  const strokes = struck ? { x: box.x, y: foot.y - 15, w: box.w, h: 11 } : null
  const room = (strokes ? strokes.y : foot.y) - box.y - 3
  const gap = clamp(box.w * 0.14, 14, 40)
  const w = (box.w - gap - 2) / 4
  const shift = 0.045 * room
  const h = Math.min(0.72 * w, (room - 11) / 2 - shift)
  const y = box.y + 11 + shift + h + Math.max(0, (room - 11 - 2 * (shift + h)) / 2) - 1
  const lean = clamp(rise, -2, 2) * shift
  const scale = 0.6 + 0.4 * size
  return {
    first: { x: box.x + 1 + w, y: y + lean / 2, w, h },
    second: {
      x: box.x + 1 + 2 * w + gap + w * scale,
      y: y - lean / 2,
      w: w * scale,
      h: h * scale,
    },
    strokes,
    foot,
  }
}

const sizeOf = (set: GatesSettings): number => (set.second === SLOW ? 0 : set.level2)
/** The eyes as the knobs alone set them: where the handles stand. */
const atRest = (view: DisplayView, set: GatesSettings): GatesLayout =>
  gatesLayout(view, set.play, sizeOf(set), tunedApart(set, HOME_HZ) / 12)

/** How far the thread is drawn aside by a Bend of 0..1, in pixels. */
const THREAD = 13
const threadHigh = (bend: number): number => 2 + THREAD * bend

/** The thread between the eyes: what the second does to the first, and the first to the second. */
function drawThread(
  frame: DisplayFrame<GatesState>,
  at: GatesLayout,
  set: GatesSettings,
  apart: number,
): void {
  const { ctx, colours, state } = frame
  const from: Point = [at.first.x + at.first.w, at.first.y]
  const to: Point = [at.second.x - at.second.w, at.second.y]
  // As far as the thread can swing at this Bend, with the point that sets it on top.
  const reach = threadHigh(set.bend)
  const w = (to[0] - from[0]) / 2
  leaf(ctx, { x: from[0] + w, y: (from[1] + to[1]) / 2, w, h: reach }, reach)
  ctx.globalAlpha = INK.fill
  ctx.fillStyle = colours.ink
  ctx.fill()
  ctx.globalAlpha = 1
  const strand = (high: number, turns: number, phase: number): Point[] =>
    Array.from({ length: 49 }, (_, i) => {
      const t = i / 48
      const swing = high * lidAt(2 * t - 1) * Math.cos(2 * Math.PI * (turns * (t - 0.5) + phase))
      return [from[0] + 2 * t * w, from[1] + t * (to[1] - from[1]) - swing] as const
    })
  // Two notes that have a key each bend each other less.
  const held = set.second === OWN_KEY ? 1 - 0.85 * apart : 1
  const slow = set.second === SLOW
  const phase = state.ran * (slow ? slowHz(set) : 1.3)
  if (set.back > 0)
    trace(ctx, strand(THREAD * set.back * held, 1.5, -phase), {
      colour: colours.ink,
      width: 0.8,
      alpha: 0.7,
    })
  const main = strand(reach * held, slow ? 0.5 : 2, phase)
  trace(ctx, main, { colour: colours.ink, width: 1.6 })
  if (set.ring > 0)
    for (const i of [8, 16, 24, 32, 40])
      dot(ctx, main[i][0], main[i][1], 0.8 + 1.7 * set.ring, colours.ink)
}

/** A stroke as a small eye: shut and black, open on the light, or, where chance left it out, open on nothing. */
function drawStroke(
  { ctx, colours }: DisplayFrame<GatesState>,
  [x, y]: Point,
  size: number,
  lit: boolean,
  shut = true,
): void {
  leaf(ctx, { x, y, w: 1.75 * size, h: size }, size)
  ctx.fillStyle = lit ? colours.accent : shut ? colours.ink : colours.plate
  ctx.fill()
  ctx.strokeStyle = colours.ink
  ctx.lineWidth = 1.2
  ctx.stroke()
}

/** How many seconds of the pulse the picture shows. */
const PULSE_SECONDS = 2.4

/** The strokes of the pulse or the row, under both eyes, since each strikes both. */
function drawStrokes(
  frame: DisplayFrame<GatesState>,
  box: Box,
  set: GatesSettings,
  held: number,
): void {
  const { ctx, colours, state } = frame
  const middle = box.y + box.h / 2
  if (set.play === PULSE) {
    // Time runs through the middle, where the gates are struck.
    const every = 60 / (set.rate * STEPS_A_BEAT[clamp(set.steps, 0, 5)])
    const light = Math.max(state.gates[0].light, state.gates[1].light)
    const past = state.sounding ? Math.min(state.since, every) : 0
    rule(ctx, box.x, middle, box.x + box.w, middle, { colour: colours.ink, alpha: INK.rule })
    for (let k = -Math.ceil(PULSE_SECONDS / every); k <= PULSE_SECONDS / every; k++) {
      const x = box.x + box.w * (0.5 + (k * every - past) / PULSE_SECONDS)
      if (x < box.x + 4 || x > box.x + box.w - 4) continue
      const now = k === 0 && state.sounding
      drawStroke(frame, [x, middle], now ? 2.4 + 2.4 * Math.sqrt(light) : 1.8, now)
    }
    return
  }
  const row = GATE_ROWS[clamp(set.row, 0, GATE_ROWS.length - 1)]
  const marks = held === 1 ? row.alone : row.chord
  const now = state.sounding ? Math.round(frame.meter('step')) - 1 : -1
  const glows = Math.max(state.gates[0].light, state.gates[1].light) > 0.004
  const most = Math.max(...marks.map((mark) => mark?.[0] ?? 0), 1)
  const places = marks.map((mark, i): Point => [
    box.x + ((i + 0.5) * box.w) / marks.length,
    box.y + box.h - 3 - ((mark?.[0] ?? 0) / most) * (box.h - 6),
  ])
  trace(
    ctx,
    places.filter((_, i) => marks[i]),
    { colour: colours.ink, width: 0.8, alpha: INK.back },
  )
  marks.forEach((mark, i) => {
    const [x, y] = places[i]
    const here = i === now
    if (mark)
      drawStroke(frame, places[i], 1.7 + 1.6 * mark[1] + (here ? 1 : 0), here && glows, !here)
    else rule(ctx, x - 3, y, x + 3, y, { colour: colours.ink, alpha: here ? 1 : INK.back })
  })
}

/** Under the outer corners: the notes that sound, and at rest by hand how the two are played. */
function drawWords(frame: DisplayFrame<GatesState>, at: GatesLayout, set: GatesSettings): void {
  const { state } = frame
  if (!state.sounding && at.strokes) return
  const y = (at.strokes ?? at.foot).y - (at.strokes ? 1 : 5)
  const [first, second] = state.gates
  text(frame, state.sounding ? pitchName(first.hz) : PLAYS[set.play], 7, y)
  const heard = state.sounding && set.second !== SLOW
  text(frame, heard ? pitchName(second.hz) : SECONDS[set.second], frame.width - 7, y, {
    align: 'right',
  })
}

function gatesHandles(view: DisplayView): [DisplayHandle, DisplayHandle] {
  const set = gatesSettings((name) => view.value(name))
  const at = atRest(view, set)
  const [foldX, foldY] = rayPlace(at.first, foldAcross(set.fold), 0)
  const wide = 2 * RAYS_WIDE * at.first.w
  const x = (at.first.x + at.first.w + at.second.x - at.second.w) / 2
  const line = (at.first.y + at.second.y) / 2
  const high = line - threadHigh(set.bend)
  const hand = (hold: DisplayHold | undefined, name: string, value: number): number =>
    hold ? (hold[name] ??= value) : value
  return [
    {
      key: 'fold',
      name: 'Fold',
      x: foldX,
      y: foldY,
      drag: (px, _y, hold) => ({
        fold: clamp(hand(hold, 'fold', set.fold) + (px - hand(hold, 'x', foldX)) / wide, 0, 1),
      }),
      reset: () => ({ fold: view.spec('fold')?.default ?? 0.33 }),
    },
    {
      key: 'bend',
      name: 'Bend',
      x,
      y: high,
      drag: (_x, py, hold) => ({
        bend: clamp(hand(hold, 'bend', set.bend) - (py - hand(hold, 'y', high)) / THREAD, 0, 1),
      }),
      reset: () => ({ bend: view.spec('bend')?.default ?? 0.42 }),
    },
  ]
}

/** What the gates do now, read from the device; on a still draw and in silence, what the knobs make of a stroke. */
function followGates(frame: DisplayFrame<GatesState>, set: GatesSettings): void {
  const { state, dt } = frame
  const running = frame.powered && frame.signal !== null
  const read = (name: string): number => (running ? frame.meter(name) : 0)
  const hz = [read('pitch1'), read('pitch2')]
  state.sounding = hz[0] >= 0.01 && hz[1] >= 0.01
  const apart = state.sounding && read('apart') > 0.5 ? 1 : 0
  state.apart = dt > 0 ? follow(state.apart, apart, dt, 0.06, 0.12) : apart
  const slow = set.second === SLOW
  const [first, second] = state.gates
  const home = state.sounding ? hz[0] : first.hz
  const tuned = slow ? slowHz(set) * 16 : home * Math.pow(2, tunedApart(set, home) / 12)
  const other = state.sounding && !slow ? hz[1] : tuned
  const struck = Math.max(first.light, second.light)
  followGate(
    first,
    {
      light: read('light1'),
      folds: state.sounding ? read('folds') : strokeFolds(set, 1, 0),
      hz: home,
      size: 1,
    },
    dt,
  )
  followGate(
    second,
    {
      light: read('light2'),
      folds: state.sounding ? read('folds2') : strokeFolds(set, 1, 1),
      hz: other,
      size: apart ? 1 : sizeOf(set),
      rise: slow ? -2 : Math.log2(other / home),
    },
    dt,
  )
  state.since += dt
  if (Math.max(read('light1'), read('light2')) > struck + 0.12) {
    if (state.since > 0.06) state.since = 0
  }
  if (state.sounding) state.ran += dt
  state.dream = dt > 0 ? follow(state.dream, state.sounding ? 0 : 1, dt, 0.5, 0.03) : 1
  // The waves walk slowly through the eyes, each at its own pace, so neither stands like a stamp.
  first.phase = 0.17 * state.ran
  second.phase = slow
    ? state.ran * slowHz(set)
    : 0.17 * state.ran * clamp(second.hz / first.hz, 0.25, 4)
}

const twoGates = plateDisplay<GatesState>({
  place: 'window',
  columns: 2,
  params: GATES_PARAMS,
  live: { meters: true, signal: true, notes: true, fps: 60 },
  info: 'Two gates as two eyes. A stroke throws the lids open, and they close with the loudness. In each is its wave: a stroke folds it, and it comes undone as it dies; the rays count its folds. The thread is how the second bends the first. Drag the point on the rays for Fold, the one on the thread for Bend.',
  init: () => ({
    gates: [asleep(), asleep()],
    apart: 0,
    ran: 0,
    since: 9,
    sounding: false,
    dream: 0,
    heard: [],
    shown: 0,
  }),
  draw(frame) {
    ground(frame)
    const { state } = frame
    const set = gatesSettings((name) => frame.value(name))
    followGates(frame, set)
    const [, second] = state.gates
    const at = gatesLayout(frame, set.play, second.size, second.rise)
    drawThread(frame, at, set, state.apart)
    for (const [o, eye] of [at.first, at.second].entries())
      drawEye(frame, eye, voiceOf(set, state.gates, o, state.apart), set.foldMotion, o, state.dream)
    const held = frame.notes.filter((note) => note.released === null).length
    if (at.strokes) drawStrokes(frame, at.strokes, set, held)
    drawWords(frame, at, set)
    for (const one of gatesHandles(frame))
      handle(frame, one.x, one.y, { hot: frame.hot === one.key, radius: 2.8 })
    levelFoot(frame, at.foot, meanOutShare(state, frame, 1))
  },
  handles: (view) => gatesHandles(view),
})

export const TWO_GATES_FACES: Readonly<Record<string, PlateFace>> = {
  'two-gates': {
    display: twoGates,
    face: ['fold', 'bend', 'memory', 'decay'],
    labels: { foldMotion: 'Motion', back: 'Back' },
    sections: [
      ['wave', 'shape', 'fold', 'foldMotion'],
      ['second', 'tune2', 'level2', 'bend', 'back', 'ring'],
      ['gate', 'memory', 'spring', 'attack', 'hold', 'decay'],
      ['play', 'rate', 'steps', 'row', 'chance', 'glide'],
      ['drift', 'volume'],
    ],
  },
}
