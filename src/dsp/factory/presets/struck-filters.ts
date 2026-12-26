import { type FactoryPreset, type Phrase } from '../types'

// Struck Filters is a drum on every key, so a preset here says first who
// strikes: a hand, and then its phrase is a drummer's, or the row, and then
// the hand only holds the drums it is to play. Rooms are small and thin: these
// are close, dry, low drums, and a long tail would lie on their notes.

type Hit = readonly [beat: number, note: number, gain: number]
/** Strokes of a hand, at so many seconds a beat. */
const strokes = /* @__NO_SIDE_EFFECTS__ */ (
  beatSec: number,
  holdSec: number,
  hits: readonly Hit[],
): Phrase => ({
  notes: hits.map(([beat, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: holdSec,
    note,
    gain,
  })),
})
/** Keys held for a row to strike. */
const held = /* @__NO_SIDE_EFFECTS__ */ (...keys: readonly number[]): Phrase => ({
  notes: keys.map((note, i) => ({ atSec: 0, durSec: 6.6, note, gain: i === 0 ? 0.85 : 0.75 })),
})

/** A foot on one low drum, with a second one that answers. */
const FOOT = strokes(0.52, 0.3, [
  [0, 41, 0.95],
  [2, 41, 0.85],
  [3.5, 41, 0.5],
  [4, 41, 0.95],
  [6, 46, 0.8],
  [7.5, 41, 0.45],
  [8, 41, 0.95],
  [10, 41, 0.85],
  [11, 46, 0.7],
])
/** Five drums from high to low, as sticks go round them. */
const ROUND = strokes(0.3, 0.4, [
  [0, 69, 0.8],
  [1, 69, 0.45],
  [2, 65, 0.75],
  [3, 62, 0.7],
  [4, 57, 0.8],
  [6, 53, 0.95],
  [9, 57, 0.5],
  [10, 62, 0.65],
  [12, 65, 0.8],
  [13, 62, 0.5],
  [14, 57, 0.75],
  [15, 53, 0.6],
  [16, 50, 0.95],
])
/** Two pieces of wood that share one bar. */
const WOOD = strokes(0.24, 0.12, [
  [0, 60, 0.9],
  [3, 60, 0.7],
  [6, 60, 0.85],
  [10, 67, 0.75],
  [12, 60, 0.9],
  [15, 67, 0.5],
  [16, 60, 0.9],
  [19, 60, 0.7],
  [22, 60, 0.85],
  [24, 67, 0.6],
])
/** Two hands on three skins, open strokes and dead ones between. */
const HANDS = strokes(0.19, 0.16, [
  [0, 55, 0.9],
  [2, 60, 0.4],
  [3, 60, 0.7],
  [4, 65, 0.85],
  [6, 60, 0.35],
  [7, 55, 0.6],
  [8, 55, 0.85],
  [10, 65, 0.5],
  [11, 65, 0.8],
  [12, 60, 0.7],
  [14, 60, 0.35],
  [15, 65, 0.6],
  [16, 55, 0.95],
  [18, 60, 0.4],
  [19, 60, 0.75],
  [20, 65, 0.9],
  [22, 55, 0.5],
  [24, 55, 0.95],
])
/** Drops far enough apart to ring. */
const DROPS = strokes(0.42, 0.5, [
  [0, 62, 0.8],
  [2.5, 69, 0.6],
  [4, 77, 0.7],
  [7, 72, 0.5],
  [8, 65, 0.8],
  [10.5, 74, 0.6],
  [12, 69, 0.7],
])

export const STRUCK_FILTERS_PRESETS: readonly FactoryPreset[] = [
  // Weight on the floor.
  {
    id: 'struck-filters-one-foot-low-floor',
    name: 'One foot, low floor',
    category: 'drum',
    description:
      'A dry bass drum that falls two octaves on its note in a moment, thick in the lows and gone before the next.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Weight on the floor',
      params: { volume: -5 },
    },
    effects: [{ deviceId: 'analog-drive', preset: 'Low warmth' }],
    preview: FOOT,
  },
  {
    id: 'struck-filters-velvet-thud',
    name: 'Velvet thud',
    category: 'drum',
    description:
      'A great soft drum struck with felt: no click at all, a slow low swell and a long dark ring in a small room.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Weight on the floor',
      params: {
        hit: 0,
        noise: 0.02,
        bend: 7,
        bendTime: 0.22,
        ring: 3.4,
        grit: 0.05,
        tune: -14,
        volume: -5,
      },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.14 } }],
    preview: FOOT,
  },
  // Soft tom row.
  {
    id: 'struck-filters-barrels-down-the-stairs',
    name: 'Barrels down the stairs',
    category: 'drum',
    description:
      'Round, tuned drums that sigh down to their notes and stand wide from side to side, in a wooden room.',
    instrument: { deviceId: 'struck-filters', preset: 'Three barrels', params: { volume: -3.9 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.16 } }],
    preview: ROUND,
  },
  {
    id: 'struck-filters-felt-on-five-skins',
    name: 'Felt on five skins',
    category: 'drum',
    description:
      'Small skins under brushes of felt, with more breath than ring, laid on a quarter inch of warm tape.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Brushed skin',
      params: {
        tune: -5,
        ring: 0.9,
        noise: 0.45,
        noiseTime: 0.25,
        tap: 0.3,
        bend: 3,
        volume: -2.2,
      },
    },
    effects: [{ deviceId: 'tape', preset: 'Quarter inch' }],
    preview: ROUND,
  },
  // Wooden clave.
  {
    id: 'struck-filters-two-sticks-at-noon',
    name: 'Two sticks at noon',
    category: 'drum',
    description:
      'Hard dry wood on wood, a short clear note with a second one inside it, in a tight bright chamber.',
    instrument: { deviceId: 'struck-filters', preset: 'Wooden clave', params: { volume: 4 } },
    effects: [
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.16 } },
      { deviceId: 'ambient-limiter', preset: 'Wall only', params: { ceiling: -10, gain: 2.5 } },
    ],
    preview: WOOD,
  },
  {
    id: 'struck-filters-log-that-talks-back',
    name: 'Log that talks back',
    category: 'drum',
    description:
      'A larger, lower block of wood struck with a soft stick, and one clean echo that answers from the side.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Wooden clave',
      params: {
        tune: 7,
        ring: 0.7,
        hit: 0.35,
        second: 15.3,
        secondLevel: 0.4,
        shake: 0.3,
        tap: 0.1,
        volume: 4,
      },
    },
    effects: [
      {
        deviceId: 'analog-delay',
        preset: 'Clean echo',
        params: { time: 360, feedback: 0.12, mix: 0.24 },
      },
    ],
    preview: WOOD,
  },
  // Conga hands.
  {
    id: 'struck-filters-palms-and-fingertips',
    name: 'Palms and fingertips',
    category: 'drum',
    description:
      'Bare hands on three tuned skins that stop them as they lift, slaps and open notes close to the ear.',
    instrument: { deviceId: 'struck-filters', preset: 'Hands on skin', params: { volume: -1.4 } },
    effects: [{ deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.12 } }],
    preview: HANDS,
  },
  {
    id: 'struck-filters-hands-in-the-yard',
    name: 'Hands in the yard',
    category: 'drum',
    description:
      'Bigger, looser drums played with flat hands, their notes left to ring, heard between two walls outdoors.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Hands on skin',
      params: {
        tune: -8,
        ring: 2.4,
        noise: 0.35,
        bend: 9,
        bendTime: 0.1,
        choke: 0.2,
        second: 8.1,
        tap: 0.08,
        volume: -3.4,
      },
    },
    effects: [
      { deviceId: 'analog-drive', preset: 'First hint' },
      { deviceId: 'expanse', preset: 'Small box', params: { mix: 0.16 } },
    ],
    preview: HANDS,
  },
  // Metal drop.
  {
    id: 'struck-filters-coins-in-a-pool',
    name: 'Coins in a pool',
    category: 'bell',
    description:
      'Small bright pieces of metal that clang, calm down and ring clear, each rising a little as it sinks.',
    instrument: { deviceId: 'struck-filters', preset: 'Metal drops', params: { volume: 1.9 } },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Bright air', params: { mix: 0.16 } }],
    preview: DROPS,
  },
  {
    id: 'struck-filters-rain-on-thin-tin',
    name: 'Rain on thin tin',
    category: 'drum',
    description:
      'A row that throws short metal ticks over the keys you hold, never two on one place, wide and small.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Metal drops',
      params: {
        play: 4,
        row: 6,
        rate: 116,
        chance: 0.7,
        ring: 1.6,
        bend: 2,
        bendTime: 0.02,
        spread: 1,
        drift: 0.7,
        volume: 3,
      },
    },
    effects: [
      { deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.14 } },
      { deviceId: 'ambient-limiter', preset: 'Wall only', params: { ceiling: -10, gain: 3.5 } },
    ],
    preview: held(57, 62, 65, 69),
  },
  // Dripping cave.
  {
    id: 'struck-filters-cave-with-one-lamp',
    name: 'Cave with one lamp',
    category: 'texture',
    description:
      'Drops that leap up to their notes, slow and never quite when you wait for them, in a dark cave.',
    instrument: { deviceId: 'struck-filters', preset: 'Dripping cave', params: { volume: 1 } },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Dark cave', params: { mix: 0.24 } }],
    preview: held(50, 57, 64, 69),
  },
  {
    id: 'struck-filters-first-day-of-thaw',
    name: 'First day of thaw',
    category: 'texture',
    description:
      'Fat low drops from every side, a few a second, with fading echoes under them, as when snow leaves a roof.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Dripping cave',
      params: {
        tune: 5,
        row: 6,
        rate: 74,
        chance: 0.6,
        bend: -24,
        bendTime: 0.05,
        ring: 3,
        hit: 0.15,
        secondLevel: 0.15,
      },
    },
    effects: [{ deviceId: 'tape-echo', preset: 'Thin and fading', params: { mix: 0.22 } }],
    preview: held(50, 57, 62, 65, 72),
  },
  // Bass line of drums.
  {
    id: 'struck-filters-drums-that-walk',
    name: 'Drums that walk',
    category: 'bass',
    description:
      'Hold a chord and low, thick drums climb it one after the other, stopped short, a bass line with a skin.',
    instrument: { deviceId: 'struck-filters', preset: 'Walking drums' },
    effects: [{ deviceId: 'analog-drive', preset: 'Iron lows' }],
    preview: held(38, 45, 48),
  },
  {
    id: 'struck-filters-three-against-the-floor',
    name: 'Three against the floor',
    category: 'bass',
    description:
      'Round sub notes in threes from the drums you hold, soft at the front, their pitch dipping as they land.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Walking drums',
      params: {
        play: 2,
        row: 4,
        rate: 112,
        hit: 0.1,
        grit: 0.15,
        ring: 5,
        bend: 4,
        bendTime: 0.09,
        second: 12,
        secondLevel: 0.2,
        choke: 0.5,
        volume: -2,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Warm thump' },
      { deviceId: 'fdn-reverb', preset: 'Short ambience', params: { mix: 0.1 } },
    ],
    preview: held(38, 50, 57),
  },
  // Hats from noise.
  {
    id: 'struck-filters-breath-off-the-beat',
    name: 'Breath off the beat',
    category: 'drum',
    description:
      'Nothing but breath through small filters, a running row of hats with a lilt and a pitch you choose.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Breath off the beat',
      params: { volume: 1.7 },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.1 } }],
    preview: held(60, 67),
  },
  {
    id: 'struck-filters-lazy-gourd',
    name: 'Gourd, lazy wrist',
    category: 'drum',
    description:
      'Short dry puffs with a hollow note behind them, shaken in threes, a shaker with something in its hand.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Breath off the beat',
      params: {
        tune: 14,
        row: 3,
        rate: 108,
        tap: 0.5,
        noiseTime: 0.1,
        noise: 0.95,
        hit: 0.1,
        swing: 0.6,
        ring: 0.5,
        shake: 0.2,
        volume: 0,
      },
    },
    effects: [
      { deviceId: 'patina', preset: 'New tape' },
      { deviceId: 'ambient-limiter', preset: 'Wall only', params: { ceiling: -9.4, gain: 6 } },
    ],
    preview: held(60, 64),
  },
  // Broken machine.
  {
    id: 'struck-filters-loose-belt',
    name: 'Loose belt, lost screw',
    category: 'drum',
    description:
      'A kit that stumbles and clatters, its drums tearing at the edge, on tape with its needles to the right.',
    instrument: { deviceId: 'struck-filters', preset: 'Broken machine' },
    effects: [{ deviceId: 'tape', preset: 'Hot glue' }],
    preview: held(45, 52, 57, 62, 67),
  },
  {
    id: 'struck-filters-motor-with-a-limp',
    name: 'Motor with a limp',
    category: 'drum',
    description:
      'A small tired engine that drops a stroke now and then, all knock and dull metal, through an old kitchen radio.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Broken machine',
      params: {
        row: 6,
        rate: 84,
        chance: 0.75,
        tune: -12,
        ring: 0.35,
        bend: 12,
        shake: 0.6,
        grit: 0.45,
        noise: 0.2,
        swing: 0.8,
        second: 4.4,
        volume: 4,
      },
    },
    effects: [
      { deviceId: 'patina', preset: 'Kitchen radio', params: { mix: 0.7 } },
      { deviceId: 'ambient-limiter', preset: 'Wall only', params: { ceiling: -10, gain: 7 } },
    ],
    preview: held(45, 52, 57, 62, 67),
  },
  // Heartbeat.
  {
    id: 'struck-filters-pulse-under-a-coat',
    name: 'Pulse under a coat',
    category: 'drum',
    description:
      'Two soft low strokes and a wait, one a second, felt more than heard: a heart through winter wool.',
    instrument: { deviceId: 'struck-filters', preset: 'Heartbeat', params: { volume: -3 } },
    effects: [{ deviceId: 'ambient-eq', preset: 'Muffled' }],
    preview: held(50),
  },
  {
    id: 'struck-filters-second-heart',
    name: 'Second heart',
    category: 'drum',
    description:
      'A quicker, smaller heart on two drums a fifth apart, with a little breath in each beat, in a dark small room.',
    instrument: {
      deviceId: 'struck-filters',
      preset: 'Heartbeat',
      params: {
        tune: -12,
        rate: 92,
        noise: 0.3,
        noiseTime: 0.12,
        ring: 1.1,
        bend: 5,
        secondLevel: 0.4,
        shake: 0.2,
        spread: 0.4,
        volume: -4,
      },
    },
    effects: [{ deviceId: 'expanse', preset: 'Small dark room', params: { mix: 0.18 } }],
    preview: held(45, 52),
  },
]
