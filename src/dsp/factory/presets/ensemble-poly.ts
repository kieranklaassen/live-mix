import { type FactoryPreset, type Phrase } from '../types'

// Ensemble Poly brings its own chorus, phase and ensemble, so no second one
// follows it here: what comes after it is a room, tape, a repeat or a cabinet.
// Rooms stay small. The two presets with a key tuned low are heard on a chord
// that has the key and then on one that has not.

const SWEET_THIRD: Phrase = {
  notes: [
    { atSec: 0, durSec: 2.6, note: 48 },
    { atSec: 0, durSec: 2.6, note: 55 },
    { atSec: 0, durSec: 2.6, note: 64 },
    { atSec: 0, durSec: 2.6, note: 72, gain: 0.6 },
    { atSec: 2.8, durSec: 2.6, note: 50 },
    { atSec: 2.8, durSec: 2.6, note: 57 },
    { atSec: 2.8, durSec: 2.6, note: 65 },
    { atSec: 2.8, durSec: 2.6, note: 72, gain: 0.6 },
  ],
}

const QUARTER_TONE: Phrase = {
  notes: [
    { atSec: 0, durSec: 2.8, note: 52 },
    { atSec: 0, durSec: 2.8, note: 59 },
    { atSec: 0, durSec: 2.8, note: 64 },
    { atSec: 0, durSec: 2.8, note: 69, gain: 0.6 },
    { atSec: 3, durSec: 2.6, note: 50 },
    { atSec: 3, durSec: 2.6, note: 57 },
    { atSec: 3, durSec: 2.6, note: 65 },
    { atSec: 3, durSec: 2.6, note: 69, gain: 0.6 },
  ],
}

export const ENSEMBLE_POLY_PRESETS: readonly FactoryPreset[] = [
  // Ensemble strings.
  {
    id: 'ensemble-poly-evening-section',
    name: 'Evening string section',
    category: 'string',
    description:
      'Six players become a section: saws through the ensemble, with a slow bow and a wooden room close round them.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Evening strings' },
    effects: [{ deviceId: 'ether-reverb', preset: 'Room', params: { mix: 0.22 } }],
  },
  {
    id: 'ensemble-poly-low-section-on-tape',
    name: 'Low section on tape',
    category: 'string',
    description:
      'The ensemble turned dark and slow for the lower strings, on quarter inch tape that takes the last of the edge off.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Evening strings',
      params: { cutoff: 720, attack: 0.4, sub: 0.6, release: 2.2, volume: -11.5 },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber' },
    ],
    preview: 'low',
  },
  // Brass that opens.
  {
    id: 'ensemble-poly-gold-doors',
    name: 'Gold doors opening',
    category: 'pad',
    description:
      'Brass whose filter opens a moment after the key, wider the harder you play, on a short plate.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Brass that opens' },
    effects: [{ deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.18 } }],
  },
  {
    id: 'ensemble-poly-far-horns-at-dusk',
    name: 'Slow gold from afar',
    category: 'pad',
    description:
      'The same brass taking half a second to open, dry of any chorus, heard from across a room.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Brass that opens',
      params: {
        attack: 0.5,
        decay: 3.5,
        release: 1.2,
        effect: 0,
        cutoff: 330,
        envAmount: 0.66,
        volume: -4.5,
      },
    },
    effects: [{ deviceId: 'distance', preset: 'Across the room' }],
  },
  // A slow pad for a scene.
  {
    id: 'ensemble-poly-before-the-title',
    name: 'Before the title',
    category: 'pad',
    description:
      'Two seconds to arrive, a sub two octaves down and a filter that breathes every eight seconds, in a dark hall.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Slow score' },
    effects: [{ deviceId: 'hall-reverb', preset: 'Dark hall', params: { mix: 0.24 } }],
  },
  {
    id: 'ensemble-poly-door-left-ajar',
    name: 'A door left ajar',
    category: 'pad',
    description:
      'A brighter pad with all six voices wandering, its highs softened and one faint echo behind it.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Slow score',
      params: {
        cutoff: 760,
        attack: 1.1,
        release: 3.5,
        subOctave: 0,
        sub: 0.2,
        drift: 0.55,
        volume: -12.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm' },
      { deviceId: 'analog-delay', preset: 'Faint halo' },
    ],
  },
  // Chords with one key tuned low.
  {
    id: 'ensemble-poly-the-third-comes-home',
    name: 'The third comes home',
    category: 'keys',
    description:
      'Every E is 14 cents low, so C major comes to rest without a beat. Dry voices in tune, in a small booth.',
    instrument: { deviceId: 'ensemble-poly', preset: 'One sweet third' },
    effects: [{ deviceId: 'ether-reverb', preset: 'Small booth', params: { mix: 0.2 } }],
    preview: SWEET_THIRD,
  },
  {
    id: 'ensemble-poly-a-quarter-tone-away',
    name: 'A quarter tone away',
    category: 'pad',
    description:
      'Every B stands half way to B flat, so a chord that has it belongs to another music. Phase and a small plate.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Another music',
      params: { lowKey: 12, attack: 0.25, release: 1.4, volume: -8 },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.22 } }],
    preview: QUARTER_TONE,
  },
  // Arpeggios in a hall.
  {
    id: 'ensemble-poly-braided-stairs',
    name: 'Braided stairs',
    category: 'plucked',
    description:
      'A thin pulse walks up and down the hand and an octave more, braided by the ensemble, in a hall.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Wide arpeggio', params: { volume: -7.6 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Hall', params: { mix: 0.24 } }],
  },
  {
    id: 'ensemble-poly-drops-from-the-gutter',
    name: 'Drops from the gutter',
    category: 'plucked',
    description:
      'Hollow drops fall through the chord four to a beat, each with a dark repeat behind it.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Falling drops' },
    effects: [
      { deviceId: 'tape-echo', preset: 'Short and soft', params: { mix: 0.24 } },
      { deviceId: 'fdn-reverb', preset: 'Room', params: { mix: 0.2 } },
    ],
  },
  // Six voices on one key.
  {
    id: 'ensemble-poly-six-as-one',
    name: 'Six as one',
    category: 'string',
    description:
      'One line played by all six voices, sliding from key to key as a hand would, on a medium plate.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Six on one key' },
    effects: [{ deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.2 } }],
    preview: 'line',
  },
  {
    id: 'ensemble-poly-low-six-abreast',
    name: 'Six abreast, down low',
    category: 'bass',
    description:
      'All six voices on one low key with a full sub, their filter closing a little after each, warmed by tape.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Six on one key',
      params: {
        cutoff: 420,
        envAmount: 0.42,
        sub: 0.75,
        attack: 0.004,
        decay: 0.9,
        sustain: 0.45,
        glide: 0.05,
        effectAmount: 0.12,
        volume: -5,
      },
    },
    effects: [{ deviceId: 'tape', preset: 'Warm thump', params: { mix: 0.7 } }],
  },
  // Hollow pulse keys.
  {
    id: 'ensemble-poly-hollow-keys-by-window',
    name: 'Hollow keys at a window',
    category: 'keys',
    description: 'A square wave struck and left to fall, a slow chorus on it, in a small room.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Hollow keys', params: { volume: -5.5 } },
    effects: [{ deviceId: 'ether-reverb', preset: 'Room', params: { mix: 0.18 } }],
  },
  {
    id: 'ensemble-poly-trembling-keys-amp',
    name: 'Keys that tremble',
    category: 'keys',
    description:
      'Saw keys whose level sways five times a second, through a warm preamp and a hint of spring.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Trembling keys',
      params: { lfoAmount: 0.45 },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue', params: { outputDb: -3 } },
      { deviceId: 'spring-reverb', preset: 'Hint of spring' },
    ],
  },
  // Organs with a slow phase.
  {
    id: 'ensemble-poly-organ-through-a-shell',
    name: 'Organ through a shell',
    category: 'organ',
    description:
      'An open gate and a deep sub, with the slow phase hollowing the chord out and filling it again.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Phase organ' },
    effects: [{ deviceId: 'ether-reverb', preset: 'Bright chamber', params: { mix: 0.18 } }],
  },
  {
    id: 'ensemble-poly-small-organ-turning',
    name: 'Small organ, turning',
    category: 'organ',
    description:
      'A rounder organ with less sub and only a shade of phase, through a cabinet that turns slowly.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Phase organ',
      params: { cutoff: 1100, sub: 0.45, effectAmount: 0.4, wave: 1, volume: -15 },
    },
    effects: [
      { deviceId: 'rotary', preset: 'Soft blend' },
      { deviceId: 'ether-reverb', preset: 'Room', params: { mix: 0.15 } },
    ],
  },
  // Bright plucks.
  {
    id: 'ensemble-poly-sun-on-wire',
    name: 'Sun on wire',
    category: 'plucked',
    description:
      'A saw that opens at once and shuts within the second, with a light ensemble, in bright air.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Bright and brief', params: { volume: -0.8 } },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Bright air', params: { mix: 0.2 } }],
  },
  {
    id: 'ensemble-poly-plucks-over-water',
    name: 'Plucks over water',
    category: 'plucked',
    description: 'Softer plucks from a thin pulse, with repeats that wander a little as they go.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Bright and brief',
      params: { wave: 2, cutoff: 900, envAmount: 0.5, decay: 2.8, release: 1.4, volume: 0.6 },
    },
    effects: [
      { deviceId: 'analog-delay', preset: 'Slow drift', params: { mix: 0.25 } },
      { deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.16 } },
    ],
  },
  // Dark drones.
  {
    id: 'ensemble-poly-under-the-house',
    name: 'Under the house',
    category: 'drone',
    description:
      'Squares and a sub two octaves down that take four seconds to come, their filter rising and sinking in a cellar.',
    instrument: { deviceId: 'ensemble-poly', preset: 'Dark drone' },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Dark cave', params: { mix: 0.2 } }],
  },
  {
    id: 'ensemble-poly-slow-animal',
    name: 'Slow animal',
    category: 'drone',
    description:
      'A drone of moving pulses that all wander far, turned over by the slow phase and dulled by old tape.',
    instrument: {
      deviceId: 'ensemble-poly',
      preset: 'Dark drone',
      params: {
        wave: 3,
        subOctave: 0,
        sub: 0.5,
        cutoff: 330,
        drift: 0.9,
        resonance: 0.55,
        effectAmount: 0.9,
        volume: -16,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Under a blanket' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } },
    ],
  },
]
