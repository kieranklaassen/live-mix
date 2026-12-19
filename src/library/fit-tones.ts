// The tones of what rings on after a stroke: which they are, what they sound
// like without what is no tone, and how they would go on if no other stroke came.
//
// A partial is a tone or not by how far it stands above what lies about it.
// What is no tone, noise and hiss, has no phase to keep, and turned piece by
// piece it would be another noise. So a ring is split into the two where it has
// some of both, and each is laid in its own way.

import {
  type Frame,
  frameOf,
  movedOn,
  partialsOf,
  powerOf,
  readerOf,
  type Spectra,
  turn,
  type Turns,
} from './fit-partials'
import { crossed } from './fit-round'

/**
 * A tone stands so much above what lies about it, as a power: 12 dB. In 48 slices
 * of noise nothing did, and of what rings on after a note 89 parts in 100 or more.
 */
const STANDS = 10 ** 1.2
/** What lies about it: so many bins to each side, of a transform no longer than the piece. */
const ABOUT = 12
/** Of the tones and what is no tone, one that is 20 dB under the other goes along with it. */
const LEAST = 1e-2
/**
 * Two tones are told from one that glides or trembles by what lies between them,
 * which is 10 dB under the softer one. Neither is 15 dB under the loudest.
 */
const PARTED = 0.1
const LOUD = 0.03
/**
 * What lies as near to a tone as this goes along with it, in Hz and as a part of
 * the tone: a tone that glides or trembles is as wide as that, and split it
 * would sound twice.
 */
const BESIDE_HZ = 140
const BESIDE = 0.12
/** A ring that goes on may be so much louder than it was, as a power: 3 dB, as two partials that beat are. */
const LET_GO = 2

export type Reader = ReturnType<typeof readerOf>

/** Where a piece can lie in a slice, counted from its stroke, and hold nothing of either stroke. */
export interface Room {
  readonly lowest: number
  readonly highest: number
  /** How long a piece is. */
  readonly length: number
}

/** Multiplies the bins of a piece, and those that mirror them, by `gains`. */
function louder({ re, im }: Spectra, gains: Float64Array): void {
  const size = re[0].length
  for (const part of [...re, ...im]) {
    for (let k = 0; k < gains.length; k += 1) part[k] *= gains[k]
    for (let k = gains.length; k < size; k += 1) part[k] *= gains[size - k]
  }
}

export function copyPiece({ re, im }: Spectra, into: Spectra): void {
  re.forEach((part, pair) => into.re[pair].set(part))
  im.forEach((part, pair) => into.im[pair].set(part))
}

/**
 * What lays pieces of a sound one over the other, each about the frame it is
 * given, and tells what they make from frame `from` to `to`.
 */
export function layer({ fft, window, channels }: Reader, from: number, to: number) {
  const size = window.length
  const out = Array.from({ length: channels }, () => new Float32Array(to))
  const weight = new Float64Array(to)
  return {
    lay: (at: number, { re, im }: Spectra): void => {
      const begins = at - size / 2
      const first = Math.max(0, from - begins)
      const last = Math.min(size, to - begins)
      for (let i = first; i < last; i += 1) weight[begins + i] += window[i] * window[i]
      re.forEach((real, pair) => {
        fft.inverse(real, im[pair])
        for (const [c, made] of [real, im[pair]].entries()) {
          if (2 * pair + c >= channels) continue
          const x = out[2 * pair + c]
          for (let i = first; i < last; i += 1) x[begins + i] += window[i] * made[i]
        }
      })
    },
    made: (): readonly Float32Array[] => {
      for (const x of out) {
        for (let i = from; i < to; i += 1) x[i] = weight[i] > 1e-3 ? x[i] / weight[i] : 0
      }
      return out
    },
  }
}

/** The bins of the tones as ones among noughts, with what is beside each. */
function withBeside(tones: Float64Array, hz: number): Float64Array {
  const mask = tones.slice()
  const beside = (from: number, to: number): boolean =>
    Math.abs(from - to) * hz <= Math.max(BESIDE_HZ, BESIDE * from * hz)
  for (const by of [1, -1]) {
    let tone = -1
    for (let k = by > 0 ? 0 : mask.length - 1; k >= 0 && k < mask.length; k += by) {
      if (tones[k] > 0) tone = k
      if (tone >= 0 && beside(tone, k)) mask[k] = 1
    }
  }
  return mask
}

/** The tones of what rings on. */
interface Tones {
  /** Their bins, as ones among noughts: all of them where the rest is not worth it. */
  readonly mask: Float64Array
  /** How far the two that lie nearest are from each other, in Hz. */
  readonly apart: number
}

/** What is told of the tones of what rings on, and null where there are none to speak of. */
export function tonesOf(
  { empty, read }: Reader,
  sampleRate: number,
  { lowest, highest, length }: Room,
): Tones | null {
  const piece = empty()
  const size = piece.re[0].length
  const bins = size / 2 + 1
  const power = new Float64Array(bins)
  const sum = new Float64Array(bins)
  const late = [highest - length / 4, highest]
  const looks = highest - lowest > length / 2 ? [lowest, (lowest + highest) >> 1, ...late] : late
  for (const at of looks) {
    read(at, piece)
    powerOf(piece, power)
    for (let k = 0; k < bins; k += 1) sum[k] += power[k]
  }
  // The logarithms of the powers added up, for the middle of those about a peak.
  const logs = new Float64Array(bins + 1)
  for (let k = 0; k < bins; k += 1) logs[k + 1] = logs[k] + Math.log(sum[k] + 1e-30)
  const wide = Math.round((ABOUT * size) / length)
  const { begins, peaks } = partialsOf(sum)
  const mask = new Float64Array(bins)
  const loud = LOUD * sum.reduce((most, value) => Math.max(most, value), 0)
  let apart = Infinity
  let before = -1
  let tonal = 0
  let rest = 0
  peaks.forEach((peak, p) => {
    const to = p + 1 < begins.length ? begins[p + 1] : bins
    let its = 0
    for (let k = begins[p]; k < to; k += 1) its += sum[k]
    const [low, high] = [Math.max(0, peak - wide), Math.min(bins, peak + wide + 1)]
    if (sum[peak] >= STANDS * Math.exp((logs[high] - logs[low]) / (high - low))) {
      mask.fill(1, begins[p], to)
      tonal += its
      if (sum[peak] < loud) return
      const between = before < 0 ? 1 : sum[begins[p]] / Math.min(sum[before], sum[peak])
      if (between < PARTED) apart = Math.min(apart, ((peak - before) * sampleRate) / size)
      before = peak
    } else rest += its
  })
  if (tonal <= LEAST * (tonal + rest)) return null
  const isAll = rest <= LEAST * (tonal + rest)
  return { mask: isAll ? mask.fill(1) : withBeside(mask, sampleRate / size), apart }
}

/** Where the strongest tone is looked for, in Hz, and how far from one it was at: some two semitones. */
const LOWEST_HZ = 30
const HIGHEST_HZ = 5000
const NEAR = 1.15
/** A tone has its power in a few bins, and noise has it anywhere: no less than this part of all is in so many on each side of its peak. */
const ITS_PART = 0.2
const ITS_BINS = 3

/**
 * How high the strongest tone of `x` is in the `length` frames from `at` on, or
 * the strongest of those about the pitch `near` where that is not 0. How far its
 * wave has come `by` frames later tells that far better than its bin. It is no
 * number where nothing stands out as a tone does.
 */
export function toneAt(
  x: Float32Array,
  sampleRate: number,
  at: number,
  length: number,
  by: number,
  near: number,
): number {
  const size = 2 ** Math.ceil(Math.log2(length))
  const reader = readerOf([x], frameOf(size, length))
  const [one, two] = [reader.empty(), reader.empty()]
  reader.read(at + length / 2, one)
  reader.read(at + by + length / 2, two)
  const power = new Float64Array(size / 2 + 1)
  powerOf(one, power)
  const [low, high] = near === 0 ? [LOWEST_HZ, HIGHEST_HZ] : [near / NEAR, near * NEAR]
  let bin = Math.round((low * size) / sampleRate)
  for (let k = bin; k <= (high * size) / sampleRate; k += 1) if (power[k] > power[bin]) bin = k
  let its = 0
  let all = 0
  power.forEach((value, k) => {
    all += value
    if (Math.abs(k - bin) <= ITS_BINS) its += value
  })
  if (its < ITS_PART * all) return NaN
  const [a, b, c, d] = [one.re[0][bin], one.im[0][bin], two.re[0][bin], two.im[0][bin]]
  const turned = Math.atan2(d * a - c * b, c * a + d * b) / (2 * Math.PI)
  const waves = (bin * by) / size
  return ((turned - Math.round(turned - waves)) * sampleRate) / by
}

/** What a sound is with nothing but the bins of `mask`, up to frame `to`. */
export function onlyTones(
  reader: Reader,
  mask: Float64Array,
  { lowest, length }: Pick<Room, 'lowest' | 'length'>,
  to: number,
): readonly Float32Array[] {
  const piece = reader.empty()
  const { lay, made } = layer(reader, 0, to)
  for (let at = lowest; at < to + length / 4; at += length / 2) {
    reader.read(at, piece)
    louder(piece, mask)
    lay(at, piece)
  }
  return made()
}

/**
 * What rings on in a slice as it would go on past frame `count - leads` of it,
 * for `more` frames past its end, if no other stroke came: each partial goes on
 * in its wave, and dies away as fast as it did.
 */
export function goneOn(
  sound: readonly Float32Array[],
  frame: Frame,
  length: number,
  leads: number,
  more: number,
): readonly Float32Array[] {
  const count = sound[0].length
  const reader = readerOf(sound, frame)
  const highest = count - leads - length / 2
  const [last, before] = [reader.empty(), reader.empty()]
  reader.read(highest, last)
  reader.read(highest - length / 4, before)
  const bins = last.re[0].length / 2 + 1
  const [is, was] = [new Float64Array(bins), new Float64Array(bins)]
  powerOf(last, is)
  powerOf(before, was)
  const { begins } = partialsOf(is)
  // How far each partial moves on in a quarter of a piece, and what is left of it then: twice that for half a piece.
  const { re, im } = movedOn(last, before, begins, begins)
  const count2 = begins.length
  const turns: Turns = { cos: new Float64Array(count2), sin: new Float64Array(count2) }
  const left = new Float64Array(bins)
  begins.forEach((begin, p) => {
    const end = p + 1 < begins.length ? begins[p + 1] : bins
    let [now, then] = [0, 0]
    for (let k = begin; k < end; k += 1) {
      now += is[k]
      then += was[k]
    }
    const angle = 2 * Math.atan2(im[p], re[p])
    turns.cos[p] = Math.cos(angle)
    turns.sin[p] = Math.sin(angle)
    left.fill(now < then ? now / then : 1, begin, end)
  })
  const to = Math.ceil(count + more)
  const { lay, made } = layer(reader, count - 2 * leads, to)
  const piece = reader.empty()
  copyPiece(last, piece)
  lay(highest, piece)
  for (let at = highest + length / 2; at < to + length / 4; at += length / 2) {
    turn(last, begins, turns)
    louder(last, left)
    copyPiece(last, piece)
    lay(at, piece)
  }
  return made()
}

/**
 * How long before the next stroke it is heard already, in steps of `step` frames
 * and no more than `most`: a hit is found a wave late at times, and that wave is
 * the stroke's. The sound is louder there than what would have gone on, and is
 * not that.
 */
export function heardEarly(
  sound: readonly Float32Array[],
  on: readonly Float32Array[],
  step: number,
  most: number,
): number {
  const count = sound[0].length
  let [is, goes, found] = [0, 0, 0]
  for (let back = step; back <= most; back += step) {
    let apart = 0
    sound.forEach((x, c) => {
      for (let i = count - back; i < count - back + step; i += 1) {
        is += x[i] * x[i]
        goes += on[c][i] * on[c][i]
        apart += (x[i] - on[c][i]) ** 2
      }
    })
    if (is > 1.5 * goes && apart > (0.5 * goes * step) / back) found = back
  }
  return found
}

/**
 * What rings on as it is in the file up to frame `at`, and as it would have gone
 * on from there, with a crossfade of `fade` frames before. A note that was let go
 * by then, over the last `back` frames, does not go on.
 */
export function joined(
  sound: readonly Float32Array[],
  on: readonly Float32Array[],
  at: number,
  fade: number,
  back: number,
): readonly Float32Array[] {
  let [is, goes] = [0, 0]
  sound.forEach((x, c) => {
    for (let i = at - back; i < at; i += 1) {
      is += x[i] * x[i]
      goes += on[c][i] * on[c][i]
    }
  })
  const gain = goes > 0 ? Math.min(1, Math.sqrt((LET_GO * is) / goes)) : 1
  return sound.map((x, c) => {
    const y = on[c].map((value) => gain * value)
    y.set(x.subarray(0, at - fade))
    for (let i = at - fade; i < at; i += 1) {
      const w = crossed(i - at + fade, fade)
      y[i] = (1 - w) * x[i] + w * y[i]
    }
    return y
  })
}
