// How many notes each instrument of the engine's can sound at once. One more
// takes the place of another, which is cut off for it within a few
// milliseconds. Whoever has notes ring on past their keys has to know it. Beside
// that, what an instrument does with keys that are held together.

import { type HandName } from '../music/performing'

/** Most instruments have as many as this. */
const USUAL = 12

/** Those that have others, by what their sources say: a test reads it there. */
const OTHERS: Readonly<Record<number, readonly string[]>> = {
  128: ['glow-organ', 'wheel-and-dog'],
  48: ['zone-sampler'],
  32: ['felt-piano', 'harp'],
  20: ['tine-piano'],
  16: [
    ...['afterglow', 'closed-eyes', 'common-air', 'droplets', 'ember', 'fm-glass', 'mallets'],
    ...['organ', 'sampler', 'staircase', 'string-machine', 'tape-orchestra', 'twin-bars'],
    ...['wavetable', 'zither'],
  ],
  10: [
    ...['bronze-vowels', 'coloured-noise', 'dusk', 'fingertip', 'graft', 'pedal-steel'],
    ...['shortwave', 'string-section'],
  ],
  8: [
    ...['atmosphere', 'aurora', 'binaural', 'breath-pacer', 'clarinet', 'drone', 'flute'],
    ...[
      'grain-synth',
      'horns',
      'isochronic',
      'outdoors',
      'still-point',
      'struck-filters',
      'tanpura',
    ],
    ...['thesis', 'west-coast'],
  ],
  6: ['ensemble-poly', 'hand-horn', 'overtone'],
  4: ['double-bass', 'solo-cello', 'solo-viola', 'solo-violin', 'string-bass'],
  2: ['ribbon', 'two-gates'],
  // These slide from one key to the next where both are held.
  1: ['acid-bass', 'fm-bass', 'ladder-bass', 'step-line', 'sub-bass', 'three-waves'],
}

const VOICES = new Map(
  Object.entries(OTHERS).flatMap(([count, ids]) => ids.map((id) => [id, Number(count)] as const)),
)

type Controls = Readonly<Record<string, number>>

/** Players in one group of the string section, by its control for them. */
const SEATS = [1, 4, 8]
const GROUPS = 5

/** Those whose keys are shared out among players, and are fewer where the players are. */
const SHARED_OUT = new Map<string, (controls: Controls) => number>([
  [
    'string-section',
    ({ seats, part, basses }) => {
      const each = SEATS[seats] ?? 8
      // One group alone, or all of them, less the basses where they rest or double.
      return part > 0 ? each : each * (basses > 0 ? GROUPS - 1 : GROUPS)
    },
  ],
])

/** How many notes an instrument can sound at once, as its controls are set where they are said. */
export function voicesOf(deviceId: string, controls?: Controls): number {
  const most = VOICES.get(deviceId) ?? USUAL
  return controls ? Math.min(most, SHARED_OUT.get(deviceId)?.(controls) ?? most) : most
}

/**
 * How long the keys of one chord may take to go down, in seconds, on an
 * instrument that does something else with one that comes later: it slides there
 * from a note that sounds, or sweeps the whole chord anew.
 */
const CHORD_SEC = new Map([
  ['bent-blade', 0.06],
  ['chord-harp', 0.03],
  ['double-bass', 0.06],
  ['fingertip', 0.06],
  ['pedal-steel', 0.05],
  ['ribbon', 0.06],
  ['solo-cello', 0.06],
  ['solo-viola', 0.06],
  ['solo-violin', 0.06],
  ['step-line', 0.06],
  ['string-section', 0.06],
])

/** How long an instrument takes for one chord. Nothing for one that strikes every key, whenever it comes. */
export const chordSecOf = (deviceId: string): number | undefined => CHORD_SEC.get(deviceId)

/** Those that do so where a control of theirs is set for it. */
const JOINS_WHERE = new Map<string, (controls: Controls) => boolean>([
  // Under half a millisecond from string to string a key is one pluck.
  ['chord-harp', ({ strum }) => strum >= 0.5],
  // Legato, the last of its three voice modes.
  ['ember', ({ voiceMode }) => voiceMode === 2],
  // All six voices on one key, or a note that slides in from the one before it.
  ['ensemble-poly', ({ play, glide }) => play === 1 || glide > 0],
  // Any but the first, in which each finger has a note of its own.
  ['fingertip', ({ fingers }) => fingers !== 0],
  // Solo, the first of its two ways to play.
  ['hand-horn', ({ play }) => play === 0],
  // As far as it bends from a string that is held.
  ['pedal-steel', ({ range }) => range > 0],
  // Unless the last choice gives another held key a finger of its own.
  ['ribbon', ({ second }) => second !== 4],
  // Unless each note gets a bow of its own.
  ...['double-bass', 'solo-cello', 'solo-viola', 'solo-violin'].map(
    (id) => [id, ({ leftHand }: Controls) => leftHand !== 2] as const,
  ),
  // Long bows, one for each note, or a trembling one: a short, thrown or plucked note is one of its own.
  ['string-section', ({ way }) => way === 0 || way === 1 || way === 4],
  // Both oscillators on one key, the first choice of what the second follows.
  ['two-gates', ({ second }) => second === 0],
])

/**
 * Whether an instrument, with its controls set so, takes a key that is still
 * held together with the next one: it slides from the one to the other, or it
 * strikes both.
 */
export const joinsHeld = (deviceId: string, controls: Controls): boolean =>
  voicesOf(deviceId) === 1 || (JOINS_WHERE.get(deviceId)?.(controls) ?? false)

/** Those that are sung. They have keys, and what comes out of them has a breath. */
const SUNG: readonly string[] = ['choir']

/** Those that are plucked, whatever they are else, where a control of theirs is set for it. */
const PLUCKED_WHERE = new Map<string, (controls: Controls) => boolean>([
  // Plucked, the first of its three ways to play.
  ['bowed-string', ({ mode }) => mode === 0],
  // The last of the ways a bow can go, which is none.
  ...['double-bass', 'solo-cello', 'solo-viola', 'solo-violin'].map(
    (id) => [id, ({ stroke }: Controls) => stroke === 4] as const,
  ),
  ['string-section', ({ way }) => way === 5],
])

/** How much of its attack a note has behind it when it is about half as loud as it will be: bows begin slowly. */
const HALF_UP = 3 / 4

/**
 * For how many seconds an instrument that is bowed, blown or sung holds a note on
 * under what takes its place in the next chord, so that nothing falls away
 * between the two. Nothing for one that is struck or plucked anew, and for one
 * that slides between keys that are held.
 */
export function carriesOver(
  deviceId: string,
  controls: Controls,
  hand?: HandName,
): number | undefined {
  const isCarried = hand === 'strings' || hand === 'winds' || SUNG.includes(deviceId)
  if (!isCarried || joinsHeld(deviceId, controls) || PLUCKED_WHERE.get(deviceId)?.(controls)) {
    return undefined
  }
  return HALF_UP * (controls.attack ?? 0)
}
