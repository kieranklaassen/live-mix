// The tunings a piece can play in, and the one sum that turns a key into its
// pitch in each. A tuning is a pitch for each of the twelve keys, set above
// the piece's root; the root itself keeps its equal-tempered pitch, so a
// drone on it sounds the same in every tuning and a piece can't drift.
//
// The answer is a key number with a fraction, not hertz, so everything that
// takes a fractional key (noteFrequency, the whole-cycles nudge, what a take
// records) goes on working.
//
// A leaf: it imports nothing, so the packs' script and
// the render workers can take it alone.

/** The menu, in the order a piece offers it. Equal is today's sound. */
export const KEY_TUNINGS = [
  'equal',
  'by-ear',
  'just',
  'pythagorean',
  'meantone',
  'slendro',
  'pelog',
  'rast',
  'bayati',
  'long-piano',
  'blue',
  'sevens',
  'neutral',
  'overtones',
  'undertones',
  'well',
  'sixth-comma',
  'third-comma',
  'five-equal',
  'seven-equal',
  'hijaz',
  'saba',
  'sikah',
  'shur',
] as const

export type KeyTuningId = (typeof KEY_TUNINGS)[number]

export const KEY_TUNING_LABELS: Readonly<Record<KeyTuningId, string>> = {
  equal: 'Equal',
  'by-ear': 'By ear',
  just: 'Just',
  pythagorean: 'Pythagorean',
  meantone: 'Meantone',
  slendro: 'Slendro',
  pelog: 'Pelog',
  rast: 'Rast',
  bayati: 'Bayati',
  'long-piano': 'Long piano',
  blue: 'Blue',
  sevens: 'Sevens',
  neutral: 'Neutral',
  overtones: 'Overtones',
  undertones: 'Undertones',
  well: 'Old organ',
  'sixth-comma': 'Sixth comma',
  'third-comma': 'Third comma',
  'five-equal': 'Five equal',
  'seven-equal': 'Seven equal',
  hijaz: 'Hijaz',
  saba: 'Saba',
  sikah: 'Sikah',
  shur: 'Shur',
}

/** The menu in groups, each tuning in one of them. */
export const KEY_TUNING_GROUPS: readonly {
  readonly label: string
  readonly tunings: readonly KeyTuningId[]
}[] = [
  { label: 'Everyday', tunings: ['equal', 'by-ear'] },
  {
    label: 'Pure',
    tunings: [
      'just',
      'pythagorean',
      'long-piano',
      'blue',
      'sevens',
      'neutral',
      'overtones',
      'undertones',
    ],
  },
  { label: 'Old keyboards', tunings: ['meantone', 'well', 'sixth-comma', 'third-comma'] },
  { label: 'Even steps', tunings: ['five-equal', 'seven-equal'] },
  { label: 'Gamelan', tunings: ['slendro', 'pelog'] },
  { label: 'Maqam and dastgah', tunings: ['rast', 'bayati', 'hijaz', 'saba', 'sikah', 'shur'] },
]

/**
 * The scale a tuning that is laid on some of the keys puts the piece in, so its
 * keys are those. The names are the app's scale lock's, and one that is laid on
 * keys no scale there has (hijaz, saba) names none.
 */
export const KEY_TUNING_SCALES: Readonly<
  Partial<Record<KeyTuningId, 'major-pentatonic' | 'minor' | 'major'>>
> = {
  slendro: 'major-pentatonic',
  pelog: 'minor',
  rast: 'major',
  bayati: 'minor',
  'five-equal': 'major-pentatonic',
  'seven-equal': 'major',
  sikah: 'minor',
  shur: 'minor',
}

/**
 * What a key is tuned against: the tuning, the piece's root as a pitch class
 * (0 is C), and for By ear the root of the chord sounding, also a pitch class.
 * A plain value, so it can cross into a worker.
 */
export interface KeyTuning {
  tuning: KeyTuningId
  root: number
  chordRoot?: number
}

/** A tuning from a second on, for a stretch of music whose key or whose chord changes. */
export interface KeyTuningFrom extends KeyTuning {
  fromSec: number
}

export function isKeyTuningId(value: unknown): value is KeyTuningId {
  return typeof value === 'string' && (KEY_TUNINGS as readonly string[]).includes(value)
}

const cents = (ratio: number): number => 1200 * Math.log2(ratio)

/**
 * The tunings that are ratios above the root, one for each of the twelve keys,
 * as they are read. By ear lays Just's on the root of each chord.
 */
export const KEY_TUNING_RATIOS = {
  just: '1/1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5 15/8',
  pythagorean: '1/1 256/243 9/8 32/27 81/64 4/3 729/512 3/2 128/81 27/16 16/9 243/128',
  'long-piano': '1/1 16/15 9/8 6/5 5/4 4/3 64/45 3/2 8/5 5/3 16/9 15/8',
  blue: '1/1 16/15 9/8 7/6 5/4 4/3 7/5 3/2 14/9 5/3 7/4 15/8',
  // Threes and sevens only. It is not in order of pitch, and is meant to be so:
  // the fifth key above the root sounds under the fourth, the tenth under the ninth.
  sevens: '1/1 567/512 9/8 147/128 21/16 1323/1024 189/128 3/2 49/32 7/4 441/256 63/32',
  neutral: '1/1 12/11 9/8 7/6 11/9 4/3 11/8 3/2 11/7 18/11 7/4 11/6',
  overtones: '1/1 17/16 9/8 19/16 5/4 21/16 11/8 3/2 13/8 27/16 7/4 15/8',
  undertones: '1/1 16/15 8/7 32/27 16/13 4/3 32/23 32/21 8/5 32/19 16/9 32/17',
} as const satisfies Partial<Record<KeyTuningId, string>>

const pure = (tuning: keyof typeof KEY_TUNING_RATIOS): readonly number[] =>
  KEY_TUNING_RATIOS[tuning].split(' ').map((ratio) => {
    const [over, under] = ratio.split('/').map(Number)
    return cents(over / under)
  })

const JUST = pure('just')

/** How many fifths up or down each key is from the root, from E flat to G sharp over C. */
const FIFTHS = [0, 7, 2, -3, 4, -1, 6, 1, 8, 3, -2, 5]

/** Twelve keys in a chain of fifths, each less than a pure one by a share of the comma of 81/80. */
const tempered = (share: number): readonly number[] =>
  FIFTHS.map((fifths) => {
    const up = fifths * (cents(3 / 2) - share * cents(81 / 80))
    return up - 1200 * Math.floor(up / 1200)
  })

type Fixed = Exclude<KeyTuningId, 'equal' | 'by-ear' | keyof typeof SETS>

/** Each degree's cents above the root, for the tunings that fix all twelve. */
const FIXED: Readonly<Record<Fixed, readonly number[]>> = {
  just: JUST,
  pythagorean: pure('pythagorean'),
  // Quarter-comma: fifths narrowed until four of them make a pure third.
  meantone: [0, 76.0, 193.2, 310.3, 386.3, 503.4, 579.5, 696.6, 772.6, 889.7, 1006.8, 1082.9],
  rast: [0, 100, 200, 300, 350, 500, 600, 700, 800, 900, 1000, 1050],
  bayati: [0, 100, 150, 300, 400, 500, 600, 700, 800, 900, 1000, 1100],
  'long-piano': pure('long-piano'),
  blue: pure('blue'),
  sevens: pure('sevens'),
  neutral: pure('neutral'),
  overtones: pure('overtones'),
  undertones: pure('undertones'),
  // Four fifths narrowed by a quarter of the comma that twelve pure ones leave, the rest pure.
  well: [
    0, 90.225, 192.18, 294.135, 390.225, 498.045, 588.27, 696.09, 792.18, 888.27, 996.09, 1092.18,
  ],
  'sixth-comma': tempered(1 / 6),
  // Three of these fifths down are a pure minor third.
  'third-comma': tempered(1 / 3),
  // Steps of 5, 12 and 5 commas under a pure fourth. The keys between are Equal's.
  hijaz: [0, 113.2, 200, 300, 384.9, 498, 600, 702, 792.2, 900, 996.1, 1100],
  // Its second, third and fourth are on the keys 2, 3 and 4. Key 1 is half way to the second.
  saba: [0, 80, 160, 300, 395, 500, 600, 700, 800, 900, 1000, 1100],
}

/** The seven keys of a major scale. */
const MAJOR = [0, 2, 4, 5, 7, 9, 11]

/**
 * The tunings of fewer than twelve tones, on the keys they are laid on. The
 * gamelan's are one representative set each: slendro sits on the major
 * pentatonic's five, pelog on the minor's seven in order (the scale lock has no
 * phrygian to put it on by name).
 */
const SETS = {
  slendro: new Map([
    [0, 0],
    [2, 231],
    [4, 474],
    [7, 717],
    [9, 955],
  ]),
  pelog: new Map([
    [0, 0],
    [2, 120],
    [3, 258],
    [5, 539],
    [7, 675],
    [8, 785],
    [10, 943],
  ]),
  'five-equal': new Map([0, 2, 4, 7, 9].map((key, step) => [key, 240 * step])),
  'seven-equal': new Map(MAJOR.map((key, step) => [key, (1200 * step) / 7])),
  sikah: new Map([
    [0, 0],
    [2, 150],
    [3, 350],
    [5, 550],
    [7, 700],
    [8, 850],
    [10, 1050],
  ]),
  shur: new Map([
    [0, 0],
    [2, 137],
    [3, 285],
    [5, 490],
    [6, 626],
    [7, 700],
    [8, 775],
    [10, 980],
  ]),
} as const satisfies Partial<Record<KeyTuningId, ReadonlyMap<number, number>>>

/** The keys above the root that a tuning of fewer than twelve tones is laid on. All others take the nearest of its tones. */
export const KEY_TUNING_KEYS: Readonly<Record<keyof typeof SETS, readonly number[]>> = {
  slendro: [...SETS.slendro.keys()],
  pelog: [...SETS.pelog.keys()],
  'five-equal': [...SETS['five-equal'].keys()],
  'seven-equal': MAJOR,
  sikah: [...SETS.sikah.keys()],
  shur: [...SETS.shur.keys()],
}

/**
 * A key of the set plays its tone. Any other takes the tone nearest its equal
 * pitch, the next root's included; a tie goes down.
 */
function setTone(degree: number, set: ReadonlyMap<number, number>): number {
  const own = set.get(degree)
  if (own !== undefined) return own
  const want = degree * 100
  let best = 0
  for (const tone of [...set.values(), 1200]) {
    if (Math.abs(tone - want) < Math.abs(best - want)) best = tone
  }
  return best
}

/** Cents above the root of the key's own octave, for a degree 0 to 11. */
function degreeCents(degree: number, context: KeyTuning): number {
  switch (context.tuning) {
    case 'equal':
      return degree * 100
    case 'slendro':
    case 'pelog':
    case 'five-equal':
    case 'seven-equal':
    case 'sikah':
    case 'shur':
      return setTone(degree, SETS[context.tuning])
    case 'by-ear': {
      // The piece root never moves, or a C over ii would sit a comma sharp
      // of the drone. Every other note is pure above the chord's root, which
      // sits by Just on the piece's root.
      if (degree === 0) return 0
      const chord = mod12((context.chordRoot ?? context.root) - context.root)
      const interval = mod12(degree - chord)
      return JUST[chord] + JUST[interval] - (chord + interval >= 12 ? 1200 : 0)
    }
    default:
      return FIXED[context.tuning][degree]
  }
}

/**
 * Under this, a key's fraction is one of Equal's own corrections (the
 * whole-cycles nudge, the drones' pure fifth) and the tuning sets that note
 * itself. Over it, the fraction is the note's own (a touch, a detune) and
 * rides on top of the tuned pitch.
 */
const OWN_OFFSET = 0.025

/** The key `key` sounds at in `context`, as a fractional key number. */
export function tuneKey(key: number, context: KeyTuning): number {
  if (context.tuning === 'equal') return key
  const whole = Math.round(key)
  const offset = key - whole
  const degree = mod12(whole - context.root)
  return (
    whole -
    degree +
    degreeCents(degree, context) / 100 +
    (Math.abs(offset) > OWN_OFFSET ? offset : 0)
  )
}

function mod12(value: number): number {
  return ((value % 12) + 12) % 12
}
