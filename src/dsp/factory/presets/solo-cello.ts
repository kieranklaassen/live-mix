import { type FactoryPreset, type Phrase } from '../types'

// One cello, and one person who plays it. So a preview is written as a cellist
// would play it: keys that overlap where the left hand goes on in one bow, a
// rest where the bow leaves the string, and two keys at once only where two
// strings beside each other can hold them. The rooms are short and small, and
// most of them are the instrument's own. What is worth hearing is the string.

type Tone = readonly [beat: number, beats: number, note: number, gain: number]
/** A tune for one player, at so many seconds a beat. */
const tune = (beatSec: number, tones: readonly Tone[]): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})
/** The same few beats for notes that are all as long as each other. */
const steps = (beatSec: number, beats: number, notes: readonly (readonly [number, number])[]) =>
  tune(
    beatSec,
    notes.map(([note, gain], at) => [at, beats, note, gain] as const).filter(([, , note]) => note),
  )

/** A slow line in the middle of the instrument that rises a sixth and comes home. */
const SLOW_LINE = tune(0.64, [
  [0, 2.1, 50, 0.6],
  [2, 1.1, 53, 0.65],
  [3, 2.1, 58, 0.85],
  [5, 1.1, 57, 0.7],
  [6, 1.1, 55, 0.65],
  [7, 1.1, 52, 0.6],
  [8, 3, 50, 0.6],
])
/** Someone who thinks between the notes. */
const TO_ONESELF = tune(0.6, [
  [0, 1.6, 57, 0.6],
  [1.5, 0.6, 59, 0.55],
  [2, 2.2, 60, 0.75],
  [5, 0.8, 59, 0.55],
  [5.7, 0.8, 57, 0.6],
  [6.4, 2.4, 52, 0.65],
  [9.4, 2.4, 57, 0.5],
])
/** The open C, and the fifth above it for a while. */
const OPEN_C = tune(0.85, [
  [0, 8.4, 36, 0.65],
  [2.6, 4.4, 43, 0.55],
])
/** The open C held under a song on the string beside it. */
const OVER_THE_C = tune(0.8, [
  [0, 9, 36, 0.6],
  [1, 1.6, 48, 0.7],
  [2.5, 1.1, 51, 0.7],
  [3.5, 1.6, 50, 0.65],
  [5, 1.1, 46, 0.6],
  [6, 2.8, 48, 0.65],
])
/** Three long notes high on two strings. */
const THIN_NOTES = tune(0.88, [
  [0, 2.6, 62, 0.55],
  [2.5, 2.2, 69, 0.65],
  [5.2, 3, 64, 0.5],
])
/** Short breaths of the bow, each a step from the last. */
const BREATHS = tune(0.64, [
  [0, 1.7, 57, 0.4],
  [2.2, 1.7, 60, 0.45],
  [4.4, 1.1, 62, 0.5],
  [5.4, 2, 59, 0.42],
  [8.2, 2.8, 57, 0.4],
])
/** Wide steps for a bow that floats. */
const FLOATING = tune(0.7, [
  [0, 2.1, 55, 0.55],
  [2, 2.1, 62, 0.65],
  [4, 1.1, 64, 0.65],
  [5, 2.1, 59, 0.6],
  [7, 3, 55, 0.5],
])
/** A call, and what comes back. */
const A_CALL = tune(0.72, [
  [0, 1.1, 57, 0.7],
  [1, 2.6, 64, 0.85],
  [4.4, 1.1, 62, 0.7],
  [5.4, 1.1, 60, 0.65],
  [6.4, 3.4, 57, 0.65],
])
/** A bass that walks down and up again. */
const WALK = steps(0.36, 0.85, [
  [38, 0.85],
  [45, 0.65],
  [48, 0.7],
  [45, 0.6],
  [43, 0.8],
  [50, 0.65],
  [47, 0.65],
  [43, 0.6],
  [36, 0.85],
  [43, 0.65],
  [40, 0.7],
  [43, 0.6],
  [41, 0.8],
  [45, 0.65],
  [40, 0.7],
  [37, 0.65],
  [38, 0.85],
])
/** A few notes let ring, with one that rolls. */
const LET_RING = tune(0.62, [
  [0, 3, 38, 0.75],
  [1, 2.4, 50, 0.6],
  [2, 2.4, 57, 0.65],
  [4, 3, 41, 0.7],
  [5, 2.4, 53, 0.6],
  [6, 2.4, 60, 0.7],
  [8, 3.4, 43, 0.75],
  [9, 2.6, 58, 0.65],
])
/** One note that will not lie still, and the step below it. */
const HELD_BREATH = tune(0.85, [
  [0, 3.2, 57, 0.5],
  [3.4, 2, 56, 0.55],
  [5.4, 3, 57, 0.5],
])
/** Two low steps that grow. */
const RISING = tune(0.83, [
  [0, 1.9, 38, 0.6],
  [2, 1.9, 41, 0.7],
  [4, 1.9, 44, 0.8],
  [6, 2.6, 43, 0.95],
])
/** Quick notes round a chord, with a hole in each bar. */
const QUICK = steps(0.17, 0.6, [
  [50, 0.75],
  [57, 0.5],
  [62, 0.6],
  [57, 0.5],
  [66, 0.75],
  [62, 0.5],
  [57, 0.55],
  [0, 0],
  [52, 0.75],
  [59, 0.5],
  [62, 0.6],
  [59, 0.5],
  [67, 0.8],
  [62, 0.5],
  [59, 0.55],
  [0, 0],
  [49, 0.75],
  [57, 0.5],
  [64, 0.6],
  [57, 0.5],
  [67, 0.75],
  [64, 0.5],
  [57, 0.55],
  [0, 0],
  [50, 0.8],
  [57, 0.55],
  [62, 0.6],
  [66, 0.6],
  [69, 0.75],
  [66, 0.5],
  [62, 0.6],
])
/** Down bows on a low figure, like steps on a wooden floor. */
const STAMPED = steps(0.27, 0.55, [
  [43, 0.9],
  [43, 0.55],
  [50, 0.7],
  [43, 0.55],
  [46, 0.85],
  [43, 0.55],
  [51, 0.7],
  [50, 0.65],
  [41, 0.9],
  [41, 0.55],
  [48, 0.7],
  [41, 0.55],
  [45, 0.85],
  [41, 0.55],
  [50, 0.7],
  [48, 0.65],
  [43, 0.95],
])
/** Sixths and fifths on two strings beside each other. */
const TWO_STRINGS = tune(0.83, [
  [0, 1.95, 50, 0.6],
  [0, 1.95, 57, 0.6],
  [2, 1.95, 48, 0.6],
  [2, 1.95, 57, 0.6],
  [4, 1.95, 46, 0.65],
  [4, 1.95, 55, 0.65],
  [6, 2.6, 45, 0.6],
  [6, 2.6, 52, 0.6],
])
/** An open string that stays while the finger beside it moves. */
const BESIDE_AN_OPEN = tune(0.6, [
  [0, 11.4, 50, 0.55],
  [0.5, 1.6, 57, 0.6],
  [2, 1.1, 59, 0.6],
  [3, 2.1, 60, 0.7],
  [5, 1.1, 59, 0.6],
  [6, 1.1, 62, 0.75],
  [7, 1.1, 60, 0.65],
  [8, 3.4, 57, 0.6],
])
/** Three beats to the bar, rocking. */
const CRADLE = tune(0.57, [
  [0, 2.1, 53, 0.55],
  [2, 1.1, 57, 0.5],
  [3, 2.1, 60, 0.65],
  [5, 1.1, 57, 0.5],
  [6, 2.1, 58, 0.6],
  [8, 1.1, 55, 0.5],
  [9, 3.4, 53, 0.55],
])
/** A tune with the end of each line held. */
const NEXT_ROOM = tune(0.68, [
  [0, 1.1, 50, 0.65],
  [1, 1.1, 52, 0.65],
  [2, 2.4, 54, 0.75],
  [5, 1.1, 57, 0.75],
  [6, 1.1, 54, 0.65],
  [7, 3.6, 52, 0.65],
])
/** Past the note where the wood gives way, and back onto it. */
const TO_THE_WOLF = tune(0.8, [
  [0, 1.6, 50, 0.65],
  [1.5, 1.1, 52, 0.7],
  [2.5, 3.2, 53, 0.8],
  [6, 2.8, 53, 0.65],
])
/** A low song that crosses the bad note on its way. */
const ACROSS_IT = tune(0.68, [
  [0, 1.6, 48, 0.7],
  [1.5, 1.6, 53, 0.85],
  [3, 1.1, 55, 0.75],
  [4, 2.1, 54, 0.8],
  [6, 1.6, 53, 0.8],
  [7.5, 3, 48, 0.65],
])

/** The presets for Solo cello. */
export const SOLO_CELLO_PRESETS: readonly FactoryPreset[] = [
  {
    id: 'solo-cello-one-slow-line',
    name: 'One slow line',
    description:
      'A singing cello in a small wooden room. The bow swells and turns, and the finger rolls once the note has settled.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Slow solo',
      params: { room: 0.12, volume: -17.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: SLOW_LINE,
  },
  {
    id: 'solo-cello-played-to-oneself',
    name: 'Played to oneself',
    description:
      'Close and dry, an arm away. You hear the hair catch, the fingers land a little beside the note, and hardly a room.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Slow solo',
      params: {
        room: 0.02,
        hand: 0.45,
        press: 0.44,
        speed: 0.42,
        vibrato: 0.24,
        release: 0.25,
        volume: -14,
      },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { low: 1.5, air: -2 } }],
    preview: TO_ONESELF,
  },
  {
    id: 'solo-cello-bow-on-the-open-c',
    name: 'Bow on the open C',
    description:
      'The lowest string, open, for as long as you hold it. The bow turns slowly and the other strings ring along above it.',
    category: 'drone',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Ground of the hall',
      params: { room: 0.3, volume: -7 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Drone', params: { presence: -2 } }],
    preview: OPEN_C,
  },
  {
    id: 'solo-cello-song-over-the-c',
    name: 'Song over the C',
    description:
      'Dark and low. Hold the bottom C and play a slow song over it: the weight on the bridge takes the edge off both.',
    category: 'drone',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Ground of the hall',
      params: {
        string: 0,
        mute: 0.3,
        attack: 0.3,
        release: 1.1,
        vibrato: 0.35,
        room: 0.2,
        volume: -12.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 2, body: 1 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: OVER_THE_C,
  },
  {
    id: 'solo-cello-thin-ice',
    name: 'Thin ice at the bridge',
    description:
      'The bow almost on the bridge: a high, glassy whistle with the note faint beneath it. Its sharpest edge is taken off.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Bridge whisper',
      params: { hand: 0.2, swell: 0.1, room: 0.25, volume: -11.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { air: -5, highCut: 9000 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } },
    ],
    preview: THIN_NOTES,
  },
  {
    id: 'solo-cello-hair-and-breath',
    name: 'Hair and breath',
    description:
      'A bow with no weight in it that hardly wakes the string. Small dry breaths, pale and close, that come from nothing.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Bridge whisper',
      params: {
        place: 0.72,
        press: 0.16,
        speed: 0.45,
        attack: 0.4,
        rosin: 0.15,
        hand: 0.12,
        swell: 0.2,
        room: 0.12,
        volume: -1,
      },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Shaded', params: { air: -3, highCut: 6500 } }],
    preview: BREATHS,
  },
  {
    id: 'solo-cello-floating-bow',
    name: 'Floating bow',
    description:
      'A quick light bow far from the bridge. The tone is round and hollow with little edge, and each note floats in.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Over the board',
      params: { room: 0.22, volume: -13 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.14 } }],
    preview: FLOATING,
  },
  {
    id: 'solo-cello-last-row-of-the-hall',
    name: 'Last row of the hall',
    description:
      'One cello far away on a stage. Soft at the edges and a little late, with a short hall round it, and still one player.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Over the board',
      params: {
        place: 0.22,
        press: 0.5,
        vibrato: 0.5,
        vibratoDelay: 0.3,
        room: 0.1,
        volume: -12.5,
      },
    },
    effects: [
      {
        deviceId: 'distance',
        preset: 'Back of the hall',
        params: { distance: 0.62, room: 0.6, decay: 1.7 },
      },
    ],
    preview: A_CALL,
  },
  {
    id: 'solo-cello-walking-fingers',
    name: 'Walking fingers',
    description:
      'Plucked with the side of the finger, round and short. A bass line that walks, close by and with no room to speak of.',
    category: 'bass',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Plucked bass',
      params: { release: 0.7, room: 0.06, volume: -16.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 2, body: 1 } },
      { deviceId: 'ambient-comp', preset: 'Pluck tamer', params: { ratio: 2, makeup: 2 } },
    ],
    preview: WALK,
  },
  {
    id: 'solo-cello-plucked-and-left',
    name: 'Plucked and left',
    description:
      'Soft plucks that are left to ring. The finger rolls on the string as it fades, and the open strings answer.',
    category: 'plucked',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Ringing pluck',
      params: { room: 0.2, volume: -12 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.13 } }],
    preview: LET_RING,
  },
  {
    id: 'solo-cello-holding-its-breath',
    name: 'Holding its breath',
    description:
      'A quiet tremolo at the tip of the bow, muted and small. It trembles unevenly, as a hand does, and stays in the back.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Tremolo cue',
      params: { strokeRate: 8.5, press: 0.4, place: 0.4, mute: 0.4, room: 0.22, volume: -5.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.13 } }],
    preview: HELD_BREATH,
  },
  {
    id: 'solo-cello-weather-from-below',
    name: 'Weather from below',
    description:
      'A low, fast tremolo that growls harder the harder you play. Dark strings, wood under them, and a short room.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Tremolo cue',
      params: { strokeRate: 11.5, press: 0.66, touch: 0.9, rosin: 0.5, room: 0.2, volume: -15.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 2, highCut: 8000 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: RISING,
  },
  {
    id: 'solo-cello-light-and-quick',
    name: 'Light and quick',
    description:
      'Short bows that leap from string to string. Each one bites, lets go and rings for a moment, light on its feet.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Short strokes',
      params: { press: 0.48, release: 0.28, room: 0.14, hand: 0.2 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: QUICK,
  },
  {
    id: 'solo-cello-heel-of-the-bow',
    name: 'Heel of the bow',
    description:
      'Short, heavy strokes low on the strings. Rosin in every start, wood in every end, and dry enough to dance to.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Short strokes',
      params: { press: 0.74, rosin: 0.65, release: 0.18, place: 0.5, room: 0.05, volume: -18 },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue', params: { driveDb: 3 } },
      { deviceId: 'ambient-eq', preset: 'Open', params: { low: 2, air: -4 } },
    ],
    preview: STAMPED,
  },
  {
    id: 'solo-cello-two-strings-at-once',
    name: 'Two strings at once',
    description:
      'Play two notes and one bow takes both. Broad sixths and fifths that lean on each other, with the free strings awake.',
    category: 'string',
    instrument: { deviceId: 'solo-cello', preset: 'Double stops', params: { room: 0.25 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: TWO_STRINGS,
  },
  {
    id: 'solo-cello-finger-beside-open',
    name: 'Beside an open string',
    description:
      'An open string that stays while a finger sings on the next. Plain and old in sound, evenly bowed, with no roll.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Double stops',
      params: {
        vibrato: 0,
        swell: 0.1,
        place: 0.42,
        press: 0.5,
        slide: 0.1,
        room: 0.12,
        volume: -12,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { low: -1, body: 1, air: -2 } },
      { deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.1 } },
    ],
    preview: BESIDE_AN_OPEN,
  },
  {
    id: 'solo-cello-cradle-song',
    name: 'Cradle in three',
    description:
      'A mute on the bridge and a slow, soft bow. Warm and covered, rocking in three, with a room as small as a bedroom.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Muted lullaby',
      params: { swell: 0.4, room: 0.16, volume: -12.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: CRADLE,
  },
  {
    id: 'solo-cello-practice-next-door',
    name: 'Practice next door',
    description:
      'The heavy mute, and a wall between you and the player. Small, dull and rather lovely, with every slide still in it.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Muted lullaby',
      params: {
        mute: 1,
        attack: 0.1,
        vibrato: 0.4,
        vibratoRate: 5,
        slide: 0.6,
        room: 0.1,
        volume: -16.5,
      },
    },
    effects: [{ deviceId: 'distance', preset: 'Next door', params: { distance: 0.5, air: 0.7 } }],
    preview: NEXT_ROOM,
  },
  {
    id: 'solo-cello-wolf-at-the-door',
    name: 'The wolf at the F',
    description:
      'Climb the G string to F and the wood fights back: the note stutters and growls and will not settle. Dry and near.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'Wolf let loose',
      params: { room: 0.1, volume: -17 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { low: 1, air: -3 } }],
    preview: TO_THE_WOLF,
  },
  {
    id: 'solo-cello-half-tamed',
    name: 'Half tamed',
    description:
      'A broad song high on the lowest string. Where it crosses the F the wood swells and shivers, and a heavy bow keeps hold.',
    category: 'string',
    instrument: {
      deviceId: 'solo-cello',
      preset: 'High on the C string',
      params: { wolf: 0.85, press: 0.68, speed: 0.6, vibrato: 0.4, room: 0.12, volume: -18.5 },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Soft tape warmth', params: { driveDb: 3, outputDb: -2 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: ACROSS_IT,
  },
]
