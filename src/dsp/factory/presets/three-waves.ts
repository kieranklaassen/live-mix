import { type FactoryPreset, type Phrase } from '../types'

// Three Waves has one voice, so every preview here is a line for one hand,
// written with keys that lean into each other where it is to slur and with a
// rest where it is to speak anew. The rooms are small: a bass wants the floor
// under it and a lead wants to stand in front of what it is put on.

type Tone = readonly [beat: number, beats: number, note: number, gain: number]
/** A line for one hand, at so many seconds a beat. */
const line = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, tones: readonly Tone[]): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})

/** A walk down low that leans on its first beat and slurs into the third. */
const WALK = line(0.5, [
  [0, 1.7, 38, 0.85],
  [2, 0.8, 45, 0.6],
  [3, 1.2, 43, 0.7],
  [4, 1.8, 41, 0.8],
  [6, 1.1, 40, 0.65],
  [7, 0.8, 36, 0.7],
  [8, 3.4, 38, 0.85],
])
/** Short low notes with holes between them, and one that slides. */
const FUNK = line(0.2, [
  [0, 0.9, 38, 0.95],
  [2, 0.5, 38, 0.5],
  [3, 0.9, 50, 0.8],
  [5, 0.6, 48, 0.65],
  [6, 1.1, 45, 0.85],
  [8, 0.5, 38, 0.6],
  [10, 1.3, 41, 0.9],
  [11, 1.6, 43, 0.8],
  [14, 0.6, 36, 0.7],
  [16, 0.9, 38, 0.95],
  [18, 0.5, 50, 0.55],
  [19, 0.9, 53, 0.85],
  [21, 0.6, 50, 0.6],
  [22, 2.6, 45, 0.85],
])
/** A lead that calls, waits, and climbs for its answer. */
const LEAD = line(0.32, [
  [0, 2.2, 57, 0.8],
  [2, 1.2, 60, 0.7],
  [3, 3.4, 62, 0.9],
  [8, 1.2, 64, 0.75],
  [9, 1.2, 67, 0.8],
  [10, 4.6, 69, 0.95],
  [14.4, 1.3, 67, 0.7],
  [15.5, 4, 62, 0.75],
])
/** A slow tune, high enough to whistle. */
const TUNE = line(0.55, [
  [0, 2.1, 69, 0.6],
  [2, 1.1, 72, 0.65],
  [3, 2.6, 76, 0.8],
  [5.5, 1.1, 74, 0.6],
  [6.5, 1.1, 72, 0.6],
  [7.5, 3.6, 69, 0.7],
])
/** Short words from a row of players, and one long one. */
const HORNS = line(0.3, [
  [0, 1.4, 50, 0.75],
  [2, 0.8, 53, 0.65],
  [3, 0.8, 55, 0.7],
  [4, 4.6, 57, 0.95],
  [10, 0.8, 55, 0.7],
  [11, 1.4, 53, 0.75],
  [13, 5.2, 50, 0.85],
])
/** One place, then the one under it. */
const LONG = line(1, [
  [0, 3.6, 38, 0.8],
  [3.5, 3.4, 33, 0.75],
])
/** Five strokes, each left to ring until the next. */
const STROKES = line(0.6, [
  [0, 1.9, 69, 0.8],
  [2, 1.4, 64, 0.65],
  [3.5, 1.9, 72, 0.75],
  [5.5, 1.4, 67, 0.6],
  [7, 3, 62, 0.8],
])
/** Two low notes to a bar, and room round them. */
const FLOOR = line(0.44, [
  [0, 2.4, 38, 0.95],
  [3, 0.9, 38, 0.6],
  [4, 2.6, 45, 0.85],
  [8, 2.4, 41, 0.9],
  [11, 0.9, 41, 0.6],
  [12, 3.2, 36, 0.9],
])

export const THREE_WAVES_PRESETS: readonly FactoryPreset[] = [
  // Round bass.
  {
    id: 'three-waves-old-carpet-slippers',
    name: 'Old carpet slippers',
    category: 'bass',
    description:
      'A round bass that walks on soft soles, a slow beat in its long notes, warmed by an iron core.',
    instrument: { deviceId: 'three-waves', preset: 'Round bass', params: { volume: -12 } },
    effects: [{ deviceId: 'analog-drive', preset: 'Low warmth' }],
    preview: WALK,
  },
  {
    id: 'three-waves-plum-coloured-bass',
    name: 'Plum coloured bass',
    category: 'bass',
    description:
      'Three triangles an octave apart, dark and full, that slide a little from key to key in a small room.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Round bass',
      params: {
        wave2: 1,
        wave3: 1,
        tune3: 0,
        beat: 0.45,
        push: 0.62,
        cutoff: 330,
        resonance: 0.32,
        contour: 0.22,
        filterDecay: 0.9,
        filterSustain: 0.5,
        glide: 0.11,
        life: 0.45,
        volume: -7,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.08 } },
    ],
    preview: WALK,
  },
  // Growling lead.
  {
    id: 'three-waves-bear-with-a-tune',
    name: 'Bear with a tune',
    category: 'keys',
    description:
      'A thick lead that growls the harder it is played and sings on its long notes, with two warm echoes.',
    instrument: { deviceId: 'three-waves', preset: 'Growling lead', params: { volume: -11 } },
    effects: [
      {
        deviceId: 'tape-echo',
        preset: 'Warm repeats',
        params: { time: 320, feedback: 0.25, mix: 0.16 },
      },
    ],
    preview: LEAD,
  },
  {
    id: 'three-waves-smoke-in-the-throat',
    name: 'Smoke in the throat',
    category: 'keys',
    description:
      'A hoarse, dark lead a fifth deep whose filter opens slowly on each note, close by on a small plate.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Growling lead',
      params: {
        wave1: 4,
        tune2: -12,
        tune3: 7,
        beat: 0.6,
        level3: 0.36,
        push: 0.66,
        cutoff: 420,
        resonance: 0.55,
        contour: 0.36,
        attack: 0.09,
        glide: 0.22,
        life: 0.7,
        volume: -11,
      },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.14 } }],
    preview: LEAD,
  },
  // Whistling solo.
  {
    id: 'three-waves-postman-on-a-hill',
    name: 'Postman on a hill',
    category: 'wind',
    description:
      'The filter alone whistles a tune, with a late vibrato and a slide between notes, in open air.',
    instrument: { deviceId: 'three-waves', preset: 'Whistling solo', params: { volume: -17 } },
    effects: [
      { deviceId: 'analog-delay', preset: 'Slapback', params: { mix: 0.14 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } },
    ],
    preview: TUNE,
  },
  {
    id: 'three-waves-saw-and-a-bow',
    name: 'Saw and a bow',
    category: 'voice',
    description:
      'A whistle with a faint string under it that sways and slides far, like a blade bent over a knee.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Whistling solo',
      params: {
        wave1: 2,
        push: 0.02,
        resonance: 0.94,
        attack: 0.16,
        glide: 0.42,
        life: 1,
        volume: -7.5,
      },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Slow drift' },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.2 } },
    ],
    preview: TUNE,
  },
  // Funk pluck.
  {
    id: 'three-waves-elbow-grease',
    name: 'Elbow grease',
    category: 'plucked',
    description:
      'A nasal, rubbery pluck with a quick wet snap on the front of each note, dry and right up close.',
    instrument: { deviceId: 'three-waves', preset: 'Funk pluck', params: { volume: -8 } },
    effects: [{ deviceId: 'analog-drive', preset: 'First hint' }],
    preview: FUNK,
  },
  {
    id: 'three-waves-corner-shop-strut',
    name: 'Corner shop strut',
    category: 'plucked',
    description:
      'A hollow pluck that slides into some of its notes, over an octave of itself, with a hint of spring.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Funk pluck',
      params: {
        wave1: 3,
        wave2: 3,
        tune2: -12,
        push: 0.55,
        cutoff: 210,
        resonance: 0.4,
        filterDecay: 0.28,
        glide: 0.05,
        volume: -7,
      },
    },
    effects: [{ deviceId: 'spring-reverb', preset: 'Hint of spring' }],
    preview: FUNK,
  },
  // Slow drone of three.
  {
    id: 'three-waves-slow-water-old-posts',
    name: 'Slow water, old posts',
    category: 'drone',
    description:
      'Three saws an octave apart swell and part once in many seconds, dark and wide in a tight chamber.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Slow drone of three',
      params: { attack: 1.1, volume: -13 },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Slow drift' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.18 } },
    ],
    preview: LONG,
  },
  {
    id: 'three-waves-low-lamp-long-wick',
    name: 'Low lamp, long wick',
    category: 'drone',
    description:
      'A low fifth of hollow waves that leans in and out of tune by a hair, under a slow and gentle phase.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Slow drone of three',
      params: {
        wave1: 3,
        wave2: 3,
        wave3: 0,
        tune2: 7,
        tune3: -12,
        beat: 0.2,
        cutoff: 420,
        resonance: 0.5,
        contour: 0.12,
        attack: 0.8,
        volume: -14,
      },
    },
    effects: [
      { deviceId: 'phaser', preset: 'Slow swirl', params: { mix: 0.35 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.16 } },
    ],
    preview: LONG,
  },
  // Brass line.
  {
    id: 'three-waves-band-on-the-green',
    name: 'Band on the green',
    category: 'wind',
    description:
      'Three saws that open together like a row of horns, brighter the harder they are blown, in a room.',
    instrument: { deviceId: 'three-waves', preset: 'Brass line', params: { volume: -21.5 } },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.16 } },
    ],
    preview: HORNS,
  },
  {
    id: 'three-waves-one-muted-horn',
    name: 'One muted horn',
    category: 'wind',
    description:
      'A single narrow horn with a hand in its bell, late to open and quick to close, on a small plate.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Brass line',
      params: {
        wave1: 4,
        wave2: 5,
        beat: 0.3,
        level2: 0.3,
        level3: 0,
        cutoff: 340,
        resonance: 0.5,
        contour: 0.4,
        attack: 0.14,
        life: 0.75,
        volume: -11,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.16 } },
    ],
    preview: HORNS,
  },
  // Hollow flute lead.
  {
    id: 'three-waves-reed-by-the-ditch',
    name: 'Reed by the ditch',
    category: 'wind',
    description:
      'A hollow pipe with breath in it and a soft octave on top, played slowly in a small wooden room.',
    instrument: { deviceId: 'three-waves', preset: 'Hollow flute', params: { volume: -12.5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } }],
    preview: TUNE,
  },
  {
    id: 'three-waves-moth-and-lampshade',
    name: 'Moth and lampshade',
    category: 'wind',
    description:
      'A flute with almost no edge whose filter flutters by a slow wave, with one dark echo behind it.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Hollow flute',
      params: {
        wave1: 0,
        level2: 0.2,
        noise: 0.18,
        cutoff: 480,
        resonance: 0.6,
        third: 1,
        tune3: 0,
        modTo: 1,
        modDepth: 0.16,
        glide: 0.16,
        volume: -9,
      },
    },
    effects: [
      {
        deviceId: 'analog-delay',
        preset: 'Dark echo',
        params: { time: 410, feedback: 0.2, mix: 0.2 },
      },
    ],
    preview: TUNE,
  },
  // Audio-rate bells.
  {
    id: 'three-waves-bent-spoons',
    name: 'Bent spoons',
    category: 'bell',
    description:
      'The third oscillator bends the other two so fast that they ring like bells, on a medium plate.',
    instrument: { deviceId: 'three-waves', preset: 'Bent bells', params: { volume: -12 } },
    effects: [{ deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.22 } }],
    preview: STROKES,
  },
  {
    id: 'three-waves-clock-under-a-pillow',
    name: 'Clock under a pillow',
    category: 'bell',
    description:
      'Soft woody chimes with a dull knock at the front, short and close, and a faint sway of tape.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Bent bells',
      params: {
        tune2: 0,
        tune3: 12,
        modDepth: 0.5,
        cutoff: 900,
        contour: 0.3,
        filterDecay: 0.5,
        decay: 1.8,
        volume: -13.5,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Cassette four-track', params: { hiss: 0 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.18 } },
    ],
    preview: STROKES,
  },
  // Sub with a thump.
  {
    id: 'three-waves-sofa-down-the-stairs',
    name: 'Sofa down the stairs',
    category: 'bass',
    description:
      'A sub you feel more than hear with a padded thump at each start, and iron to help small speakers.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Sub with a thump',
      params: { volume: -8.5 },
    },
    effects: [{ deviceId: 'analog-drive', preset: 'Iron lows' }],
    preview: FLOOR,
  },
  {
    id: 'three-waves-heavy-sole',
    name: 'Heavy sole',
    category: 'bass',
    description:
      'A square sub that knocks and then closes behind each note, pushed until its bass stands up by itself.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Sub with a thump',
      params: {
        wave1: 3,
        level2: 0.5,
        level3: 0,
        push: 0.68,
        cutoff: 95,
        resonance: 0.45,
        contour: 0.58,
        filterDecay: 0.16,
        decay: 0.8,
        sustain: 0.6,
        volume: -10,
      },
    },
    effects: [{ deviceId: 'saturator', preset: 'Soft tape warmth' }],
    preview: FLOOR,
  },
  // Torn feedback.
  {
    id: 'three-waves-torn-curtain',
    name: 'Torn curtain',
    category: 'texture',
    description:
      'The output fed back until the mixer tears, with a fifth inside it, through a warm amplifier.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Torn loop',
      params: { cutoff: 800, volume: -14 },
    },
    effects: [{ deviceId: 're-amp', preset: 'Warm stack', params: { drive: 0.15, noise: 0 } }],
    preview: LEAD,
  },
  {
    id: 'three-waves-kettle-of-wasps',
    name: 'Kettle of wasps',
    category: 'texture',
    description:
      'A low torn drone in which the third oscillator shakes the filter at its own pitch, on slow tape.',
    instrument: {
      deviceId: 'three-waves',
      preset: 'Torn loop',
      params: {
        wave1: 2,
        wave3: 0,
        tune2: 0,
        tune3: -12,
        beat: 0.4,
        level3: 0.3,
        push: 0.78,
        cutoff: 380,
        resonance: 0.45,
        contour: 0.25,
        attack: 0.3,
        modTo: 1,
        modDepth: 0.4,
        volume: -20,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } },
    ],
    preview: LONG,
  },
]
