// The movement of a string of Solo Cello, as its display works it out from
// what the device reports: one period of the wave that leaves the bow for the
// bridge, in 32 parts. A string between two ends is that wave on its way out
// less the same wave on its way back, so the 32 parts hold every shape the
// string takes in a period: the one corner that runs round it while the bow
// sings, two or three of them when it slips more often, the two that part
// where a finger plucked it.
//
// The device says it 30 times a second, each time from another moment of the
// period. Every wave is turned until its first partial stands where that of
// the last one stood, and the display then lets it go round once in a second
// or so: a light that flashes in step with the string would show it like that.

import { clamp, lerp } from '../display-kit'
import { CELLO, type BowedSize } from './bowed-sizes'

export const PARTS = 32
export const STRINGS = 4
/** The open strings of the cello, C, G, D and A. */
export const OPEN_HZ = CELLO.openHz

export const wrap = (phase: number): number => phase - Math.floor(phase)

type Places = Pick<BowedSize, 'bow' | 'pluck'>
const reach = (of: Places, plucked: boolean) => (plucked ? of.pluck : of.bow)
/** Where the bow stands on an open string, as a share of it from the bridge: `stands` for a bow and for a plucking finger. */
export function bowStands(place: number, plucked: boolean, of: Places = CELLO): number {
  const [far, near] = reach(of, plucked)
  return far * near ** place
}
/** The setting of Bow place at which the bow stands there. */
export function placeOf(stands: number, plucked: boolean, of: Places = CELLO): number {
  const [far, near] = reach(of, plucked)
  return clamp(Math.log(stands / far) / Math.log(near), 0, 1)
}

/** The wave turned back by as much as its first partial stands ahead. */
export function inStep(wave: ArrayLike<number>): Float32Array {
  let re = 0
  let im = 0
  for (let n = 0; n < PARTS; n++) {
    re += wave[n] * Math.cos((2 * Math.PI * n) / PARTS)
    im -= wave[n] * Math.sin((2 * Math.PI * n) / PARTS)
  }
  const ahead = (-Math.atan2(im, re) / (2 * Math.PI)) * PARTS
  const out = new Float32Array(PARTS)
  for (let n = 0; n < PARTS; n++) {
    const at = (((n + ahead) % PARTS) + PARTS) % PARTS
    const below = Math.floor(at)
    out[n] = lerp(wave[below % PARTS], wave[(below + 1) % PARTS], at - below)
  }
  return out
}

/** The wave of a string that slips once a period under a bow drawn down: it climbs evenly and falls at once. */
export const oneCorner = (): Float32Array =>
  inStep(Float32Array.from({ length: PARTS }, (_, n) => (n + 0.5) / PARTS - 0.5))

/** How far the string has gone, from how fast it goes: the running sum of the wave about its mean, one more than its parts. */
export function gone(wave: ArrayLike<number>): Float32Array {
  let mean = 0
  for (let n = 0; n < PARTS; n++) mean += wave[n] / PARTS
  const sum = new Float32Array(PARTS + 1)
  for (let n = 0; n < PARTS; n++) sum[n + 1] = sum[n] + (wave[n] - mean) / PARTS
  return sum
}

function read(sum: Float32Array, phase: number): number {
  const at = wrap(phase) * PARTS
  const below = Math.min(PARTS - 1, Math.floor(at))
  return lerp(sum[below], sum[below + 1], at - below)
}

/** How far aside the string stands, `x` of its sounding length from the bridge, at `phase` of its period. */
export const aside = (sum: Float32Array, x: number, phase: number): number =>
  read(sum, phase + x / 2) - read(sum, phase - x / 2)

/** How fast it goes there, in the wave's own unit: metres a second. */
export function speedAt(wave: ArrayLike<number>, x: number, phase: number): number {
  const at = (p: number) => wave[Math.floor(wrap(p) * PARTS) % PARTS]
  return at(phase + x / 2) - at(phase - x / 2)
}

/** The furthest the string goes from its rest at any place and any time. */
export function widest(sum: Float32Array): number {
  let most = 0
  let least = 0
  for (const value of sum) {
    most = Math.max(most, value)
    least = Math.min(least, value)
  }
  return most - least
}

export interface Corner {
  /** Where in the period it leaves the bridge. */
  phase: number
  /** How sharp it is, beside the sharpest. */
  share: number
}

/** The corners of the string: where its wave jumps. At most three, and none that a smooth wave has. */
export function cornersOf(wave: ArrayLike<number>): Corner[] {
  const jump = (n: number) => Math.abs(wave[(n + 2) % PARTS] - wave[(n + PARTS - 1) % PARTS])
  let most = 0
  let mean = 0
  for (let n = 0; n < PARTS; n++) {
    most = Math.max(most, jump(n))
    mean += jump(n) / PARTS
  }
  if (!(most > 1.9 * mean)) return []
  const found: Corner[] = []
  for (let n = 0; n < PARTS; n++) {
    const here = jump(n)
    if (here < 0.5 * most) continue
    const [before, after] = [jump((n + PARTS - 1) % PARTS), jump((n + 1) % PARTS)]
    if (here < before || here <= after) continue
    const near = (after - before) / (2 * (2 * here - before - after) + 1e-9)
    found.push({ phase: wrap((n + 1 + clamp(near, -0.5, 0.5)) / PARTS), share: here / most })
  }
  return found.sort((a, b) => b.share - a.share).slice(0, 3)
}

/** Where a corner is at `phase`, as a share of the sounding length from the bridge: out to the finger and back. */
export function cornerAt(corner: Corner, phase: number): number {
  const off = wrap(phase - corner.phase)
  return 2 * Math.min(off, 1 - off)
}

/**
 * How many halves of a wave an open string rings in beside a note: the first
 * of its partials that the note has as well. Null where the two share none.
 */
export function partialShared(openHz: number, noteHz: number): number | null {
  for (let own = 1; own <= 6; own++)
    for (let its = 1; its <= 5; its++) {
      const cents = 1200 * Math.log2((own * openHz) / (its * noteHz))
      if (Math.abs(cents) < 32) return own
    }
  return null
}

/** The partials of an open string that a finger wakes by touching it, up to the sixth. */
const NODES = [2, 3, 4, 5, 6]

export interface Touched {
  /** Where the finger that only touches lies, as a share of the open string from the bridge. */
  at: number
  /** Where the sounding string ends: at the nut, or at a second finger that holds it down. */
  end: number
}
/**
 * How a string is touched for a harmonic whose own period takes `stop` of it:
 * at a node of the open string, or two octaves over a finger that stops it.
 * Null where it gives none there, and the finger presses as it always does.
 */
export function touchedAt(stop: number): Touched | null {
  const near = (share: number) => Math.abs(12 * Math.log2(share)) < 0.35
  if (NODES.some((node) => near(node * stop))) return { at: stop, end: 1 }
  return 4 * stop < 1.024 ? { at: 3 * stop, end: Math.min(1, 4 * stop) } : null
}

/** Seconds the display takes for one period: a low string goes round more slowly than a high one. */
export const roundSeconds = (hz: number): number => 1.65 * (clamp(hz, 40, 2000) / 65) ** -0.26

/** How wide a string is drawn that swings so fast at the bridge, 0..1: 46 dB of it. */
export const swingShare = (metresASecond: number): number =>
  metresASecond > 1e-4 ? clamp(1 + (20 * Math.log10(metresASecond)) / 46, 0, 1.12) : 0
