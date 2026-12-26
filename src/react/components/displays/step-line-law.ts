// The arithmetic of Step Line for its display: the rows it plays, which of the
// held keys a step takes, and how one note opens, closes and gives way. Every
// figure is the device's own (`cpp/devices/step-line/`: `step_line.h`,
// `step_line_osc.h`, `step_line_hand.h`, `rows.h`, and the player of steps in
// `cpp/kit/steps.h`), and the comment at each says which.

import { clamp } from '../display-kit'

/** One step of a row (`kit::RowStep`): what it does, which key of the chord it takes, its accent and its chance. */
export interface LineStep {
  kind: 'play' | 'slide' | 'hold' | 'rest'
  offset: number
  accent: number
  chance: number
}

const row = (name: string, words: string, swing = 0) => ({
  name,
  swing,
  steps: words.split(' ').map((word): LineStep => {
    const kind =
      word === '-' ? 'rest' : word === '=' ? 'hold' : word.startsWith('~') ? 'slide' : 'play'
    const said = kind === 'play' || kind === 'slide'
    const [offset, accent = 0, chance = 1] = said
      ? word.replace('~', '').split(':').map(Number)
      : [0]
    return { kind, offset, accent, chance }
  }),
})

/** `kRows`, in the order of the Row control: key, accent and chance of a stroke, `~` slides, `=` holds on, `-` rests. */
export const LINE_ROWS: readonly { name: string; swing: number; steps: readonly LineStep[] }[] = [
  row('Straight', '0:0.6 0 0:0.25 0'),
  row('With rests', '0:0.8 - 0 0:0.3 - 0:0.7 - 0'),
  row('Off the beat', '- - 0:0.7 0 - - 1:0.9 -'),
  row('Long and short', '0:0.7 = = 2 1:0.5 = = -'),
  row('Held in threes', '0:0.8 = = 3 = = 1:0.5 = = 4 = = 0:0.6 = 2 ='),
  row('Walking', '0:0.7 = 1 = 2:0.4 = 3 = 4:0.6 = 3 = 2:0.4 = 1 ='),
  row('Rubber', '0:0.8 ~1 = ~0 - 0:0.4 ~-1 -'),
  row('Gallop', '0:0.8 - 0:0.1 1:0.2'),
  row('Shuffle', '0:0.8 0 - 1:0.3 0:0.5 - 1 2:0.4', 1),
  row('Sixteen wide', '0:1 3 - -1:0.5 4:0.4 = - 0:0.7 5 - -2:0.8 ~0 - 6:0.3 2 -'),
  row(
    'Now and then',
    '0:0.8 - 1:0.2:0.35 0:0:0.5 - 2:0.4:0.6 - 3:0:0.3 0:0.6:0.7 - -1:0.3:0.5 - 4:0:0.4 1:0.2:0.4 - 5:0.5:0.3',
  ),
  row('Long held', '0:0.4 = = = = = ~1 = = = = = ~-1 = = -'),
]

/** `kPivot`, `kEnvOctaves`, `kWobbleOctaves`, `kShakeSemitones`, `kOffCents`, and the ends of the oscillator's pitch. */
const PIVOT = 84.3763
const ENV_OCTAVES = 6
const WOBBLE_OCTAVES = 2.6
const SHAKE_SEMITONES = 2.2
const OFF_CENTS = 48
/** `Contour::kAim`, `kThousandth`. */
const AIM = 1.3
const THOUSANDTH = 6.907755279

const NAMES = [
  'cutoff', 'resonance', 'envAmount', 'keyFollow', 'wobble', 'hold', 'attack', 'decay',
  'sustain', 'release', 'glide', 'offTune', 'play', 'row', 'rate', 'gate',
] as const // prettier-ignore

/** What the display reads off the knobs: the names are the device's. */
export type LineSettings = Record<(typeof NAMES)[number], number>
export const LINE_PARAMS: readonly string[] = NAMES

export function lineSettings(value: (name: string) => number): LineSettings {
  const set = Object.fromEntries(NAMES.map((name) => [name, value(name)])) as LineSettings
  set.play = clamp(Math.round(set.play), 0, 5)
  set.row = clamp(Math.round(set.row), 0, LINE_ROWS.length - 1)
  return set
}

/** Pitch as the device counts it: semitones over 1 Hz. */
export const toSemitones = (hz: number): number => 12 * Math.log2(Math.max(hz, 1e-3))
export const fromSemitones = (semitones: number): number => Math.pow(2, semitones / 12)
/** Seconds one step of the row lasts, and one turn of the slow wave. */
export const stepSeconds = (set: Pick<LineSettings, 'rate'>): number => 15 / set.rate
/** How many steps after the row's start a step begins: the second of a pair comes late by the row's swing. */
export const stepStart = (step: number, swing: number): number =>
  step + (step % 2 === 1 ? swing / 3 : 0)

// --- Which key a step takes ------------------------------------------------------

/** Where the order stands: the key it took last, in semitones, and the octave it took it in. */
export interface OrderPlace {
  last: number | null
  octave: number
  rising: boolean
}
export const ORDER_START: OrderPlace = { last: null, octave: 0, rising: true }

/** `StepPlayer::note_at`: the key `offset` keys of the chord from one of them, the chord repeating in every octave. */
export function chordNote(keys: readonly number[], rank: number, octave: number, offset: number) {
  const place = rank + offset
  const turns = Math.floor(place / keys.length)
  let pitch = keys[place - turns * keys.length] + 12 * (octave + turns)
  // The device brings a pitch it cannot play in by octaves.
  while (pitch > toSemitones(12000)) pitch -= 12
  while (pitch < toSemitones(8)) pitch += 12
  return pitch
}

/**
 * `StepPlayer::choose` for Play's rows: the lowest key, up, down, and up and
 * down over two octaves. `keys` are the held ones from low to high. By chance
 * nobody can say beforehand, and it stays on the lowest until it is heard.
 */
export function nextKey(
  play: number,
  keys: readonly number[],
  at: OrderPlace,
): OrderPlace & { rank: number } {
  const top = keys.length - 1
  const last = at.last
  if (play < 2 || play > 4) return { last: keys[0], octave: 0, rising: true, rank: 0 }
  const octaves = play === 4 ? 2 : 1
  const above = (): (OrderPlace & { rank: number }) | null => {
    const rank = last === null ? -1 : keys.findIndex((key) => key > last)
    if (rank >= 0) return { last: keys[rank], octave: at.octave, rising: true, rank }
    return at.octave + 1 < octaves
      ? { last: keys[0], octave: at.octave + 1, rising: true, rank: 0 }
      : null
  }
  const below = (): (OrderPlace & { rank: number }) | null => {
    let rank = top
    while (rank >= 0 && last !== null && keys[rank] >= last) rank -= 1
    if (rank >= 0) return { last: keys[rank], octave: at.octave, rising: false, rank }
    return at.octave > 0
      ? { last: keys[top], octave: at.octave - 1, rising: false, rank: top }
      : null
  }
  const low = { last: keys[0], octave: 0, rising: true, rank: 0 }
  if (play === 3)
    return (
      (last === null ? null : below()) ?? {
        last: keys[top],
        octave: octaves - 1,
        rising: false,
        rank: top,
      }
    )
  if (play === 2) return (last === null ? null : above()) ?? low
  if (last === null) return low
  return (at.rising ? (above() ?? below()) : (below() ?? above())) ?? low
}

// --- One note ----------------------------------------------------------------------

/** What happens to the line at a moment: a stroke, a slide to a new pitch, or the end of its gate. */
export interface LineEvent {
  at: number
  kind: 'strike' | 'slide' | 'end'
  /** Semitones over 1 Hz; the end of a gate has none. */
  pitch: number
  accent: number
  /** Which step or key it belongs to. */
  of: number
}

/** One moment of the line. */
export interface LinePoint {
  at: number
  /** Semitones over 1 Hz, with the way of a slide and the shake of the slow wave in it. */
  pitch: number
  /** Octaves the filter stands over the note; under none it is closed over it. */
  open: number
  /** The level, 1 for a full stroke at its height. */
  level: number
  of: number
}

/** How far a note starts beside its pitch at most, in cents: `off` times three quarters of the draw. */
export const besideCents = (offTune: number): number => 0.75 * Math.pow(offTune, 1.5) * OFF_CENTS

/** One turn of the slow wave (`control`): a triangle that starts where it is going up. */
export const slowWave = (turn: number): number =>
  turn < 0.25 ? 4 * turn : turn < 0.75 ? 2 - 4 * turn : 4 * turn - 4

/** `control`: the octaves over a note at which the filter stands, for the envelope's level and the slow wave's place. */
export function openOver(
  set: LineSettings,
  pitch: number,
  touch: number,
  accent: number,
  contour: number,
  wave: number,
): number {
  const depth = (0.5 + 0.72 * touch) * (1 + 0.4 * accent)
  const octaves =
    Math.log2(set.cutoff) +
    (set.keyFollow * (pitch - PIVOT)) / 12 +
    set.envAmount * ENV_OCTAVES * depth * contour +
    Math.max(set.wobble, 0) * WOBBLE_OCTAVES * wave +
    (touch - 0.7) * 1.1 +
    0.45 * accent +
    0.5 * Math.max(-set.wobble, 0) * wave
  return clamp(octaves, 4, 14.5) - pitch / 12
}

/** `stir`: how busy the hand is after a stroke that came so many seconds after the last. */
const stirred = (stir: number, gone: number): number =>
  Math.min(1, stir * Math.exp(-1.6 * gone) + (gone < 0.5 ? 0.3 : 0))

/**
 * The line the device plays for these events, point by point until `until`:
 * its one envelope (`Contour`) charged by each stroke from what was left of
 * the last, its filter over it, and its pitch on the way of each slide
 * (`PitchPath`). `round` is how long a row takes to come round, for how busy
 * its strokes have made it when it starts; `shaken`
 * is when the shake of the slow wave comes in after a stroke, none in a row.
 */
export function playLine(
  set: LineSettings,
  events: readonly LineEvent[],
  until: number,
  options: { touch?: number; round?: number; shaken?: number; points?: number } = {},
): LinePoint[] {
  const { touch = 0.7, round = 0, shaken = 0, points = 220 } = options
  const attack = Math.max(0.0015, set.attack * (1.45 - 0.65 * touch))
  const rise = Math.log(AIM / (AIM - 1)) / attack
  const step = stepSeconds(set)
  const grain = until / points
  const line: LinePoint[] = []
  let contour = 0
  let gate = 0
  let from = 0
  let to = 0
  let slide = 0
  let slid = 0
  let accent = 0
  let of = -1
  let rising = false
  let held = false
  let struck = -100
  let stir = 0
  const strikes = round > 0 ? events.filter((event) => event.kind === 'strike') : []
  for (const lap of [-3, -2, -1]) {
    for (const { at } of strikes) {
      stir = stirred(stir, at + lap * round - struck)
      struck = at + lap * round
    }
  }
  events.forEach((event, i) => {
    const end = Math.min(until, events[i + 1]?.at ?? until)
    if (event.kind === 'end') held = false
    else {
      accent = event.accent
      of = event.of
      if (event.kind === 'slide' && held) {
        from = to
        slid = event.at
        slide = set.glide * (event.pitch > from ? 0.88 : 1.15) * 0.25
      } else {
        rising = held = true
        slide = 0
        stir = stirred(stir, event.at - struck)
        struck = event.at
      }
      to = event.pitch
    }
    const quick = (1 - 0.3 * stir) * (1 - 0.4 * accent)
    let t = event.at
    // A stroke is looked at closely while it rises and while a slide is on its way, and then by the grain.
    let dt = event.kind === 'end' ? grain : Math.min(grain, Math.max(attack / 3, grain / 6))
    while (t < end && line.length < 4000) {
      const turn = t / step
      const wave = slowWave(turn - Math.floor(turn))
      const late = clamp((t - struck - shaken) * 1.8, 0, 1)
      const shake = Math.pow(Math.max(-set.wobble, 0), 1.5) * SHAKE_SEMITONES * wave * late
      const way = slide > 0 ? (from - to) * Math.exp(-(t - slid) / slide) : 0
      const level = contour + (gate - contour) * set.hold
      line.push({
        at: t,
        pitch: to + way + shake * (0.55 + 0.65 * touch),
        open: openOver(set, to + way, touch, accent, contour, wave),
        level: level * (1 + 0.4 * accent),
        of,
      })
      const go = Math.min(dt, end - t) || dt
      if (!held) {
        const fall = Math.exp((-THOUSANDTH * go) / set.release)
        contour *= fall
        gate *= fall
      } else {
        const charged = Math.exp(-rise * go)
        gate = Math.min(1, AIM + (gate - AIM) * charged)
        if (rising) {
          contour = AIM + (contour - AIM) * charged
          if (contour >= 1) rising = false
          contour = Math.min(1, contour)
        } else {
          const fall = Math.exp((-THOUSANDTH * go) / (set.decay * quick))
          contour = set.sustain + (contour - set.sustain) * fall
        }
      }
      t += go
      dt = Math.min(grain, dt * 1.35)
    }
  })
  return line
}

/** The events of one round of a row, in seconds: `notes` holds the pitch each step takes, null where it is not drawn. */
export function rowEvents(set: LineSettings, notes: readonly (number | null)[]): LineEvent[] {
  const { steps, swing } = LINE_ROWS[set.row]
  const step = stepSeconds(set)
  const events: LineEvent[] = []
  let sounds = false
  steps.forEach(({ kind, accent }, i) => {
    const at = stepStart(i, swing) * step
    const pitch = notes[i]
    if (kind === 'rest' || (kind === 'play' && pitch === null)) {
      if (sounds) events.push({ at, kind: 'end', pitch: 0, accent: 0, of: i })
      sounds = false
    } else if (kind !== 'hold' && pitch !== null) {
      events.push({
        at,
        kind: kind === 'slide' && sounds ? 'slide' : 'strike',
        pitch,
        accent,
        of: i,
      })
      sounds = true
    }
    // `place_gate`: the note ends inside this step unless the next one takes it on.
    const next = steps[(i + 1) % steps.length].kind
    if (!sounds || next === 'hold' || next === 'slide' || set.gate >= 1) return
    const length = stepStart(i + 1, swing) - stepStart(i, swing)
    events.push({ at: at + set.gate * length * step, kind: 'end', pitch: 0, accent: 0, of: i })
    sounds = false
  })
  return events
}
