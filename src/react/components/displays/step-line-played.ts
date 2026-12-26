// What the Step Line display keeps of what was played: this round of the row
// and the three before it, each note with the pitch it was given and how far
// beside it the oscillator started, or, by hand, the last seconds of the line.
//
// The device reports its step, its pitch, how far it is out of tune, its
// filter, its level and how many notes it has struck. What a step will play is
// worked out ahead with the device's own order; what it did play is taken from
// the pitch it reports, so a row in which chance has a say is drawn as heard.

import { clamp, dice, follow } from '../display-kit'
import { type DisplayFrame } from '../plate-display'
import { type HeardLevel } from './instrument-parts'
import {
  LINE_ROWS,
  ORDER_START,
  besideCents,
  chordNote,
  nextKey,
  playLine,
  stepSeconds,
  stepStart,
  toSemitones,
  type LineEvent,
  type LinePoint,
  type LineSettings,
  type OrderPlace,
} from './step-line-law'

/** A note a step gave: its pitch in semitones over 1 Hz, how many cents beside it, and whether it is still a guess. */
export interface LineNote {
  pitch: number
  beside: number
  sure: boolean
}
/** A moment of the line played by hand, on a clock that runs only while something sounds. */
export interface HandPoint extends LinePoint {
  beside: number
  /** The key it is on its way to. */
  key: number
}

export interface LineState extends HeardLevel {
  /** The way of playing and the row the rounds are of. */
  of: string
  chord: readonly number[]
  fewer: number | null
  running: boolean
  step: number
  /** When the step it is on began. */
  since: number
  order: OrderPlace
  notes: (LineNote | null)[]
  past: LineNote[][]
  strikes: number
  hand: HandPoint[]
  clock: number
  stroke: number
  low: number | null
  high: number | null
  said: { words: string; at: number }
}

/** The keys the picture stands on before any is pressed: D2 A2 F3. */
const FIRST_CHORD = [73.4162, 110, 174.6141].map(toSemitones)
const ROUNDS = 3
/** Keys that are let go one after another are one hand leaving. */
const LEAVES_SEC = 0.15
/** So long a stretch of a line played by hand is kept, in seconds. */
export const HAND_SEC = 9

export const lineState = (): LineState => ({
  of: '',
  chord: FIRST_CHORD,
  fewer: null,
  running: false,
  step: 0,
  since: 0,
  order: ORDER_START,
  notes: [],
  past: [],
  strikes: -1,
  hand: [],
  clock: 0,
  stroke: 0,
  low: null,
  high: null,
  heard: [],
  shown: 0,
  said: { words: '', at: -1 },
})

const heldKeys = (frame: DisplayFrame<LineState>): number[] =>
  frame.notes
    .filter((note) => note.released === null)
    .map((note) => toSemitones(note.frequency))
    .sort((a, b) => a - b)

/** A draw as the device makes one, the same every time: what a round not heard yet might be beside its pitch. */
const drawn = (step: number, round: number, offTune: number): number =>
  besideCents(offTune) * (dice(step, 2 * round) + dice(step, 2 * round + 1) - 1)

/** The notes of a row from step `first` on, by the order, from where it stands. */
function ahead(state: LineState, set: LineSettings, first: number, order: OrderPlace): void {
  const { steps } = LINE_ROWS[set.row]
  let at = order
  for (let i = first; i < steps.length; i++) {
    const { kind, offset, chance } = steps[i]
    if (kind !== 'play' && kind !== 'slide') {
      state.notes[i] = null
      continue
    }
    const key = nextKey(set.play, state.chord, at)
    at = key
    const last = state.past[i]?.[0]
    // By chance the note a step had last time stands for the one it will have.
    const pitch =
      set.play === 5 && last ? last.pitch : chordNote(state.chord, key.rank, key.octave, offset)
    state.notes[i] = {
      pitch,
      beside: drawn(i, 0, set.offTune),
      sure: chance >= 1 && set.play !== 5,
    }
  }
}

/** Every pitch a step could have been given: the chord's keys in the octaves the order goes through. */
function heardAs(
  state: LineState,
  set: LineSettings,
  step: number,
  pitch: number,
  guess: number,
): number {
  const { offset } = LINE_ROWS[set.row].steps[step]
  let best = guess
  for (let octave = 0; octave < (set.play >= 4 ? 2 : 1); octave++)
    for (let rank = 0; rank < state.chord.length; rank++) {
      const note = chordNote(state.chord, rank, octave, offset)
      if (Math.abs(note - pitch) < Math.abs(best - pitch) - 0.5) {
        best = note
        state.order = { ...state.order, last: state.chord[rank], octave }
      }
    }
  return best
}

/** Where the row is, in steps from its start: null while it stands. */
export function followRow(frame: DisplayFrame<LineState>, set: LineSettings): number | null {
  const { state, now } = frame
  const { steps, swing } = LINE_ROWS[set.row]
  const count = steps.length
  const of = `${set.play},${set.row}`
  const fresh = state.of !== of
  if (fresh) {
    state.of = of
    // The round begins anew: the step it was at may not be there in another row.
    state.running = false
    state.past = []
    state.notes = []
    state.hand = []
  }
  const held = heldKeys(frame)
  if (held.length > 0 && held.length < state.chord.length) state.fewer ??= now
  else state.fewer = null
  if (held.length > 0 && (state.fewer === null || now - state.fewer > LEAVES_SEC || !state.running))
    state.chord = held

  const reading = frame.powered && frame.signal ? Math.round(frame.meter('step')) : 0
  const step = reading >= 1 ? Math.min(reading, count) - 1 : -1
  if (step < 0) {
    const stood = state.running
    state.running = false
    // Before it is played it shows what it would play, and after that what it played last.
    if (!stood && (fresh || state.past.length === 0)) ahead(state, set, 0, ORDER_START)
    return null
  }
  const seconds = stepSeconds(set)
  const strikes = Math.round(frame.meter('strikes'))
  let gone = (step - state.step + count) % count
  if (!state.running) {
    state.running = true
    state.order = ORDER_START
    state.step = -1
    state.notes = []
    state.since = now
    gone = step + 1
  }
  for (let k = 0; k < gone; k++) {
    const length = (stepStart(state.step + 1, swing) - stepStart(state.step, swing)) * seconds
    state.step = (state.step + 1) % count
    // A reading comes a little late, and never evenly: the clock is trusted more.
    const due = state.since + length
    state.since = Math.abs(now - due) < 0.07 ? due + 0.2 * (now - due) : now
    const was = state.notes[state.step]
    if (was?.sure) {
      state.past[state.step] = [was, ...(state.past[state.step] ?? [])].slice(0, ROUNDS)
    }
    ahead(state, set, state.step, state.order)
    const { kind } = steps[state.step]
    if (kind === 'play' || kind === 'slide') {
      state.order = nextKey(set.play, state.chord, state.order)
      const note = state.notes[state.step]
      if (note) note.sure = true
      const silent = kind === 'play' && steps[state.step].chance < 1 && strikes === state.strikes
      if (silent) state.notes[state.step] = null
    }
  }
  if (gone > 0) ahead(state, set, state.step + 1, state.order)
  state.strikes = strikes
  // What sounds says which key it was, and how far it is beside it.
  const { kind } = steps[state.step]
  const note = state.notes[state.step]
  const hz = frame.meter('pitchNow')
  if (note && hz >= 8 && (kind === 'play' || kind === 'slide')) {
    note.beside = clamp(frame.meter('besideNow'), -100, 100)
    if (set.play === 5 || gone > 0)
      note.pitch = heardAs(state, set, state.step, toSemitones(hz), note.pitch)
  }
  const length = stepStart(state.step + 1, swing) - stepStart(state.step, swing)
  return stepStart(state.step, swing) + clamp((now - state.since) / seconds, 0, length)
}

/** The rounds before this one as they are drawn: the ones heard, or before that what Off tune would make of them. */
export function pastRounds(state: LineState, set: LineSettings): LineNote[][] {
  return state.notes.map((note, i) => {
    const past = state.past[i] ?? []
    if (past.length > 0 || !note) return past
    return [1, 2, 3].map((round) => ({ ...note, beside: drawn(i, round, set.offTune) }))
  })
}

// --- By hand ------------------------------------------------------------------------

const [D2, A2, F3] = FIRST_CHORD
/** A phrase that stands there before anything is played: keys that are joined, and one struck by itself. */
const FIRST_PHRASE: readonly LineEvent[] = [
  { at: 0, kind: 'strike', pitch: D2, accent: 0, of: 0 },
  { at: 1, kind: 'slide', pitch: A2, accent: 0, of: 1 },
  { at: 1.7, kind: 'slide', pitch: F3, accent: 0, of: 2 },
  { at: 2.8, kind: 'slide', pitch: F3 - 5, accent: 0, of: 3 },
  { at: 3.4, kind: 'end', pitch: 0, accent: 0, of: 3 },
  { at: 3.8, kind: 'strike', pitch: A2 - 2, accent: 0, of: 4 },
  { at: 4.7, kind: 'slide', pitch: D2, accent: 0, of: 5 },
  { at: 6.1, kind: 'end', pitch: 0, accent: 0, of: 5 },
]
const PHRASE_SEC = 7

export function firstPhrase(set: LineSettings): HandPoint[] {
  const keys = FIRST_PHRASE.filter((event) => event.kind !== 'end').map((event) => event.pitch)
  return playLine(set, FIRST_PHRASE, PHRASE_SEC, { shaken: 0.44, points: 420 }).map((point) => ({
    ...point,
    beside: drawn(point.of, 0, set.offTune),
    key: keys[point.of],
    of: point.of < 4 ? 0 : 1,
  }))
}

/** Adds this frame to the line played by hand. True while it sounds. */
export function followHand(frame: DisplayFrame<LineState>): boolean {
  const { state, dt } = frame
  if (state.of !== 'hand') {
    state.of = 'hand'
    state.running = false
    state.past = []
    state.notes = []
  }
  const hz = frame.powered && frame.signal ? frame.meter('pitchNow') : 0
  const level = frame.meter('levelNow')
  if (!(hz >= 8) || !(level > 0.012) || !(dt > 0)) return false
  const strikes = Math.round(frame.meter('strikes'))
  const last = state.hand[state.hand.length - 1]
  const struck = !last || strikes !== state.strikes
  if (struck) {
    state.stroke += 1
    state.strikes = strikes
    state.clock += last ? 0.09 : 0
  }
  state.clock += Math.min(dt, 0.1)
  const held = frame.notes.filter((note) => note.released === null)
  const key =
    held.length > 0 ? toSemitones(held[held.length - 1].frequency) : (last?.key ?? toSemitones(hz))
  const pitch = toSemitones(hz)
  const open = Math.log2(Math.max(frame.meter('cutoffNow'), 16)) - pitch / 12
  // The readings come at half the pace of the frames: between two of them the line goes on without a stair.
  const ease = (from: number | undefined, to: number): number =>
    struck || from === undefined ? to : follow(from, to, dt, 0.018, 0.018)
  state.hand.push({
    at: state.clock,
    pitch: ease(last?.pitch, pitch),
    open: ease(last?.open, open),
    level: ease(last?.level, level),
    beside: ease(last?.beside, clamp(frame.meter('besideNow'), -100, 100)),
    of: state.stroke,
    key,
  })
  while (state.hand[0].at < state.clock - HAND_SEC) state.hand.shift()
  return true
}
