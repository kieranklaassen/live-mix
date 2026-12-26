// The display of Step Line: its one line, written on a staff of the keys that
// are down.
//
// Every key the row can reach is a line of the staff. A note is a stroke of
// the pen on it, as thick as the filter stands open and gone when the note is
// silent, so a pluck is a drop, a held note a taper, a slow wave a string of
// beads; an accent is heavier because the filter opens further under it. A
// slide is one stroke that goes from line to line on the pitch's own way, and
// a rest is left open. A stroke lies a little off its line where the note is
// out of tune (drawn far larger than it is), and the three rounds before this
// one stay as hairs beside it. What sounds is in the accent up to now.
//
// Under the staff is the row itself: a dot strikes, larger with an accent, a
// bar holds on, an arch slides, a ring rests. By hand there is no row, and the
// line is the last seconds that were played, on a clock that stands still in
// silence. At the right the filter: where it stands (Cutoff), how far a note
// opens it (Env amount), both to be dragged, and where it is now.

import { INK, clamp, ground, handle, rule, trace, type Box } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayHold,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare } from './instrument-parts'
import { LINE_PARAMS, LINE_ROWS, lineSettings } from './step-line-law'
import { lineState, type LineState } from './step-line-played'
import { drawHand, drawRow, lineLayout, type LineLayout } from './step-line-staff'

/** The filter's scale: where a frequency stands on it. */
const FILTER_LOW = 25
const FILTER_HIGH = 16000
const filterOctaves = Math.log2(FILTER_HIGH / FILTER_LOW)
export const filterY = (hz: number, box: Box): number =>
  box.y + box.h * (1 - clamp(Math.log2(Math.max(hz, 1) / FILTER_LOW) / filterOctaves, 0, 1))
/** `depth` for a key at the touch of 0.7 the scale is drawn for: how many octaves Env amount moves the filter at its end. */
export const REACH_OCTAVES = 6 * (0.5 + 0.72 * 0.7)

function drawFilter(frame: DisplayFrame<LineState>, at: LineLayout): void {
  const { ctx, colours } = frame
  const { filter } = at
  const [cutoff, reach] = lineHandles(frame)
  const x = filter.x + filter.w / 2
  rule(ctx, x, filter.y, x, filter.y + filter.h, { colour: colours.ink, alpha: INK.rule })
  trace(ctx, [[cutoff.x, cutoff.y], [reach.x, reach.y]], { colour: colours.ink, width: 2.5 }) // prettier-ignore
  const now = frame.powered && frame.signal ? frame.meter('cutoffNow') : 0
  if (now >= 16) {
    const y = filterY(now, filter)
    trace(ctx, [[filter.x, y], [filter.x + filter.w, y]], { colour: colours.accent, width: 2.5 }) // prettier-ignore
  }
  handle(frame, cutoff.x, cutoff.y, { hot: frame.hot === 'cutoff', radius: 3 })
  handle(frame, reach.x, reach.y, { hot: frame.hot === 'reach', radius: 2 })
}

/** How near the two points on the filter's rail come to each other, in pixels. */
const APART = 7

function lineHandles(view: DisplayView): [DisplayHandle, DisplayHandle] {
  const { filter } = lineLayout(view, 0)
  const cutoff = view.value('cutoff')
  const amount = view.value('envAmount')
  const octave = filter.h / filterOctaves
  const home = filterY(cutoff, filter)
  // Two points on one rail are never nearer than two fingers' tips can tell.
  const far = filterY(cutoff * Math.pow(2, amount * REACH_OCTAVES), filter)
  const apart = Math.max(APART, Math.abs(far - home))
  const up = home - apart
  const down = home + apart
  const reach =
    (amount < 0 && down <= filter.y + filter.h) || up < filter.y
      ? Math.max(home + APART, Math.min(down, filter.y + filter.h))
      : up
  // A point moves from the setting it was taken at, so one that lies past the scale does not jump.
  const octavesFrom = (y: number, from: number, hold?: DisplayHold): number =>
    ((hold ? (hold.y ??= from) : from) - y) / octave
  return [
    {
      key: 'cutoff',
      name: 'Cutoff',
      x: filter.x + filter.w / 2,
      y: home,
      drag: (_x, y, hold) => {
        const start = hold ? (hold.value ??= cutoff) : cutoff
        return { cutoff: clamp(start * Math.pow(2, octavesFrom(y, home, hold)), 25, 8000) }
      },
      reset: () => ({ cutoff: view.spec('cutoff')?.default ?? 440 }),
    },
    {
      key: 'reach',
      name: 'Env amount',
      x: filter.x + filter.w / 2,
      y: reach,
      drag: (_x, y, hold) => {
        const start = hold ? (hold.value ??= amount) : amount
        return { envAmount: clamp(start + octavesFrom(y, reach, hold) / REACH_OCTAVES, -1, 1) }
      },
      reset: () => ({ envAmount: view.spec('envAmount')?.default ?? 0.38 }),
    },
  ]
}

const stepLine = plateDisplay<LineState>({
  place: 'window',
  columns: 2,
  params: LINE_PARAMS,
  live: { meters: true, signal: true, notes: true, fps: 60 },
  info: 'The line, on a staff of the held keys. A stroke is as thick as the filter is open; it slides from key to key, and lies off its line where it is out of tune. Hairs are the rounds before. Below, the steps: dots strike, bars hold, arches slide, rings rest. At the right, Cutoff and Env amount.',
  init: lineState,
  draw(frame) {
    ground(frame)
    const set = lineSettings((name) => frame.value(name))
    const at = lineLayout(frame, set.play, LINE_ROWS[set.row].steps.length)
    if (set.play === 0) drawHand(frame, at, set)
    else drawRow(frame, at, set)
    drawFilter(frame, at)
    levelFoot(frame, at.foot, meanOutShare(frame.state, frame, 1))
  },
  handles: (view) => lineHandles(view),
})

export const STEP_LINE_FACES: Readonly<Record<string, PlateFace>> = {
  'step-line': {
    display: stepLine,
    face: ['cutoff', 'resonance', 'decay', 'row'],
    labels: { envAmount: 'Env', keyFollow: 'Follow', subShape: 'Shape' },
    sections: [
      ['play', 'row', 'rate', 'gate'],
      ['attack', 'decay', 'sustain', 'release', 'hold', 'volume'],
      ['saw', 'pulse', 'sub', 'noise', 'width', 'widthBy', 'subShape'],
      ['glide', 'offTune'],
      ['cutoff', 'resonance', 'envAmount', 'keyFollow', 'wobble'],
    ],
  },
}
