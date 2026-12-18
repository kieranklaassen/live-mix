// What rings on after a stroke, made of the two ways in which it was laid: each
// partial from the one in which it strays less from the file.
//
// Long pieces tell the notes of a chord from each other, and tear a tone that
// trembles or glides. Short ones follow such a tone, and take two notes that lie
// near each other for one, which puts both out of tune. Where a voice trembles
// over a chord, each way is right for one of the two.

import { judgeOf, momentOf, type Strays } from './fit-judge'
import { readerOf } from './fit-partials'
import { LONG_PIECE_SECONDS } from './fit-ring'
import { onlyTones } from './fit-tones'

/** A partial is taken from the second way where it strays clearly less there: by this part of it, as a power. */
const CLEARLY = 0.64
/**
 * And only where neither it nor what lies this near it strays more than so many
 * times as much in moments as long as a long piece. In a shorter moment two notes
 * some 25 Hz apart are one that beats, and laid out of tune they beat more like
 * the file than laid in tune.
 */
const NO_WORSE = 1.5
const NEAR_HZ = 30
/** What the second way changes begins over this time after what is copied, and is over by the end of the slice. */
const FADE_SECONDS = 0.003

/**
 * What makes one ring of two: `made`, which strays from the file as `first`
 * says, and `again`, the same slice laid in the second way. `kept` and `dueAt`
 * are what the judge was told of them.
 */
export function eitherOf(sampleRate: number) {
  const [strays, finer] = [judgeOf(sampleRate), judgeOf(sampleRate, LONG_PIECE_SECONDS)]
  const { frame, length } = momentOf(sampleRate)
  const fade = Math.round(FADE_SECONDS * sampleRate)
  const near = Math.round((NEAR_HZ * frame.window.length) / sampleRate)
  return (
    file: readonly Float32Array[],
    [made, again]: readonly [Float32Array[], Float32Array[]],
    first: Strays,
    kept: number,
    dueAt: (place: number) => number,
  ): Float32Array[] => {
    const second = strays(file, again, kept, dueAt)
    const [was, is] = [made, again].map((ring) => finer(file, ring, kept, dueAt).bins)
    // The bins of a longer moment are as wide, or a whole part of that.
    const by = (was.length - 1) / (first.bins.length - 1)
    const isWorse = first.bins.map((_, k) => (is[k * by] > NO_WORSE * was[k * by] ? 1 : 0))
    const mask = first.bins.map((off, k) => {
      const beside = isWorse.subarray(Math.max(0, k - near), k + near + 1)
      return second.bins[k] < CLEARLY * off && !beside.includes(1) ? 1 : 0
    })
    const apart = made.map((x, c) => again[c].map((value, i) => value - x[i]))
    const long = made[0].length
    const those = onlyTones(readerOf(apart, frame), mask, { lowest: length / 2, length }, long)
    return made.map((x, c) => {
      const y = x.slice()
      for (let i = kept; i < long - fade; i += 1) {
        y[i] += Math.min(1, (i - kept) / fade, (long - fade - i) / fade) * those[c][i]
      }
      return y
    })
  }
}
