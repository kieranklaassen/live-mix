import { type FactoryPreset } from '../types'
import { steps, tune } from './one-player'

// One viola: the voice in the middle, darker than the violin and slower to
// speak. Its tunes lie low and take their time, keys that overlap are played in
// one bow, and two keys are held at once only where two strings can take them.

/** A line that stays inside a sixth and says what it has to say. */
const INSIDE_A_SIXTH = tune(0.66, [
  [0, 1.6, 62, 0.6],
  [1.5, 1.1, 65, 0.65],
  [2.5, 2.1, 67, 0.8],
  [4.5, 0.6, 65, 0.65],
  [5, 1.6, 64, 0.7],
  [6.5, 1.1, 60, 0.6],
  [7.5, 3, 62, 0.55],
])
/** The part between two others: small steps, held full length. */
const BETWEEN_OTHERS = tune(0.8, [
  [0, 1.6, 60, 0.6],
  [1.5, 0.6, 59, 0.55],
  [2, 2.1, 57, 0.6],
  [4, 1.1, 60, 0.65],
  [5, 1.1, 62, 0.65],
  [6, 1.1, 59, 0.6],
  [7, 2.2, 60, 0.55],
])
/** A falling song with a leap in the middle. */
const FALLING = tune(0.7, [
  [0, 1.6, 69, 0.75],
  [1.5, 0.6, 67, 0.65],
  [2, 1.6, 65, 0.7],
  [3.5, 0.6, 62, 0.6],
  [4, 2.1, 70, 0.9],
  [6, 1.1, 69, 0.75],
  [7, 1.1, 65, 0.65],
  [8, 2.4, 62, 0.6],
])
/** Down in the cellar, on the lowest string. */
const CELLAR = tune(0.78, [
  [0, 2.1, 48, 0.65],
  [2, 1.1, 51, 0.65],
  [3, 2.1, 55, 0.8],
  [5, 1.1, 53, 0.7],
  [6, 1.1, 50, 0.65],
  [7, 2.6, 48, 0.6],
])
/** An old tune with its corners left on. */
const OLD_TUNE = tune(0.34, [
  [0, 2.1, 55, 0.8],
  [2, 1.1, 57, 0.6],
  [3, 1.1, 58, 0.65],
  [4, 2.1, 62, 0.8],
  [6, 1.1, 60, 0.6],
  [7, 1.1, 58, 0.6],
  [8, 2.1, 57, 0.75],
  [10, 1.1, 53, 0.6],
  [11, 1.1, 57, 0.6],
  [12, 3.4, 55, 0.7],
  [16, 1.1, 62, 0.75],
  [17, 1.1, 63, 0.65],
  [18, 2.1, 62, 0.75],
  [20, 1.1, 58, 0.6],
  [21, 3, 55, 0.7],
])
/** Quick notes that run along under one bow. */
const RUNNING_WATER = steps(0.165, 1.15, [
  [55, 0.6],
  [58, 0.5],
  [62, 0.55],
  [65, 0.6],
  [67, 0.65],
  [65, 0.55],
  [62, 0.5],
  [58, 0.5],
  [53, 0.6],
  [57, 0.5],
  [60, 0.55],
  [64, 0.6],
  [65, 0.65],
  [64, 0.55],
  [60, 0.5],
  [57, 0.5],
  [51, 0.6],
  [55, 0.5],
  [58, 0.55],
  [62, 0.6],
  [67, 0.7],
  [65, 0.6],
  [62, 0.55],
  [58, 0.5],
  [50, 0.6],
  [54, 0.5],
  [57, 0.55],
  [60, 0.6],
  [62, 0.65],
  [60, 0.55],
  [57, 0.5],
  [54, 0.5],
  [55, 0.6],
  [58, 0.5],
  [62, 0.55],
  [67, 0.6],
])
/** A low question, asked twice near the bridge. */
const ASKED_TWICE = tune(0.7, [
  [0, 1.1, 55, 0.7],
  [1, 1.1, 58, 0.7],
  [2, 2.4, 61, 0.8],
  [5, 1.1, 55, 0.65],
  [6, 1.1, 57, 0.65],
  [7, 2.6, 60, 0.7],
])
/** Long notes with nothing between them. */
const SPLINTERS = tune(0.95, [
  [0, 2.6, 62, 0.55],
  [2.6, 2.1, 67, 0.6],
  [4.8, 2.6, 60, 0.5],
])
/** Wide steps taken slowly. */
const MIST = tune(0.8, [
  [0, 2.1, 57, 0.55],
  [2, 2.1, 64, 0.65],
  [4, 1.6, 62, 0.6],
  [5.5, 3, 55, 0.5],
])
/** Rocking in three. */
const ROCKED = tune(0.56, [
  [0, 2.1, 60, 0.55],
  [2, 1.1, 64, 0.5],
  [3, 2.1, 67, 0.65],
  [5, 1.1, 65, 0.55],
  [6, 2.1, 62, 0.6],
  [8, 1.1, 59, 0.5],
  [9, 3.2, 60, 0.5],
])
/** The same few notes, heard through a wall of wool. */
const WRAPPED = tune(0.72, [
  [0, 1.1, 55, 0.7],
  [1, 1.6, 63, 0.8],
  [2.5, 0.6, 62, 0.65],
  [3, 2.1, 60, 0.7],
  [5, 1.1, 58, 0.65],
  [6, 1.1, 56, 0.65],
  [7, 2.6, 55, 0.6],
])
/** Plucks with a step missing. */
const A_STEP_MISSING = steps(0.3, 0.8, [
  [48, 0.85],
  [0, 0],
  [55, 0.6],
  [60, 0.65],
  [0, 0],
  [58, 0.7],
  [55, 0.6],
  [0, 0],
  [51, 0.8],
  [0, 0],
  [58, 0.6],
  [63, 0.7],
  [0, 0],
  [62, 0.7],
  [58, 0.6],
  [55, 0.6],
  [53, 0.8],
  [0, 0],
  [57, 0.6],
  [60, 0.7],
  [55, 0.75],
])
/** Broken chords left to ring over one another. */
const LEFT_RINGING = tune(0.36, [
  [0, 6, 48, 0.75],
  [1, 5, 55, 0.6],
  [2, 5, 64, 0.65],
  [3, 4, 69, 0.7],
  [6, 6, 50, 0.75],
  [7, 5, 57, 0.6],
  [8, 5, 65, 0.65],
  [9, 4, 69, 0.65],
  [12, 6, 48, 0.75],
  [13, 6, 55, 0.6],
  [14, 6, 64, 0.65],
  [15, 6, 67, 0.65],
])
/** One note trembling, and its neighbour. */
const COLD_HANDS = tune(0.9, [
  [0, 2.8, 60, 0.5],
  [2.9, 1.8, 58, 0.5],
  [4.8, 2.9, 60, 0.45],
])
/** A light figure for a bow that jumps. */
const PEBBLES = steps(0.17, 0.6, [
  [55, 0.8],
  [62, 0.5],
  [67, 0.65],
  [62, 0.5],
  [58, 0.7],
  [62, 0.5],
  [67, 0.6],
  [0, 0],
  [53, 0.8],
  [60, 0.5],
  [65, 0.65],
  [60, 0.5],
  [57, 0.7],
  [60, 0.5],
  [65, 0.6],
  [0, 0],
  [51, 0.8],
  [58, 0.5],
  [63, 0.65],
  [58, 0.5],
  [67, 0.75],
  [63, 0.55],
  [58, 0.6],
  [0, 0],
  [50, 0.8],
  [57, 0.5],
  [62, 0.65],
  [66, 0.7],
  [0, 0],
  [62, 0.6],
  [55, 0.75],
])
/** The off beats, where a viola so often lives. */
const OFF_BEATS = steps(0.24, 0.7, [
  [0, 0],
  [58, 0.75],
  [0, 0],
  [58, 0.65],
  [0, 0],
  [60, 0.75],
  [58, 0.55],
  [57, 0.65],
  [0, 0],
  [57, 0.75],
  [0, 0],
  [57, 0.65],
  [0, 0],
  [58, 0.75],
  [57, 0.55],
  [54, 0.65],
  [0, 0],
  [55, 0.75],
  [0, 0],
  [55, 0.65],
  [50, 0.7],
  [54, 0.65],
  [55, 0.8],
])
/** Notes that are touched where the string divides. */
const PALE_LIGHT = tune(0.85, [
  [0, 2.6, 67, 0.55],
  [2.5, 2.1, 74, 0.6],
  [4.6, 2.9, 72, 0.5],
])
/** An open string held, and a slow tune on the one above it. */
const OPEN_BELOW = tune(0.95, [
  [0, 7.7, 48, 0.6],
  [0.6, 2.1, 55, 0.55],
  [2.6, 1.1, 58, 0.6],
  [3.6, 1.6, 57, 0.6],
  [5.1, 2.8, 55, 0.55],
])
/** Two strings that move a step at a time. */
const CLOSE_PAIR = tune(0.85, [
  [0, 1.95, 57, 0.6],
  [0, 1.95, 65, 0.65],
  [2, 1.95, 55, 0.6],
  [2, 1.95, 64, 0.65],
  [4, 1.95, 53, 0.65],
  [4, 1.95, 62, 0.65],
  [6, 2.4, 52, 0.6],
  [6, 2.4, 60, 0.6],
])
/** A speech, with the weight on its long words. */
const A_SPEECH = tune(0.68, [
  [0, 0.6, 50, 0.75],
  [0.5, 2.1, 57, 0.95],
  [2.5, 0.6, 58, 0.8],
  [3, 1.1, 57, 0.8],
  [4, 1.1, 53, 0.75],
  [5, 2.1, 62, 0.95],
  [7, 1.1, 58, 0.8],
  [8, 2.6, 57, 0.75],
])

/** The presets for Solo Viola. */
export const SOLO_VIOLA_PRESETS: readonly FactoryPreset[] = [
  {
    id: 'solo-viola-voice-in-the-middle',
    name: 'Voice in the middle',
    description:
      'A viola singing in a small room: darker than you expect and a little slow to speak, with a roll that comes late.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Slow solo',
      params: { room: 0.14, volume: -13 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: INSIDE_A_SIXTH,
  },
  {
    id: 'solo-viola-between-the-others',
    name: 'Between the others',
    description:
      'The part nobody notices until it stops. An even bow, a modest roll, and a tone that slips in between two voices.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Between two others',
      params: { room: 0.12, volume: -11 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1, air: -2 } }],
    preview: BETWEEN_OTHERS,
  },
  {
    id: 'solo-viola-late-october',
    name: 'Late October',
    description:
      'A broad, brown song with slides in it. The hand rolls slow and wide, and the bow gives every long note a middle.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Autumn song',
      params: { room: 0.16, volume: -15 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: FALLING,
  },
  {
    id: 'solo-viola-down-in-the-cellar',
    name: 'Down in the cellar',
    description:
      'The lowest string, bowed over the end of the fingerboard. Veiled and thick, with more wood in it than edge.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Veiled C string',
      params: { room: 0.16, volume: -17 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: CELLAR,
  },
  {
    id: 'solo-viola-older-than-the-house',
    name: 'Older than the house',
    description:
      'Straight notes, a gritty bow and the open strings humming along. An old tune played dry, with no roll and no polish.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Plain and old',
      params: { place: 0.42, room: 0.08, volume: -15 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1, air: -4 } }],
    preview: OLD_TUNE,
  },
  {
    id: 'solo-viola-water-under-a-bridge',
    name: 'Water under a bridge',
    description:
      'Quick notes that run on in one bow. Let your keys overlap and they pour into each other without a single new start.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Between two others',
      params: {
        attack: 0.07,
        slide: 0.08,
        speed: 0.55,
        place: 0.22,
        vibrato: 0.12,
        wood: 2,
        room: 0.14,
        volume: -13.5,
      },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.11 } }],
    preview: RUNNING_WATER,
  },
  {
    id: 'solo-viola-narrow-eyes',
    name: 'Narrow eyes',
    description:
      'The bow close to the bridge, so the note comes out tight and a little nasal. It asks a question and does not smile.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Near the bridge',
      params: { room: 0.14, volume: -12 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { low: 1, air: -5, highCut: 9000 } },
    ],
    preview: ASKED_TWICE,
  },
  {
    id: 'solo-viola-splinters-of-ice',
    name: 'Splinters of ice',
    description:
      'Right on the bridge with a light, quick bow. The note breaks into whistles over a faint low hum, kept soft on top.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Broken glass',
      params: { hand: 0.35, room: 0.24, wood: 2, volume: -5.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { presence: -2, air: -6, highCut: 7500 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: SPLINTERS,
  },
  {
    id: 'solo-viola-mist-off-the-field',
    name: 'Mist off the field',
    description:
      'A quick, light bow far up over the fingerboard. Hollow and wide awake, and each note arrives as breath before tone.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Breath on the board',
      params: { attack: 0.3, room: 0.2, volume: -19.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.13 } }],
    preview: MIST,
  },
  {
    id: 'solo-viola-rocked-to-sleep',
    name: 'Rocked to sleep',
    description:
      'A mute on the bridge and a bow that swells and sinks, three beats to the bar. Soft all the way round, and near.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Lullaby with a mute',
      params: { room: 0.16, release: 0.6, volume: -17.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: ROCKED,
  },
  {
    id: 'solo-viola-wrapped-in-wool',
    name: 'Wrapped in wool',
    description:
      'The heavy mute and a firm arm, so there is plenty of feeling and hardly any noise. Every slide is still in there.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Lullaby with a mute',
      params: {
        mute: 1,
        press: 0.66,
        attack: 0.12,
        vibrato: 0.6,
        vibratoRate: 5.2,
        slide: 0.65,
        place: 0.45,
        release: 0.4,
        room: 0.1,
        volume: -17,
      },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Soft tape warmth', params: { driveDb: 3, outputDb: -2 } },
    ],
    preview: WRAPPED,
  },
  {
    id: 'solo-viola-round-and-woody',
    name: 'Round and woody',
    description:
      'Plucked with the soft of the finger, over the fingerboard. Rounder than a violin and drier than a bass, and close by.',
    category: 'plucked',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Round under the finger',
      params: { release: 0.7, room: 0.1, volume: -17 },
    },
    effects: [{ deviceId: 'ambient-comp', preset: 'Pluck tamer', params: { ratio: 2, makeup: 2 } }],
    preview: A_STEP_MISSING,
  },
  {
    id: 'solo-viola-let-them-ring',
    name: 'Let them all ring',
    description:
      'Bright plucks nearer the bridge that are left alone to fade. Four strings overlap like a small harp with a wooden heart.',
    category: 'plucked',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Bright and picked',
      params: { place: 0.5, wood: 0, room: 0.2, volume: -13.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } }],
    preview: LEFT_RINGING,
  },
  {
    id: 'solo-viola-shivers-at-the-tip',
    name: 'Shivers at the tip',
    description:
      'A muted tremolo, small and uneven, from the last inch of the bow. It trembles under other things and never steps in front.',
    category: 'string',
    instrument: { deviceId: 'solo-viola', preset: 'Shiver', params: { room: 0.22, volume: -5 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: COLD_HANDS,
  },
  {
    id: 'solo-viola-pebbles-on-water',
    name: 'Pebbles on water',
    description:
      'A thrown bow that skips off the string and leaves each note to ring for a moment. Light, round and never twice the same.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Thrown bow',
      params: { release: 0.55, room: 0.14, volume: -13.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: PEBBLES,
  },
  {
    id: 'solo-viola-on-the-off-beat',
    name: 'On the off beat',
    description:
      'Short, dry bows on the string, made to answer a bass. A little rosin at the front and a quick stop at the end.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Dry short bows',
      params: { rosin: 0.45, place: 0.44, volume: -11 },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.08 } }],
    preview: OFF_BEATS,
  },
  {
    id: 'solo-viola-pale-light',
    name: 'Pale light',
    description:
      'A finger that only touches the string, and a clear, cool tone with no weight in it. Slow to come and slow to leave.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Pale harmonics',
      params: { place: 0.28, room: 0.26, volume: -6 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } }],
    preview: PALE_LIGHT,
  },
  {
    id: 'solo-viola-open-string-below',
    name: 'Open string below',
    description:
      'Hold the open C and move a finger on the string beside it. A slow, plain bow, and the whole body of wood humming.',
    category: 'drone',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Open drone',
      params: { attack: 0.4, rosin: 0.35, release: 1.2, room: 0.2, volume: -6.5 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Drone', params: { presence: -2 } }],
    preview: OPEN_BELOW,
  },
  {
    id: 'solo-viola-arm-in-arm',
    name: 'Arm in arm',
    description:
      'Two notes under one bow, a sixth apart, stepping down together. Warm and full, as if a second player had sat down.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Slow solo',
      params: { press: 0.58, place: 0.28, vibrato: 0.32, sympathy: 0.7, room: 0.16, volume: -11 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: CLOSE_PAIR,
  },
  {
    id: 'solo-viola-has-something-to-say',
    name: 'Something to say',
    description:
      'A heavy arm, a wide roll and the bow used to its end. It speaks low and loud, and the harder you play the more it opens.',
    category: 'string',
    instrument: {
      deviceId: 'solo-viola',
      preset: 'Slow solo',
      params: {
        press: 0.66,
        speed: 0.74,
        place: 0.48,
        vibrato: 0.64,
        slide: 0.45,
        swell: 0.65,
        touch: 0.9,
        rosin: 0.45,
        room: 0.16,
        volume: -17.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, air: -2 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: A_SPEECH,
  },
]
