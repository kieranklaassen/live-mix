import { describe, expect, it } from 'vitest'

import { seededRandom } from '../../core/clips/chance'
import { fitLoop } from '../fit'
import { cutLoop } from '../fit-cut'
import { judgeOf } from '../fit-judge'
import { endOf, through } from '../fit-moments'

const RATE = 48000
const framesOf = (seconds: number): number => Math.round(seconds * RATE)
const toDb = (power: number): number => 10 * Math.log10(power + 1e-20)
const up = (semitones: number): number => 2 ** (semitones / 12)

/** A loop of `count` strokes `gap` seconds apart: each a knock, and what `note` is from it on up to the next. */
function strokes(
  count: number,
  gap: number,
  note: (t: number, i: number) => number,
  hiss = 0,
): { readonly audio: Float32Array[]; readonly hits: number[] } {
  const chance = seededRandom(7, 'strokes')
  const hits = Array.from({ length: count }, (_, i) => 0.05 + i * gap)
  const x = new Float32Array(framesOf(count * gap))
  hits.forEach((hit, i) => {
    for (let k = 0; k < framesOf(gap); k += 1) {
      const t = k / RATE
      const knock = 0.2 * (2 * chance() - 1) * Math.exp(-t / 0.003)
      x[(framesOf(hit) + k) % x.length] = knock + note(t, i) + hiss * (2 * chance() - 1)
    }
  })
  return { audio: [x], hits }
}

const moved = (
  { audio, hits }: ReturnType<typeof strokes>,
  semitones: number,
  ratio: number,
): Float32Array =>
  fitLoop(
    audio,
    RATE,
    { beats: 8, ratio, semitones, how: 'cut', said: '' },
    { seconds: (audio[0].length / RATE) * ratio },
    hits,
  )[0]

/** What is near `hz` in `x` about second `at`, through a bell-shaped window of `seconds`. */
function heard(
  x: Float32Array,
  hz: number,
  at: number,
  seconds: number,
): { re: number; im: number; level: number } {
  const size = framesOf(seconds)
  const from = framesOf(at) - (size >> 1)
  let [re, im, weight] = [0, 0, 0]
  for (let i = 0; i < size; i += 1) {
    const w = 0.5 - 0.5 * Math.cos((2 * Math.PI * (i + 0.5)) / size)
    const value = w * x[(((from + i) % x.length) + x.length) % x.length]
    const angle = (2 * Math.PI * hz * (from + i)) / RATE
    re += value * Math.cos(angle)
    im -= value * Math.sin(angle)
    weight += w
  }
  return { re, im, level: toDb((re * re + im * im) / (weight * weight)) }
}

/** How far in cents what sounds near `hz` is from it, over 30 ms about second `at`. */
function centsOff(x: Float32Array, hz: number, at: number): number {
  const [one, other] = [at - 0.002, at + 0.002].map((t) => heard(x, hz, t, 0.026))
  const gained = Math.atan2(
    other.im * one.re - other.re * one.im,
    other.re * one.re + other.im * one.im,
  )
  return 1200 * Math.log2(1 + gained / (2 * Math.PI * hz * 0.004))
}

const levelOf = (x: Float32Array, from: number, to: number): number => {
  const those = x.subarray(framesOf(from), framesOf(to))
  return toDb(those.reduce((sum, value) => sum + value ** 2, 0) / those.length)
}

/** Where what is heard `t` seconds after a stroke was before: the first 60 ms stay, and the rest is made longer evenly. */
const cameFrom = (t: number, gap: number, was: number): number =>
  t < 0.06 ? t : 0.06 + ((t - 0.06) * (was - 0.06)) / (gap - 0.06)

describe('a note that slides to another', () => {
  // It holds for 120 ms, and then goes by 1.2 cents in every millisecond, which is an octave in a second.
  const [gap, first, still] = [0.42, 220, 0.12]
  const hzAt = (t: number, way: number): number => first * 2 ** (way * Math.max(0, t - still))
  /** How many waves it has gone through by then: what its frequency adds up to. */
  const wavesBy = (t: number, way: number): number => {
    const slid = (2 ** (way * Math.max(0, t - still)) - 1) / (way * Math.LN2)
    return first * (Math.min(t, still) + slid)
  }
  const partials = [1, 2, 3, 4, 5, 6]

  it.each([
    [3, 1, 'down', 0],
    [3, 1, 'up', 0.03],
    [-2, 1, 'down', 0.03],
    [0, 1.15, 'up', 0.03],
    [0, 0.85, 'down', 0.03],
  ])(
    'moved by %i semitones and made %f as long slides %s all the way, in noise of %f, and is heard once',
    (semitones, ratio, direction, hiss) => {
      const way = direction === 'up' ? 1 : -1
      const note = (t: number): number => {
        const waves = 2 * Math.PI * wavesBy(t, way)
        return partials.reduce((sum, k) => {
          return sum + (0.25 / k) * Math.exp(-2 * t * (1 + k / 5)) * Math.sin(k * waves)
        }, 0)
      }
      const loop = strokes(6, gap, note, hiss)
      const out = moved(loop, semitones, ratio)
      const [by, long] = [up(semitones), gap * ratio]
      loop.hits.slice(0, -1).forEach((hit, i) => {
        // Up to where it changes over to how it lies under the next stroke.
        for (let t = 0.07; t < long - 0.026; t += 0.01) {
          const hz = by * hzAt(by * cameFrom(t, long, gap / by), way)
          const name = `${t.toFixed(2)} s after stroke ${i}`
          // It is no more than 25 ms from its even place: near a stroke it lies as it does in the file.
          expect(Math.abs(centsOff(out, hz, hit * ratio + t)), name).toBeLessThan(25 * 1.2)
          const { level } = heard(out, hz, hit * ratio + t, 0.05)
          for (const beside of [0.6, 0.7, 1.4, 1.5]) {
            const other = heard(out, hz * beside, hit * ratio + t, 0.05).level
            expect(other - level, `${name}, ${beside} times as high`).toBeLessThan(-20)
          }
        }
      })
    },
  )
})

describe('a note that is over before the next stroke', () => {
  // Two partials, let go from 0.2 s on and gone 20 ms later.
  const gap = 0.4
  const note = (t: number): number => {
    const gone = Math.min(1, Math.max(0, (t - 0.2) / 0.02))
    const tone = Math.sin(2 * Math.PI * 220 * t) + Math.sin(2 * Math.PI * 331 * t)
    return 0.15 * tone * (0.5 + 0.5 * Math.cos(Math.PI * gone))
  }
  const loop = strokes(6, gap, note)

  /** The seconds after a stroke when `x` has fallen by `down` dB for good, in steps of a millisecond. */
  const fallenAt = (x: Float32Array, stroke: number, long: number, down: number): number => {
    const loud = levelOf(x, stroke + 0.07, stroke + 0.12)
    for (let t = long - 0.02; t > 0.06; t -= 0.001) {
      if (levelOf(x, stroke + t - 0.0025, stroke + t + 0.0025) > loud - down) return t
    }
    return 0
  }

  it.each([
    [3, 1],
    [-3, 1],
    [0, 1.2],
    [0, 0.83],
    [2, 1.1],
  ])(
    'moved by %i semitones and made %f as long is over at its place on the beat, and then it is silent',
    (semitones, ratio) => {
      const out = moved(loop, semitones, ratio)
      const wasFast = fallenAt(loop.audio[0], 0.05, gap, 25) - fallenAt(loop.audio[0], 0.05, gap, 3)
      loop.hits.slice(0, -1).forEach((hit, i) => {
        const [stroke, long] = [hit * ratio, gap * ratio]
        const place = fallenAt(out, stroke, long, 6)
        expect(Math.abs(place - 0.21 * ratio), `its place after stroke ${i}`).toBeLessThan(0.008)
        const fast = fallenAt(out, stroke, long, 25) - fallenAt(out, stroke, long, 3)
        // It took 10 ms, and is measured in steps of a millisecond.
        expect(fast - wasFast, `how much longer it takes after stroke ${i}`).toBeLessThan(0.009)
        const rang = levelOf(out, stroke + 0.07, stroke + 0.12)
        for (let t = 0.21 * ratio + 0.04; t < long - 0.006; t += 0.005) {
          const is = levelOf(out, stroke + t, stroke + t + 0.005)
          expect(is - rang, `${t.toFixed(3)} s after stroke ${i}`).toBeLessThan(-60)
        }
      })
    },
  )
})

describe('a stroke that is found late', () => {
  it.each([1.1, 0.9])('made %f as long keeps the wave that came before it', (ratio) => {
    // A low note struck every 0.4 s, and each stroke is said to be 9 ms after it begins.
    const [gap, late] = [0.4, framesOf(0.009)]
    const { audio, hits } = strokes(6, gap, (t, i) => {
      const hz = [55, 62, 73][i % 3]
      return 0.4 * Math.sin(2 * Math.PI * hz * t) * Math.exp(-t / 0.12)
    })
    const ats = hits.map((hit) => framesOf(hit) + late)
    const found = ats.map((at) => ({ at, struck: true }))
    const [out] = cutLoop(audio, RATE, found, framesOf(6 * gap * ratio))
    ats.slice(1).forEach((at, i) => {
      const near = Math.round(at * ratio)
      const isKept = (place: number): boolean =>
        audio[0]
          .subarray(at - late + 48, at)
          .every((value, k) => out[place - late + 48 + k] === value)
      const places = Array.from({ length: 97 }, (_, k) => near - 48 + k)
      expect(places.some(isKept), `before stroke ${i + 1}`).toBe(true)
    })
  })
})

describe('a tone that trembles', () => {
  it('moved up by 5 semitones has no hole where long pieces would take it for several', () => {
    // Six harmonics that go up and down by 70 cents, six times in a second.
    const [gap, semitones] = [0.5, 5]
    const [wide, times] = [0.04, 6]
    const turned = (t: number): number =>
      210 * (t - (wide / (2 * Math.PI * times)) * (Math.cos(2 * Math.PI * times * t) - 1))
    const loop = strokes(4, gap, (t) =>
      [1, 2, 3, 4, 5, 6].reduce((sum, k) => sum + 0.1 * Math.sin(2 * Math.PI * k * turned(t)), 0),
    )
    const out = moved(loop, semitones, 1)
    const levels = loop.hits.slice(0, -1).flatMap((hit) =>
      Array.from({ length: 36 }, (_, k) => {
        const at = hit + 0.07 + k * 0.01
        return { at: at - hit, level: levelOf(out, at, at + 0.02) }
      }),
    )
    const middle = levels.map(({ level }) => level).sort((a, b) => a - b)[levels.length >> 1]
    for (const { at, level } of levels) {
      expect(level - middle, `${at.toFixed(2)} s after its stroke`).toBeGreaterThan(-3)
    }
  })
})

describe('the end of a sound, and what is due where', () => {
  const slice = { start: 0, end: framesOf(0.4), long: framesOf(0.5), kept: framesOf(0.06) }
  const sound = (level: (t: number) => number): Float32Array[] => [
    Float32Array.from({ length: slice.end }, (_, i) => {
      return level(i / RATE) * Math.sin((2 * Math.PI * 300 * i) / RATE)
    }),
  ]

  it('is where it falls and stays silent, and its place is as much later as the slice is longer', () => {
    const knots = endOf(
      sound((t) => (t < 0.2 ? 0.5 : 0)),
      RATE,
      slice,
    )
    expect(knots).toHaveLength(2)
    const [before, after] = knots
    expect(before.at).toBeLessThan(framesOf(0.2))
    expect(before.at).toBeGreaterThan(framesOf(0.14))
    expect(after.at).toBeGreaterThan(framesOf(0.2))
    expect(after.at).toBeLessThan(framesOf(0.22))
    const place = through([{ at: 0, place: 0 }, ...knots, { at: slice.end, place: slice.long }])
    const falls = Array.from({ length: slice.long }, (_, i) => i).find(
      (i) => place(i) >= framesOf(0.2),
    )
    expect(Math.abs((falls ?? 0) - framesOf(0.25))).toBeLessThan(framesOf(0.005))
    expect(place(before.place + 100) - place(before.place)).toBe(100)
  })

  it.each([
    ['rings on up to the next stroke', () => 0.5],
    ['dies away', (t: number) => 0.5 * Math.exp(-t / 0.05)],
    ['stops and comes back', (t: number) => (t > 0.15 && t < 0.25 ? 0 : 0.5)],
    ['is over with the next stroke', (t: number) => (t < 0.395 ? 0.5 : 0)],
  ])('is not there for one that %s', (_, level) => {
    expect(endOf(sound(level), RATE, slice)).toEqual([])
  })
})

describe('how far a ring strays from the file', () => {
  const tone = (hz: number, level: number, turn: number): Float32Array[] => [
    Float32Array.from({ length: framesOf(0.4) }, (_, i) => {
      return level * Math.sin((2 * Math.PI * hz * i) / RATE + turn)
    }),
  ]
  const file = tone(440, 0.5, 0)
  const strays = judgeOf(RATE)
  const from = (made: Float32Array[]): number => strays(file, made, framesOf(0.06), (at) => at)

  it('is nothing for the same tone at another place of its wave', () => {
    expect(from(tone(440, 0.5, 2))).toBeLessThan(0.01)
  })

  it('is half of it for one half as loud, and more for one that is bent by a third of a semitone or gone', () => {
    expect(from(tone(440, 0.25, 1))).toBeCloseTo(0.5, 2)
    expect(from(tone(440 * up(1 / 3), 0.5, 1))).toBeGreaterThan(0.7)
    expect(from(tone(440, 0, 0))).toBeCloseTo(1, 2)
  })
})
