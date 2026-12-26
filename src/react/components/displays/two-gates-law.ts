// What Two Gates does to a wave, as its core does it (`cpp/devices/two-gates/`):
// the folder and the waves beside it (folder.h), the bending and the ringing
// (two_gates.h), and the circuit of a gate at one amount of light (gate.h).
// The display draws what comes out of `gateWave` and nothing it made up.

import { clamp } from '../display-kit'

export const GATES_PARAMS = [
  'wave',
  'shape',
  'fold',
  'foldMotion',
  'second',
  'tune2',
  'level2',
  'bend',
  'back',
  'ring',
  'gate',
  'play',
  'rate',
  'steps',
  'row',
] as const
export type GatesParam = (typeof GATES_PARAMS)[number]
export type GatesSettings = Readonly<Record<GatesParam, number>>
/** The parameters that are a choice, which a sweep may leave between two. */
const CHOICES = new Set<GatesParam>(['wave', 'second', 'gate', 'play', 'steps', 'row'])

export const gatesSettings = (value: (name: string) => number): GatesSettings =>
  Object.fromEntries(
    GATES_PARAMS.map((name) => [name, CHOICES.has(name) ? Math.round(value(name)) : value(name)]),
  ) as Record<GatesParam, number>

export const OWN_KEY = 1
export const FIXED = 2
export const SLOW = 3
export const HELD = 1
export const PULSE = 2
export const IN_ROW = 3

// --- The folder -------------------------------------------------------------

/** Where the six cells turn the wave round, and where it stands there. */
export const TURNS_AT = [0.62, 1.72, 2.9, 4.12, 5.4, 6.75]
const STANDS = [0.62, -0.52, 0.68, -0.74, 0.82, -0.88]
const KNEE = 0.34
const REST_DRIVE = 0.36
const FULL_DRIVE = 7.2
const SLOPES = [
  1,
  ...TURNS_AT.slice(1).map((at, i) => (STANDS[i + 1] - STANDS[i]) / (at - TURNS_AT[i])),
  1.25,
]
const corner = (z: number): number => 0.5 * (z + Math.sqrt(z * z + KNEE * KNEE))

/** What the folder makes of one input. */
export function foldOf(x: number): number {
  let y = x
  for (let c = 0; c < TURNS_AT.length; c++)
    y += (SLOPES[c + 1] - SLOPES[c]) * (corner(x - TURNS_AT[c]) - corner(-x - TURNS_AT[c]))
  return y
}

/** How hard the sine is driven by a fold of 0 to 1. */
export const driveOf = (folds: number): number =>
  REST_DRIVE + (FULL_DRIVE - REST_DRIVE) * Math.pow(clamp(folds, 0, 1), 1.4)
const biasOf = (drive: number): number => {
  const over = drive - REST_DRIVE
  return (0.3 * over) / (0.3 + over) + 0.03 * over
}

/** How far each of the six cells is awake at a drive, 0..1. */
export const cellsAwake = (drive: number): number[] =>
  TURNS_AT.map((at) => clamp((drive + biasOf(drive) - at) / 0.9 + 0.5, 0, 1))

/** The fold at which a cell is half awake. */
export function foldThatWakes(cell: number): number {
  let low = 0
  let high = 1
  for (let i = 0; i < 24; i++) {
    const middle = (low + high) / 2
    const drive = driveOf(middle)
    if (drive + biasOf(drive) < TURNS_AT[cell]) low = middle
    else high = middle
  }
  return high
}

interface Levels {
  offset: number
  note: number
  gain: number
  over: number
}
const LEVELS = 96
const levels: (Levels | undefined)[] = []

/** What a drive leaves as an offset, how much of the note is in it, and the gain that evens it out. */
function levelsOf(drive: number): Levels {
  const slot = Math.round(((drive - REST_DRIVE) / (FULL_DRIVE - REST_DRIVE)) * LEVELS)
  const known = levels[slot]
  if (known) return known
  let sum = 0
  let square = 0
  let first = 0
  for (let k = 0; k < 128; k++) {
    const sine = Math.sin((2 * Math.PI * (k + 0.5)) / 128)
    const y = foldOf(drive * sine + biasOf(drive))
    sum += y / 128
    square += (y * y) / 128
    first += (y * sine * 2) / 128
  }
  const over = 1.25 + 0.26 * (drive - REST_DRIVE)
  const above = Math.max(0, 2 * (square - sum * sum) - first * first)
  const gain = 1 / Math.sqrt(1 + 0.8 * over * over * above)
  return (levels[slot] = { offset: sum, note: first, gain, over: gain * over })
}

// --- The gate ---------------------------------------------------------------

/** What each place of the switch puts in the circuit: how fast it charges, its load, its makeup. */
const CIRCUITS = [
  { capacitors: 60, load: 0.28, makeup: 1.48 },
  { capacitors: 1, load: 0, makeup: 1 },
  { capacitors: 0.5, load: 0.035, makeup: 1.05 },
]
const LIT_OHMS = 28000

// --- One oscillator, through its gate ---------------------------------------

export interface GateVoice {
  /** Its pitch, and that of the other one that bends and rings it. */
  hz: number
  otherHz: number
  /** How far it is folded, 0..1, and how much of `wave` stands in for the folds. */
  folds: number
  share: number
  wave: number
  /** How far the other bends it (radians) and rings it (0..1). */
  index: number
  ring: number
  /** How far a slow other bends its speed. */
  slow: number
  /** The light in the gate, 0..1, and the switch. */
  light: number
  gate: number
  /** Where the two stand in their cycles at the left edge of the picture. */
  phase: number
  otherPhase: number
}

/** The points of one cycle. */
export const CYCLE_POINTS = 112
/** The filters run in for so many cycles before the picture begins. */
const RUN_IN = 1.5

/** How far Bend bends, in radians, and how much of it fits under the top of the band. */
export const bendIndex = (bend: number, hz: number, otherHz: number): number =>
  Math.min(5 * Math.pow(bend, 1.6), Math.max(0, (12000 - hz) / otherHz - 1))

/** The wave a gate lets through, over so many cycles, and its level against what went in. */
export function gateWave(
  voice: GateVoice,
  cycles: number,
): { wave: Float32Array; peak: number; passes: number } {
  const { hz, otherHz, folds, share, wave: kind, index, ring, slow, light } = voice
  const rate = CYCLE_POINTS * hz
  const swing = 1 + (0.8 * index * otherHz) / hz
  const drive = Math.max(REST_DRIVE, Math.min(driveOf(folds), 8000 / (hz * swing)))
  const { offset, note, gain, over } = levelsOf(drive)
  const bias = biasOf(drive)
  const beside = besideWave(kind, clamp(5000 / (hz * swing), 2, 20))
  const summer = 1 - Math.exp((-2 * Math.PI * 2600) / rate)
  const wire = 1 - Math.exp((-2 * Math.PI * 7000) / rate)
  const circuit = CIRCUITS[clamp(voice.gate, 0, 2)]
  const charge = (0.5 / rate / LIT_OHMS) * circuit.capacitors
  const g1 = (charge / 1e-9) * light
  const g2 = (charge / 220e-12) * light
  const ga = 1 + (charge / 220e-12) * circuit.load
  const run = Math.round(RUN_IN * CYCLE_POINTS)
  const count = Math.max(2, Math.round(cycles * CYCLE_POINTS) + 1)
  const out = new Float32Array(count)
  let round = 0
  let rounder = 0
  let s1 = 0
  let s2 = 0
  let peak = 0
  let went = 0
  let came = 0
  let turned = voice.phase - run / CYCLE_POINTS
  for (let i = -run; i < count; i++) {
    const other = Math.sin(2 * Math.PI * (voice.otherPhase + ((i / CYCLE_POINTS) * otherHz) / hz))
    const sine = Math.sin(2 * Math.PI * turned + index * other)
    turned += (1 + slow * other) / CYCLE_POINTS
    round += summer * (foldOf(drive * sine + bias) - offset - note * sine - round)
    rounder += wire * (round - rounder)
    let y = (1 - share) * (gain * sine + over * rounder)
    if (share > 0) y += share * beside(sine)
    y *= 1 - ring + 1.35 * ring * other
    const u1 = ((s1 + g1 * y) * ga - g1 * s2) / ((1 + 2 * g1) * ga + g1 * g2)
    const u2 = (s2 + g2 * u1) / ga
    s1 = 2 * u1 - s1
    s2 = 2 * u2 - s2
    if (i < 0) continue
    const passed = u2 * circuit.makeup
    out[i] = passed
    peak = Math.max(peak, Math.abs(passed))
    went += y * y
    came += passed * passed
  }
  return { wave: out, peak, passes: went > 0 ? Math.sqrt(came / went) : 0 }
}

const flat = (x: number): number => x / Math.sqrt(1 + x * x)
const SHARPER = 3
const TIP = 0.98

/** What the pressed waves leave as an offset, and what brings them to the loudness of a sine. */
function edgeLevels(edge: number): { offset: number; pulse: number; square: number } {
  let sum = 0
  let power = 0
  let pressed = 0
  for (let k = 0; k < 32; k++) {
    const sine = Math.sin((2 * Math.PI * (k + 0.5)) / 32)
    const y = flat(SHARPER * edge * (sine - TIP))
    sum += y / 32
    power += (y * y) / 32
    pressed += flat(edge * sine) ** 2 / 32
  }
  return {
    offset: sum,
    pulse: (0.7 * Math.SQRT1_2) / Math.sqrt(Math.max(1e-3, power - sum * sum)),
    square: (0.8 * Math.SQRT1_2) / Math.sqrt(pressed),
  }
}

/** The wave Shape brings in: a triangle, a square, or the pressed tip of the sine. */
function besideWave(kind: number, edge: number): (sine: number) => number {
  if (kind === 0)
    return (sine) => {
      const u = sine * sine
      return 1.15 * sine * (0.67676 + u * (-0.56267 + u * (2.98904 + u * (-4.7053 + u * 2.56178))))
    }
  const at = edgeLevels(edge)
  if (kind === 1) return (sine) => at.square * flat(edge * sine)
  return (sine) => at.pulse * (flat(SHARPER * edge * (sine - TIP)) - at.offset)
}

// --- The row ----------------------------------------------------------------

/** A step of a row: the place among the keys it goes to and its accent; a rest, or a hold, has none. */
export type RowMark = readonly [key: number, accent: number, slides?: boolean] | null

/** The five steps of each row, on a chord and on one key alone, as the core lays them. */
export const GATE_ROWS: readonly {
  name: string
  chord: readonly RowMark[]
  alone: readonly RowMark[]
}[] = [
  {
    name: 'Climb',
    chord: [
      [0, 1],
      [1, 0.2],
      [2, 0.4],
      [3, 0.2],
      [4, 0.6],
    ],
    alone: [
      [0, 1],
      [0, 0.2],
      [1, 0.6],
      [1, 0.2],
      [2, 0.5],
    ],
  },
  {
    name: 'Hand drum',
    chord: [[0, 1], null, [1, 0], [1, 0.8], null],
    alone: [[0, 1], null, [0, 0], [1, 0.8], null],
  },
  {
    name: 'Gallop',
    chord: [[0, 1], null, [2, 0.3], [0, 0.1], [0, 0.5]],
    alone: [[0, 1], null, [1, 0.3], [0, 0.1], [0, 0.5]],
  },
  {
    name: 'Slide',
    chord: [[0, 1], [2, 0, true], [1, 0, true], [3, 0, true], null],
    alone: [[0, 1], null, [1, 0, true], null, [0, 0, true]],
  },
  {
    name: 'Fall',
    chord: [[5, 1], [3, 0.5], [1, 0.3], null, null],
    alone: [[2, 1], [1, 0.5], [0, 0.3], null, null],
  },
  {
    name: 'Wander',
    chord: [[0, 0.6], [0, 0], null, [0, 1], [0, 0.2]],
    alone: [[0, 0.6], [0, 0], null, [0, 1], [0, 0.2]],
  },
]
/** The strokes of a beat at each place of Steps. */
export const STEPS_A_BEAT = [0.5, 1, 2, 3, 4, 6]
