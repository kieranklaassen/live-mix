import { type FactoryPreset, type Phrase } from '../types'

// Glow Organ rubs where two keys are near each other, so most presets here are
// played in two parts or more, and the phrases are written for the hands of
// each: a cluster that grows by one key at a time, a left hand that walks, a
// single finger that plays a waltz. Rooms are small: this organ stood in one,
// and has a spring of its own.

type Note = readonly [beat: number, beats: number, note: number, gain?: number]
/** Notes at so many seconds a beat, each held a little short of the next. */
const line = /* @__NO_SIDE_EFFECTS__ */ (beatSec: number, notes: readonly Note[]): Phrase => ({
  notes: notes.map(([beat, beats, note, gain = 0.7]) => ({
    atSec: beat * beatSec,
    durSec: Math.max(0.05, beats * beatSec - 0.03),
    note,
    gain,
  })),
})

/** A cluster to which one key comes at a time, and from which the first one leaves. */
const CLUSTER = line(1, [
  [0, 5.4, 62, 0.6],
  [1.1, 5.3, 64, 0.5],
  [2.2, 4.4, 57, 0.6],
  [3.3, 3.3, 65, 0.5],
  [4.6, 2, 69, 0.45],
  [5.4, 1.2, 60, 0.5],
])
/** A wide stack of seconds that slides by one key in the middle. */
const SECONDS = line(1, [
  [0, 6.6, 50, 0.6],
  [0.3, 6.3, 57, 0.5],
  [0.7, 2.6, 67, 0.55],
  [1.2, 5.4, 69, 0.5],
  [3.2, 3.4, 66, 0.55],
  [4.4, 2.2, 74, 0.4],
])
/** Eight to the bar in the left hand, two short words in the right. */
const BOOGIE = line(0.19, [
  ...[36, 48, 40, 52, 43, 55, 45, 57, 46, 58, 45, 57, 43, 55, 40, 52].map((note, i): Note => [
    i,
    0.8,
    note,
    i % 2 ? 0.6 : 0.85,
  ]),
  ...[41, 53, 45, 57, 48, 60, 50, 62, 51, 63, 50, 62, 48, 60, 45, 57].map((note, i): Note => [
    16 + i,
    0.8,
    note,
    i % 2 ? 0.6 : 0.85,
  ]),
  [6, 1, 67, 0.8],
  [6, 1, 70, 0.8],
  [7, 2.5, 72, 0.9],
  [14, 1, 75, 0.7],
  [15, 2, 76, 0.8],
  [22, 1, 72, 0.8],
  [22, 1, 75, 0.8],
  [23, 3, 77, 0.9],
])
/** A bass that strides, with the chord on the off beat. */
const STRIDE = line(0.24, [
  [0, 0.9, 43, 0.9],
  [1, 0.6, 59, 0.6],
  [1, 0.6, 62, 0.6],
  [1, 0.6, 65, 0.6],
  [2, 0.9, 38, 0.85],
  [3, 0.6, 59, 0.6],
  [3, 0.6, 62, 0.6],
  [3, 0.6, 65, 0.6],
  [4, 0.9, 43, 0.9],
  [5, 0.9, 46, 0.7],
  [6, 0.9, 47, 0.8],
  [7, 0.9, 50, 0.7],
  [8, 0.9, 36, 0.95],
  [9, 0.6, 58, 0.6],
  [9, 0.6, 60, 0.6],
  [9, 0.6, 64, 0.6],
  [10, 0.9, 43, 0.8],
  [11, 0.6, 58, 0.6],
  [11, 0.6, 60, 0.6],
  [11, 0.6, 64, 0.6],
  [12, 0.9, 36, 0.9],
  [13, 0.9, 39, 0.7],
  [14, 0.9, 40, 0.8],
  [15, 0.9, 42, 0.7],
  [16, 4, 43, 0.9],
  [16, 4, 59, 0.7],
  [16, 4, 65, 0.7],
  [16, 4, 69, 0.7],
])
/** Four voices that move as a hymn does: some stay, one steps. */
const HYMN = line(0.95, [
  [0, 2, 48, 0.6],
  [0, 1, 64, 0.65],
  [0, 3, 55, 0.5],
  [0, 1, 72, 0.7],
  [1, 1, 65, 0.6],
  [1, 1, 74, 0.7],
  [2, 1, 47, 0.6],
  [2, 1, 67, 0.65],
  [2, 1, 74, 0.7],
  [3, 1, 45, 0.6],
  [3, 1, 57, 0.5],
  [3, 1, 64, 0.65],
  [3, 1, 72, 0.7],
  [4, 1, 41, 0.6],
  [4, 1, 57, 0.5],
  [4, 1, 65, 0.65],
  [4, 1, 69, 0.7],
  [5, 2, 43, 0.65],
  [5, 2, 55, 0.5],
  [5, 1, 65, 0.6],
  [6, 1, 64, 0.55],
  [5, 2, 71, 0.65],
])
/** Bare fifths that stand long enough to be heard beating. */
const FIFTHS = line(1, [
  [0, 3.2, 50, 0.7],
  [0, 3.2, 57, 0.7],
  [1.4, 1.8, 64, 0.5],
  [3.4, 3.2, 48, 0.7],
  [3.4, 3.2, 55, 0.7],
  [4.6, 2, 62, 0.5],
  [5.4, 1.2, 69, 0.4],
])
/** One finger low, one tune high, in three. */
const WALTZ = line(0.42, [
  [0, 2.8, 36, 0.75],
  [0, 2, 76, 0.7],
  [2, 1, 74, 0.6],
  [3, 2.8, 41, 0.7],
  [3, 2, 72, 0.7],
  [5, 1, 69, 0.55],
  [6, 2.8, 43, 0.75],
  [6, 1, 71, 0.6],
  [7, 1, 74, 0.65],
  [8, 1, 77, 0.7],
  [9, 5, 36, 0.75],
  [9, 5, 76, 0.75],
])
/** The same three beats under a tune that sighs. */
const SAD_WALTZ = line(0.48, [
  [0, 2.8, 45, 0.7],
  [0, 3, 72, 0.7],
  [3, 2.8, 38, 0.7],
  [3, 2, 74, 0.7],
  [5, 1, 77, 0.6],
  [6, 2.8, 40, 0.7],
  [6, 2, 76, 0.7],
  [8, 1, 74, 0.55],
  [9, 4.6, 45, 0.7],
  [9, 4.6, 72, 0.65],
])
/** Two keys held for the whole of it, and a third that comes late. */
const DRONE = line(1, [
  [0, 6.8, 45, 0.7],
  [0.6, 6.2, 52, 0.6],
  [2.8, 4, 57, 0.5],
])
/** A drone of a fourth, and over it a note that leans on the next. */
const LEANING = line(1, [
  [0, 6.8, 50, 0.6],
  [0.4, 6.4, 55, 0.6],
  [1.6, 2.4, 64, 0.5],
  [3.8, 3, 62, 0.5],
])
/** One voice that takes its time, with a turn in it. */
const SOLO = line(0.5, [
  [0, 2.9, 62, 0.8],
  [3, 0.5, 64, 0.6],
  [3.5, 0.5, 65, 0.65],
  [4, 3, 69, 0.9],
  [7, 1, 67, 0.65],
  [8, 1.5, 65, 0.7],
  [9.5, 0.5, 64, 0.55],
  [10, 3.2, 62, 0.75],
])
/** The hands of somebody who plays with a band: short, late, together. */
const COMP = line(0.27, [
  ...[53, 57, 60, 63].flatMap((note): Note[] => [
    [0, 0.8, note, 0.9],
    [3, 0.6, note, 0.65],
    [6, 1.8, note, 0.95],
    [11, 0.6, note, 0.7],
  ]),
  ...[53, 56, 58, 62].flatMap((note): Note[] => [
    [13, 0.6, note, 0.85],
    [15, 0.6, note, 0.6],
    [18, 5, note, 0.95],
  ]),
])
/** A few old chords with rests to hear the case hum in. */
const OLD = line(0.9, [
  [0, 1.6, 57, 0.6],
  [0, 1.6, 60, 0.6],
  [0.05, 1.6, 64, 0.6],
  [2.4, 1.4, 55, 0.6],
  [2.4, 1.4, 59, 0.55],
  [2.45, 1.4, 62, 0.6],
  [4.6, 2.3, 53, 0.6],
  [4.6, 2.3, 57, 0.55],
  [4.68, 2.3, 60, 0.6],
  [5.6, 1.3, 64, 0.5],
])
/** A carol in two parts over a held note. */
const CAROL = line(0.62, [
  [0, 4, 48, 0.55],
  [0, 1, 67, 0.6],
  [0, 1, 64, 0.5],
  [1, 0.5, 69, 0.55],
  [1.5, 0.5, 67, 0.5],
  [1, 1, 65, 0.45],
  [2, 2, 64, 0.6],
  [2, 2, 60, 0.5],
  [4, 4, 43, 0.55],
  [4, 1, 74, 0.6],
  [4, 1, 65, 0.5],
  [5, 0.5, 74, 0.5],
  [5, 3, 62, 0.45],
  [6, 2, 71, 0.6],
  [8, 3, 48, 0.55],
  [8, 3, 64, 0.5],
  [8, 3, 72, 0.6],
])

export const GLOW_ORGAN_PRESETS: readonly FactoryPreset[] = [
  // A cluster that changes slowly.
  {
    id: 'glow-organ-seven-keys-at-dusk',
    name: 'Seven keys at dusk',
    category: 'pad',
    description:
      'Hollow tones that take three seconds to rise; each new key makes the ones already held sink and give way.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Slow cluster',
      params: { rub: 0.6, attack: 2.2, volume: -4.5 },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Warm undertow', params: { mix: 0.24 } }],
    preview: CLUSTER,
  },
  {
    id: 'glow-organ-lamps-under-the-ice',
    name: 'Lamps under the ice',
    category: 'texture',
    description:
      'Thin bright seconds on the four and two foot stops, slow to rise and slow to go, drifting in a slow chorus.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Slow cluster',
      params: {
        tab: 3,
        eight: 0.3,
        four: 0.7,
        two: 0.6,
        attack: 1.4,
        release: 4.5,
        tone: 7000,
        rub: 0.4,
        vibrato: 0,
        volume: -2,
      },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Slow drift', params: { mix: 0.35 } },
      { deviceId: 'fdn-reverb', preset: 'Thin veil', params: { mix: 0.3 } },
    ],
    preview: SECONDS,
  },
  // A boogie in the left hand.
  {
    id: 'glow-organ-boogie-in-the-front-room',
    name: 'Boogie in the front room',
    category: 'organ',
    description:
      'Every stop at once with the contacts snapping, for a left hand that walks in octaves, through a small box.',
    instrument: { deviceId: 'glow-organ', preset: 'Boogie left hand', params: { volume: -15.5 } },
    effects: [{ deviceId: 'ambient-comp', preset: 'Keys' }],
    preview: BOOGIE,
  },
  {
    id: 'glow-organ-stride-on-a-rug',
    name: 'Stride on a rug',
    category: 'organ',
    description:
      'A round flute with a hard click and almost no tail, dull and close, for a bass that strides under short chords.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Boogie left hand',
      params: {
        tab: 0,
        eight: 1,
        four: 0.5,
        two: 0,
        tone: 1800,
        click: 0.9,
        drive: 0.15,
        cabinet: 2,
        spring: 0,
        volume: -11.5,
      },
    },
    effects: [{ deviceId: 'tape', preset: 'Warm thump' }],
    preview: STRIDE,
  },
  // The church of a small room.
  {
    id: 'glow-organ-chapel-behind-the-shop',
    name: 'Chapel behind the shop',
    category: 'organ',
    description:
      'A hollow pipe with no vibrato for four slow voices, the spring turned up and a small chamber round it.',
    instrument: { deviceId: 'glow-organ', preset: 'Little chapel', params: { volume: -10 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.3 } }],
    preview: HYMN,
  },
  {
    id: 'glow-organ-sunday-with-the-door-open',
    name: 'Sunday, the door open',
    category: 'organ',
    description:
      'The full organ let speak slowly at a low swell, dark and far off, in a hall of some seconds.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Little chapel',
      params: {
        tab: 4,
        eight: 0.9,
        four: 0.45,
        two: 0.2,
        swell: 0.7,
        attack: 0.12,
        release: 0.7,
        tone: 3200,
        spring: 0.3,
        volume: -9.5,
      },
    },
    effects: [
      { deviceId: 'ambient-eq', preset: 'Distant' },
      { deviceId: 'hall-reverb', preset: 'Dark hall', params: { mix: 0.26 } },
    ],
    preview: HYMN,
  },
  // Fifths that beat.
  {
    id: 'glow-organ-two-lamps-a-fifth-apart',
    name: 'Two lamps a fifth apart',
    category: 'drone',
    description:
      'Bare fifths in the reed with no vibrato, straight from the wire, so their slow beating is all that moves.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Beating fifths',
      params: { rub: 0.55, volume: -8.5 },
    },
    effects: [{ deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.2 } }],
    preview: FIFTHS,
  },
  {
    id: 'glow-organ-fifths-gone-a-little-off',
    name: 'Fifths gone a little off',
    category: 'pad',
    description:
      'Old oscillators, each some cents from where it began: the fifths of a hollow pipe beat faster, each at its own pace.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Beating fifths',
      params: {
        tab: 1,
        age: 0.75,
        four: 0.4,
        two: 0.15,
        rub: 0.45,
        attack: 0.6,
        release: 1.6,
        cabinet: 2,
        tone: 3000,
        volume: -5,
      },
    },
    effects: [{ deviceId: 'hall-reverb', preset: 'Warm undertow', params: { mix: 0.22 } }],
    preview: FIFTHS,
  },
  // A waltz from one finger.
  {
    id: 'glow-organ-waltz-for-a-tin-roof',
    name: 'Waltz for a tin roof',
    category: 'organ',
    description:
      'One low finger gives a bass with a major chord, and thin bright strings play the tune over it, on a small spring.',
    instrument: { deviceId: 'glow-organ', preset: 'One finger waltz', params: { volume: -13 } },
    effects: [{ deviceId: 'spring-reverb', preset: 'Hint of spring' }],
    preview: WALTZ,
  },
  {
    id: 'glow-organ-last-dance-by-the-sink',
    name: 'Last dance by the sink',
    category: 'organ',
    description:
      'A round flute sings over a bass and its minor chord from one finger, on tape that is a little worn.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Minor accompanist',
      params: { volume: -13, vibrato: 0.5 },
    },
    effects: [
      { deviceId: 'tape', preset: 'Cassette four-track' },
      { deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.2 } },
    ],
    preview: SAD_WALTZ,
  },
  // A long drone on the two foot stop.
  {
    id: 'glow-organ-wire-above-the-field',
    name: 'Wire above the field',
    category: 'drone',
    description:
      'Only the four and the two foot, soft and high over keys held low, that swell and turn slowly in the air.',
    instrument: { deviceId: 'glow-organ', preset: 'Two foot drone', params: { volume: -16 } },
    effects: [
      { deviceId: 'phaser', preset: 'Slow swirl', params: { mix: 0.4 } },
      { deviceId: 'hall-reverb', preset: 'Airy tail', params: { mix: 0.3 } },
    ],
    preview: DRONE,
  },
  {
    id: 'glow-organ-whistle-in-the-chimney',
    name: 'Whistle in the chimney',
    category: 'drone',
    description:
      'A hollow two foot stop with a slow wide vibrato and the hum of the case under it, with dark echoes behind.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Two foot drone',
      params: {
        tab: 1,
        four: 0,
        two: 1,
        hum: 0.6,
        vibrato: 0.7,
        vibratoRate: 2.6,
        rub: 0.7,
        attack: 1,
        release: 2.5,
        cabinet: 2,
        tone: 3500,
        volume: -13.5,
      },
    },
    effects: [{ deviceId: 'tape-echo', preset: 'Long dark trail', params: { mix: 0.25 } }],
    preview: LEANING,
  },
  // A solo in the reed.
  {
    id: 'glow-organ-reed-at-the-window',
    name: 'Reed at the window',
    category: 'wind',
    description:
      'One nasal voice with a full vibrato and a small push of the tubes, with a single slap of tape behind it.',
    instrument: { deviceId: 'glow-organ', preset: 'Reed solo', params: { volume: -7 } },
    effects: [
      { deviceId: 'tape-echo', preset: 'Single slap', params: { mix: 0.2 } },
      { deviceId: 'plate-reverb', preset: 'Small plate', params: { mix: 0.18 } },
    ],
    preview: SOLO,
  },
  {
    id: 'glow-organ-old-song-on-the-wireless',
    name: 'Old song on the wireless',
    category: 'wind',
    description:
      'The reed with its octave, slow to speak, heard from the loudspeaker of a set in the next room.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Reed solo',
      params: {
        four: 0.6,
        attack: 0.06,
        release: 0.25,
        vibratoRate: 4.8,
        vibrato: 0.45,
        drive: 0.1,
        cabinet: 2,
        volume: -12.5,
      },
    },
    effects: [
      { deviceId: 'radio', preset: 'Kitchen radio', params: { static: 0.1 } },
      { deviceId: 'ether-reverb', preset: 'Room', params: { mix: 0.2 } },
    ],
    preview: SOLO,
  },
  // Chords that push the tubes.
  {
    id: 'glow-organ-hot-tubes-late-set',
    name: 'Hot tubes, late set',
    category: 'organ',
    description:
      'All stops, a hard touch and the last tubes pushed until short chords growl, turned slowly by a rotary cabinet.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Hot comping',
      params: { tone: 7000, volume: -13.5 },
    },
    effects: [{ deviceId: 'rotary', preset: 'Chorale' }],
    preview: COMP,
  },
  {
    id: 'glow-organ-short-words-small-room',
    name: 'Short words, small room',
    category: 'organ',
    description:
      'Dry reed chords cut off at once, warm with drive and held level, from a small box in a small room.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Dry plucks',
      params: { drive: 0.5, rub: 0.45, click: 0.6, release: 0.03, tone: 3800, volume: -12.5 },
    },
    effects: [
      { deviceId: 'ambient-comp', preset: 'Glue' },
      { deviceId: 'hall-reverb', preset: 'Tight chamber', params: { mix: 0.14 } },
    ],
    preview: COMP,
  },
  // Hum and dust.
  {
    id: 'glow-organ-attic-with-one-window',
    name: 'Attic with one window',
    category: 'texture',
    description:
      'A round flute whose tubes have aged apart, some weak and some with the octave shining through, over the hum.',
    instrument: { deviceId: 'glow-organ', preset: 'Hum and dust', params: { volume: -8.5 } },
    effects: [{ deviceId: 'vinyl', preset: 'Dull stylus', params: { crackle: 0.12 } }],
    preview: OLD,
  },
  {
    id: 'glow-organ-left-on-since-morning',
    name: 'Left on since morning',
    category: 'texture',
    description:
      'A tired full organ with a slow vibrato and a loud hum, half worn away by an old cassette.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Tired attic organ',
      params: { hum: 0.75, volume: -5 },
    },
    effects: [
      { deviceId: 'tape', preset: 'Worn thin' },
      { deviceId: 'hall-reverb', preset: 'Faint halo', params: { mix: 0.2 } },
    ],
    preview: OLD,
  },
  // A soft carol.
  {
    id: 'glow-organ-carol-by-the-stove',
    name: 'Carol by the stove',
    category: 'keys',
    description:
      'A round flute with a soft start and a gentle vibrato, no push and hardly a click, for two voices over a held bass.',
    instrument: { deviceId: 'glow-organ', preset: 'Soft carol', params: { volume: -12 } },
    effects: [{ deviceId: 'hall-reverb', preset: 'Room', params: { mix: 0.22 } }],
    preview: CAROL,
  },
  {
    id: 'glow-organ-snow-on-the-organ-lid',
    name: 'Snow on the organ lid',
    category: 'keys',
    description:
      'The flute an octave higher with the glint of the two foot on top, wide and light in a bright small hall.',
    instrument: {
      deviceId: 'glow-organ',
      preset: 'Soft carol',
      params: {
        eight: 0.45,
        four: 0.8,
        two: 0.6,
        tone: 5500,
        attack: 0.02,
        release: 0.5,
        vibrato: 0.2,
        spring: 0.55,
        volume: -8.5,
      },
    },
    effects: [
      { deviceId: 'chorus', preset: 'Subtle widener' },
      { deviceId: 'fdn-reverb', preset: 'Bright air', params: { mix: 0.24 } },
    ],
    preview: CAROL,
  },
]
