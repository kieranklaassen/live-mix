// Every key of the tunings that are ratios, chains of fifths or tones on some of
// the keys, against the figures they are made of, in every root. And what is
// said of each tuning held to what it sounds at.

import { describe, expect, it } from 'vitest'

import {
  isKeyTuningId,
  KEY_TUNING_GROUPS,
  KEY_TUNING_KEYS,
  KEY_TUNING_LABELS,
  KEY_TUNING_SCALES,
  KEY_TUNINGS,
  type KeyTuningId,
  tuneKey,
} from '../tuning'
import { KEY_TUNING_NOTES } from '../tuning-notes'

const cents = (ratio: number): number => 1200 * Math.log2(ratio)
const pure = (...ratios: readonly number[]): readonly number[] => ratios.map(cents)

/** Twelve keys in a chain of fifths of `fifth` cents, from E flat to G sharp over C. */
const chain = (fifth: number): readonly number[] =>
  Array.from({ length: 12 }, (_, key) => {
    // The key is `n` fifths from the root: 7 n is the key and some octaves.
    const n = [-3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8].find((each) => (7 * each - key) % 12 === 0)
    return ((((n ?? 0) * fifth) % 1200) + 1200) % 1200
  })
const COMMA = cents(81 / 80)

/** Where the twelve keys lie above the root, in cents. A key with no tone of its own is null. */
const TABLE: Readonly<Partial<Record<KeyTuningId, readonly (number | null)[]>>> = {
  'long-piano': pure(
    ...[1, 16 / 15, 9 / 8, 6 / 5, 5 / 4, 4 / 3, 64 / 45, 3 / 2, 8 / 5, 5 / 3, 16 / 9, 15 / 8],
  ),
  blue: pure(
    ...[1, 16 / 15, 9 / 8, 7 / 6, 5 / 4, 4 / 3, 7 / 5, 3 / 2, 14 / 9, 5 / 3, 7 / 4, 15 / 8],
  ),
  sevens: pure(
    ...[1, 567 / 512, 9 / 8, 147 / 128, 21 / 16, 1323 / 1024, 189 / 128],
    ...[3 / 2, 49 / 32, 7 / 4, 441 / 256, 63 / 32],
  ),
  neutral: pure(
    ...[1, 12 / 11, 9 / 8, 7 / 6, 11 / 9, 4 / 3, 11 / 8, 3 / 2, 11 / 7, 18 / 11, 7 / 4, 11 / 6],
  ),
  overtones: pure(...[16, 17, 18, 19, 20, 21, 22, 24, 26, 27, 28, 30].map((n) => n / 16)),
  undertones: pure(...[32, 30, 28, 27, 26, 24, 23, 21, 20, 19, 18, 17].map((n) => 32 / n)),
  well: [
    ...[0, 90.225, 192.18, 294.135, 390.225, 498.045],
    ...[588.27, 696.09, 792.18, 888.27, 996.09, 1092.18],
  ],
  'sixth-comma': chain(cents(3 / 2) - COMMA / 6),
  'third-comma': chain(cents(3 / 2) - COMMA / 3),
  'five-equal': [0, null, 240, null, 480, null, null, 720, null, 960, null, null],
  'seven-equal': [0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6].map((step, key) =>
    [0, 2, 4, 5, 7, 9, 11].includes(key) ? (1200 * step) / 7 : null,
  ),
  hijaz: [0, 113.2, 200, 300, 384.9, 498, 600, 702, 792.2, 900, 996.1, 1100],
  saba: [0, 80, 160, 300, 395, 500, 600, 700, 800, 900, 1000, 1100],
  sikah: [0, null, 150, 350, null, 550, null, 700, 850, null, 1050, null],
  shur: [0, null, 137, 285, null, 490, 626, 700, 775, null, 980, null],
}

/** The tones of a tuning on fewer keys, with the root above. */
const tonesOf = (table: readonly (number | null)[]): number[] => [
  ...table.filter((each) => each !== null),
  1200,
]

const LAID_ON_SOME = Object.keys(KEY_TUNING_KEYS) as (keyof typeof KEY_TUNING_KEYS)[]
const isLaidOnSome = (tuning: KeyTuningId): boolean => tuning in KEY_TUNING_KEYS

describe('the table of tunings', () => {
  it.each(Object.entries(TABLE))('sets every key of %s in every root', (name, table) => {
    const tuning = name as KeyTuningId
    for (let root = 0; root < 12; root += 1) {
      for (let key = root; key < 128; key += 1) {
        const degree = (key - root) % 12
        const above = 100 * (tuneKey(key, { tuning, root }) - (key - degree))
        const own = table[degree]
        if (own !== null) {
          expect(above, `${name} on ${root}, key ${key}`).toBeCloseTo(own, 6)
          continue
        }
        // No tone nearer than the one it takes.
        const nearest = Math.min(...tonesOf(table).map((tone) => Math.abs(tone - 100 * degree)))
        expect(Math.abs(above - 100 * degree), `${name}, key ${key}`).toBeCloseTo(nearest, 6)
        expect(tonesOf(table).some((tone) => Math.abs(tone - above) < 1e-6)).toBe(true)
      }
    }
  })

  it('goes up with the keys, but for the one that is not meant to', () => {
    for (const tuning of KEY_TUNINGS) {
      const back: number[] = []
      for (let key = 24; key < 96; key += 1) {
        const step = tuneKey(key + 1, { tuning, root: 0 }) - tuneKey(key, { tuning, root: 0 })
        if (isLaidOnSome(tuning)) expect(step, `${tuning}, key ${key}`).toBeGreaterThanOrEqual(0)
        else if (step <= 0) back.push((key + 1) % 12)
      }
      const turns = tuning === 'sevens' ? [5, 10] : []
      expect([...new Set(back)], tuning).toEqual(turns)
    }
  })

  it('lays a tuning of fewer tones on keys of the scale it sets', () => {
    const scales = {
      'major-pentatonic': [0, 2, 4, 7, 9],
      minor: [0, 2, 3, 5, 7, 8, 10],
      major: [0, 2, 4, 5, 7, 9, 11],
    }
    for (const tuning of LAID_ON_SOME) {
      const scale = KEY_TUNING_SCALES[tuning]
      expect(KEY_TUNING_KEYS[tuning], tuning).toEqual(
        expect.arrayContaining(scale ? scales[scale] : []),
      )
      const own = KEY_TUNING_KEYS[tuning].map((key) => tuneKey(60 + key, { tuning, root: 0 }))
      expect(new Set(own).size, tuning).toBe(own.length)
    }
  })
})

describe('what is said of the tunings', () => {
  it('gives each a short label of its own', () => {
    const labels = KEY_TUNINGS.map((tuning) => KEY_TUNING_LABELS[tuning])
    expect(new Set(labels).size).toBe(KEY_TUNINGS.length)
    for (const label of labels) expect(label).toMatch(/^[A-Z][a-z ]{2,11}$/)
    expect(Object.keys(KEY_TUNING_LABELS)).toEqual([...KEY_TUNINGS])
    expect(KEY_TUNINGS.every(isKeyTuningId)).toBe(true)
    expect(isKeyTuningId('toString')).toBe(false)
  })

  it('has each in one group', () => {
    const grouped = KEY_TUNING_GROUPS.flatMap(({ tunings }) => tunings)
    expect([...grouped].sort()).toEqual([...KEY_TUNINGS].sort())
    expect(new Set(KEY_TUNING_GROUPS.map(({ label }) => label)).size).toBe(KEY_TUNING_GROUPS.length)
  })

  it('writes the twelve keys as they sound', () => {
    for (const tuning of KEY_TUNINGS) {
      const { about, keys } = KEY_TUNING_NOTES[tuning]
      expect(about, tuning).toMatch(/^[A-Z].*\.$/)
      expect(keys, tuning).toHaveLength(12)
      keys.forEach((text, key) => {
        const [, over, under, whole] = /^(?:(\d+)\/(\d+)|(\d+) c)$/.exec(text) ?? []
        const said = whole === undefined ? cents(Number(over) / Number(under)) : Number(whole)
        const sounds = 100 * tuneKey(key, { tuning, root: 0 })
        expect(Math.abs(said - sounds), `${tuning}: ${text}`).toBeLessThan(
          whole === undefined ? 0.001 : 0.5001,
        )
      })
    }
    const abouts = KEY_TUNINGS.map((tuning) => KEY_TUNING_NOTES[tuning].about)
    expect(new Set(abouts).size).toBe(KEY_TUNINGS.length)
  })

  /** How far one key lies above another of a tuning on C, in cents. */
  const between = (tuning: KeyTuningId, low: number, high: number): number =>
    100 * (tuneKey(high, { tuning, root: 0 }) - tuneKey(low, { tuning, root: 0 }))
  const says = (tuning: KeyTuningId, words: string): void =>
    expect(KEY_TUNING_NOTES[tuning].about).toContain(words)

  it.each([
    ['just', 'pure thirds', 0, 4, 5 / 4],
    ['just', 'Pure fifths', 0, 7, 3 / 2],
    ['pythagorean', '(81/64)', 0, 4, 81 / 64],
    ['long-piano', 'Pure thirds and fifths', 0, 4, 5 / 4],
    ['long-piano', 'two pure fourths up (16/9)', 0, 10, (4 / 3) ** 2],
    ['blue', '(7/6, 7/5, 7/4)', 0, 3, 7 / 6],
    ['blue', '(7/6, 7/5, 7/4)', 0, 6, 7 / 5],
    ['blue', '(7/6, 7/5, 7/4)', 0, 10, 7 / 4],
    ['blue', 'pure major third', 0, 4, 5 / 4],
    ['neutral', '(11/9, 18/11, 11/6)', 0, 4, 11 / 9],
    ['neutral', '(11/9, 18/11, 11/6)', 0, 9, 18 / 11],
    ['neutral', '(11/9, 18/11, 11/6)', 0, 11, 11 / 6],
    ['overtones', 'from the 16th to the 30th', 0, 11, 30 / 16],
    ['undertones', 'pure fourth', 0, 5, 4 / 3],
    ['third-comma', 'Pure minor thirds', 0, 3, 6 / 5],
    ['third-comma', 'pure major sixths', 0, 9, 5 / 3],
    ['meantone', 'Pure major thirds', 0, 4, 5 / 4],
    ['hijaz', 'pure fourth', 0, 5, 4 / 3],
  ] as const)('is right about %s: %s', (tuning, words, low, high, ratio) => {
    says(tuning, words)
    expect(Math.abs(between(tuning, low, high) - cents(ratio))).toBeLessThan(0.1)
  })

  it.each([
    ['meantone', '5 c narrow', 0, 7, cents(3 / 2) - 5],
    ['undertones', '27 c wide', 0, 7, cents(3 / 2) + 27],
    ['well', '6 c narrow', 0, 7, cents(3 / 2) - 6],
    ['sixth-comma', '4 c narrow', 0, 7, cents(3 / 2) - 4],
    ['sixth-comma', '7 c wide', 0, 4, cents(5 / 4) + 7],
    ['third-comma', '7 c narrow', 0, 7, cents(3 / 2) - 7],
    ['five-equal', '240 c', 0, 2, 240],
    ['seven-equal', '171 c', 0, 2, 171],
  ] as const)('is right to a cent about %s: %s', (tuning, words, low, high, is) => {
    says(tuning, words)
    expect(Math.abs(between(tuning, low, high) - is)).toBeLessThan(0.51)
  })

  it('has four narrow fifths in Old organ, and no pure third in Sevens', () => {
    const fifths = Array.from({ length: 12 }, (_, key) => between('well', key, key + 7))
    expect(fifths.filter((each) => each < cents(3 / 2) - 5)).toHaveLength(4)
    expect(fifths.filter((each) => Math.abs(each - cents(3 / 2)) < 0.01)).toHaveLength(8)
    says('sevens', 'no pure major third (5/4)')
    for (let key = 0; key < 12; key += 1) {
      for (let to = key + 1; to < key + 12; to += 1) {
        expect(Math.abs(between('sevens', key, to) - cents(5 / 4))).toBeGreaterThan(0.1)
      }
    }
  })
})
