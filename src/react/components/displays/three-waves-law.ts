// The arithmetic of Three Waves that its display draws by. It is the device's
// own (`cpp/devices/three-waves/`; the constants carry its names): the shapes
// of the oscillators as they come out of the drawer, how loud a level knob lets
// them be, where the filter stands for a key, and what its four poles do to a
// wave.

import { clamp } from '../display-kit'

export const THREE_PARAMS = [
  'wave1',
  'wave2',
  'wave3',
  'tune2',
  'tune3',
  'level2',
  'level3',
  'noise',
  'push',
  'cutoff',
  'resonance',
  'contour',
  'third',
  'modTo',
  'modDepth',
] as const

export type ThreeSettings = Record<(typeof THREE_PARAMS)[number], number>

export function threeSettings(value: (name: string) => number): ThreeSettings {
  const set = Object.fromEntries(THREE_PARAMS.map((name) => [name, value(name)])) as ThreeSettings
  for (const name of ['wave1', 'wave2', 'wave3'] as const)
    set[name] = clamp(Math.floor(set[name] + 0.5), 0, 5)
  return set
}

export const THREE_MIDDLE_C = 261.6256
/** `kFollow`, `kContourOctaves`: how far the filter goes with the keys, and how far a contour opens it. */
const FOLLOW = 0.6
const CONTOUR_OCTAVES = 7
/** `kFullLoop`: the loop of the filter at resonance 1; four poles sing at 4. */
const FULL_LOOP = 4.4

/** `kDrawer`: what is a little off in each oscillator. */
const DRAWER = [
  { bulge: 0.03, fold: 0.009, duty: -0.011 },
  { bulge: -0.018, fold: -0.014, duty: 0.016 },
  { bulge: 0.044, fold: 0.019, duty: 0.007 },
] as const
/** `kEven`, `kWidth`. */
const EVEN = [1.12, 1.12, 1, 0.68, 0.8, 1.1]
const WIDTH = [0.5, 0.5, 0.5, 0.49, 0.25, 0.09]

/** `Oscillator::shape` of oscillator `n` (0 to 2) at `phase`, with its edges as sharp as they are drawn. */
export function threeShape(n: number, wave: number, phase: number): number {
  const parts = DRAWER[n]
  const t = phase - Math.floor(phase)
  const saw = 2 * t - 1 + parts.bulge * (4 * t * (1 - t) - 0.6666667)
  if (wave === 2) return EVEN[2] * saw
  if (wave < 2) {
    const triangle = 1 - 2 * Math.abs(2 * t - 1 + parts.fold)
    return EVEN[wave] * (wave === 0 ? triangle : 0.62 * triangle + 0.42 * saw)
  }
  const width = WIDTH[wave] + parts.duty
  return EVEN[wave] * ((t < width ? 1 : -1) - (2 * width - 1))
}

/** `share_of`: how loud a level knob lets an oscillator be; the first one is 1. */
export const threeShare = (level: number): number => 2 * level * Math.sqrt(level)

export const threeRatio = (semitones: number): number => 2 ** (semitones / 12)

/** Where the filter stands for a key at `hz` played at 0.7, with its contour open by `open` (0 to 1): `octaves` in `control`. */
export function threeCorner(
  set: Pick<ThreeSettings, 'cutoff' | 'resonance' | 'contour'>,
  hz: number,
  open: number,
): number {
  const sings = clamp((set.resonance - 0.72) * 6, 0, 1)
  const follow = FOLLOW + (1 - FOLLOW) * sings
  const octaves = follow * Math.log2(hz / THREE_MIDDLE_C) + CONTOUR_OCTAVES * set.contour * open
  return clamp(set.cutoff * 2 ** octaves, 20, 20000)
}

/** What the ladder does to a sine at `ratio` times its cutoff: 1 / |(1 + jw)^4 + k|. */
export function threePass(ratio: number, resonance: number): number {
  const w = ratio * ratio
  const re = 1 - 6 * w + w * w + FULL_LOOP * resonance
  const im = 4 * ratio * (1 - w)
  return 1 / Math.hypot(re, im)
}

/** A loop that sings has no end to its ringing, so what is drawn has three quarters of it. */
const DRAWN_LOOP = 3.3

/**
 * A wave through the four poles of the filter, sample by sample, so that it is
 * rounded, sinks and rings after each of its edges as the sound does. `into`
 * holds the wave and is written over; `corner` is the cutoff in turns a sample.
 * With the bass that the loop takes given back, or a wave would vanish that is
 * only thinner.
 */
export function threeFilter(into: Float32Array, corner: number, resonance: number): void {
  const k = DRAWN_LOOP * clamp(resonance, 0, 1)
  const g = Math.tan(Math.PI * clamp(corner, 1e-5, 0.42))
  const G = g / (1 + g)
  const s = [0, 0, 0, 0]
  const back = 1 + 0.6 * k
  for (let i = 0; i < into.length; i += 1) {
    // What the four stages hold, as it reaches the last of them.
    const held = (((s[0] * G + s[1]) * G + s[2]) * G + s[3]) / (1 + g)
    let y = (into[i] - k * held) / (1 + k * G ** 4)
    for (let pole = 0; pole < 4; pole += 1) {
      const v = (y - s[pole]) * G
      y = v + s[pole]
      s[pole] = y + v
    }
    into[i] = y * back
  }
}
