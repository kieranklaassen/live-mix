import { describe, expect, it } from 'vitest'

import { seededRandom } from '../../core/clips/chance'
import { fitLoop } from '../fit'
import { heardEarly, slideOf } from '../fit-moments'
import { atPitch } from '../fit-speed'

const RATE = 48000
const framesOf = (seconds: number): number => Math.round(seconds * RATE)
const toDb = (power: number): number => 10 * Math.log10(power + 1e-13)
const wave = (hz: number, t: number): number => Math.sin(2 * Math.PI * hz * t)

/** What a stroke is `t` seconds after it begins. `noise` is new at every frame, from -1 to 1. */
type Sound = (t: number, i: number, noise: () => number) => number

interface Loop {
  readonly audio: readonly Float32Array[]
  readonly hits: readonly number[]
  readonly seconds: number
}

/** A knock that is over after some 15 ms. */
const knock = (t: number, noise: () => number): number => 0.25 * noise() * Math.exp(-t / 0.003)

/** A loop of a knock after each of `gaps`, with `sound` from there on up to the next one. */
function loopOf(gaps: readonly number[], sound: Sound): Loop {
  const chance = seededRandom(11, 'last moment')
  const noise = (): number => 2 * chance() - 1
  const seconds = gaps.reduce((sum, gap) => sum + gap, 0)
  const x = new Float32Array(framesOf(seconds))
  const hits = gaps.map((_, i) => gaps.slice(0, i).reduce((sum, gap) => sum + gap, 0.05))
  hits.forEach((hit, i) => {
    for (let k = 0; k < framesOf(gaps[i]); k += 1) {
      x[(framesOf(hit) + k) % x.length] = knock(k / RATE, noise) + sound(k / RATE, i, noise)
    }
  })
  return { audio: [x], hits, seconds }
}

/** What becomes of a loop, beside its file at that pitch, and the frames each stroke was at and is due at. */
function moved({ audio, hits, seconds }: Loop, semitones: number, ratio: number) {
  const plan = { beats: 8, ratio, semitones, how: 'cut', said: '' } as const
  const [out] = fitLoop(audio, RATE, plan, { seconds: seconds * ratio }, hits)
  const [file] = atPitch(audio, semitones)
  const was = hits.map((hit) => Math.round((hit * file.length) / seconds))
  const due = hits.map((hit) => Math.round((hit * out.length) / seconds))
  return { out, file, was, due }
}

/**
 * For how many frames, from a hair after each stroke but the last, a loop is the file
 * from there on, and for how many it is the file before the next stroke.
 */
function ownFrames({ out, file, was, due }: ReturnType<typeof moved>) {
  const hair = framesOf(0.001)
  // A stroke may begin up to 2 ms beside the place it was found at, in both.
  const near = Array.from({ length: 2 * framesOf(0.002) + 1 }, (_, k) => k - framesOf(0.002))
  const most = (count: (by: number) => number): number => Math.max(...near.map(count))
  return was.slice(0, -1).map((at, i) => {
    const long = due[i + 1] - due[i]
    const after = most((by) => {
      let k = hair
      while (k < long && out[due[i] + by + k] === file[at + k]) k += 1
      return k
    })
    const before = most((by) => {
      let k = hair
      while (k < long && out[due[i + 1] + by - k] === file[was[i + 1] - k]) k += 1
      return k
    })
    return { long, after, before }
  })
}

const dying =
  (hz: readonly number[], seconds: number, hiss: number): Sound =>
  (t, i, noise) =>
    0.3 * wave(hz[i % hz.length], t) * Math.exp(-t / seconds) + hiss * noise()
const chord: Sound = (t, _, noise) => {
  const tones = [196, 247, 311].reduce((sum, hz) => sum + 0.1 * wave(hz, t), 0)
  return tones * Math.exp(-t / 0.4) + 0.05 * noise()
}

describe('a ring made longer or shorter', () => {
  const four = [0.4, 0.4, 0.4, 0.4]
  const sounds: readonly [string, readonly number[], Sound][] = [
    ['a chord over hiss', four, chord],
    ['a bass', four, dying([55, 49, 65, 41], 0.5, 0)],
    ['a tone over hiss', four, dying([220, 262, 330, 247], 0.4, 0.05)],
    [
      'a click of wood over hiss',
      [0.25, 0.125, 0.125, 0.25, 0.25],
      dying([900, 905, 783], 0.045, 0.02),
    ],
    ['steady hiss', four, (_t, _i, noise) => 0.05 * noise()],
  ]
  const cases = sounds.flatMap(([name, gaps, sound]) =>
    (
      [
        [-3, 1],
        [0, 0.8],
        [-0.14, 1],
        [3, 1],
        [0, 1.25],
        [0.14, 1],
      ] as const
    ).map(([semitones, ratio]) => [name, semitones, ratio, gaps, sound] as const),
  )

  it.each(cases)(
    '%s moved by %f semitones and made %f as long is the file from each stroke on and the file before the next one',
    (_, semitones, ratio, gaps, sound) => {
      for (const { long, after, before } of ownFrames(
        moved(loopOf(gaps, sound), semitones, ratio),
      )) {
        // One joint is all there is beside them, and where a tone is turned it takes no longer than this.
        expect(after + before).toBeGreaterThan(long - framesOf(0.023))
        const isLonger = semitones > 0 || ratio > 1
        // Made longer it leads into the stroke as it did, and made shorter it goes on up to there.
        if (isLonger) expect(before).toBeGreaterThan(Math.min(framesOf(0.058), long / 4 - 48))
        else expect(after).toBeGreaterThan(long - framesOf(0.0145))
      }
    },
  )
})

/** The power of `x` in 5 ms about frame `at`. */
function powerAt(x: Float32Array, at: number): number {
  const those = x.subarray(at - framesOf(0.0025), at + framesOf(0.0025))
  return those.reduce((sum, value) => sum + value ** 2, 0) / those.length
}

/**
 * How many dB what lies in the last 60 ms before each next stroke is at most over
 * the file, and under it: beside what that has so long before its next stroke or so
 * long after the last one, 6 ms about, whichever is nearer.
 */
function besideFile(made: ReturnType<typeof moved>): { over: number; under: number } {
  let [over, under] = [-Infinity, -Infinity]
  const step = framesOf(0.002)
  for (let i = 0; i + 1 < made.was.length; i += 1) {
    const [was, is] = [made.was, made.due].map((at) => [at[i], at[i + 1]])
    for (let back = 3 * step; back < framesOf(0.06); back += step) {
      const its = [was[1] - back, was[0] + is[1] - is[0] - back].flatMap((at) =>
        [-3, -2, -1, 0, 1, 2, 3]
          .map((k) => at + k * step)
          .filter((near) => near < was[1] - framesOf(0.003))
          .map((near) => toDb(powerAt(made.file, near))),
      )
      const level = toDb(powerAt(made.out, is[1] - back))
      over = Math.max(over, level - Math.max(...its))
      under = Math.max(under, Math.min(...its) - level)
    }
  }
  return { over, under }
}

/** The partials of one note, each softer than the one below it. */
const partials = (hz: number, count: number, t: number): number =>
  Array.from({ length: count }, (_, k) => wave((k + 1) * hz, t) / (k + 1)).reduce((a, b) => a + b)

describe('the last moment before a stroke', () => {
  const NOTES = [110, 131, 98, 147]

  it.each([
    [3, 1],
    [0, 1 / 0.9],
    [-5, 1],
  ])(
    'moved by %i semitones and made %f as long has nothing in the silence after a loud note',
    (semitones, ratio) => {
      // The note is on the half of the beat, with a noise of its own, and gone 80 ms before the next.
      const loop = loopOf([0.5, 0.5, 0.5, 0.5], (t, i, noise) => {
        const on = Math.max(0, Math.min(1, (t - 0.25) / 0.004, (0.42 - t) / 0.006))
        return on * (0.3 * partials(NOTES[i], 6, t) + 0.12 * noise())
      })
      expect(besideFile(moved(loop, semitones, ratio)).over).toBeLessThan(3)
    },
  )

  it.each([
    [3, 1],
    [0, 1 / 0.9],
    [-5, 1],
  ])(
    'moved by %i semitones and made %f as long has nothing of a held note with breath in it that was let go',
    (semitones, ratio) => {
      const loop = loopOf([0.5, 0.5, 0.5, 0.5], (t, i, noise) => {
        const on = Math.max(0, Math.min(1, t / 0.03, (0.4 - t) / 0.012))
        return on * (0.15 * partials(2 * NOTES[i], 14, t) + 0.03 * noise())
      })
      expect(besideFile(moved(loop, semitones, ratio)).over).toBeLessThan(3)
    },
  )

  it.each([
    [-5, 1],
    [5, 1],
    [0, 1 / 0.9],
  ])(
    'moved by %i semitones and made %f as long has bright noise that dies fast as loud as it was',
    (semitones, ratio) => {
      const loop = loopOf(new Array<number>(8).fill(0.273), (t, i, noise) => {
        const low = i % 4 === 0 ? 0.6 * wave(50 + 90 * Math.exp(-t / 0.02), t) : 0
        const bright = (i % 2 ? 0.15 : 0.22) * noise() * Math.exp(-t / 0.055)
        return low * Math.exp(-t / 0.12) + bright
      })
      const made = moved(loop, semitones, ratio)
      const highs = (x: Float32Array): Float32Array =>
        x.map((value, i) => (i > 1 ? value - 2 * x[i - 1] + x[i - 2] : 0))
      const { over, under } = besideFile({ ...made, out: highs(made.out), file: highs(made.file) })
      expect(over).toBeLessThan(1)
      expect(under).toBeLessThan(1)
    },
  )
})

describe('a tone that slides only in its last moment', () => {
  // It goes up by two semitones in the last 80 ms before the next stroke.
  const [gap, slides] = [0.4, 0.08]
  const note: Sound = (t) => {
    const past = Math.max(0, t - (gap - slides))
    const pace = Math.LN2 / 6 / slides
    return 0.3 * Math.sin(2 * Math.PI * 330 * (t - past + (Math.exp(pace * past) - 1) / pace))
  }

  it('is told from one that slides all the way, and from one that comes to its pitch', () => {
    const those = (sound: Sound): readonly Float32Array[] => [
      Float32Array.from({ length: framesOf(gap) }, (_, k) => sound(k / RATE, 0, () => 0)),
    ]
    const slideIn = (sound: Sound) => slideOf(those(sound), RATE, framesOf(0.06))
    expect(slideIn(note)).toBe('late')
    expect(slideIn((t) => 0.3 * wave(330 * (1 + 0.1 * t), t))).toBe('whole')
    expect(slideIn((t) => 0.3 * wave(330, t + 0.002 * Math.exp(-t / 0.03)))).toBeNull()
  })

  it.each([
    [0, 0.8],
    [0, 1.25],
    [-4, 1],
  ])('moved by %i semitones and made %f as long goes all the way', (semitones, ratio) => {
    const made = moved(loopOf([gap, gap, gap, gap], note), semitones, ratio)
    for (const { before } of ownFrames(made)) expect(before).toBeGreaterThan(framesOf(slides))
  })
})

it('hears a stroke that begins before it was found', () => {
  const noise = seededRandom(3, 'early')
  const ring = Float32Array.from({ length: framesOf(0.3) }, (_, k) => 0.1 * wave(98, k / RATE))
  expect(heardEarly([ring], RATE)).toBe(0)
  const early = framesOf(0.006)
  const from = ring.length - early
  const x = ring.map((value, i) => value + (i < from ? 0 : 0.3 * (2 * noise() - 1)))
  expect(Math.abs(heardEarly([x], RATE) - early)).toBeLessThanOrEqual(framesOf(0.001))
})
