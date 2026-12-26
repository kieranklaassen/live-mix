// The display of Ensemble Poly: its six voices as strings of light.
//
// Each voice is a string that stands at the key it plays, on a floor of
// octaves. It is as tall as its filter is open, so it grows as a note swells
// and sinks as it falls, between two lines: where the filter rests and how far
// the contour opens it, both leaning the way the filter follows the keys. A
// light burns at its tip, larger the more the filter sings. It is as wide and
// as bright as the note is loud, and leans by the cents it is off, so six
// voices on one key are a sheaf.
//
// The effect is drawn as what it makes of a string. Ensemble has no string
// left in the middle, only its three players a third of a turn apart, which
// braid it. Chorus sets two copies beside it that swing against each other.
// Phase leaves the string and takes pieces out of it, at the very pitches its
// short line takes out, and they climb and sink.
//
// An arpeggio's keys lie on the floor, and the string it plays now is lit. The
// key that is tuned low is marked in every octave and has a thicker string.
//
// The device reports each voice and the sweep. Two points can be dragged, at
// the low end of those lines: Cutoff and Contour.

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
  trackPhase,
} from '../display-kit'
import { type PhaseTrack, type Point } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import {
  POLY_CONTOUR_OCTAVES,
  POLY_EFFECTS,
  POLY_KEYS,
  POLY_PLAYS,
  POLY_UNISON,
  POLY_VOICES,
  polyIsLow,
  polyLatched,
  polyOpen,
  polySettings,
  polySweepHz,
  polyWalks,
  type PolySettings,
} from './ensemble-poly-law'
import {
  HIGH_KEY,
  LOW_KEY,
  LOW_OCTAVE,
  drawString,
  polyLayout,
  polyX,
  polyY,
  pxPerOctave,
  type PolyLayout,
  type PolyString,
} from './ensemble-poly-strings'
import { keyOfHz, levelFoot, meanOutShare, type HeardLevel } from './instrument-parts'

/** The chord that stands on the display, faint, until a key is played. */
const REST_KEYS = [50, 57, 65, 69, 72, 76]
const LEVEL_SEC = 1
interface PolyState extends HeardLevel {
  strings: PolyString[]
  sweep: PhaseTrack | null
  slow: number
  /** How much of the chord at rest is seen. */
  rest: number
  /** The keys the arpeggio walks over, by the note that holds each. */
  walk: Map<number, number>
}

/** The floor: octaves of C, the keys of an arpeggio, and the key that is tuned low. */
function drawFloor(frame: DisplayFrame<PolyState>, at: PolyLayout, set: PolySettings): void {
  const { ctx, colours, state } = frame
  const { field } = at
  const y = field.y + field.h
  rule(ctx, field.x - 4, y, field.x + field.w + 4, y, { colour: colours.ink, alpha: INK.rule })
  for (let key = 36; key <= HIGH_KEY; key += 12) {
    const x = polyX(at, key)
    rule(ctx, x, y, x, y + 3, { colour: colours.ink, alpha: INK.back })
    text(frame, `C${key / 12 - 1}`, x, at.words, { align: 'center', alpha: INK.text })
  }
  if (set.low > 0)
    for (let key = LOW_KEY; key <= HIGH_KEY; key++)
      if (polyIsLow(set.low, key)) {
        const x = polyX(at, key - set.cents / 100)
        trace(
          ctx,
          [
            [x, y],
            [x, y + 4],
          ],
          { colour: colours.accent, width: 2 },
        )
      }
  if (polyWalks(set.play))
    for (const key of state.walk.values())
      for (const up of [0, 12])
        dot(ctx, polyX(at, key + up), y, 1.8, colours.ink, { alpha: INK.text })
}

/** The keys an arpeggio walks over: those that are down, and with a latch those of the last hand. */
function followWalk(frame: DisplayFrame<PolyState>, set: PolySettings): void {
  const { walk } = frame.state
  const held = frame.notes.filter((note) => note.released === null)
  if (!polyLatched(set.play) || held.length > 0) {
    const ids = new Set(held.map((note) => note.id))
    const anew = !polyLatched(set.play) || held.every((note) => !walk.has(note.id))
    if (anew) for (const id of [...walk.keys()]) if (!ids.has(id)) walk.delete(id)
  }
  for (const note of held) walk.set(note.id, keyOfHz(note.frequency))
}

function followVoices(frame: DisplayFrame<PolyState>, set: PolySettings): void {
  const { state, dt } = frame
  // The slow wave as far as an eye follows it: a fast one evens out.
  state.slow = follow(state.slow, clamp(frame.meter('slow'), -1, 1), dt, 0.12, 0.12)
  let sounding = false
  for (let v = 0; v < POLY_VOICES; v++) {
    const string = state.strings[v]
    const level = clamp(frame.meter(`level${v + 1}`), 0, 1)
    const open = frame.meter(`open${v + 1}`)
    if (open >= 1 && frame.powered) {
      const fresh = string.level < 0.004
      string.key = frame.meter(`key${v + 1}`)
      string.off = follow(string.off, frame.meter(`off${v + 1}`), fresh ? 1 : dt, 0.1, 0.1)
      string.open = follow(string.open, Math.log2(open), fresh ? 1 : dt, 0.03, 0.05)
      sounding = true
    }
    string.level = follow(string.level, open >= 1 && frame.powered ? level : 0, dt, 0.03, 0.09)
  }
  state.rest = follow(state.rest, sounding ? 0 : 1, dt, 0.8, 0.15)
  state.sweep = trackPhase(
    state.sweep,
    clamp(frame.meter('sweep'), 0, 1),
    polySweepHz(set.effect, set.amount),
    dt,
  )
}

function draw(frame: DisplayFrame<PolyState>): void {
  const { ctx, colours, state } = frame
  ground(frame)
  const at = polyLayout(frame)
  const set = polySettings((name) => frame.value(name))
  followVoices(frame, set)
  followWalk(frame, set)

  // Where the filters rest and how far the contour opens them, over the keys.
  const edge = (level: number): Point[] =>
    Array.from({ length: 29 }, (_, i) => {
      const key = LOW_KEY + 2 * i
      return [polyX(at, key), polyY(at, polyOpen(set, key, level))]
    })
  trace(ctx, edge(0), { colour: colours.ink, width: 1, alpha: INK.rule })
  trace(ctx, edge(1), { colour: colours.ink, width: 1, alpha: INK.rule, dash: [1, 3] })
  drawFloor(frame, at, set)

  const turn = state.sweep?.phase ?? 0
  const slow = state.slow * set.slowAmount
  if (state.rest > 0.02)
    for (const [v, key] of REST_KEYS.entries())
      drawString(
        frame,
        at,
        set,
        {
          key: polyIsLow(set.low, key) ? key - set.cents / 100 : key,
          off: 0,
          open: polyOpen(set, key, 0.7),
          level: 0.62,
        },
        turn + v * 0.04,
        { strength: 0.6 * state.rest, lit: false, low: polyIsLow(set.low, key), share: 1 },
      )
  const newest = Math.round(frame.meter('newest')) - 1
  state.strings.forEach((string, v) => {
    if (string.level < 0.004) return
    drawString(
      frame,
      at,
      set,
      {
        key: string.key,
        off: string.off + (set.slowTo === 0 ? 416 * slow * slow * Math.sign(slow) : 0),
        open: string.open + (set.slowTo === 1 ? 2.2 * slow : 0),
        level: clamp(string.level * (set.slowTo === 2 ? 1 + 0.5 * slow : 1), 0, 1),
      },
      turn,
      {
        strength: Math.min(1, string.level / 0.06),
        lit: polyWalks(set.play) && v === newest,
        low: polyIsLow(set.low, string.key + set.cents / 200),
        share: set.play === POLY_UNISON ? 0.4 : 1,
      },
    )
  })

  const play = POLY_PLAYS[set.play] ?? ''
  text(frame, polyWalks(set.play) ? `${play}  ${Math.round(set.tempo)}` : play, 6, 12)
  const low = set.low > 0 ? `${POLY_KEYS[set.low - 1]} −${Math.round(set.cents)} ct   ` : ''
  text(frame, `${low}${POLY_EFFECTS[set.effect] ?? ''}`, frame.width - 6, 12, { align: 'right' })
  for (const point of handlesOf(frame))
    handle(frame, point.x, point.y, { hot: frame.hot === point.key, radius: 2.8 })
  levelFoot(frame, at.foot, meanOutShare(state, frame, LEVEL_SEC))
}

function handlesOf(view: DisplayView): readonly DisplayHandle[] {
  const at = polyLayout(view)
  const set = polySettings((name) => view.value(name))
  // Both are on the lowest key of the floor, where the filter has followed so far.
  const followed = (set.follow * (LOW_KEY - 60)) / 12
  const rest = Math.log2(set.cutoff) + followed
  const open = rest + POLY_CONTOUR_OCTAVES * set.contour
  const [restY, openY] = [polyY(at, rest), polyY(at, open)]
  // What lies past the picture when it is taken stays past it by as much.
  const past = (hold: DisplayHold | undefined, octave: number, y: number): number => {
    const now = octave - octaveOf(at, y)
    return hold ? (hold.past ??= now) : now
  }
  return [
    {
      key: 'cutoff',
      name: 'Cutoff',
      x: at.field.x,
      y: restY,
      drag: (_, y, hold) => ({
        cutoff: clamp(Math.pow(2, octaveOf(at, y) + past(hold, rest, restY) - followed), 60, 9000),
      }),
      reset: () => ({ cutoff: view.spec('cutoff')?.default ?? 620 }),
    },
    {
      key: 'contour',
      name: 'Contour',
      // Where the two would lie on each other it stands beside the first.
      x: at.field.x + 8 * clamp(1 - Math.abs(openY - restY) / 8, 0, 1),
      y: openY,
      drag: (_, y, hold) => ({
        envAmount: clamp(
          (octaveOf(at, y) + past(hold, open, openY) - rest) / POLY_CONTOUR_OCTAVES,
          -1,
          1,
        ),
      }),
      reset: () => ({ envAmount: view.spec('envAmount')?.default ?? 0.44 }),
    },
  ]
}

const octaveOf = (at: PolyLayout, y: number): number =>
  LOW_OCTAVE + (at.field.y + at.field.h - y) / pxPerOctave(at)

const ensemblePoly = plateDisplay<PolyState>({
  place: 'window',
  columns: 2,
  params: [
    'cutoff',
    'resonance',
    'envAmount',
    'keyFollow',
    'effect',
    'effectAmount',
    'play',
    'tempo',
    'lowKey',
    'lowCents',
  ],
  live: { meters: true, signal: true, notes: true },
  info: 'Six voices as strings of light. Each stands at its key and is as tall as its filter is open. Ensemble braids it, Chorus sets two copies swinging beside it, Phase takes pieces out of it. Drag the two rings at the left for Cutoff and Contour.',
  init: () => ({
    strings: Array.from({ length: POLY_VOICES }, () => ({
      key: 60,
      off: 0,
      open: LOW_OCTAVE,
      level: 0,
    })),
    sweep: null,
    slow: 0,
    rest: 1,
    walk: new Map(),
    heard: [],
    shown: 0,
  }),
  draw,
  handles: handlesOf,
})

export const ENSEMBLE_POLY_FACES: Readonly<Record<string, PlateFace>> = {
  'ensemble-poly': {
    display: ensemblePoly,
    face: ['cutoff', 'effectAmount', 'attack', 'release'],
    labels: {
      subOctave: 'Sub Oct',
      keyFollow: 'Follow',
      effectAmount: 'Amount',
      lfoAmount: 'Slow By',
    },
    sections: [
      ['wave', 'sub', 'subOctave', 'drift'],
      ['cutoff', 'resonance', 'envAmount', 'keyFollow'],
      ['lfoRate', 'lfoAmount', 'lfoTo', 'glide'],
      ['play', 'lowKey', 'effect', 'tempo', 'lowCents', 'effectAmount'],
      ['attack', 'decay', 'sustain', 'release', 'ampShape', 'volume'],
    ],
  },
}
