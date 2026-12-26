// The staff of the Step Line display: the lines the keys give it, the round of
// the row or the last seconds of a hand written on them, and the steps under it.

import {
  INK,
  clamp,
  dot,
  follow,
  lerp,
  rule,
  text,
  trace,
  type Box,
  type Point,
} from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'
import { pitchName } from './instrument-parts'
import {
  LINE_ROWS,
  fromSemitones,
  playLine,
  rowEvents,
  stepSeconds,
  stepStart,
  type LineSettings,
} from './step-line-law'
import { besidePx, curved, nibbed, penWidth, ring, write, type Stroke } from './step-line-pen'
import { firstPhrase, followHand, followRow, pastRounds, type LineState } from './step-line-played'

export interface LineLayout {
  /** The staff; its lines begin here and their names end left of it. */
  staff: Box
  /** The steps of the row; null by hand. */
  steps: Box | null
  /** The filter's scale. */
  filter: Box
  foot: Box
  /** The thickest a stroke is. */
  pen: number
}

export function lineLayout(
  size: Pick<DisplayView, 'width' | 'height'>,
  play: number,
  count = 8,
): LineLayout {
  const box: Box = { x: 5, y: 5, w: size.width - 10, h: size.height - 10 }
  const foot: Box = { x: box.x, y: box.y + box.h - 3, w: box.w, h: 3 }
  const filter: Box = { x: box.x + box.w - 9, y: box.y + 3, w: 9, h: foot.y - box.y - 9 }
  const names = size.width < 160 ? 0 : 16
  const steps =
    play === 0 ? null : { x: box.x + names, y: foot.y - 13, w: filter.x - box.x - names - 7, h: 8 }
  const floor = steps ? steps.y - 4 : foot.y - 5
  const staff: Box = {
    x: box.x + names,
    y: box.y + 9,
    w: filter.x - box.x - names - 7,
    h: floor - box.y - 9,
  }
  return {
    staff,
    steps,
    filter,
    foot,
    // By hand no broader than a turn of a vibrato is long; in a row a stroke leaves room for its way.
    pen: clamp(play === 0 ? 0.052 * staff.w : Math.min(0.18 * staff.h, (0.85 * staff.w) / count), 4, 15), // prettier-ignore
  }
}

/** Brings the staff's range to the pitches there are, and gives each its height. */
function heights(
  frame: DisplayFrame<LineState>,
  { staff: box, pen }: LineLayout,
  pitches: readonly number[],
): (pitch: number) => number {
  const { state, dt } = frame
  const low = Math.min(...pitches)
  const high = Math.max(...pitches)
  const spare = Math.max(0.5, (12 - (high - low)) / 2)
  state.low = state.low === null ? low - spare : follow(state.low, low - spare, dt || 1, 0.14, 0.14)
  state.high =
    state.high === null ? high + spare : follow(state.high, high + spare, dt || 1, 0.14, 0.14)
  const from = state.low
  const span = Math.max(1, state.high - from)
  const edge = pen / 2 + 2
  return (pitch) => box.y + edge + (box.h - 2 * edge) * (1 - (pitch - from) / span)
}

function drawStaff(
  frame: DisplayFrame<LineState>,
  box: Box,
  lines: readonly number[],
  y: (pitch: number) => number,
): void {
  const { ctx, colours } = frame
  let named = Infinity
  for (const pitch of [...new Set(lines.map((line) => Math.round(line * 4) / 4))].sort(
    (a, b) => a - b,
  )) {
    const at = y(pitch)
    if (at < box.y - 4 || at > box.y + box.h + 4) continue
    rule(ctx, box.x, at, box.x + box.w, at, { colour: colours.ink, alpha: 0.28 })
    if (box.x < 12 || named - at < 9) continue
    text(frame, pitchName(fromSemitones(pitch)), box.x - 3, at + 3, { align: 'right' })
    named = at
  }
}

/** A light round the place where the line is now, as wide as the filter is open. */
function glow(frame: DisplayFrame<LineState>, { x, y }: Stroke, pen: number): void {
  const level = frame.meter('levelNow')
  if (!(level > 0.01)) return
  const open = Math.log2(
    Math.max(frame.meter('cutoffNow'), 16) / Math.max(frame.meter('pitchNow'), 1),
  )
  const radius = 5 + 0.9 * penWidth({ open, level }, pen)
  dot(frame.ctx, x, y, radius, frame.colours.accent, { alpha: 0.22 })
  dot(frame.ctx, x, y, 0.72 * radius, frame.colours.accent, { alpha: 0.3 })
}

/** The word over the staff: the row, or the key that was played last. It changes three times a second at most. */
function say(frame: DisplayFrame<LineState>, at: LineLayout, words: string): void {
  const { said } = frame.state
  if (words !== said.words && !(frame.now - said.at < 0.33))
    frame.state.said = { words, at: frame.now }
  text(frame, frame.state.said.words, at.staff.x, at.staff.y - 2)
}

/** The row under the staff: a dot strikes, a bar holds on, an arch slides, a ring rests. */
function drawSteps(
  frame: DisplayFrame<LineState>,
  box: Box,
  set: LineSettings,
  xOf: (step: number) => number,
  playing: number,
): void {
  const { ctx, colours } = frame
  const { steps, swing } = LINE_ROWS[set.row]
  const cell = xOf(1) - xOf(0)
  const y = box.y + box.h / 2
  steps.forEach(({ kind, accent, chance }, i) => {
    const x = xOf(stepStart(i, swing))
    const colour = i === playing ? colours.accent : colours.ink
    const before = xOf(stepStart(i - 1, swing))
    if (kind === 'hold')
      trace(ctx, [[i > 0 && steps[i - 1].kind !== 'hold' ? before : before, y], [x, y]], { colour, width: 1.4 }) // prettier-ignore
    if (kind === 'slide') {
      const arch = [0, 0.25, 0.5, 0.75, 1].map((t): Point => [
        lerp(before, x, t),
        y - 12 * t * (1 - t),
      ])
      trace(ctx, arch, { colour, width: 1.2 })
    }
    if (kind === 'rest' || (kind === 'play' && chance < 1)) {
      ctx.beginPath()
      ctx.arc(x, y, Math.min(1.7, cell / 4), 0, Math.PI * 2)
      ctx.globalAlpha = kind === 'rest' && i !== playing ? INK.back : 1
      ctx.strokeStyle = colour
      ctx.lineWidth = 0.9
      ctx.stroke()
      ctx.globalAlpha = 1
      if (kind === 'play') dot(ctx, x, y, 1, colour)
    } else if (kind !== 'hold') {
      const size = Math.min(1, cell / 9) * (1.7 + 2 * accent)
      dot(ctx, x, y, i === playing ? size + 0.8 : size, colour)
    }
  })
}

export function drawRow(frame: DisplayFrame<LineState>, at: LineLayout, set: LineSettings): void {
  const { ctx, colours, state } = frame
  const { steps, swing } = LINE_ROWS[set.row]
  const { staff } = at
  const head = followRow(frame, set)
  const seconds = stepSeconds(set)
  const xOf = (step: number): number => staff.x + 10 + (step / steps.length) * (staff.w - 12)
  const notes = state.notes
  const pitches = notes.flatMap((note) => (note ? [note.pitch] : []))
  const past = pastRounds(state, set)
  // The staff is of all four rounds, so that a tune that changes does not move it.
  for (const rounds of past) for (const { pitch } of rounds) pitches.push(pitch)
  const lines = pitches.length > 0 ? pitches : [...state.chord]
  const y = heights(frame, at, lines)
  for (let beat = 4; beat < steps.length; beat += 4)
    rule(ctx, xOf(beat), staff.y, xOf(beat), staff.y + staff.h, {
      colour: colours.ink,
      alpha: INK.grid,
    })
  drawStaff(frame, staff, lines, y)

  // The rounds before this one, where they had the same note: a hair for each, as far off the line as it was.
  past.forEach((rounds, i) =>
    rounds.forEach(({ pitch, beside }, round) => {
      if (pitch !== notes[i]?.pitch) return
      let end = i + 1
      while (end < steps.length && steps[end].kind === 'hold') end += 1
      const height = y(pitch) + besidePx(-beside)
      const from = xOf(stepStart(i, swing))
      const to = xOf(stepStart(end, swing)) - 2
      trace(ctx, [[from, height], [to, height]], { colour: colours.ink, width: 0.75, alpha: 0.7 - 0.15 * round }) // prettier-ignore
    }),
  )

  const events = rowEvents(
    set,
    notes.map((note) => note?.pitch ?? null),
  )
  const until = steps.length * seconds
  const line = playLine(set, events, until, { round: until, points: 16 * steps.length })
  const now = head === null ? -1 : head * seconds
  let begun = 0
  for (const event of events) if (event.kind === 'strike' && event.at <= now) begun = event.at
  const strokes: { line: Stroke[]; sure: boolean; lit: boolean }[] = []
  let of = -2
  let beside = 0
  let before = 0
  for (const point of line) {
    const note = notes[point.of]
    if (!note) continue
    const lit = point.at >= begun && point.at <= now
    const last = strokes[strokes.length - 1]
    const slides = steps[point.of].kind === 'slide'
    // The device takes a twentieth of a second from one note's place beside its pitch to the next's.
    beside = slides ? follow(beside, note.beside, point.at - before, 0.025, 0.025) : note.beside
    before = point.at
    const drawnAt: Stroke = {
      x: xOf(point.at / seconds),
      y: y(point.pitch) + besidePx(-beside),
      width: penWidth(point, at.pen),
    }
    if (last?.lit !== lit || (of !== point.of && !slides)) {
      const joined = last && of === point.of ? last.line.slice(-1) : []
      strokes.push({ line: [...joined, drawnAt], sure: note.sure, lit })
    } else last.line.push(drawnAt)
    of = point.of
  }
  for (const stroke of strokes) stroke.line = nibbed(stroke.line)
  ring(
    frame,
    strokes.filter((stroke) => stroke.sure).map((stroke) => stroke.line),
    set.resonance,
  )
  const lit = strokes.filter((stroke) => stroke.lit).pop()
  const tip = lit?.line[lit.line.length - 1]
  if (tip) glow(frame, tip, at.pen)
  // What sounds is written last, over what is still to come.
  strokes.sort((a, b) => Number(a.lit) - Number(b.lit))
  for (const stroke of strokes) {
    write(ctx, stroke.line, stroke.lit ? colours.accent : colours.ink)
    if (!stroke.sure) write(ctx, stroke.line, colours.plate, (width) => width - 1.6)
  }
  if (at.steps) drawSteps(frame, at.steps, set, xOf, head === null ? -1 : state.step)
  say(frame, at, LINE_ROWS[set.row].name)
}

/** Pixels a second of a line played by hand. */
const HAND_PACE = 44

export function drawHand(frame: DisplayFrame<LineState>, at: LineLayout, set: LineSettings): void {
  const { ctx, colours, state } = frame
  const { staff } = at
  const sounds = followHand(frame)
  const played = state.hand.length > 0
  const line = played ? state.hand : firstPhrase(set)
  const end = played ? state.clock : line[line.length - 1].at
  const right = staff.x + staff.w - at.pen / 2
  const pace = played ? HAND_PACE : (staff.w - 16) / end
  const xOf = (time: number): number => right - (end - time) * pace
  const shown = line.filter((point) => xOf(point.at) >= staff.x + 8)
  const y = heights(
    frame,
    at,
    shown.flatMap((point) => [point.pitch, point.key]),
  )
  drawStaff(
    frame,
    staff,
    shown.map((point) => point.key),
    y,
  )
  const strokes: Stroke[][] = []
  let of = NaN
  for (const point of shown) {
    if (point.of !== of) strokes.push([])
    of = point.of
    strokes[strokes.length - 1].push({
      x: xOf(point.at),
      y: y(point.pitch) + besidePx(-point.beside),
      width: penWidth(point, at.pen),
    })
  }
  const written = strokes.map((stroke) => nibbed(curved(stroke)))
  ring(frame, written, set.resonance)
  const newest = written[written.length - 1]
  if (sounds) glow(frame, newest[newest.length - 1], at.pen)
  for (const stroke of written)
    write(ctx, stroke, sounds && stroke === newest ? colours.accent : colours.ink)
  const last = line[line.length - 1]
  const cents = Math.round(last.beside)
  const off = played ? `  ${cents > 0 ? '+' : cents < 0 ? '−' : ''}${Math.abs(cents)} ct` : ''
  say(frame, at, played ? `${pitchName(fromSemitones(last.key))}${off}` : 'By hand')
}
