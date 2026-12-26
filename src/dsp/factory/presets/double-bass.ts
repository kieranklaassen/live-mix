import { type FactoryPreset } from '../types'
import { steps, tune } from './one-player'

// One double bass. Half of its life is plucked, so more of its presets are than
// in the rest of the family, and what is bowed takes longer to speak. The keys
// overlap where the left hand goes on in one bow or lets a pluck ring into the
// next. The low end is the instrument's own: nothing here adds an octave.

/** A slow line in the low middle, with one step up at its heart. */
const LOW_AND_SLOW = tune(0.74, [
  [0, 1.6, 43, 0.65],
  [1.5, 1.1, 46, 0.65],
  [2.5, 2.1, 50, 0.85],
  [4.5, 1.1, 48, 0.7],
  [5.5, 1.1, 45, 0.65],
  [6.5, 2.9, 43, 0.6],
])
/** Four to the bar, through two chords and back. */
const FOUR_TO_THE_BAR = steps(0.4, 0.95, [
  [43, 0.85],
  [47, 0.65],
  [50, 0.7],
  [52, 0.65],
  [53, 0.85],
  [50, 0.65],
  [47, 0.7],
  [43, 0.65],
  [36, 0.85],
  [40, 0.65],
  [43, 0.7],
  [45, 0.65],
  [46, 0.85],
  [45, 0.65],
  [43, 0.7],
  [42, 0.65],
  [43, 0.9],
])
/** Two notes and a rest, and a third that rings. */
const LATE_NIGHT = tune(0.5, [
  [0, 3, 38, 0.8],
  [3, 1.2, 45, 0.6],
  [4, 3.4, 48, 0.7],
  [8, 3, 43, 0.8],
  [11, 1.2, 50, 0.6],
  [12, 3.4, 47, 0.7],
])
/** Quick plucks with a skip in them. */
const ROOF_AND_ROAD = tune(0.2, [
  [0, 1.6, 40, 0.95],
  [2, 0.7, 40, 0.6],
  [3, 1.6, 47, 0.85],
  [6, 0.7, 45, 0.65],
  [7, 0.7, 47, 0.7],
  [8, 1.6, 40, 0.95],
  [10, 0.7, 40, 0.6],
  [11, 1.6, 47, 0.85],
  [14, 0.7, 50, 0.7],
  [15, 0.7, 47, 0.65],
  [16, 1.6, 45, 0.95],
  [18, 0.7, 45, 0.6],
  [19, 1.6, 52, 0.85],
  [22, 0.7, 50, 0.65],
  [23, 0.7, 52, 0.7],
  [24, 1.6, 40, 0.95],
  [26, 0.7, 43, 0.65],
  [27, 0.7, 45, 0.7],
  [28, 0.7, 47, 0.75],
  [30, 4, 40, 0.95],
])
/** Whole notes, each the floor for something else. */
const THE_FLOOR = tune(0.98, [
  [0, 2.05, 36, 0.65],
  [2, 2.05, 33, 0.65],
  [4, 2.05, 29, 0.7],
  [6, 1.8, 31, 0.65],
])
/** The lowest string for as long as the bow lasts. */
const BOTTOM = tune(1, [[0, 7.4, 28, 0.65]])
/** A song far up the neck, where a bass turns into a voice. */
const UP_THE_NECK = tune(0.68, [
  [0, 1.6, 57, 0.65],
  [1.5, 0.6, 59, 0.6],
  [2, 2.1, 60, 0.8],
  [4, 1.1, 64, 0.9],
  [5, 1.1, 62, 0.75],
  [6, 1.6, 59, 0.7],
  [7.5, 2.8, 57, 0.6],
])
/** The bottom line of a slow piece for a few players. */
const UNDER_A_FEW = tune(0.6, [
  [0, 1.1, 38, 0.7],
  [1, 1.1, 42, 0.65],
  [2, 1.1, 45, 0.7],
  [3, 2.1, 43, 0.75],
  [5, 1.1, 40, 0.65],
  [6, 1.1, 45, 0.7],
  [7, 1.1, 33, 0.7],
  [8, 3, 38, 0.7],
])
/** Low joined notes that move quicker than you would think. */
const LONG_STAIRS = steps(0.21, 1.15, [
  [31, 0.65],
  [34, 0.55],
  [38, 0.6],
  [41, 0.6],
  [43, 0.7],
  [41, 0.6],
  [38, 0.55],
  [34, 0.55],
  [36, 0.65],
  [39, 0.55],
  [43, 0.6],
  [46, 0.65],
  [48, 0.7],
  [46, 0.6],
  [43, 0.55],
  [39, 0.55],
  [38, 0.65],
  [41, 0.55],
  [45, 0.6],
  [48, 0.65],
  [50, 0.75],
  [48, 0.6],
  [45, 0.6],
  [42, 0.55],
  [43, 0.65],
  [38, 0.55],
  [34, 0.55],
  [31, 0.65],
])
/** Two heavy notes dragged across the floor. */
const DRAGGED = tune(0.9, [
  [0, 1.7, 33, 0.8],
  [2, 1.7, 34, 0.85],
  [4, 1.1, 31, 0.8],
  [5, 2.6, 33, 0.75],
])
/** Long notes at the bridge. */
const COLD_IRON = tune(1, [
  [0, 2.7, 38, 0.55],
  [2.7, 2.1, 45, 0.6],
  [4.9, 2.5, 41, 0.5],
])
/** Wide steps in a fog. */
const HARBOUR = tune(0.86, [
  [0, 2.6, 36, 0.6],
  [2.5, 2.1, 43, 0.65],
  [4.6, 1.6, 41, 0.6],
  [6.2, 2.3, 36, 0.5],
])
/** A cradle for something large. */
const LARGE_CRADLE = tune(0.6, [
  [0, 2.1, 41, 0.6],
  [2, 1.1, 45, 0.55],
  [3, 2.1, 48, 0.7],
  [5, 1.1, 46, 0.55],
  [6, 2.1, 43, 0.6],
  [8, 1.1, 40, 0.55],
  [9, 2.8, 41, 0.55],
])
/** Two notes that rumble, one above the other. */
const FAR_THUNDER = tune(0.9, [
  [0, 2.6, 28, 0.6],
  [2.7, 2.1, 31, 0.7],
  [4.9, 2.6, 29, 0.6],
])
/** A small figure for a big bow. */
const BIG_AND_LIGHT = steps(0.21, 0.6, [
  [38, 0.85],
  [45, 0.55],
  [50, 0.65],
  [45, 0.55],
  [54, 0.75],
  [50, 0.55],
  [45, 0.6],
  [0, 0],
  [43, 0.85],
  [50, 0.55],
  [55, 0.65],
  [50, 0.55],
  [47, 0.75],
  [50, 0.55],
  [43, 0.6],
  [0, 0],
  [33, 0.85],
  [45, 0.55],
  [49, 0.65],
  [45, 0.55],
  [52, 0.75],
  [49, 0.55],
  [45, 0.6],
  [0, 0],
  [38, 0.85],
  [42, 0.6],
  [45, 0.65],
  [50, 0.75],
])
/** Left, right, left, right. */
const BOOTS = steps(0.32, 0.6, [
  [36, 0.9],
  [43, 0.6],
  [36, 0.8],
  [43, 0.6],
  [39, 0.9],
  [43, 0.6],
  [38, 0.8],
  [35, 0.65],
  [36, 0.9],
  [43, 0.6],
  [41, 0.8],
  [38, 0.65],
  [43, 0.9],
  [31, 0.75],
  [36, 0.95],
])
/** Touched, not pressed: notes that hang above the instrument. */
const LAMPS = tune(0.9, [
  [0, 2.6, 52, 0.6],
  [2.6, 2.1, 57, 0.65],
  [4.8, 2.6, 50, 0.55],
])
/** Two strings at once, slow as a door. */
const SLOW_DOOR = tune(1, [
  [0, 2.6, 38, 0.6],
  [0, 2.6, 45, 0.6],
  [2.7, 2, 36, 0.6],
  [2.7, 2, 43, 0.6],
  [4.8, 2.7, 33, 0.6],
  [4.8, 2.7, 40, 0.55],
])
/** A solo that has waited all evening. */
const ITS_TURN = tune(0.64, [
  [0, 0.6, 38, 0.8],
  [0.5, 2.1, 50, 0.95],
  [2.5, 0.6, 48, 0.75],
  [3, 1.1, 46, 0.8],
  [4, 1.1, 45, 0.75],
  [5, 2.1, 53, 0.95],
  [7, 1.1, 50, 0.8],
  [8, 2.8, 45, 0.75],
])
/** Soft plucks that slide into each other. */
const SLIDING_HOME = tune(0.56, [
  [0, 2.6, 45, 0.75],
  [2.4, 2.4, 48, 0.65],
  [5, 1.4, 52, 0.75],
  [6.2, 2.4, 50, 0.65],
  [9, 3.6, 45, 0.7],
])

/** The presets for Double Bass. */
export const DOUBLE_BASS_PRESETS: readonly FactoryPreset[] = [
  {
    id: 'double-bass-slow-to-speak',
    name: 'Slow to speak',
    description:
      'A bowed bass alone in a small room. Each note takes a moment to wake, then swells, and the big hand begins to roll.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Slow solo',
      params: { room: 0.14, volume: -18 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: LOW_AND_SLOW,
  },
  {
    id: 'double-bass-four-to-the-bar',
    name: 'Four to the bar',
    description:
      'Plucked with the side of the finger, one note leaning into the next. It walks, it is close, and it stays out of the way.',
    category: 'bass',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Walking pluck',
      params: { room: 0.08, volume: -20.5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, body: 1 } },
      { deviceId: 'ambient-comp', preset: 'Pluck tamer', params: { ratio: 2, makeup: 2 } },
    ],
    preview: FOUR_TO_THE_BAR,
  },
  {
    id: 'double-bass-last-table-by-door',
    name: 'Last table by the door',
    description:
      'Long, soft plucks over the fingerboard that bloom and hang in the air. The finger rolls as they fade, late at night.',
    category: 'bass',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Let it ring warm',
      params: { release: 2.5, room: 0.18, volume: -19 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } }],
    preview: LATE_NIGHT,
  },
  {
    id: 'double-bass-roof-and-road',
    name: 'Roof and road',
    description:
      'Hard plucks near the bridge with wood and finger in the front of each one. Short, dry and quick on its feet.',
    category: 'bass',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Snap near the end',
      params: { place: 0.75, wood: 0, room: 0.06, volume: -23.5 },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue', params: { driveDb: 3 } },
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1.5, air: -3 } },
    ],
    preview: ROOF_AND_ROAD,
  },
  {
    id: 'double-bass-slides-home',
    name: 'Slides all the way home',
    description:
      'Warm plucks where the finger stays down and slides to the next note. A lazy tune, half sung, with the wood behind it.',
    category: 'plucked',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Let it ring warm',
      params: {
        slide: 0.85,
        place: 0.3,
        wood: 1,
        attack: 0.08,
        release: 1.4,
        vibrato: 0.65,
        room: 0.1,
        volume: -12,
      },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.09 } }],
    preview: SLIDING_HOME,
  },
  {
    id: 'double-bass-floor-of-the-house',
    name: 'Floor of the house',
    description:
      'Plain bowed notes that carry whatever stands on them. No show and hardly any roll, only a wide, even, wooden low end.',
    category: 'bass',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Foundation',
      params: { room: 0.14, volume: -12.5 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1 } }],
    preview: THE_FLOOR,
  },
  {
    id: 'double-bass-bottom-of-the-lake',
    name: 'Bottom of the lake',
    description:
      'The lowest string, open, bowed very slowly for as long as you hold it. The other strings and the wood ring with it.',
    category: 'drone',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Ground under it all',
      params: { attack: 0.7, release: 1.2, room: 0.22, volume: -11 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Drone', params: { presence: -2 } }],
    preview: BOTTOM,
  },
  {
    id: 'double-bass-far-up-the-neck',
    name: 'Far up the neck',
    description:
      'A song on the top string, up where the bass becomes a voice. A little hoarse, very warm, and full of slides.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'High solo song',
      params: { room: 0.16, volume: -21 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { air: -2 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: UP_THE_NECK,
  },
  {
    id: 'double-bass-under-a-few-players',
    name: 'Under a few players',
    description:
      'A clear, light bow for the bottom line of a small group. It speaks sooner than its size and leaves the middle free.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Chamber bass',
      params: { attack: 0.1, room: 0.12, volume: -15 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.09 } }],
    preview: UNDER_A_FEW,
  },
  {
    id: 'double-bass-long-dark-stairs',
    name: 'Long dark stairs',
    description:
      'Low notes joined under one bow and moving fast. Keys that overlap run together, so it climbs without a single new start.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Foundation',
      params: {
        leftHand: 0,
        attack: 0.08,
        slide: 0.06,
        speed: 0.56,
        wood: 2,
        place: 0.42,
        room: 0.12,
        volume: -12.5,
      },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.09 } }],
    preview: LONG_STAIRS,
  },
  {
    id: 'double-bass-dragging-a-chest',
    name: 'Dragging a chest',
    description:
      'A slow bow with far too much weight on it. The string creaks and tears before it sings, down low, dry and very near.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Gravel',
      params: { rosin: 0.8, press: 0.8, place: 0.5, room: 0.06, volume: -15 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { presence: -2, highCut: 6000 } }],
    preview: DRAGGED,
  },
  {
    id: 'double-bass-cold-iron-gate',
    name: 'Cold iron gate',
    description:
      'The bow on the bridge of a very large instrument: metal and whistles above, a dim low note below, with a soft top.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Iron at the bridge',
      params: { hand: 0.35, room: 0.24, wood: 2, volume: -14 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { presence: -2, air: -5, highCut: 7000 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: COLD_IRON,
  },
  {
    id: 'double-bass-harbour-in-fog',
    name: 'Harbour in the fog',
    description:
      'A light, fast bow far from the bridge. Wide, hollow and slow to arrive, like something large that passes without a light.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Fog over the board',
      params: { attack: 0.35, room: 0.22, volume: -14.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.13 } }],
    preview: HARBOUR,
  },
  {
    id: 'double-bass-cradle-for-a-bear',
    name: 'Cradle for a bear',
    description:
      'A mute on the bridge and a slow, swelling bow, rocking in three. Enormous and gentle, with every edge taken off.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Muted night',
      params: { attack: 0.24, release: 0.7, room: 0.16, volume: -14 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: LARGE_CRADLE,
  },
  {
    id: 'double-bass-thunder-two-hills-off',
    name: 'Thunder two hills off',
    description:
      'A quiet, uneven tremolo on the lowest string, muted and dark. You feel it before you hear it, and it stays far away.',
    category: 'texture',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Thunder tremolo',
      params: { press: 0.46, place: 0.34, mute: 0.4, wood: 2, room: 0.24 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } }],
    preview: FAR_THUNDER,
  },
  {
    id: 'double-bass-big-and-light',
    name: 'Big and light-footed',
    description:
      'The bow is dropped on the string and jumps away. Round, short notes with a thump of wood, each one its own size.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Thrown bow',
      params: { release: 0.6, room: 0.14, volume: -13.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.09 } }],
    preview: BIG_AND_LIGHT,
  },
  {
    id: 'double-bass-boots-in-the-yard',
    name: 'Boots in the yard',
    description:
      'Short, firm bows that stay on the string and stop dead. Rosin at the front of each step and hardly any room behind it.',
    category: 'bass',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Short march',
      params: { room: 0.08, volume: -18 },
    },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue', params: { driveDb: 3 } },
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, air: -4 } },
    ],
    preview: BOOTS,
  },
  {
    id: 'double-bass-lamps-over-water',
    name: 'Lamps over water',
    description:
      'The finger only touches the string, and a clear tone hangs high above the big body. Slow, still and a little lonely.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Far harmonics',
      params: { place: 0.3, room: 0.26, volume: -9 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } }],
    preview: LAMPS,
  },
  {
    id: 'double-bass-a-heavy-door',
    name: 'A heavy door',
    description:
      'Two low strings under one bow, in bare fifths. They beat against each other slowly and lean on the wood until it hums.',
    category: 'drone',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Slow solo',
      params: {
        press: 0.6,
        vibrato: 0.08,
        swell: 0.2,
        sympathy: 0.8,
        place: 0.34,
        attack: 0.24,
        room: 0.16,
        volume: -12.5,
      },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { body: -1 } }],
    preview: SLOW_DOOR,
  },
  {
    id: 'double-bass-finally-its-turn',
    name: 'Finally its turn',
    description:
      'The whole bow and the whole arm. A big, dark solo with a wide roll that opens the harder you play it, and never barks.',
    category: 'string',
    instrument: {
      deviceId: 'double-bass',
      preset: 'Slow solo',
      params: {
        press: 0.66,
        speed: 0.74,
        place: 0.5,
        vibrato: 0.62,
        slide: 0.5,
        swell: 0.65,
        touch: 0.9,
        rosin: 0.45,
        room: 0.16,
        volume: -19.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, air: -2 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.11 } },
    ],
    preview: ITS_TURN,
  },
]
