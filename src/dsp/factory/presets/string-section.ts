import { type FactoryPreset, type Phrase } from '../types'

// Forty players, or twenty, or five. The previews are written as a score would
// be: chords with a bass under them and room between the inner parts, keys that
// overlap by a little where a line should be joined, and rests where bows leave
// the string. The hall is the instrument's own and small, and what stands after
// it is an equaliser that rounds the top or a short room, never much of either.

type Tone = readonly [beat: number, beats: number, note: number, gain: number]
/** Notes for several hands, at so many seconds a beat. */
const score = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, tones: readonly Tone[]): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})
type Chord = readonly [beat: number, beats: number, gain: number, ...notes: number[]]
/** Whole chords, each held for so many beats. */
const chords = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, all: readonly Chord[]): Phrase =>
  score(
    beatSec,
    all.flatMap(([beat, beats, gain, ...notes]) =>
      notes.map((note): Tone => [beat, beats, note, gain]),
    ),
  )
/** A figure in even steps: 0 for a rest. */
const steps = /* @__NO_SIDE_EFFECTS__ */ (
  beatSec: number,
  beats: number,
  notes: readonly (readonly [number, number])[],
) =>
  score(
    beatSec,
    notes.map(([note, gain], at): Tone => [at, beats, note, gain]).filter(([, , note]) => note),
  )

/** Four quiet chords that hardly move, the tune in the top one step at a time. */
const LAMPS = chords(1, [
  [0, 2.6, 0.42, 38, 50, 57, 65, 69],
  [2.5, 2.6, 0.46, 34, 50, 58, 65, 70],
  [5, 2.6, 0.5, 41, 48, 57, 64, 72],
  [7.5, 3.4, 0.42, 36, 52, 55, 64, 67],
])
/** Four voices, a chord to each word. */
const HYMN = chords(0.86, [
  [0, 1.05, 0.55, 43, 55, 62, 71],
  [1, 1.05, 0.58, 42, 57, 62, 69],
  [2, 1.05, 0.62, 40, 55, 64, 71],
  [3, 1.9, 0.66, 36, 55, 64, 72],
  [5, 1.05, 0.6, 38, 57, 66, 74],
  [6, 1.05, 0.56, 38, 54, 60, 69],
  [7, 2.6, 0.52, 43, 50, 59, 67],
])
/** A tune in the top over slow chords. */
const WIDE_TUNE = score(0.7, [
  [0, 4.1, 41, 0.7],
  [0, 4.1, 57, 0.6],
  [0, 4.1, 65, 0.6],
  [0, 1.6, 72, 0.8],
  [1.5, 0.6, 74, 0.75],
  [2, 2.1, 77, 0.9],
  [4, 4.1, 38, 0.7],
  [4, 4.1, 57, 0.6],
  [4, 4.1, 65, 0.6],
  [4, 1.6, 76, 0.85],
  [5.5, 0.6, 74, 0.75],
  [6, 2.1, 69, 0.8],
  [8, 4.4, 34, 0.75],
  [8, 4.4, 58, 0.65],
  [8, 4.4, 65, 0.65],
  [8, 1.6, 74, 0.85],
  [9.5, 0.6, 72, 0.75],
  [10, 2.4, 70, 0.75],
])
/** Two chords that lean on each other and come to rest. */
const BARELY = chords(1, [
  [0, 3.2, 0.3, 45, 57, 64, 71],
  [3.1, 3.2, 0.34, 41, 57, 64, 69],
  [6.2, 3.6, 0.28, 38, 57, 65, 69],
])
/** A small night song with a held chord under it. */
const NIGHT = score(0.8, [
  [0, 4.6, 40, 0.4],
  [0, 4.6, 55, 0.4],
  [0, 4.6, 59, 0.4],
  [0.5, 1.6, 64, 0.5],
  [2, 1.1, 67, 0.55],
  [3, 1.7, 66, 0.5],
  [4.5, 5, 36, 0.42],
  [4.5, 5, 55, 0.4],
  [4.5, 5, 60, 0.4],
  [4.5, 1.6, 64, 0.5],
  [6, 3.6, 62, 0.45],
])
/** High open fifths, touched and left. */
const CEILING = chords(1, [
  [0, 2.8, 0.55, 55, 62, 69, 74],
  [2.7, 2.8, 0.5, 52, 59, 67, 76],
  [5.4, 3.4, 0.5, 50, 57, 69, 78],
])
/** Two close chords for bows that shake. */
const RAIN = chords(1, [
  [0, 2.6, 0.35, 45, 57, 60, 64, 72],
  [2.5, 2.6, 0.42, 43, 55, 59, 65, 71],
  [5, 3, 0.34, 45, 57, 60, 64, 69],
])
/** The lowest strings, one step at a time. */
const CELLAR = score(1, [
  [0, 2.6, 33, 0.7],
  [2.5, 2.6, 36, 0.75],
  [5, 2.1, 34, 0.8],
  [7, 3, 33, 0.65],
])
/** Five people who listen to each other. */
const AT_TABLE = score(0.66, [
  [0, 3.1, 48, 0.55],
  [0, 3.1, 55, 0.5],
  [0, 3.1, 64, 0.5],
  [0.5, 1.1, 72, 0.6],
  [1.5, 1.6, 76, 0.7],
  [3, 3.1, 45, 0.55],
  [3, 3.1, 57, 0.5],
  [3, 1.6, 64, 0.5],
  [3, 1.1, 74, 0.65],
  [4, 2.1, 72, 0.6],
  [4.5, 1.6, 65, 0.5],
  [6, 3.6, 43, 0.55],
  [6, 3.6, 55, 0.5],
  [6, 3.6, 62, 0.5],
  [6, 3.6, 71, 0.55],
])
/** Even short notes in the middle, with the basses on the first of each four. */
const NIGHT_TRAIN = score(0.2, [
  ...Array.from({ length: 32 }, (_, at): Tone => {
    const note = [62, 57, 65, 57, 62, 57, 64, 57][at % 8] + (at < 16 ? 0 : at < 24 ? -2 : -1)
    return [at, 0.6, note, at % 4 === 0 ? 0.75 : 0.5]
  }),
  ...[38, 38, 38, 41, 36, 36, 33, 33].map((note, at): Tone => [4 * at, 0.8, note, 0.75]),
])
/** Bows that fall in threes, from one chord into the next. */
const STONES = score(0.17, [
  ...[
    [67, 71, 74],
    [67, 71, 76],
    [66, 69, 74],
    [64, 67, 72],
  ].flatMap((chord, bar) =>
    [0, 1, 2, 4, 6].flatMap((at) =>
      chord.map((note): Tone => [8 * bar + at, 0.55, note, at === 0 ? 0.8 : 0.5]),
    ),
  ),
  ...[43, 40, 38, 36].map((note, bar): Tone => [8 * bar, 0.7, note, 0.75]),
])
/** Plucks up a chord and down again. */
const TIPTOE = score(0.26, [
  ...[55, 62, 67, 71, 74, 71, 67, 62, 52, 60, 67, 72, 76, 72, 67, 60].map((note, at): Tone => [
    at,
    0.9,
    note,
    at % 8 === 0 ? 0.75 : 0.55,
  ]),
  ...[50, 57, 66, 69, 74, 69, 66, 57].map((note, at): Tone => [16 + at, 0.9, note, 0.55]),
  [24, 3, 43, 0.75],
  [24, 3, 59, 0.6],
  [24, 3, 67, 0.65],
])
/** A bass that walks with no shoes on. */
const BAREFOOT = steps(0.42, 0.9, [
  [33, 0.8],
  [40, 0.65],
  [43, 0.7],
  [45, 0.65],
  [38, 0.8],
  [45, 0.65],
  [42, 0.7],
  [38, 0.65],
  [40, 0.75],
  [44, 0.65],
  [47, 0.7],
  [40, 0.65],
  [33, 0.8],
])
/** One long line for eight cellos. */
const BY_THE_WINDOW = score(0.74, [
  [0, 1.6, 50, 0.6],
  [1.5, 0.6, 52, 0.6],
  [2, 2.1, 53, 0.7],
  [4, 1.1, 57, 0.75],
  [5, 2.1, 62, 0.85],
  [7, 1.1, 60, 0.7],
  [8, 1.1, 58, 0.65],
  [9, 3, 57, 0.6],
])
/** Heavy steps, each with its own bow. */
const DUG_IN = chords(0.52, [
  [0, 0.92, 0.85, 40, 52, 59, 67],
  [1, 0.92, 0.7, 40, 52, 59, 67],
  [2, 1.8, 0.9, 36, 52, 60, 69],
  [4, 0.92, 0.85, 38, 54, 62, 69],
  [5, 0.92, 0.7, 38, 54, 62, 69],
  [6, 1.8, 0.95, 43, 55, 62, 71],
  [8, 2.8, 0.9, 40, 52, 59, 67, 76],
])
/** One chord that comes in and one that takes its place. */
const FOG = chords(1, [
  [0, 5.2, 0.6, 38, 50, 57, 64, 69],
  [5, 4.6, 0.6, 34, 50, 58, 65, 74],
])
/** A tune in the middle of everything. */
const INNER_VOICE = score(0.72, [
  [0, 2.1, 55, 0.6],
  [2, 1.1, 58, 0.65],
  [3, 2.6, 62, 0.75],
  [5.5, 0.6, 60, 0.6],
  [6, 1.1, 58, 0.65],
  [7, 1.1, 57, 0.6],
  [8, 3, 55, 0.55],
])
/** Shaking bows that climb and get louder. */
const THE_DOOR = chords(0.9, [
  [0, 1.7, 0.45, 38, 50, 57, 62],
  [1.7, 1.7, 0.6, 38, 51, 58, 63],
  [3.4, 1.7, 0.78, 38, 53, 60, 65],
  [5.1, 3, 0.95, 38, 54, 62, 69],
])
/** One high line that takes its time. */
const FIRST_LIGHT = score(0.78, [
  [0, 2.1, 74, 0.5],
  [2, 1.1, 76, 0.55],
  [3, 2.6, 81, 0.7],
  [5.5, 0.6, 79, 0.6],
  [6, 1.6, 78, 0.6],
  [7.5, 3, 74, 0.5],
])
/** Open chords high up, a little brighter each time. */
const FROST = chords(1, [
  [0, 3.1, 0.45, 62, 69, 74, 78],
  [3, 3.1, 0.5, 62, 67, 74, 79],
  [6, 3.6, 0.45, 61, 69, 73, 76],
])

/** The presets for String Section. */
export const STRING_SECTION_PRESETS: readonly FactoryPreset[] = [
  {
    id: 'string-section-lamps-turned-low',
    name: 'Lamps turned low',
    description:
      'Quiet chords for a slow scene. Everybody plays, nobody plays out, and one bow after another turns in its own time.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Warm film pad',
      params: { swell: 0.42, attack: 0.3, release: 0.8, press: 0.44, room: 0.32, volume: 2 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { body: 1, highCut: 9000 } }],
    preview: LAMPS,
  },
  {
    id: 'string-section-hymn-in-four-parts',
    name: 'Hymn in four parts',
    description:
      'Four to a group, close and plain, with a breath between the chords. Little vibrato, so the parts stand clear.',
    category: 'string',
    instrument: { deviceId: 'string-section', preset: 'Chorale', params: { room: 0.3, volume: 1 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: HYMN,
  },
  {
    id: 'string-section-the-whole-valley',
    name: 'The whole valley',
    description:
      'The big one: a broad tune on top with slides in it, basses an octave down, and forty bows that lean in. Play it hard.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'The big tune',
      params: { room: 0.3, volume: -10 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { low: 1, air: -3 } }],
    preview: WIDE_TUNE,
  },
  {
    id: 'string-section-bows-on-velvet',
    name: 'Bows on velvet',
    description:
      'Light bows over the fingerboard. Soft and hollow, hardly any vibrato, and as quiet as forty people can be.',
    category: 'pad',
    instrument: {
      deviceId: 'string-section',
      preset: 'Over the board',
      params: { room: 0.35, volume: 6 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { low: 1, air: -2 } }],
    preview: BARELY,
  },
  {
    id: 'string-section-snow-on-the-roof',
    name: 'Snow on the roof',
    description:
      'Mutes on every bridge. A covered, close tone for small songs at night, slow to start and slow to leave.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Muted night',
      params: { room: 0.22, volume: 2.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: NIGHT,
  },
  {
    id: 'string-section-pale-ceiling',
    name: 'Pale ceiling',
    description:
      'Fingers that only touch the strings. Thin, still and whistling, with the sharpest of it rounded off.',
    category: 'pad',
    instrument: { deviceId: 'string-section', preset: 'Harmonics', params: { volume: 2 } },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Open', params: { air: -5, highCut: 8500 } },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.12 } },
    ],
    preview: CEILING,
  },
  {
    id: 'string-section-poplars-before-rain',
    name: 'Poplars before rain',
    description:
      'A soft tremolo far from the bridge. Forty bows shake, each at its own pace, and together they only rustle.',
    category: 'texture',
    instrument: {
      deviceId: 'string-section',
      preset: 'Tremolo fear',
      params: {
        place: 0.12,
        swell: 0.32,
        strokes: 8,
        tuning: 0.4,
        press: 0.4,
        attack: 0.5,
        release: 0.9,
        room: 0.3,
        volume: 11,
      },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { highCut: 7500 } }],
    preview: RAIN,
  },
  {
    id: 'string-section-below-the-trapdoor',
    name: 'Below the trapdoor',
    description:
      'Eight basses and nobody else, slow and heavy, with slides between the notes. It fills a cinema from below.',
    category: 'bass',
    instrument: {
      deviceId: 'string-section',
      preset: 'Low doom',
      params: { room: 0.2, tuning: 0.45, volume: -5 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, highCut: 6000 } }],
    preview: CELLAR,
  },
  {
    id: 'string-section-five-at-a-table',
    name: 'Five at a table',
    description:
      'One player to a part, close enough to hear each bow turn. Small, warm and human, with next to no hall.',
    category: 'string',
    instrument: { deviceId: 'string-section', preset: 'Five soloists', params: { volume: 1 } },
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.1 } }],
    preview: AT_TABLE,
  },
  {
    id: 'string-section-rails-at-midnight',
    name: 'Rails at midnight',
    description:
      'Short bows on the string that keep a train going. Each stroke bites, stops and leaves the next one room.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Pulse of short bows',
      params: { room: 0.16, volume: -2 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, highCut: 9000 } }],
    preview: NIGHT_TRAIN,
  },
  {
    id: 'string-section-skipping-stones',
    name: 'Skipping stones',
    description:
      'Bows that fall on the string and bounce off, so each note rings a moment. Light, quick and in good spirits.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Thrown and ringing',
      params: { room: 0.2, volume: -3.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.1 } }],
    preview: STONES,
  },
  {
    id: 'string-section-on-tiptoe',
    name: 'On tiptoe',
    description:
      'Everybody puts the bow down and plucks. Round wooden notes that land close together but never quite as one.',
    category: 'plucked',
    instrument: {
      deviceId: 'string-section',
      preset: 'Pizzicato',
      params: { room: 0.28, volume: -5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.1 } }],
    preview: TIPTOE,
  },
  {
    id: 'string-section-barefoot-walk',
    name: 'Barefoot walk',
    description:
      'Four plucked basses with the soft of the finger. A deep, short note with wood round it, dry enough for a bass line.',
    category: 'bass',
    instrument: {
      deviceId: 'string-section',
      preset: 'Pizzicato',
      params: { part: 5, seats: 1, attack: 0.15, apart: 0.25, swell: 0.6, room: 0.08, volume: 5 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1.5, body: 1 } },
      { deviceId: 'ambient-comp', preset: 'Pluck tamer', params: { ratio: 2, makeup: 1 } },
    ],
    preview: BAREFOOT,
  },
  {
    id: 'string-section-eight-by-the-window',
    name: 'Eight by the window',
    description:
      'The cellos alone, all eight on one long song. Dark and warm, with slides that only some of them make.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Cellos alone',
      params: { room: 0.22, volume: 0 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } }],
    preview: BY_THE_WINDOW,
  },
  {
    id: 'string-section-heels-in-the-ground',
    name: 'Heels in the ground',
    description:
      'A new bow for every chord, and weight on each of them. Broad, firm steps with a clear start to each.',
    category: 'string',
    instrument: { deviceId: 'string-section', preset: 'A bow for each', params: { volume: -15 } },
    effects: [
      { deviceId: 'saturator', preset: 'Warm glue', params: { driveDb: 2 } },
      { deviceId: 'ambient-eq', preset: 'Open', params: { low: 1, air: -4 } },
    ],
    preview: DUG_IN,
  },
  {
    id: 'string-section-shapes-in-the-fog',
    name: 'Shapes in the fog',
    description:
      'Chords that take about three seconds to arrive, never everybody at once, and leave as slowly. Hold them long.',
    category: 'pad',
    instrument: {
      deviceId: 'string-section',
      preset: 'Out of nowhere',
      params: { place: 0.35, tuning: 0.5, swell: 0.65, room: 0.4, volume: -4 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { highCut: 7000 } }],
    preview: FOG,
  },
  {
    id: 'string-section-the-inner-voice',
    name: 'The inner voice',
    description:
      'Four violas by themselves. A plain, slightly husky song from the middle of the section, with hardly a hall.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Cellos alone',
      params: { part: 3, seats: 1, swell: 0.6, vibrato: 0.4, slide: 0.3, room: 0.14, volume: 4.5 },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Tight room', params: { mix: 0.1 } }],
    preview: INNER_VOICE,
  },
  {
    id: 'string-section-the-door-opens',
    name: 'The door opens',
    description:
      'A full tremolo over a low note that will not move. It climbs, and hard keys throw it wide open.',
    category: 'texture',
    instrument: {
      deviceId: 'string-section',
      preset: 'Tremolo fear',
      params: { place: 0.5, swell: 0.8, basses: 1, room: 0.25, volume: -14 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Warm', params: { low: 1, highCut: 9000 } }],
    preview: THE_DOOR,
  },
  {
    id: 'string-section-first-light-on-the-hill',
    name: 'First light on the hill',
    description:
      'The first violins alone on a high, slow line. Sweet and even, with the top kept soft and slides only here and there.',
    category: 'string',
    instrument: {
      deviceId: 'string-section',
      preset: 'Warm film pad',
      params: { part: 1, swell: 0.6, attack: 0.16, slide: 0.35, press: 0.46, room: 0.3, volume: 2 },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Warm', params: { highCut: 9000 } },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.12 } },
    ],
    preview: FIRST_LIGHT,
  },
  {
    id: 'string-section-frost-on-the-glass',
    name: 'Frost on the glass',
    description:
      'Harmonics under slow, shaking bows, with the basses at rest. A pale shimmer that stays quiet and never stings.',
    category: 'texture',
    instrument: {
      deviceId: 'string-section',
      preset: 'High shimmer',
      params: { room: 0.35, volume: 9 },
    },
    effects: [{ deviceId: 'ambient-eq', preset: 'Open', params: { air: -5, highCut: 8000 } }],
    preview: FROST,
  },
]
