import { type FactoryPreset, type Phrase } from '../types'

// Step Line is one voice, so a preset here says first who plays it: a hand,
// and then its phrase is a line with joined keys in it, or the row, and then
// the hand only holds the chord the steps are taken from. Two for each way it
// is good at: walking, rubber, squelching, glass, sub, hats, solo, broken,
// organ and one long breath. Echoes keep the time of the row: at so many beats
// a minute a step is 15,000 milliseconds divided by them.

type Key = readonly [at: number, hold: number, note: number, gain: number]
/** Keys of a hand, in seconds; one that starts before the last has ended slides. */
const line = /* @__NO_SIDE_EFFECTS__ */ (keys: readonly Key[]): Phrase => ({
  notes: keys.map(([atSec, durSec, note, gain]) => ({ atSec, durSec, note, gain })),
})
/** A chord held for a row to play on. */
const held = /* @__NO_SIDE_EFFECTS__ */ (...keys: readonly number[]): Phrase => ({
  notes: keys.map((note, i) => ({ atSec: 0, durSec: 7, note, gain: i === 0 ? 0.8 : 0.7 })),
})

/** A low line with one long bend in every bar. */
const BENT = line([
  [0, 0.75, 33, 0.85],
  [0.7, 0.5, 40, 0.7],
  [1.5, 0.25, 33, 0.6],
  [1.9, 0.9, 36, 0.85],
  [2.7, 0.7, 31, 0.7],
  [3.8, 0.8, 33, 0.9],
  [4.5, 0.4, 45, 0.75],
  [5.2, 0.3, 40, 0.6],
  [5.7, 1.4, 33, 0.85],
])
/** Three low notes, far apart in time. */
const DEEP = line([
  [0, 1.9, 38, 0.8],
  [2.2, 0.5, 38, 0.6],
  [2.9, 1.8, 34, 0.8],
  [4.9, 2, 31, 0.85],
])
/** A slow tune whose keys are nearly all joined. */
const SONG = line([
  [0, 1.5, 62, 0.65],
  [1.4, 0.8, 65, 0.7],
  [2.1, 1.6, 69, 0.85],
  [3.6, 0.6, 67, 0.6],
  [4.1, 1.3, 64, 0.7],
  [5.6, 1.6, 57, 0.75],
])
/** The same hand lower down, with a leap in it. */
const LOW_SONG = line([
  [0, 1.3, 50, 0.7],
  [1.2, 1.2, 57, 0.8],
  [2.6, 0.5, 55, 0.6],
  [3, 1.5, 53, 0.75],
  [4.4, 0.5, 48, 0.65],
  [4.8, 2.2, 50, 0.8],
])
/** Short keys on an organ, off the beat. */
const STABS = line([
  [0, 0.5, 57, 0.8],
  [0.75, 0.2, 64, 0.65],
  [1.25, 0.4, 62, 0.7],
  [2, 0.6, 60, 0.8],
  [2.75, 0.2, 67, 0.65],
  [3.25, 0.5, 64, 0.7],
  [4, 0.5, 65, 0.8],
  [4.75, 0.2, 60, 0.65],
  [5.25, 1.3, 57, 0.8],
])

const wall = /* @__NO_SIDE_EFFECTS__ */ (gain: number) =>
  ({
    deviceId: 'ambient-limiter',
    preset: 'Wall only',
    params: { ceiling: -10, gain },
  }) as const

export const STEP_LINE_PRESETS: readonly FactoryPreset[] = [
  // Walking bass.
  {
    id: 'step-line-walks-home-late',
    name: 'Walks home late',
    category: 'bass',
    description:
      'A round saw bass walks up a chord and down again, two steps to a note, in a small wooden room.',
    instrument: { deviceId: 'step-line', preset: 'Walking bass', params: { volume: -9.5 } },
    effects: [
      { deviceId: 'analog-drive', preset: 'Low warmth' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } },
    ],
    preview: held(38, 41, 45),
  },
  {
    id: 'step-line-stairs-in-soft-shoes',
    name: 'Stairs in soft shoes',
    category: 'bass',
    description:
      'A dark, hollow bass goes up and down two octaves of the keys that are held, each step short and padded.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Walking bass',
      params: {
        saw: 0,
        pulse: 0.7,
        width: 0,
        sub: 0.3,
        cutoff: 300,
        envAmount: 0.24,
        decay: 0.3,
        sustain: 0,
        hold: 0.05,
        play: 4,
        row: 0,
        rate: 46,
        gate: 0.5,
      },
    },
    effects: [{ deviceId: 'tape', preset: 'Warm thump', params: { hiss: 0 } }],
    preview: held(33, 36, 40),
  },
  // Rubber bass.
  {
    id: 'step-line-rubber-band-low',
    name: 'Rubber band, low',
    category: 'bass',
    description:
      'A thick pulse that bends from key to key like a pulled band, its filter opening on each new pull.',
    instrument: { deviceId: 'step-line', preset: 'Rubber bass' },
    effects: [{ deviceId: 'analog-drive', preset: 'Iron lows' }],
    preview: BENT,
  },
  {
    id: 'step-line-bends-by-itself',
    name: 'Bends by itself',
    category: 'bass',
    description:
      'A row that slides up a key and back while the note rings, with a slapped echo half a beat behind it.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Rubber bass',
      params: {
        saw: 0.6,
        pulse: 0.3,
        cutoff: 420,
        glide: 0.24,
        play: 1,
        row: 6,
        rate: 92,
        gate: 0.7,
      },
    },
    effects: [
      {
        deviceId: 'tape-echo',
        preset: 'Single slap',
        params: { time: 326, lowCut: 300, mix: 0.2 },
      },
    ],
    preview: held(33, 40, 43),
  },
  // Squelching row.
  {
    id: 'step-line-wet-boots',
    name: 'Wet boots',
    category: 'bass',
    description:
      'Sixteen steps leap over three octaves through a filter near its whistle, every note a wet drop that closes at once.',
    instrument: { deviceId: 'step-line', preset: 'Squelching row' },
    effects: [
      { deviceId: 'analog-drive', preset: 'Console' },
      { deviceId: 'expanse', preset: 'Small box', params: { lowCut: 400, mix: 0.12 } },
    ],
    preview: held(33, 40, 45),
  },
  {
    id: 'step-line-frogs-by-the-lock',
    name: 'Frogs by the lock',
    category: 'texture',
    description:
      'A thin pulse with the envelope turned round: each note starts shut and croaks open, thrown from side to side by echoes.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Squelching row',
      params: {
        saw: 0.1,
        pulse: 0.9,
        width: 0.7,
        widthBy: 0,
        sub: 0,
        cutoff: 1500,
        resonance: 0.88,
        envAmount: -0.55,
        decay: 0.6,
        hold: 0.7,
        row: 2,
        rate: 76,
        gate: 0.9,
        volume: -9,
      },
    },
    effects: [
      {
        deviceId: 'tape-echo',
        preset: 'Dotted bounce',
        params: { time: 592, lowCut: 250, mix: 0.3 },
      },
    ],
    preview: held(45, 48, 52),
  },
  // Arpeggio of glass.
  {
    id: 'step-line-crystal-stairs',
    name: 'Crystal stairs',
    category: 'plucked',
    description:
      'Thin, ringing drops run up and down two octaves of a held chord, each left to ring into bright air.',
    instrument: { deviceId: 'step-line', preset: 'Glass arpeggio' },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Bright air', params: { mix: 0.26 } }, wall(3)],
    preview: held(62, 65, 69, 76),
  },
  {
    id: 'step-line-drips-off-the-eaves',
    name: 'Drips off the eaves',
    category: 'plucked',
    description:
      'A whistling filter tuned to the keys drips down a chord now and then, with a clean echo a beat behind each drop.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Glass arpeggio',
      params: {
        pulse: 0.25,
        cutoff: 523,
        resonance: 0.97,
        envAmount: 0.05,
        keyFollow: 1,
        decay: 0.7,
        play: 3,
        row: 1,
        rate: 63,
        gate: 0.12,
        release: 2.4,
        volume: -5,
      },
    },
    effects: [
      {
        deviceId: 'analog-delay',
        preset: 'Clean echo',
        params: { time: 952, feedback: 0.35, mix: 0.3 },
      },
      { deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.18 } },
      wall(4),
    ],
    preview: held(69, 72, 76, 81),
  },
  // Sub only.
  {
    id: 'step-line-under-the-cellar-floor',
    name: 'Under the cellar floor',
    category: 'bass',
    description:
      'Only the sub, an octave under the keys and almost a sine: felt before it is heard, with a little iron to find it by.',
    instrument: { deviceId: 'step-line', preset: 'Sub only' },
    effects: [{ deviceId: 'analog-drive', preset: 'Iron lows' }],
    preview: DEEP,
  },
  {
    id: 'step-line-heavy-gate-opens',
    name: 'Heavy gate opens',
    category: 'bass',
    description:
      'A thin sub two octaves down growls open under a slow wave, a hinge that turns once for each step of its clock.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Sub only',
      params: { subShape: 2, cutoff: 260, resonance: 0.42, wobble: 0.45, rate: 20, volume: -3 },
    },
    effects: [{ deviceId: 'analog-drive', preset: 'Triode glow', params: { output: -4 } }],
    preview: line([
      [0, 3.2, 50, 0.8],
      [3.1, 3.6, 46, 0.8],
    ]),
  },
  // Noise hats in a row.
  {
    id: 'step-line-sand-in-a-tin',
    name: 'Sand in a tin',
    category: 'drum',
    description:
      'Noise alone, closed short by its envelope: a galloping hat with its weight on the beat, in a small bright box.',
    instrument: { deviceId: 'step-line', preset: 'Hats in a row' },
    effects: [
      { deviceId: 'expanse', preset: 'Small box', params: { lowCut: 700, mix: 0.12 } },
      wall(2),
    ],
    preview: held(60),
  },
  {
    id: 'step-line-broom-on-the-porch',
    name: 'Broom on the porch',
    category: 'drum',
    description:
      'Darker noise with a slower rise sweeps long and short in a shuffle, like a broom that keeps its own time.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Hats in a row',
      params: {
        cutoff: 1300,
        resonance: 0.12,
        envAmount: 0.25,
        attack: 0.035,
        decay: 0.5,
        release: 0.3,
        row: 3,
        rate: 96,
        gate: 0.8,
      },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.14 } }, wall(5)],
    preview: held(60),
  },
  // Slow solo with slides.
  {
    id: 'step-line-alone-on-the-pier',
    name: 'Alone on the pier',
    category: 'wind',
    description:
      'A slow voice that slides between joined keys and leans into the long ones, with warm repeats far behind it.',
    instrument: { deviceId: 'step-line', preset: 'Slow solo', params: { volume: -13 } },
    effects: [
      { deviceId: 'tape-echo', preset: 'Warm repeats', params: { lowCut: 250, mix: 0.2 } },
      { deviceId: 'hall-reverb', preset: 'Warm undertow', params: { mix: 0.2 } },
    ],
    preview: SONG,
  },
  {
    id: 'step-line-whistle-over-water',
    name: 'Whistle over water',
    category: 'wind',
    description:
      'The filter sings by itself in tune with the keys, a lonely whistle with a late vibrato over an open valley.',
    instrument: { deviceId: 'step-line', preset: 'Whistler', params: { volume: -16 } },
    effects: [{ deviceId: 'fdn-reverb', preset: 'Open valley', params: { mix: 0.26 } }, wall(3)],
    preview: SONG,
  },
  // Broken and out of tune.
  {
    id: 'step-line-left-in-the-attic',
    name: 'Left in the attic',
    category: 'keys',
    description:
      'A machine that wants mending: no note starts where it should, its low half growls and dust comes through.',
    instrument: { deviceId: 'step-line', preset: 'Wants mending', params: { volume: -11 } },
    effects: [
      { deviceId: 'tape', preset: 'Cassette four-track', params: { hiss: 0 } },
      { deviceId: 'spring-reverb', preset: 'Dark amp spring', params: { mix: 0.12 } },
    ],
    preview: LOW_SONG,
  },
  {
    id: 'step-line-toy-left-in-the-rain',
    name: 'Toy left in the rain',
    category: 'keys',
    description:
      'A little reedy pulse far out of tune, played by a row that forgets most of its notes, on worn tape.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Now and then',
      params: {
        pulse: 0.8,
        width: 0.65,
        sub: 0,
        cutoff: 1100,
        offTune: 0.85,
        decay: 0.6,
        release: 0.8,
        rate: 88,
        volume: -5.5,
      },
    },
    effects: [
      { deviceId: 'tape', preset: 'Seasick', params: { hiss: 0 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } },
      wall(3),
    ],
    preview: held(60, 64, 69),
  },
  // Plastic organ.
  {
    id: 'step-line-organ-under-the-arm',
    name: 'Organ under the arm',
    category: 'organ',
    description:
      'A small plastic organ: an even square and the octave under it, on and off with the key, through a turning speaker.',
    instrument: { deviceId: 'step-line', preset: 'Plastic organ', params: { volume: -15.5 } },
    effects: [{ deviceId: 'rotary', preset: 'Chorale', params: { mix: 0.6 } }],
    preview: STABS,
  },
  {
    id: 'step-line-chapel-of-tin',
    name: 'Chapel of tin',
    category: 'organ',
    description:
      'A reedy organ stop that goes up its chord by itself, a hand never lifting, in a low stone room.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Plastic organ',
      params: {
        saw: 0.5,
        pulse: 0.5,
        width: 0.55,
        sub: 0.2,
        cutoff: 1700,
        release: 0.3,
        play: 2,
        row: 4,
        rate: 104,
        gate: 0.95,
        volume: -10,
      },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Subtle widener' },
      { deviceId: 'expanse', preset: 'Low cathedral', params: { lowCut: 200, mix: 0.2 } },
    ],
    preview: held(50, 57, 60),
  },
  // Long held row.
  {
    id: 'step-line-one-long-breath',
    name: 'One long breath',
    category: 'pad',
    description:
      'One note for four beats that moves twice without letting go, opening slowly and closing slower, in a warm hall.',
    instrument: { deviceId: 'step-line', preset: 'Long held row', params: { volume: -9 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Warm undertow', params: { mix: 0.26 } }],
    preview: held(45, 52, 57),
  },
  {
    id: 'step-line-tide-under-the-jetty',
    name: 'Tide under the jetty',
    category: 'drone',
    description:
      'Low and wide, a held row swells over the sub while the slow wave rolls its filter once a step, in stereo haze.',
    instrument: {
      deviceId: 'step-line',
      preset: 'Long held row',
      params: {
        saw: 0.2,
        pulse: 0.8,
        width: 0.5,
        widthBy: 2,
        sub: 0.7,
        subShape: 0,
        cutoff: 260,
        resonance: 0.35,
        wobble: 0.34,
        hold: 0.9,
        attack: 0.9,
        glide: 1.3,
        rate: 38,
        volume: -11,
      },
    },
    effects: [
      { deviceId: 'stereo-detune', preset: 'Soft halo', params: { focus: 250 } },
      { deviceId: 'shaped-reverb', preset: 'Slow tide', params: { lowCut: 250, mix: 0.2 } },
    ],
    preview: held(38, 45, 50),
  },
]
