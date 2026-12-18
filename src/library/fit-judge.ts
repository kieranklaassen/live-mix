// How far what was laid after a stroke strays from the file: how much of its
// tones is not what the file has at the place that is due there.
//
// Where in its wave a partial is does not count, for at another length it is
// another place. So each partial of the file is first turned until it lies with
// what was laid as well as it can. What is over then is a tone that is bent, that
// is louder or softer than it was, that beats where it did not, or that is gone.

import { type Frame, frameOf, partialsOf, powerOf, readerOf, type Spectra } from './fit-partials'

/** How long a moment is: long enough to tell most partials from each other. */
const MOMENT_SECONDS = 0.1
/** The last moment ends so long before the next stroke, where the ring has gone over to the file. */
const LAST_SECONDS = 0.013
/** A partial counts when it is no more than 15 dB under the loudest one of its moment, as a power. */
const COUNTS = 0.03
/** What strays in a moment that is 30 dB under the loudest one, as a power, counts half. */
const SOFT = 1e-3

/** What of a partial, the bins `from` to `to`, is in both of two pieces, whatever its turn in each. */
function inBoth(a: Spectra, b: Spectra, from: number, to: number): number {
  const size = a.re[0].length
  let [re, im] = [0, 0]
  for (let pair = 0; pair < a.re.length; pair += 1) {
    const [ar, ai, br, bi] = [a.re[pair], a.im[pair], b.re[pair], b.im[pair]]
    for (let k = from; k < to; k += 1) {
      const m = (size - k) & (size - 1)
      re += ar[k] * br[k] + ai[k] * bi[k] + ar[m] * br[m] + ai[m] * bi[m]
      im += ai[k] * br[k] - ar[k] * bi[k] - ai[m] * br[m] + ar[m] * bi[m]
    }
  }
  return Math.hypot(re, im)
}

/** The sum of the bins of each partial of `power`. */
const sums = (power: Float64Array, begins: Int32Array): number[] =>
  Array.from(begins, (begin, p) => {
    const end = p + 1 < begins.length ? begins[p + 1] : power.length
    let sum = 0
    for (let k = begin; k < end; k += 1) sum += power[k]
    return sum
  })

/** What a moment of `seconds` is cut out with, and how many frames it is long. */
export function momentOf(
  sampleRate: number,
  seconds = MOMENT_SECONDS,
): { readonly frame: Frame; readonly length: number } {
  const length = 4 * Math.round((seconds * sampleRate) / 4)
  return { frame: frameOf(2 ** Math.ceil(Math.log2(length)), length), length }
}

/** How far a ring strays from the file. */
export interface Strays {
  /** Over all its moments: 0 where it is the file's all along, and 1 where as much of it is not the file's as the file has. */
  readonly far: number
  /** And bin by bin of a moment: how much there is not the file's of the partials it was of, all moments together. */
  readonly bins: Float64Array
}

/**
 * What tells how far a ring strays, looked at in moments of `seconds`. `made` is
 * the whole slice as it was laid, of which the first `kept` frames are copied,
 * and `dueAt` the frame of the file due at each of its own.
 */
export function judgeOf(sampleRate: number, seconds = MOMENT_SECONDS) {
  const { frame, length } = momentOf(sampleRate, seconds)
  const half = length / 2
  const last = half + Math.round(LAST_SECONDS * sampleRate)
  return (
    file: readonly Float32Array[],
    made: readonly Float32Array[],
    kept: number,
    dueAt: (place: number) => number,
  ): Strays => {
    const [ofFile, ofMade] = [readerOf(file, frame), readerOf(made, frame)]
    const [was, is] = [ofFile.empty(), ofMade.empty()]
    const power = new Float64Array(frame.window.length / 2 + 1)
    const bins = new Float64Array(power.length)
    const moments: { readonly strays: number; readonly has: number }[] = []
    for (let at = Math.max(kept, half); at <= made[0].length - last; at += half / 2) {
      const due = Math.round(dueAt(at))
      ofFile.read(Math.max(half, Math.min(file[0].length - half, due)), was)
      ofMade.read(at, is)
      powerOf(was, power)
      const { begins } = partialsOf(power)
      const had = sums(power, begins)
      powerOf(is, power)
      const has = sums(power, begins)
      const loudest = Math.max(...had)
      let [strays, all] = [0, 0]
      begins.forEach((begin, p) => {
        const end = p + 1 < begins.length ? begins[p + 1] : power.length
        const off = Math.max(0, had[p] + has[p] - 2 * inBoth(was, is, begin, end))
        for (let k = begin; k < end; k += 1) bins[k] += off
        if (had[p] < COUNTS * loudest) return
        strays += off
        all += had[p]
      })
      moments.push({ strays, has: all })
    }
    const loudest = Math.max(0, ...moments.map(({ has }) => has))
    if (loudest === 0) return { far: 0, bins }
    const parts = moments.map(({ strays, has }) => strays / (has + SOFT * loudest))
    return { far: Math.sqrt(parts.reduce((sum, part) => sum + part, 0) / parts.length), bins }
  }
}
