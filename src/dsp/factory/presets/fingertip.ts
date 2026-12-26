import { type FactoryPreset, type Phrase } from '../types'

// Fingertip plays a line with fingers that slide, and a chord with fingers
// that each lie where they fell. So a preview is written for a hand: keys that
// overlap where a finger is to go from one to the next, a rest where it lifts,
// and for the sostenuto a chord first and then the tune on top of it. Rooms are
// small. What rings here is the material and its body, and a hall hides both.

type Tone = readonly [beat: number, beats: number, note: number, gain: number]
/** A tune for one hand, at so many seconds a beat. */
const tune = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, tones: readonly Tone[]): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})

/** A chord that is caught, and a tune over it that takes its time. */
const OVER_A_CHORD = tune(0.8, [
  [0, 1.6, 50, 0.6],
  [0, 1.6, 57, 0.55],
  [0, 1.6, 65, 0.5],
  [2, 1.6, 72, 0.6],
  [3.5, 1.1, 74, 0.7],
  [4.5, 2.1, 77, 0.85],
  [6.5, 1.1, 76, 0.7],
  [7.5, 2.6, 69, 0.6],
])
/** Wide steps for one finger that hardly leaves the blade. */
const WIDE = tune(0.7, [
  [0, 1.6, 69, 0.6],
  [1.5, 2.1, 76, 0.75],
  [3.5, 1.1, 74, 0.65],
  [4.5, 1.6, 72, 0.6],
  [6, 2.6, 79, 0.8],
  [8.5, 2.5, 76, 0.55],
])
/** Breaths, with room between them to take the next. */
const BREATHS = tune(0.6, [
  [0, 1.8, 64, 0.6],
  [2.2, 0.8, 67, 0.55],
  [3, 2.2, 69, 0.75],
  [5.8, 1.6, 67, 0.6],
  [7.8, 0.8, 62, 0.5],
  [8.6, 2.8, 64, 0.65],
])
/** Three wet fingers on three glasses, and a fourth. */
const RIMS = tune(1, [
  [0, 3.4, 60, 0.6],
  [0.5, 3.2, 67, 0.65],
  [1.2, 2.8, 76, 0.55],
  [4, 3, 57, 0.6],
  [4.4, 2.8, 69, 0.65],
  [5, 2.4, 72, 0.6],
])
/** A slow song that rises a sixth and comes home. */
const SONG = tune(0.62, [
  [0, 2.1, 57, 0.6],
  [2, 1.1, 60, 0.65],
  [3, 2.1, 65, 0.8],
  [5, 1.1, 64, 0.65],
  [6, 2.1, 62, 0.75],
  [8, 2.6, 57, 0.55],
])
/** A low string that goes a long way down. */
const DEEP_SONG = tune(0.85, [
  [0, 2.1, 50, 0.65],
  [2, 1.1, 57, 0.75],
  [3, 1.6, 55, 0.65],
  [4.5, 1.1, 53, 0.6],
  [5.5, 2.6, 45, 0.8],
])
/** Two hands on bars and skins. */
const STRUCK = tune(0.22, [
  [0, 0.8, 50, 0.85],
  [2, 0.8, 57, 0.6],
  [3, 0.8, 60, 0.7],
  [5, 0.8, 62, 0.55],
  [6, 0.8, 57, 0.75],
  [8, 0.8, 48, 0.85],
  [10, 0.8, 55, 0.6],
  [11, 0.8, 64, 0.75],
  [13, 0.8, 60, 0.6],
  [14, 0.8, 55, 0.7],
  [16, 2.5, 50, 0.9],
])
/** Many fingers that come one after another and stay. */
const GATHERING = tune(0.7, [
  [0, 7, 57, 0.6],
  [0.8, 6.2, 64, 0.55],
  [1.7, 5.4, 69, 0.6],
  [2.7, 4.4, 71, 0.5],
  [3.6, 3.5, 76, 0.55],
  [4.4, 2.8, 60, 0.6],
])
/** Words said close to an ear. */
const MURMURED = tune(0.42, [
  [0, 1.1, 60, 0.4],
  [1, 1.6, 64, 0.5],
  [3, 0.9, 62, 0.35],
  [4, 2.2, 65, 0.55],
  [7, 1.1, 64, 0.4],
  [8, 0.9, 62, 0.35],
  [9, 3.2, 57, 0.5],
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

export const FINGERTIP_PRESETS: readonly FactoryPreset[] = [
  // Solo over a caught chord.
  {
    id: 'fingertip-three-keys-asleep',
    name: 'Three keys asleep',
    category: 'string',
    description:
      'The first chord after a rest is caught and bows on by itself, soft, while a singing string goes over it.',
    instrument: { deviceId: 'fingertip', preset: 'Solo over a chord', params: { volume: -12 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.16 } }],
    preview: OVER_A_CHORD,
  },
  {
    id: 'fingertip-choir-stays-behind',
    name: 'The choir stays behind',
    category: 'voice',
    description:
      'Open voices hold the first chord that is struck, and one of them steps forward to sing on top.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Open throat',
      params: {
        hold: 2,
        caughtLevel: -9,
        front: 0.52,
        slide: 0.24,
        body: 0.62,
        width: 0.5,
        volume: -8,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.18 } },
    ],
    preview: OVER_A_CHORD,
  },
  // Singing saw.
  {
    id: 'fingertip-rain-off-the-porch',
    name: 'Rain off the porch',
    category: 'string',
    description:
      'A bent blade that sings with one finger on it, wide in its shaking, on a dry wooden porch.',
    instrument: { deviceId: 'fingertip', preset: 'Singing saw', params: { volume: -8.5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } }],
    preview: WIDE,
  },
  {
    id: 'fingertip-blade-in-the-loft',
    name: 'Blade in the loft',
    category: 'string',
    description:
      'A slower, duller blade that goes a long way between its notes, with one worn echo behind it.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Singing saw',
      params: {
        front: 0.66,
        slide: 0.95,
        vibratoRate: 4.4,
        vibrato: 0.55,
        body: 0.85,
        ring: 0.85,
        volume: -9,
      },
    },
    effects: [{ deviceId: 'tape-echo', preset: 'Worn tape', params: { mix: 0.2, feedback: 0.25 } }],
    preview: WIDE,
  },
  // Blown bottle.
  {
    id: 'fingertip-green-bottle',
    name: 'Green bottle',
    category: 'wind',
    description:
      'Breath across the neck of a big bottle: more air than tone, round and low, close by.',
    instrument: { deviceId: 'fingertip', preset: 'Blown bottle' },
    effects: [{ deviceId: 'distance', preset: 'A few steps back' }],
    preview: BREATHS,
  },
  {
    id: 'fingertip-shelf-of-jars',
    name: 'Shelf of jars',
    category: 'wind',
    description:
      'Small jars blown one for each finger, short and airy, each with a soft double beside it.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Blown bottle',
      params: {
        front: 0.22,
        fingers: 0,
        body: 0.2,
        attack: 0.05,
        release: 0.35,
        width: 0.8,
        air: 0.6,
        volume: 0.5,
      },
    },
    effects: [
      { deviceId: 'stereo-detune', preset: 'Doubled' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: BREATHS,
  },
  // Rubbed glass.
  {
    id: 'fingertip-six-wet-glasses',
    name: 'Six wet glasses',
    category: 'pad',
    description:
      'A finger round the rim of each glass, slow to speak and slow to leave, far apart on a long table.',
    instrument: { deviceId: 'fingertip', preset: 'Rim of glass' },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.2 } }],
    preview: RIMS,
  },
  {
    id: 'fingertip-window-in-february',
    name: 'Window in February',
    category: 'pad',
    description:
      'Glass rubbed harder and nearer its edge, colder and with more grain, in a slow wide sway.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Rim of glass',
      params: { front: 0.42, press: 0.78, air: 0.7, attack: 0.7, body: 0.2, tip: 0.55, volume: -7 },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Slow drift' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.18 } },
    ],
    preview: RIMS,
  },
  // Throat.
  {
    id: 'fingertip-nobody-knows-the-words',
    name: 'Nobody knows the words',
    category: 'voice',
    description:
      'A full throat on an open vowel that leans into every long note, with a little warm tape on it.',
    instrument: { deviceId: 'fingertip', preset: 'Open throat', params: { volume: -10 } },
    effects: [
      { deviceId: 'tape', preset: 'Warm thump' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: SONG,
  },
  {
    id: 'fingertip-voices-two-fields-off',
    name: 'Voices two fields off',
    category: 'voice',
    description:
      'Closed, dark voices that gather slowly, each a little beside the other, heard over open ground.',
    instrument: { deviceId: 'fingertip', preset: 'Voices over water' },
    effects: [{ deviceId: 'distance', preset: 'Open air' }],
    preview: GATHERING,
  },
  // Struck and pressed.
  {
    id: 'fingertip-bench-of-planks',
    name: 'Bench of planks',
    category: 'plucked',
    description:
      'Short wooden bars struck with the nail, dry and warm, in the corner of a small workshop.',
    instrument: { deviceId: 'fingertip', preset: 'Nail on wood', params: { volume: -3.5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } }],
    preview: STRUCK,
  },
  {
    id: 'fingertip-palm-on-the-drum',
    name: 'Palm on the drum',
    category: 'string',
    description:
      'A skin that is struck and then kept sounding under the palm, slow to turn and full of growl.',
    instrument: { deviceId: 'fingertip', preset: 'Pressed skin' },
    effects: [
      { deviceId: 'saturator', preset: 'Soft tape warmth' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: SONG,
  },
  // A long slide on a low string.
  {
    id: 'fingertip-last-boat-leaves',
    name: 'The last boat leaves',
    category: 'string',
    description:
      'One finger on a low gut string, with long slides between the notes and a slow deep vibrato.',
    instrument: { deviceId: 'fingertip', preset: 'Long low slide', params: { volume: -11 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.18 } }],
    preview: DEEP_SONG,
  },
  {
    id: 'fingertip-rosin-and-wire',
    name: 'Rosin and wire',
    category: 'string',
    description:
      'A low string bowed hard near its end: bright, rough at the edge, quicker from note to note.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Raw bow',
      params: {
        fingers: 2,
        slide: 0.3,
        body: 0.7,
        vibrato: 0.4,
        front: 0.86,
        air: 0.55,
        volume: -13.5,
      },
    },
    effects: [{ deviceId: 're-amp', preset: 'Combo in a room', params: { drive: 0.2, noise: 0 } }],
    preview: DEEP_SONG,
  },
  // Slow swarm.
  {
    id: 'fingertip-bees-at-dusk',
    name: 'Bees at dusk',
    category: 'pad',
    description:
      'Many thin strings that never settle on their notes, each shaking by itself, wide and slow to come.',
    instrument: { deviceId: 'fingertip', preset: 'Slow swarm', params: { volume: -6.5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.22 } }],
    preview: GATHERING,
  },
  {
    id: 'fingertip-moths-round-a-lamp',
    name: 'Moths round a lamp',
    category: 'texture',
    description:
      'Wet glass under restless fingers, high and faint, with older touches coming back out of order.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Slow swarm',
      params: { material: 3, front: 0.2, attack: 1.2, air: 0.8, vibrato: 0.75, tip: 0.7 },
    },
    effects: [
      { deviceId: 'echo-memory', preset: 'Flickers', params: { mix: 0.3 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.15 } },
    ],
    preview: GATHERING,
  },
  // Whispered touch.
  {
    id: 'fingertip-said-to-the-pillow',
    name: 'Said to the pillow',
    category: 'voice',
    description:
      'A throat with hardly any voice in it, nearly all breath, very close and very soft.',
    instrument: { deviceId: 'fingertip', preset: 'Whispered touch', params: { volume: 4 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } }],
    preview: MURMURED,
  },
  {
    id: 'fingertip-back-of-the-hand',
    name: 'Back of the hand',
    category: 'string',
    description:
      'A gut string that is only brushed: thin, airy and hollow, with a slow lift at the end of a note.',
    instrument: {
      deviceId: 'fingertip',
      params: {
        front: 0.05,
        press: 0.08,
        touch: 0.5,
        air: 0.95,
        tip: 0,
        attack: 0.16,
        body: 0.8,
        volume: 5.5,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Under a blanket' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.16 } },
    ],
    preview: MURMURED,
  },
  // Deep breath bass.
  {
    id: 'fingertip-lungs-of-the-ship',
    name: 'Lungs of the ship',
    category: 'bass',
    description:
      'A long pipe blown hard, round and dark, with the breath at the front of every note.',
    instrument: { deviceId: 'fingertip', preset: 'Breath bass', params: { volume: -8 } },
    effects: [{ deviceId: 'saturator', preset: 'Warm glue' }],
    preview: LOW,
  },
  {
    id: 'fingertip-foghorn-lullaby',
    name: 'Foghorn lullaby',
    category: 'bass',
    description:
      'A low reed that opens slowly and slides to its next note, pushed through a warm loudspeaker.',
    instrument: {
      deviceId: 'fingertip',
      preset: 'Breath bass',
      params: { front: 0.86, press: 0.5, attack: 0.12, release: 0.3, slide: 0.32, swell: 0.8 },
    },
    effects: [{ deviceId: 're-amp', preset: 'Warm stack', params: { drive: 0.25, noise: 0 } }],
    preview: LOW,
  },
]
