import { type FactoryPreset, type Phrase } from '../types'

// Two Gates is struck and goes out by itself, so a phrase here is a hand that
// taps, two hands that answer each other, or keys that are held for the pulse
// and the row to strike. Its gates close on the lows last: rooms are small and
// dark, and none is longer than the gate it follows.

type Hit = readonly [beat: number, note: number, gain: number, beats?: number]
/** Notes at so many seconds a beat, each held for as many beats as it says, or half of one. */
const played = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, hits: readonly Hit[]): Phrase => ({
  notes: hits.map(([beat, note, gain, beats = 0.5]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})
/** Keys held for the pulse or the row to strike. */
const held = /* @__NO_SIDE_EFFECTS__ */ (...keys: readonly number[]): Phrase => ({
  notes: keys.map((note, i) => ({ atSec: 0, durSec: 6.4, note, gain: i === 0 ? 0.85 : 0.75 })),
})

/** One low key, held and let go in time to hear it close. */
const LONG_LOW = played(1, [[0, 38, 0.85, 4.8]])

/** A tune that turns back on itself, with its low note under it. */
const WOOD = played(0.3, [
  [0, 50, 0.9],
  [1, 57, 0.6],
  [2, 62, 0.75],
  [3, 60, 0.5],
  [4, 65, 0.85],
  [5.5, 64, 0.55],
  [6, 62, 0.7],
  [8, 48, 0.9],
  [9, 55, 0.55],
  [10, 64, 0.8],
  [11, 60, 0.5],
  [12, 57, 0.7],
  [14, 55, 0.5],
  [15, 53, 0.6],
  [16, 50, 0.9],
])
/** Two lines, the upper in twos over the lower, that meet on the octave. */
const TWO_LINES = played(0.44, [
  [0, 50, 0.7, 1.8],
  [0, 57, 0.8, 0.9],
  [1, 59, 0.55, 0.9],
  [2, 53, 0.65, 1.8],
  [2, 57, 0.7, 0.9],
  [3, 62, 0.65, 0.9],
  [4, 52, 0.65, 1.8],
  [4, 60, 0.75, 0.9],
  [5, 59, 0.55, 0.9],
  [6, 50, 0.7, 1.8],
  [6, 62, 0.75, 0.9],
  [7, 65, 0.7, 0.9],
  [8, 55, 0.7, 1.8],
  [8, 64, 0.85, 0.9],
  [9, 62, 0.6, 0.9],
  [10, 53, 0.65, 1.8],
  [10, 57, 0.7, 0.9],
  [11, 62, 0.6, 0.9],
  [12, 52, 0.6, 1.8],
  [12, 60, 0.65, 1.8],
  [14, 50, 0.7, 2],
  [14, 62, 0.7, 2],
])
/** A call for a horn, and its answer a step lower. */
const CALL = played(0.5, [
  [0, 50, 0.7, 1.4],
  [1.5, 57, 0.8, 0.45],
  [2, 62, 0.95, 2.6],
  [5, 60, 0.6, 0.45],
  [5.5, 57, 0.6, 0.45],
  [6, 59, 0.8, 1.9],
  [8, 55, 0.6, 0.9],
  [9, 50, 0.75, 3],
])
/** Struck far enough apart to be heard out. */
const BELLS = played(0.55, [
  [0, 62, 0.8],
  [2, 69, 0.55],
  [3, 65, 0.65],
  [5, 72, 0.6],
  [6, 57, 0.8],
  [8, 64, 0.6],
  [9.5, 69, 0.5],
])
/** Drops that fall when they are ready. */
const DROPS = played(0.4, [
  [0, 62, 0.8],
  [2.5, 74, 0.6],
  [3.1, 69, 0.4],
  [5, 57, 0.8],
  [7.4, 77, 0.55],
  [8, 65, 0.7],
  [10.7, 72, 0.6],
  [11.2, 64, 0.45],
  [13, 60, 0.8],
])

const on = /* @__NO_SIDE_EFFECTS__ */ (
  preset: string,
  params: Readonly<Record<string, number>> = {},
): FactoryPreset['instrument'] => ({ deviceId: 'two-gates', preset, params })

export const TWO_GATES_PRESETS: readonly FactoryPreset[] = [
  // Wooden pluck.
  {
    id: 'two-gates-box-of-walnut',
    name: 'Box of walnut',
    category: 'plucked',
    description:
      'Dry taps on small tuned wood that go dark before they go quiet, close to the ear in a tight room.',
    instrument: on('Wooden pluck'),
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.14 } }],
    preview: WOOD,
  },
  {
    id: 'two-gates-cork-and-gut',
    name: 'Cork and gut',
    category: 'plucked',
    description:
      'A rounder, longer pluck with an octave under each note, its brightness gone in a blink, on warm tape.',
    instrument: on('Wooden pluck', {
      fold: 0.24,
      foldMotion: 0.42,
      tune2: -12,
      level2: 0.5,
      bend: 0.12,
      memory: 0.6,
      hold: 0.012,
      decay: 0.8,
      volume: -11.5,
    }),
    effects: [
      { deviceId: 'tape', preset: 'Quarter inch' },
      { deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.13 } },
    ],
    preview: WOOD,
  },
  // Two-voice counterpoint.
  {
    id: 'two-gates-two-at-one-table',
    name: 'Two at one table',
    category: 'keys',
    description:
      'Two hollow voices, one for each key, whose lows ring on when their light is out. Made for two lines.',
    instrument: on('Two players', { volume: -15 }),
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.18 } }],
    preview: TWO_LINES,
  },
  {
    id: 'two-gates-left-hand-right-hand',
    name: 'Left hand, right hand',
    category: 'keys',
    description:
      'Two folded voices that speak brightly and close like wood, each key its own, with a faint slow chorus.',
    instrument: on('Two players', {
      wave: 0,
      shape: 0.2,
      fold: 0.3,
      foldMotion: 0.3,
      gate: 2,
      memory: 0.8,
      hold: 0.02,
      decay: 1.4,
      volume: -11.8,
    }),
    effects: [
      { deviceId: 'chorus', preset: 'Faint air' },
      { deviceId: 'fdn-reverb', preset: 'Short ambience', params: { mix: 0.14 } },
    ],
    preview: TWO_LINES,
  },
  // Folded brass.
  {
    id: 'two-gates-horn-of-folded-tin',
    name: 'Horn of folded tin',
    category: 'wind',
    description:
      'A sine folded over itself until it blares, leant on while the key is held, with a hall far behind it.',
    instrument: on('Folded brass', { volume: -16.8 }),
    effects: [{ deviceId: 'hall-reverb', preset: 'Dark hall', params: { mix: 0.18 } }],
    preview: CALL,
  },
  {
    id: 'two-gates-mute-in-the-bell',
    name: 'Mute in the bell',
    category: 'wind',
    description:
      'A soft, covered horn that opens late in the note and slides a little on its way, on a worn tape.',
    instrument: on('Folded brass', {
      fold: 0.4,
      foldMotion: 0.12,
      second: 0,
      tune2: 0.08,
      level2: 0.5,
      attack: 0.16,
      decay: 0.5,
      glide: 0.09,
      drift: 0.3,
      gate: 1,
      volume: -17,
    }),
    effects: [
      { deviceId: 'tape', preset: 'Worn thin' },
      { deviceId: 'plate-reverb', preset: 'Dark plate', params: { mix: 0.18 } },
    ],
    preview: CALL,
  },
  // Palms in a row.
  {
    id: 'two-gates-five-taps-on-a-skin',
    name: 'Five taps on a skin',
    category: 'drum',
    description:
      'Hold three keys and a small tuned hand drum goes round them in fives, some taps left out by chance.',
    instrument: on('Palms in a row', { volume: -3.4 }),
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.14 } }],
    preview: held(50, 57, 62),
  },
  {
    id: 'two-gates-gallop-on-clay-pots',
    name: 'Gallop on clay pots',
    category: 'drum',
    description:
      'Low pots of clay struck at a gallop, a ringing second pitch in each, driven softly and heard in a yard.',
    instrument: on('Palms in a row', {
      row: 2,
      rate: 96,
      tune2: 16,
      level2: 0.35,
      bend: 0.42,
      ring: 0.3,
      memory: 0.7,
      decay: 0.3,
      chance: 0.2,
      volume: -8,
    }),
    effects: [
      { deviceId: 'analog-drive', preset: 'First hint' },
      { deviceId: 'expanse', preset: 'Small box', params: { mix: 0.16 } },
    ],
    preview: held(45, 52, 57),
  },
  // Metal bells.
  {
    id: 'two-gates-bells-that-disagree',
    name: 'Bells that disagree',
    category: 'bell',
    description:
      'Struck metal in which one fixed note rubs against each key, so no two bells are of the same casting.',
    instrument: on('Metal bells', { volume: -8 }),
    effects: [{ deviceId: 'hall-reverb', preset: 'Hall', params: { mix: 0.2 } }],
    preview: BELLS,
  },
  {
    id: 'two-gates-spoon-on-a-lamp',
    name: 'Spoon on a lamp',
    category: 'bell',
    description:
      'A small clear bell with a glassy front and a sweet octave and fifth inside, which echoes once or twice.',
    instrument: on('Metal bells', {
      second: 0,
      tune2: 19,
      level2: 0.3,
      bend: 0.4,
      ring: 0.12,
      gate: 2,
      memory: 0.9,
      decay: 2.2,
      spring: 0.12,
      volume: -10.5,
    }),
    effects: [
      { deviceId: 'analog-delay', preset: 'Clean echo', params: { mix: 0.2, feedback: 0.2 } },
      { deviceId: 'fdn-reverb', preset: 'Bright air', params: { mix: 0.14 } },
    ],
    preview: BELLS,
  },
  // Repeating pulse.
  {
    id: 'two-gates-lamp-that-counts',
    name: 'Lamp that counts',
    category: 'plucked',
    description:
      'Hold two keys and both blink eight times a second, each blink folded anew, never quite like the last.',
    instrument: on('Quick lamp', { second: 1, volume: -9 }),
    effects: [{ deviceId: 'tape-echo', preset: 'Short and soft', params: { mix: 0.18 } }],
    preview: held(50, 57),
  },
  {
    id: 'two-gates-slow-heart-low-light',
    name: 'Slow heart, low light',
    category: 'bass',
    description:
      'A low note struck twice a second whose gate never quite closes in between, thick and dark on tape.',
    instrument: on('Quick lamp', {
      rate: 120,
      steps: 1,
      tune2: -12,
      level2: 0.6,
      fold: 0.26,
      foldMotion: 0.3,
      bend: 0.14,
      memory: 0.95,
      hold: 0.05,
      decay: 0.7,
      chance: 0.15,
      gate: 1,
      volume: -16,
    }),
    effects: [
      { deviceId: 'tape', preset: 'Warm thump' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } },
    ],
    preview: LONG_LOW,
  },
  // Bird calls.
  {
    id: 'two-gates-first-bird-of-the-day',
    name: 'First bird of the day',
    category: 'texture',
    description:
      'Chirps and slow whoops that a hidden second wave bends out of one held key, each unlike the one before.',
    instrument: on('Calls at dawn', { volume: -8 }),
    effects: [{ deviceId: 'fdn-reverb', preset: 'Open valley', params: { mix: 0.2 } }],
    preview: held(74),
  },
  {
    id: 'two-gates-owl-in-the-boathouse',
    name: 'Owl in the boathouse',
    category: 'texture',
    description:
      'A low round hoot that sways as it dies, called again and again over dark water, with one murky echo.',
    instrument: on('Calls at dawn', {
      tune2: 2,
      bend: 0.32,
      ring: 0.45,
      rate: 52,
      attack: 0.12,
      hold: 0.3,
      decay: 1.1,
      memory: 0.6,
      gate: 2,
      fold: 0.12,
      spring: 0.25,
      volume: -9.5,
    }),
    effects: [
      { deviceId: 'analog-delay', preset: 'Dark echo', params: { mix: 0.22 } },
      { deviceId: 'hall-reverb', preset: 'Dark hall', params: { mix: 0.16 } },
    ],
    preview: held(57),
  },
  // Slow fold drone.
  {
    id: 'two-gates-tide-in-a-sine',
    name: 'Tide in a sine',
    category: 'drone',
    description:
      'One low note whose folds come in slowly after it has opened, and lean from side to side for as long as you stay.',
    instrument: on('Slow folds', { volume: -15.5 }),
    effects: [{ deviceId: 'hall-reverb', preset: 'Warm undertow', params: { mix: 0.24 } }],
    preview: LONG_LOW,
  },
  {
    id: 'two-gates-wall-of-warm-dust',
    name: 'Wall of warm dust',
    category: 'drone',
    description:
      'Two low voices a hair apart that beat and wander, folded just far enough to glow, through a dark spring.',
    instrument: on('Slow folds', {
      second: 0,
      tune2: 0.12,
      level2: 0.85,
      fold: 0.34,
      foldMotion: 0.1,
      bend: 0,
      ring: 0,
      drift: 0.8,
      attack: 0.7,
      decay: 3,
      wave: 1,
      shape: 0.2,
      volume: -13.5,
    }),
    effects: [
      { deviceId: 'phaser', preset: 'Glacial sweep' },
      { deviceId: 'spring-reverb', preset: 'Dark amp spring', params: { mix: 0.16 } },
    ],
    preview: LONG_LOW,
  },
  // Spring drips.
  {
    id: 'two-gates-tap-left-running',
    name: 'Tap left running',
    category: 'texture',
    description:
      'The shortest flash a gate can give, thrown into two coiled springs: a drip, a splash and a wet tail.',
    instrument: on('Spring drips', { volume: -6 }),
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm' }],
    preview: DROPS,
  },
  {
    id: 'two-gates-gutter-after-rain',
    name: 'Gutter after rain',
    category: 'texture',
    description:
      'Fat low drops with a dive inside them, wobbling in the wire, a few warm repeats running down the wall.',
    instrument: on('Spring drips', {
      tune2: -7,
      level2: 0.5,
      bend: 0.55,
      fold: 0.18,
      foldMotion: 0.5,
      memory: 0.4,
      hold: 0.01,
      decay: 0.16,
      spring: 0.7,
      chance: 0.6,
      volume: -7.5,
    }),
    effects: [{ deviceId: 'tape-echo', preset: 'Warm repeats', params: { mix: 0.22 } }],
    preview: DROPS,
  },
  // Random garden.
  {
    id: 'two-gates-garden-with-no-paths',
    name: 'Garden with no paths',
    category: 'plucked',
    description:
      'Hold a chord and notes come up out of it at random over two octaves, each with a fold of its own.',
    instrument: on('Random garden', { volume: -8.5 }),
    effects: [{ deviceId: 'fdn-reverb', preset: 'Room', params: { mix: 0.2 } }],
    preview: held(50, 57, 60, 65),
  },
  {
    id: 'two-gates-beetles-under-glass',
    name: 'Beetles under glass',
    category: 'texture',
    description:
      'Quick dry ticks and glints that scatter over the keys you hold, some bright, some barely lit, set wide.',
    instrument: on('Random garden', {
      rate: 118,
      steps: 4,
      tune2: 24,
      level2: 0.3,
      bend: 0.5,
      ring: 0.4,
      memory: 0.15,
      hold: 0.005,
      decay: 0.14,
      spring: 0.12,
      chance: 1,
      volume: 1,
    }),
    effects: [
      { deviceId: 'grain-delay', preset: 'Faint glints', params: { mix: 0.18 } },
      { deviceId: 'plate-reverb', preset: 'Bright plate', params: { mix: 0.12 } },
      { deviceId: 'ambient-limiter', preset: 'Wall only', params: { ceiling: -10, gain: 3 } },
    ],
    preview: held(62, 67, 69, 76),
  },
]
