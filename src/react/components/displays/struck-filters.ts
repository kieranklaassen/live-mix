// The display of Struck Filters: its drums, standing on a floor of pitch.
//
// Every drum is a round skin over a line of octaves, a low one large and a high
// one small. They stand side by side, and each has a leg down to the pitch it
// has now, so a drum that bends slides its foot home. Over it is the beater
// that strikes it. What is drawn in the skin
// is what the drum is made of: two filters ringing, each a point that goes
// round and closes in as it dies, the second carried round by the first. So a
// drum's knobs are its figure: Ring winds it close, Second gives it its
// petals, Shake tangles it, Noise makes its outer turns tremble. A stroke
// throws the point out to the rim; what is still to ring is bright, what has
// rung is left behind it faint, and at the end the figure waits for the next.
//
// The device reports its eight drums (where each rests, how far it swings, how
// far it is off its pitch), so a stroke, a choke, a finger that presses and a
// row with chance in it are drawn as they happen. Under the floor, when a row
// does the striking, are its steps: the higher the mark, the higher the drum
// of the kit it strikes, and the larger, the harder.
//
// Two points on the floor can be dragged: where the drum of a middle key
// rests (Tune), and where it starts from (Bend).

import { INK, clamp, dot, fillRect, ground, handle, rule, text, type Box } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare, pitchName } from './instrument-parts'
import {
  drawDrum,
  followDrums,
  placeDrums,
  semitonePx,
  struckLayout,
  struckX,
  type StruckLayout,
  type StruckState,
} from './struck-filters-drums'
import {
  STRUCK_AS_KIT,
  STRUCK_BY_HAND,
  STRUCK_PARAMS,
  STRUCK_PARTS,
  STRUCK_ROWS,
  ratioOf,
  struckDrum,
  struckForce,
  struckSettings,
  type StruckSettings,
} from './struck-filters-law'
import { secondsText } from './tails'

/** The key the two handles stand for: C3, whose drum lies at 65 Hz where Tune begins. */
export const STRUCK_HOME_HZ = 130.8128
const PLAYS = ['By hand', 'All together', 'As a kit', 'Upward', 'By chance']
const LEVEL_SEC = 1

/** The floor: octaves of C, and on it the way from where a drum starts to where it rests. */
function drawFloor(frame: DisplayFrame<StruckState>, at: StruckLayout): void {
  const { ctx, colours } = frame
  const { stage } = at
  const y = stage.y + stage.h
  rule(ctx, stage.x, y, stage.x + stage.w, y, { colour: colours.ink, alpha: INK.back })
  const every = 12 * semitonePx(stage) < 26 ? 2 : 1
  for (let octave = 1; octave <= 7; octave += every) {
    const hz = 32.7032 * 2 ** (octave - 1)
    const x = struckX(hz, stage)
    if (x + 13 > stage.x + stage.w) break
    rule(ctx, x, y, x, y + 3, { colour: colours.ink, alpha: INK.back })
    text(frame, `C${octave}`, x + 3, y + 9, { alpha: INK.text })
  }
}

function drawHandles(frame: DisplayFrame<StruckState>): void {
  const { ctx, colours } = frame
  const [tune, bend] = struckHandles(frame)
  rule(ctx, tune.x, tune.y, bend.x, bend.y, { colour: colours.accent, width: 2 })
  handle(frame, bend.x, bend.y, { hot: frame.hot === 'bend', radius: 2 })
  handle(frame, tune.x, tune.y, { hot: frame.hot === 'tune', radius: 3 })
}

/** Where a step of the row stands, as the middle of its place, with the lateness Swing gives every second one. */
export const struckStepX = (step: number, count: number, swing: number, box: Box): number =>
  box.x + ((step + 0.5 + (step % 2 === 1 ? clamp(swing, 0, 1) / 3 : 0)) * box.w) / count

function drawSteps(frame: DisplayFrame<StruckState>, box: Box, set: StruckSettings): void {
  const { ctx, colours } = frame
  const { steps } = STRUCK_ROWS[set.row]
  const playing = frame.powered && frame.signal ? Math.round(frame.meter('step')) : -1
  const kit = set.play === STRUCK_AS_KIT
  const cell = box.w / steps.length
  steps.forEach((step, i) => {
    if (i % 4 === 0)
      fillRect(ctx, { x: box.x + i * cell, y: box.y, w: 1, h: box.h }, colours.ink, INK.rule)
    const x = struckStepX(i, steps.length, set.swing, box)
    const lit = i === playing
    if (!step) {
      dot(ctx, x, box.y + box.h - 1, 1, colours.ink, { alpha: lit ? 1 : INK.back })
      return
    }
    const level = kit ? step.drum / (STRUCK_PARTS.length - 1) : 0.5
    const y = box.y + box.h - 3.8 - level * (box.h - 7.6)
    const radius = Math.min(1, cell / 11) * (1.2 + 2.6 * struckForce(step.accent, set.accent))
    const sure = i === 0 ? 1 : step.chance * set.chance
    rule(ctx, x, y, x, box.y + box.h, {
      colour: lit ? colours.accent : colours.ink,
      alpha: lit ? 1 : INK.rule,
    })
    dot(ctx, x, y, lit ? radius + 1 : radius, lit ? colours.accent : colours.ink, {
      alpha: 0.3 + 0.7 * sure,
    })
  })
}

/** What is said at the top: who strikes, or the newest drum and its ring. It changes twice a second at most. */
function drawWords(frame: DisplayFrame<StruckState>, at: StruckLayout, set: StruckSettings): void {
  const { state, now } = frame
  const row = STRUCK_ROWS[set.row].name
  let words = at.stage.w < 160 ? row : `${PLAYS[set.play]}  ${row}`
  if (set.play === STRUCK_BY_HAND) {
    const newest = [...state.standing].sort((a, b) => b.at - a.at)[0]
    words = `${pitchName(newest.hz)}  ${secondsText(struckDrum(set, newest.hz).ring)}`
  }
  if (words !== state.said.words && !(now - state.said.at < 0.5)) state.said = { words, at: now }
  text(frame, state.said.words, at.stage.x + at.stage.w, at.stage.y + 8, { align: 'right' })
}

function struckHandles(view: DisplayView): [DisplayHandle, DisplayHandle] {
  const set = struckSettings((name) => view.value(name))
  const { stage } = struckLayout(view, set.play)
  const y = stage.y + stage.h
  const rest = STRUCK_HOME_HZ * ratioOf(set.tune)
  // A point moves from the setting it was taken at, so one that lies off the floor does not jump.
  const moved =
    (name: 'tune' | 'bend', from: number) => (x: number, _y: number, hold?: DisplayHold) => {
      const spec = view.spec(name)
      const start = hold ? (hold.value ??= set[name]) : set[name]
      const pressed = hold ? (hold.x ??= from) : from
      const value = start + (x - pressed) / semitonePx(stage)
      return { [name]: clamp(value, spec?.min ?? -24, spec?.max ?? 48) }
    }
  const home = struckX(rest, stage)
  const high = struckX(rest * ratioOf(set.bend), stage)
  return [
    {
      key: 'tune',
      name: 'Tune',
      x: home,
      y,
      drag: moved('tune', home),
      reset: () => ({ tune: view.spec('tune')?.default ?? -12 }),
    },
    {
      key: 'bend',
      name: 'Bend',
      x: high,
      y,
      drag: moved('bend', high),
      reset: () => ({ bend: view.spec('bend')?.default ?? 17 }),
    },
  ]
}

const struckFilters = plateDisplay<StruckState>({
  place: 'window',
  columns: 2,
  params: STRUCK_PARAMS,
  live: { meters: true, signal: true, notes: true },
  info: 'Drums over a floor of pitch, each with its foot on its note. In each skin its two filters ring: a stroke throws the point to the rim, and it winds in as the drum dies. The two points on the floor are Tune and Bend. Under it, the steps of the row: higher marks strike higher drums, larger ones harder.',
  init: () => ({ standing: [], kit: null, said: { words: '', at: -1 }, heard: [], shown: 0 }),
  draw(frame) {
    ground(frame)
    const set = struckSettings((name) => frame.value(name))
    const at = struckLayout(frame, set.play)
    followDrums(frame, set)
    drawFloor(frame, at)
    drawWords(frame, at, set)
    const { standing } = frame.state
    const places = placeDrums(
      standing.map((one) => one.hz),
      at.stage,
      at.most,
    )
    standing.forEach((one, i) => drawDrum(frame, at, set, one, places[i]))
    drawHandles(frame)
    if (at.steps) drawSteps(frame, at.steps, set)
    levelFoot(frame, at.foot, meanOutShare(frame.state, frame, LEVEL_SEC))
  },
  handles: (view) => struckHandles(view),
})

export const STRUCK_FILTERS_FACES: Readonly<Record<string, PlateFace>> = {
  'struck-filters': {
    display: struckFilters,
    face: ['tune', 'ring', 'bend', 'shake'],
    labels: { noiseTime: 'Breath', secondLevel: '2nd Level' },
    sections: [
      ['tune', 'ring', 'bend', 'bendTime'],
      ['hit', 'touch', 'noise', 'noiseTime'],
      ['second', 'secondLevel', 'shake', 'tap'],
      ['play', 'row', 'rate', 'accent', 'chance', 'swing'],
      ['grit', 'choke', 'spread', 'drift'],
      ['volume'],
    ],
  },
}
