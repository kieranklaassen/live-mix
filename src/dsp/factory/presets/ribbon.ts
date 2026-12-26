import { type FactoryPreset, type Phrase } from '../types'

// Ribbon is one finger that slides, so every preview here is a tune for one
// hand, written with keys that lean into each other where it is to slide and
// with a rest where it is to begin anew. Rooms are small and close: the line
// carries its own strings and its own pedal, and a long tail would lie on both.

type Tone = readonly [beat: number, beats: number, note: number, gain: number]
/** A tune for one finger, at so many seconds a beat. */
const tune = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, tones: readonly Tone[]): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})

/** A slow vocal line that rises a sixth and comes home. */
const SUNG = tune(0.62, [
  [0, 2.1, 62, 0.6],
  [2, 1.1, 65, 0.65],
  [3, 2.1, 69, 0.8],
  [5, 1.1, 67, 0.65],
  [6, 2.1, 71, 0.75],
  [8, 2.4, 69, 0.55],
])
/** Long notes a wide way apart. */
const SCORE = tune(1, [
  [0, 1.9, 57, 0.6],
  [1.8, 1.4, 64, 0.7],
  [3.1, 2.1, 72, 0.8],
  [5.1, 1.7, 71, 0.55],
])
/** Quick calls with rests between them. */
const LEAD = tune(0.24, [
  [0, 1.6, 62, 0.8],
  [1.5, 1.1, 65, 0.7],
  [2.5, 3, 67, 0.9],
  [7, 1.1, 69, 0.8],
  [8, 1.1, 67, 0.7],
  [9, 1.1, 65, 0.7],
  [10, 4.6, 62, 0.85],
  [16, 1.1, 60, 0.7],
  [17, 6, 62, 0.8],
])
/** Three notes, each with the time to fall. */
const FALLS = tune(1, [
  [0, 2, 74, 0.75],
  [2.4, 1.9, 69, 0.7],
  [4.7, 1.8, 77, 0.65],
])
/** Two lines at once, mostly a fifth apart. */
const PAIR = tune(1, [
  [0, 2.3, 50, 0.7],
  [0.3, 2, 57, 0.6],
  [2.5, 1.8, 53, 0.65],
  [2.7, 1.6, 60, 0.6],
  [4.5, 2.1, 48, 0.7],
  [4.8, 1.8, 55, 0.65],
])
/** A low line that leans on its first beat. */
const LOW = tune(0.42, [
  [0, 1.7, 38, 0.9],
  [2, 0.9, 38, 0.6],
  [2.8, 1.4, 41, 0.75],
  [4, 2.2, 43, 0.85],
  [7, 1.1, 36, 0.7],
  [8, 1.6, 38, 0.9],
  [10, 0.9, 45, 0.7],
  [10.8, 3, 43, 0.8],
])
/** A tune somebody whistles on the way home. */
const WHISTLED = tune(0.38, [
  [0, 1.1, 76, 0.6],
  [1, 1.1, 79, 0.7],
  [2, 2.1, 81, 0.75],
  [4, 1.1, 79, 0.6],
  [5, 2.6, 76, 0.65],
  [8.5, 1.1, 74, 0.6],
  [9.5, 1.1, 76, 0.65],
  [10.5, 1.1, 72, 0.6],
  [11.5, 4, 74, 0.6],
])
/** One place for the foot to rock on, then another. */
const STANDING = tune(1, [
  [0, 3.4, 57, 0.75],
  [3.3, 3.2, 62, 0.7],
])

export const RIBBON_PRESETS: readonly FactoryPreset[] = [
  // Wordless singer.
  {
    id: 'ribbon-hum-at-the-window',
    name: 'Hum at the window',
    category: 'voice',
    description:
      'A low voice behind closed lips that opens as it swells, close by in a small wooden room.',
    instrument: { deviceId: 'ribbon', preset: 'Wordless singer', params: { volume: -8 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } }],
    preview: SUNG,
  },
  {
    id: 'ribbon-aria-without-words',
    name: 'Aria without words',
    category: 'voice',
    description:
      'A full voice with a wide vibrato, open in its middle notes, on a little warm tape in a tight chamber.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Wordless singer',
      params: {
        shape: 0.9,
        cutoff: 430,
        resonance: 0.68,
        open: 0.5,
        bend: 0.2,
        secondLevel: 0.2,
        vibrato: 34,
        vibratoRate: 5.7,
        swell: 0.22,
        pedalMix: 0,
        strings: 0.2,
        volume: -8,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.16 } },
    ],
    preview: SUNG,
  },
  // Slow score line.
  {
    id: 'ribbon-snow-on-the-pass',
    name: 'Snow on the pass',
    category: 'string',
    description:
      'A slow bowed line over an octave of its own shadow, wide and grave, with strings that ring on after it.',
    instrument: { deviceId: 'ribbon', preset: 'Slow score line', params: { volume: -4 } },
    effects: [
      { deviceId: 'chorus', preset: 'Subtle widener' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.18 } },
    ],
    preview: SCORE,
  },
  {
    id: 'ribbon-the-last-reel',
    name: 'The last reel',
    category: 'string',
    description:
      'A dark bowed tone with an octave under it, heavy with warmth, through old tape that sways a little.',
    instrument: { deviceId: 'ribbon', preset: 'Dark bow', params: { volume: -8.5 } },
    effects: [
      { deviceId: 'tape', preset: 'Cassette four-track', params: { hiss: 0 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: SCORE,
  },
  // Octave pedal lead.
  {
    id: 'ribbon-two-storeys-up',
    name: 'Two storeys up',
    category: 'voice',
    description:
      'A quick bright lead with its own octave above it, warm where it is loud, and two soft echoes behind.',
    instrument: { deviceId: 'ribbon', preset: 'Octave pedal lead', params: { volume: -4 } },
    effects: [
      {
        deviceId: 'tape-echo',
        preset: 'Warm repeats',
        params: { time: 360, feedback: 0.25, mix: 0.18 },
      },
    ],
    preview: LEAD,
  },
  {
    id: 'ribbon-alley-at-two',
    name: 'Alley at two',
    category: 'voice',
    description:
      'A reedy lead that slides a fifth under its pedal, played through a warm amplifier in a small room.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Octave pedal lead',
      params: {
        shape: 0.72,
        pedal: 2,
        pedalMix: 0.4,
        cutoff: 330,
        resonance: 0.45,
        bend: 0.4,
        grain: 0.15,
        glide: 0.14,
        vibrato: 22,
        volume: -3,
      },
    },
    effects: [{ deviceId: 're-amp', preset: 'Warm stack', params: { drive: 0.2, noise: 0 } }],
    preview: LEAD,
  },
  // Dive.
  {
    id: 'ribbon-stone-in-the-well',
    name: 'Stone in the well',
    category: 'texture',
    description:
      'Every note lets go and falls three octaves under your hand, slowly, into a small dark stairwell.',
    instrument: { deviceId: 'ribbon', preset: 'Long dive', params: { volume: -5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } }],
    preview: FALLS,
  },
  {
    id: 'ribbon-kite-with-no-string',
    name: 'Kite with no string',
    category: 'texture',
    description:
      'A thin clear tone stays where it is while its double sinks an octave away from it, echoed once.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Long dive',
      params: {
        shape: 0.25,
        cutoff: 1400,
        open: 0.4,
        pedal: 5,
        footTime: 1.5,
        pedalMix: 0.5,
        vibrato: 24,
        warmth: 0.15,
        strings: 0.4,
        volume: -6,
      },
    },
    effects: [
      {
        deviceId: 'analog-delay',
        preset: 'Dark echo',
        params: { time: 420, feedback: 0.2, mix: 0.22 },
      },
    ],
    preview: FALLS,
  },
  // Two fingers in fifths.
  {
    id: 'ribbon-two-old-friends',
    name: 'Two old friends',
    category: 'string',
    description:
      'Two fingers on one ribbon, each with a line of its own, close and warm, with strings under both.',
    instrument: { deviceId: 'ribbon', preset: 'Two fingers', params: { volume: -11 } },
    effects: [
      { deviceId: 'analog-drive', preset: 'Low warmth' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: PAIR,
  },
  {
    id: 'ribbon-reeds-in-fifths',
    name: 'Reeds in fifths',
    category: 'wind',
    description:
      'One finger sounds a note and the fifth over it, plain as two pipes, turning slowly in a wooden cabinet.',
    instrument: { deviceId: 'ribbon', preset: 'Open fifths', params: { volume: -6 } },
    effects: [
      { deviceId: 'rotary', preset: 'Faint motion', params: { drive: 0.1 } },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } },
    ],
    preview: SCORE,
  },
  // Low growl.
  {
    id: 'ribbon-bear-in-the-cellar',
    name: 'Bear in the cellar',
    category: 'bass',
    description:
      'A bass that growls as it is pressed, with an octave under it from the pedal, dry and near.',
    instrument: { deviceId: 'ribbon', preset: 'Low growl', params: { volume: -5 } },
    effects: [{ deviceId: 'analog-drive', preset: 'Iron lows', params: { mix: 0.6 } }],
    preview: LOW,
  },
  {
    id: 'ribbon-rubber-stairs',
    name: 'Rubber stairs',
    category: 'bass',
    description:
      'A round, elastic bass that slides from step to step and opens on the hard ones, with nothing around it.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Low growl',
      params: {
        bend: 0.15,
        shape: 0.85,
        secondLevel: 0.5,
        cutoff: 95,
        resonance: 0.6,
        open: 0.55,
        glide: 0.2,
        pedalMix: 0,
        warmth: 0.35,
        volume: -5,
      },
    },
    effects: [
      { deviceId: 'ambient-comp', preset: 'Level' },
      { deviceId: 'chorus', preset: 'Faint air' },
    ],
    preview: LOW,
  },
  // Whistle.
  {
    id: 'ribbon-walking-home-late',
    name: 'Walking home late',
    category: 'wind',
    description:
      'Somebody whistles a tune in an empty street, a little past each note and back, with a wide vibrato.',
    instrument: { deviceId: 'ribbon', preset: 'Whistle', params: { pedalMix: 0, volume: -3 } },
    effects: [
      { deviceId: 'distance', preset: 'A few steps back' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: WHISTLED,
  },
  {
    id: 'ribbon-glass-blown-softly',
    name: 'Glass blown softly',
    category: 'wind',
    description:
      'A clear high tone with a clang of glass inside it that changes with every note, over a bent spring.',
    instrument: { deviceId: 'ribbon', preset: 'Wet glass', params: { volume: -6 } },
    effects: [{ deviceId: 'spring-reverb', preset: 'Hint of spring' }],
    preview: WHISTLED,
  },
  // Siren row.
  {
    id: 'ribbon-harbour-at-noon',
    name: 'Harbour at noon',
    category: 'texture',
    description:
      'The foot rocks the note up a fifth and down again without end, far out over water, with one long echo.',
    instrument: { deviceId: 'ribbon', preset: 'Siren row', params: { volume: -2.5 } },
    effects: [
      { deviceId: 'distance', preset: 'Across the room' },
      {
        deviceId: 'tape-echo',
        preset: 'Long dark trail',
        params: { feedback: 0.3, mix: 0.2 },
      },
    ],
    preview: STANDING,
  },
  {
    id: 'ribbon-seesaw-in-the-yard',
    name: 'Seesaw in the yard',
    category: 'texture',
    description:
      'A soft tone and its double that swings away by a fourth and comes back, quick and playful, in stereo.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Siren row',
      params: {
        shape: 0.2,
        secondLevel: 0.3,
        cutoff: 1100,
        open: 0.4,
        pedal: 4,
        footTime: 0.32,
        pedalMix: 0.5,
        strings: 0.4,
        swell: 0.06,
        volume: -5,
      },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Loose double' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } },
    ],
    preview: LEAD,
  },
  // Beating pair.
  {
    id: 'ribbon-two-lamps-beating',
    name: 'Two lamps beating',
    category: 'pad',
    description:
      'Two soft tones a hair apart that beat slowly against each other and hold quite still, warm as lamps.',
    instrument: { deviceId: 'ribbon', preset: 'Beating pair', params: { volume: -7 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.18 } }],
    preview: SCORE,
  },
  {
    id: 'ribbon-wool-and-wire',
    name: 'Wool and wire',
    category: 'pad',
    description:
      'Two bright waves rub under a dark filter that hardly opens, slow to come and slow to go, on worn tape.',
    instrument: {
      deviceId: 'ribbon',
      preset: 'Beating pair',
      params: {
        shape: 0.95,
        apart: 0.55,
        cutoff: 240,
        open: 0.35,
        resonance: 0.35,
        swell: 0.7,
        release: 1.6,
        warmth: 0.6,
        hand: 0.4,
        strings: 0.5,
        volume: -6,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Worn thin', params: { hiss: 0 } },
      { deviceId: 'phaser', preset: 'Faint shade' },
    ],
    preview: SCORE,
  },
  // Far lament.
  {
    id: 'ribbon-over-the-far-ridge',
    name: 'Over the far ridge',
    category: 'voice',
    description:
      'A small sad voice far off that finds its notes late and shakes on them, with strings ringing after it.',
    instrument: { deviceId: 'ribbon', preset: 'Far lament', params: { volume: -6 } },
    effects: [
      { deviceId: 'distance', preset: 'Back of the hall' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.18 } },
    ],
    preview: SUNG,
  },
  {
    id: 'ribbon-the-leaning-gate',
    name: 'The leaning gate',
    category: 'voice',
    description:
      'Each note begins a fourth too low and leans up into its place like a sigh, in a chamber with long strings.',
    instrument: { deviceId: 'ribbon', preset: 'Leaning in', params: { volume: -8 } },
    effects: [
      {
        deviceId: 'analog-delay',
        preset: 'Faint halo',
      },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.16 } },
    ],
    preview: SUNG,
  },
]
