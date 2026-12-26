import { type FactoryPreset } from '../types'
import { steps, tune } from './one-player'

// One violin, and one person who plays it. A key that comes before the last
// one is let go is taken in the same bow, so a line is written with its keys
// overlapping, and two keys are held at once only where two strings beside each
// other can take them. The rooms are small, and the top is never left sharp.

/** A line that climbs to its fifth, leans on it, and comes back down. */
const WARM_LINE = tune(0.62, [
  [0, 1.6, 69, 0.6],
  [1.5, 0.6, 71, 0.6],
  [2, 1.1, 72, 0.7],
  [3, 2.6, 76, 0.85],
  [5.5, 0.6, 74, 0.7],
  [6, 1.1, 72, 0.65],
  [7, 1.1, 71, 0.6],
  [8, 3, 69, 0.55],
])
/** A song that never leaves the lowest string. */
const LOW_SONG = tune(0.7, [
  [0, 1.6, 57, 0.65],
  [1.5, 1.1, 60, 0.7],
  [2.5, 2.1, 62, 0.8],
  [4.5, 1.1, 60, 0.7],
  [5.5, 1.6, 58, 0.7],
  [7, 3, 57, 0.6],
])
/** A long breath of quick notes under one bow, up and over and home. */
const ONE_BOW = steps(0.15, 1.15, [
  [62, 0.6],
  [64, 0.5],
  [66, 0.55],
  [69, 0.6],
  [71, 0.55],
  [74, 0.65],
  [76, 0.6],
  [78, 0.65],
  [81, 0.8],
  [78, 0.6],
  [76, 0.55],
  [74, 0.6],
  [76, 0.6],
  [73, 0.55],
  [71, 0.55],
  [69, 0.6],
  [71, 0.6],
  [67, 0.5],
  [66, 0.55],
  [64, 0.5],
  [67, 0.6],
  [66, 0.55],
  [64, 0.5],
  [61, 0.55],
  [62, 0.6],
  [66, 0.55],
  [69, 0.6],
  [74, 0.65],
  [73, 0.6],
  [71, 0.55],
  [69, 0.55],
  [66, 0.5],
  [64, 0.55],
  [66, 0.5],
  [67, 0.55],
  [61, 0.5],
  [62, 0.6],
])
/** Even steps, like a hymn read off the page. */
const PLAIN_STEPS = tune(0.75, [
  [0, 1.05, 67, 0.6],
  [1, 1.05, 69, 0.6],
  [2, 1.05, 71, 0.65],
  [3, 1.05, 67, 0.6],
  [4, 1.05, 72, 0.65],
  [5, 1.05, 71, 0.6],
  [6, 1.05, 69, 0.6],
  [7, 2.4, 67, 0.55],
])
/** A round dance, with the open string left sounding under it. */
const BARN_DANCE = tune(0.17, [
  [0, 11, 62, 0.6],
  [0, 2.1, 69, 0.85],
  [2, 1.1, 71, 0.6],
  [3, 2.1, 72, 0.75],
  [5, 1.1, 71, 0.6],
  [6, 2.1, 69, 0.8],
  [8, 1.1, 67, 0.6],
  [9, 2.6, 66, 0.75],
  [12, 11, 62, 0.6],
  [12, 2.1, 67, 0.85],
  [14, 1.1, 69, 0.6],
  [15, 2.1, 71, 0.75],
  [17, 1.1, 69, 0.6],
  [18, 2.1, 66, 0.8],
  [20, 1.1, 64, 0.6],
  [21, 2.6, 66, 0.75],
  [24, 11, 62, 0.6],
  [24, 2.1, 69, 0.85],
  [26, 1.1, 71, 0.6],
  [27, 2.1, 72, 0.8],
  [29, 1.1, 74, 0.65],
  [30, 2.1, 72, 0.75],
  [32, 1.1, 69, 0.6],
  [33, 2.6, 71, 0.7],
  [36, 6, 62, 0.7],
  [36, 6, 69, 0.8],
])
/** A few high notes, far apart. */
const HIGH_AND_FEW = tune(0.8, [
  [0, 2.1, 83, 0.5],
  [2, 1.1, 81, 0.5],
  [3, 2.6, 86, 0.6],
  [5.5, 1.1, 83, 0.5],
  [6.5, 2.6, 81, 0.45],
])
/** Two long notes at the bridge, and the step between them. */
const FROSTED = tune(0.9, [
  [0, 2.6, 69, 0.55],
  [2.5, 2.1, 72, 0.6],
  [4.6, 3, 67, 0.5],
])
/** Wide, easy steps for a bow that hardly presses. */
const FEATHER = tune(0.74, [
  [0, 2.1, 67, 0.55],
  [2, 2.1, 74, 0.65],
  [4, 1.1, 72, 0.6],
  [5, 1.6, 71, 0.6],
  [6.5, 3, 67, 0.5],
])
/** A small tune in three, turned over in the dark. */
const AFTER_DARK = tune(0.55, [
  [0, 2.1, 65, 0.6],
  [2, 1.1, 69, 0.55],
  [3, 2.1, 72, 0.7],
  [5, 1.1, 70, 0.55],
  [6, 2.1, 69, 0.6],
  [8, 1.1, 67, 0.55],
  [9, 3.4, 65, 0.55],
])
/** Plucks that hop between three strings. */
const HOPS = steps(0.27, 0.7, [
  [62, 0.8],
  [69, 0.55],
  [66, 0.65],
  [69, 0.5],
  [71, 0.8],
  [69, 0.55],
  [64, 0.6],
  [0, 0],
  [61, 0.8],
  [69, 0.55],
  [64, 0.6],
  [69, 0.5],
  [67, 0.75],
  [64, 0.6],
  [66, 0.6],
  [0, 0],
  [59, 0.8],
  [66, 0.6],
  [62, 0.6],
  [71, 0.7],
  [69, 0.7],
  [66, 0.6],
  [62, 0.75],
])
/** A chord taken apart and left to ring, and another. */
const IN_THE_LAP = tune(0.42, [
  [0, 5, 55, 0.75],
  [1, 4, 62, 0.6],
  [2, 4, 71, 0.65],
  [3, 4, 74, 0.7],
  [6, 5, 57, 0.75],
  [7, 4, 64, 0.6],
  [8, 4, 72, 0.7],
  [9, 3, 71, 0.6],
  [12, 5, 55, 0.75],
  [13, 5, 62, 0.6],
  [14, 5, 71, 0.65],
])
/** Two notes that shake, a half step apart. */
const BEFORE_RAIN = tune(0.9, [
  [0, 3, 69, 0.5],
  [3.1, 1.6, 70, 0.5],
  [4.7, 3, 69, 0.45],
])
/** Low steps that press on and up. */
const PRESSING_ON = tune(0.8, [
  [0, 1.9, 55, 0.65],
  [2, 1.9, 58, 0.75],
  [4, 1.9, 61, 0.85],
  [6, 2.4, 60, 0.95],
])
/** What someone hums when they think they are alone. */
const ALONE = tune(0.7, [
  [0, 1.6, 71, 0.4],
  [1.5, 1.1, 74, 0.45],
  [2.5, 2.4, 73, 0.5],
  [5.6, 1.1, 69, 0.42],
  [6.6, 3, 71, 0.4],
])
/** Quick light notes over a chord that changes once a bar. */
const SKIPPING = steps(0.155, 0.6, [
  [69, 0.8],
  [76, 0.5],
  [73, 0.6],
  [76, 0.5],
  [81, 0.75],
  [76, 0.5],
  [73, 0.55],
  [76, 0.5],
  [69, 0.8],
  [78, 0.5],
  [74, 0.6],
  [78, 0.5],
  [81, 0.75],
  [78, 0.5],
  [74, 0.55],
  [78, 0.5],
  [68, 0.8],
  [76, 0.5],
  [71, 0.6],
  [76, 0.5],
  [80, 0.75],
  [76, 0.5],
  [71, 0.55],
  [76, 0.5],
  [69, 0.8],
  [73, 0.55],
  [76, 0.6],
  [81, 0.7],
  [0, 0],
  [76, 0.5],
  [0, 0],
  [69, 0.7],
])
/** A tidy figure with rests in it. */
const NEAT = steps(0.23, 0.75, [
  [67, 0.8],
  [67, 0.55],
  [71, 0.7],
  [0, 0],
  [74, 0.8],
  [72, 0.6],
  [71, 0.6],
  [0, 0],
  [69, 0.8],
  [69, 0.55],
  [72, 0.7],
  [0, 0],
  [66, 0.8],
  [69, 0.6],
  [62, 0.65],
  [0, 0],
  [64, 0.75],
  [67, 0.6],
  [71, 0.7],
  [0, 0],
  [69, 0.75],
  [66, 0.6],
  [67, 0.85],
])
/** Notes the lower strings have in them already, touched and not pressed. */
const TOUCHED = tune(0.8, [
  [0, 2.6, 74, 0.55],
  [2.5, 2.1, 81, 0.6],
  [4.6, 1.6, 79, 0.55],
  [6.2, 2.6, 74, 0.5],
])
/** Sixths and thirds on two strings, moving together. */
const IN_SIXTHS = tune(0.85, [
  [0, 1.95, 64, 0.6],
  [0, 1.95, 72, 0.65],
  [2, 1.95, 62, 0.6],
  [2, 1.95, 71, 0.65],
  [4, 1.95, 65, 0.65],
  [4, 1.95, 74, 0.7],
  [6, 2.4, 64, 0.6],
  [6, 2.4, 72, 0.6],
])
/** Two open strings, and a finger that comes and goes on the upper one. */
const FOR_HOURS = tune(1, [
  [0, 7.4, 55, 0.6],
  [0.6, 2.6, 62, 0.55],
  [3.2, 1.9, 64, 0.55],
  [5, 2.4, 62, 0.55],
])
/** The big tune: a leap, a held top, and a slow way down. */
const FULL_VOICE = tune(0.66, [
  [0, 1.1, 62, 0.75],
  [1, 2.6, 74, 0.95],
  [3.5, 0.6, 73, 0.8],
  [4, 1.1, 71, 0.8],
  [5, 1.1, 69, 0.8],
  [6, 2.1, 71, 0.9],
  [8, 1.1, 67, 0.75],
  [9, 2.4, 66, 0.75],
])

/** The presets for Solo Violin. */
export const SOLO_VIOLIN_PRESETS: readonly FactoryPreset[] = [
  {
    id: 'solo-violin-one-warm-line',
    name: 'One warm line',
    description:
      'A singing violin in a small wooden room. The bow swells and turns, and the finger begins to roll once the note is there.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Slow solo',
      params: { room: 0.14, volume: -16 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: WARM_LINE,
  },
  {
    id: 'solo-violin-song-on-the-g',
    name: 'Song on the G string',
    description:
      'Everything on the lowest string, high up the neck if it must be. Thick, dark and slow, with a slide between the notes.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Down on the G string',
      params: { room: 0.16, volume: -13.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, body: 1 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } },
    ],
    preview: LOW_SONG,
  },
  {
    id: 'solo-violin-all-in-one-bow',
    name: 'All in one bow',
    description:
      'Quick notes joined under a single bow. Overlap your keys and each finger falls into the next note with no new start.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Chamber voice',
      params: { attack: 0.06, slide: 0.08, vibrato: 0.2, place: 0.42, volume: -12 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: ONE_BOW,
  },
  {
    id: 'solo-violin-plain-as-a-hymn',
    name: 'Plain as a hymn',
    description:
      'No vibrato and no slides, only an even bow and a clean finger. Quiet, honest and close, for a tune that needs no help.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Still and plain',
      params: { room: 0.12, volume: -13 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { body: 1, air: -3 } }],
    preview: PLAIN_STEPS,
  },
  {
    id: 'solo-violin-dance-in-the-barn',
    name: 'Dance in the barn',
    description:
      'A fiddle with rosin on it and the open string sawing under the tune. Dry boards, quick feet and a bow that digs in.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Village fiddle',
      params: { rosin: 0.6, place: 0.46, volume: -13 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1.5, air: -4 } },
      { deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.08 } },
    ],
    preview: BARN_DANCE,
  },
  {
    id: 'solo-violin-high-and-few',
    name: 'High and few',
    description:
      'A handful of notes near the top, played softly under a light mute so they glow and do not cut. Leave room round them.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Slow solo',
      params: {
        mute: 0.3,
        place: 0.24,
        press: 0.42,
        attack: 0.2,
        release: 0.7,
        vibrato: 0.34,
        room: 0.24,
        volume: -16.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Shaded', params: { air: -3, highCut: 9000 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: HIGH_AND_FEW,
  },
  {
    id: 'solo-violin-hoarfrost',
    name: 'Hoarfrost',
    description:
      'The bow on the bridge itself: thin, icy and full of whistles, with the note faint below. The sharpest of it is rounded off.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Glass at the bridge',
      params: { hand: 0.3, room: 0.22, wood: 2, volume: -7 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { presence: -2, air: -6, highCut: 7500 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.13 } },
    ],
    preview: FROSTED,
  },
  {
    id: 'solo-violin-feather-bow',
    name: 'Feather bow',
    description:
      'A fast, weightless bow over the fingerboard. Round and hollow, almost a flute, and every note drifts in from the side.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Over the board',
      params: { room: 0.2, volume: -14.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.14 } }],
    preview: FEATHER,
  },
  {
    id: 'solo-violin-mute-after-dark',
    name: 'Mute after dark',
    description:
      'The heavy mute, so nobody wakes. Small, brown and soft-edged, with a bow that leans gently into the middle of each note.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Practice mute',
      params: { room: 0.14, vibrato: 0.36, volume: -17 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: AFTER_DARK,
  },
  {
    id: 'solo-violin-fingers-only',
    name: 'Fingers only',
    description:
      'The bow is put down. Short, round plucks right beside your ear, with a little wood in each and next to no room.',
    category: 'plucked',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Plucked, dry',
      params: { place: 0.3, room: 0.06, volume: -13.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1 } },
      { deviceId: 'ambient-comp', preset: 'Pluck tamer', params: { ratio: 2, makeup: 2 } },
    ],
    preview: HOPS,
  },
  {
    id: 'solo-violin-held-in-the-lap',
    name: 'Held in the lap',
    description:
      'Held like a small guitar and plucked with the thumb. The strings ring on, and the open ones answer from underneath.',
    category: 'plucked',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Plucked and ringing',
      params: { room: 0.24, volume: -11 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } }],
    preview: IN_THE_LAP,
  },
  {
    id: 'solo-violin-leaves-before-rain',
    name: 'Leaves before rain',
    description:
      'A soft tremolo with a mute on, at the very tip of the bow. It rustles unevenly and keeps to the back of the room.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Nervous tremolo',
      params: { strokeRate: 9, press: 0.38, place: 0.28, mute: 0.5, room: 0.2, volume: -4.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.13 } }],
    preview: BEFORE_RAIN,
  },
  {
    id: 'solo-violin-trouble-on-the-stairs',
    name: 'Trouble on the stairs',
    description:
      'A hard tremolo low on the instrument. Play harder and it digs in and growls; the top is held back so it never screams.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Nervous tremolo',
      params: { press: 0.66, place: 0.5, touch: 0.9, wood: 2, rosin: 0.5, room: 0.16, volume: -14 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1.5, highCut: 8000 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } },
    ],
    preview: PRESSING_ON,
  },
  {
    id: 'solo-violin-hardly-a-sound',
    name: 'Hardly a sound',
    description:
      'A bow with almost no weight, so that hair and string speak together. Pale and close, like someone humming to themselves.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Whisper',
      params: { attack: 0.35, rosin: 0.3, release: 0.7, room: 0.16, volume: -9 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Shaded', params: { air: -3, highCut: 7000 } }],
    preview: ALONE,
  },
  {
    id: 'solo-violin-skipping-bow',
    name: 'Skipping bow',
    description:
      'The bow is thrown at the string and bounces off again. Small round notes with air between them, each one a little different.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Thrown bow',
      params: { release: 0.5, room: 0.14, hand: 0.25, volume: -13.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: SKIPPING,
  },
  {
    id: 'solo-violin-short-and-tidy',
    name: 'Short and tidy',
    description:
      'Short bows that stay on the string: a clear start, a stop, and the wood ringing after. For figures that keep the time.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Short and firm',
      params: { press: 0.56, place: 0.42, wood: 0, room: 0.12, volume: -13 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.09 } }],
    preview: NEAT,
  },
  {
    id: 'solo-violin-whistle-in-string',
    name: 'Whistle in the string',
    description:
      'The finger only touches the string, and a clear whistle comes out of it. Cool, still and round. It likes the high keys.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Whistling harmonics',
      params: { place: 0.3, room: 0.24, volume: -7 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Shaded', params: { air: -3 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: TOUCHED,
  },
  {
    id: 'solo-violin-a-pair-of-strings',
    name: 'A pair of strings',
    description:
      'Play two notes and one bow takes both. Sixths and thirds that lean on each other, with a slow roll in the hand.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Slow solo',
      params: { press: 0.56, wood: 1, place: 0.34, sympathy: 0.6, room: 0.18, volume: -12.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1 } },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } },
    ],
    preview: IN_SIXTHS,
  },
  {
    id: 'solo-violin-open-for-hours',
    name: 'Open for hours',
    description:
      'Two open strings under a slow bow, for as long as you hold them. No roll, a little grit, and the wood humming along.',
    category: 'drone',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Drone of two',
      params: { rosin: 0.35, room: 0.2, release: 1.2, volume: -7 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Drone', params: { presence: -2 } }],
    preview: FOR_HOURS,
  },
  {
    id: 'solo-violin-full-voice',
    name: 'At full voice',
    description:
      'The whole bow, a wide roll and a heavy arm. It opens up as you play harder, and stays warm at the top of the line.',
    category: 'string',
    instrument: {
      deviceId: 'solo-violin',
      preset: 'Slow solo',
      params: {
        press: 0.62,
        speed: 0.76,
        vibrato: 0.66,
        slide: 0.5,
        swell: 0.7,
        touch: 0.9,
        room: 0.18,
        volume: -17,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, air: -2 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.13 } },
    ],
    preview: FULL_VOICE,
  },
]
