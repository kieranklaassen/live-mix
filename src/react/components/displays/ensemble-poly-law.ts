// The arithmetic of Ensemble Poly that its display draws, as the device has it
// (`cpp/devices/ensemble-poly/ensemble_poly.h` and `bucket_effects.h`): how far
// a filter is open, how the one line of buckets is swept in each of its three
// wirings, and what the short line of Phase leaves of every pitch.

import { clamp } from '../display-kit'

export const POLY_VOICES = 6
export const POLY_EFFECTS = ['Dry', 'Chorus', 'Phase', 'Ensemble'] as const
export const POLY_PLAYS = ['Chords', 'Unison', 'Up', 'Down', 'Up and down', 'Left running'] as const
export const POLY_KEYS = 'C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ')
export const POLY_CHORUS = 1
export const POLY_PHASE = 2
export const POLY_ENSEMBLE = 3
export const POLY_UNISON = 1
const POLY_LEFT = 5

/** `kContourOctaves`: how far the contour opens the filter at the top of its knob. */
export const POLY_CONTOUR_OCTAVES = 5
/** Where `tune` stops a filter, in octaves. */
const LOWEST = 4
const HIGHEST = 14.3

const TURN = 2 * Math.PI

/** What the display reads off the knobs. */
export interface PolySettings {
  cutoff: number
  resonance: number
  contour: number
  follow: number
  effect: number
  amount: number
  play: number
  tempo: number
  /** 0 is none, 1 is C. */
  low: number
  cents: number
  slowTo: number
  slowAmount: number
}

export function polySettings(value: (name: string) => number): PolySettings {
  return {
    cutoff: value('cutoff'),
    resonance: value('resonance'),
    contour: value('envAmount'),
    follow: value('keyFollow'),
    effect: Math.round(value('effect')),
    amount: value('effectAmount'),
    play: Math.round(value('play')),
    tempo: value('tempo'),
    low: Math.round(value('lowKey')),
    cents: value('lowCents'),
    slowTo: Math.round(value('lfoTo')),
    slowAmount: value('lfoAmount'),
  }
}

/** Whether the instrument plays by itself, and whether it goes on with no key down. */
export const polyWalks = (play: number): boolean => play > POLY_UNISON
export const polyLatched = (play: number): boolean => play === POLY_LEFT

/**
 * `tune`: how far the filter of a voice on `key` (60 is middle C) is open with
 * its contour at `level`, in octaves (log2 of hertz), for the touch that
 * leaves the filter where the knobs set it.
 */
export function polyOpen(
  set: Pick<PolySettings, 'cutoff' | 'contour' | 'follow'>,
  key: number,
  level: number,
): number {
  const open =
    Math.log2(set.cutoff) +
    (set.follow * (key - 60)) / 12 +
    POLY_CONTOUR_OCTAVES * set.contour * level
  return clamp(open, LOWEST, HIGHEST)
}

/** `is_low`: whether a key is the one of twelve that is tuned low. */
export const polyIsLow = (low: number, key: number): boolean =>
  low > 0 && (((Math.round(key) % 12) + 12) % 12) + 1 === low

/** `BucketEffects::triangle`: from -1 at the start of a turn to 1 in its middle. */
export function polyTriangle(turns: number): number {
  const t = turns - Math.floor(turns)
  return t < 0.5 ? 4 * t - 1 : 3 - 4 * t
}

/** How many times a second the slow sweep of an effect goes round. */
export function polySweepHz(effect: number, amount: number): number {
  if (effect === POLY_CHORUS) return 0.42 + 0.4 * amount
  if (effect === POLY_PHASE) return 0.11 + 0.16 * amount
  return effect === POLY_ENSEMBLE ? 0.59 : 0
}

/** One line of the buckets: how late it is, and how loud it is beside the voices themselves. */
export interface PolyLine {
  /** Milliseconds from the middle of its sweep. */
  off: number
  gain: number
}

/**
 * The lines an effect hears a voice through, with its slow sweep at `turn`.
 * `quick` is where the quick wave of the ensemble is. Chorus has one line,
 * which is added on the left and taken away on the right: two copies that
 * swing against each other.
 */
export function polyLines(effect: number, amount: number, turn: number, quick: number): PolyLine[] {
  if (effect === POLY_CHORUS) {
    const off = (0.5 + 1.9 * amount) * polyTriangle(turn)
    const gain = 0.7 * Math.sqrt(amount)
    return [
      { off, gain },
      { off: -off, gain },
    ]
  }
  if (effect === POLY_ENSEMBLE) {
    const slow = 0.3 + 0.5 * amount
    const fast = 0.03 + 0.075 * amount
    const wet = Math.sin((TURN / 4) * Math.min(amount / 0.15, 1))
    const own = 0.96 * Math.sin((TURN / 4) * amount)
    const middle = 1 + 0.14 * amount - own
    return [0, 1, 2].map((line) => ({
      off: slow * Math.sin(TURN * (turn + line / 3)) + fast * Math.sin(TURN * (quick + line / 3)),
      gain: wet * (line === 1 ? Math.max(middle, 0.5 * own) : own),
    }))
  }
  return []
}

/** How loud the voices themselves are beside the lines: an ensemble has nothing but its lines. */
export function polyDry(effect: number, amount: number): number {
  return effect === POLY_ENSEMBLE ? Math.cos((TURN / 4) * Math.min(amount / 0.15, 1)) : 1
}

/** `phase`: how late its line is on one side, in milliseconds; the right side follows the left. */
export function polyPhaseMs(amount: number, turn: number, right = false): number {
  return 0.42 * Math.pow(2, (0.8 + 0.4 * amount) * polyTriangle(turn - (right ? 0.035 : 0)))
}

/**
 * What Phase leaves of a pitch: 0 where the line takes it out, 1 where it adds
 * all it can. The line is fed `round` of its own end and is heard at 1 + round,
 * which leaves nothing at all in the middle between two teeth.
 */
export function polyComb(amount: number, ms: number, hz: number): number {
  if (amount <= 0) return 1
  const round = 0.12 + 0.46 * amount
  const wet = Math.sqrt(amount) * (1 + round)
  const w = TURN * hz * 0.001 * ms
  const c = Math.cos(w)
  const s = -Math.sin(w)
  // 1 + wet z / (1 - round z), with z the line's delay.
  const size = (1 - round * c) ** 2 + (round * s) ** 2
  const re = 1 + (wet * (c - round)) / size
  const im = (wet * s) / size
  return Math.sqrt(re * re + im * im) / (1 + wet / (1 - round))
}
