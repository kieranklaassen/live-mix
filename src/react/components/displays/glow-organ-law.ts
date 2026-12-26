// What Glow Organ does with its keys, as its display needs it: how much of
// each tone the contacts let through, how it comes up and dies, what the years
// did to each tube, and how fast two keys beat against each other.
//
// The arithmetic is the device's (`cpp/devices/glow-organ/glow_keys.h`,
// `glow_tones.h`, `glow_organ.h`; the constants carry its names).

import { clamp } from '../display-kit'
import { type DisplayNote, type DisplayView } from '../plate-display'
import { keyOfHz } from './instrument-parts'

/** The five tabs: their names, how much of the octave above each stop they take away, and how far they lift the high tones to make up for their filters. */
export const GLOW_TABS = [
  { name: 'Soft', hollow: 0, taper: 3 },
  { name: 'Hollow', hollow: 1, taper: 0.48 },
  { name: 'Reed', hollow: 0, taper: 0.59 },
  { name: 'Bright', hollow: 0, taper: 0.43 },
  { name: 'Full', hollow: 0, taper: 1.4 },
] as const
const STEPS = [
  [0, 4, 7],
  [0, 3, 7],
  [0, 4, 7, 10],
] as const

const SPLIT_HZ = 127.1
const FOLD_HZ = 7500
const CHORD_FROM_HZ = 155
const LOWEST_HZ = 8
const CREEP_CENTS = 13
const WEIGHT_DB = 5.5
const TIRED = 0.8
/** What the device's readings of its twelve are of the sum of their tones. */
export const GLOW_READ = 0.2

const CREEP = [0.21, -0.62, 0.48, -0.17, 0.95, -0.34, 0.66, -0.91, 0.08, -0.45, 0.78, -0.73]
const OCTAVES = 13

/** How weak each divider has become, and how much of the octave above it lets through: the device's own draw. */
export const GLOW_YEARS = ((): { weight: number[][]; tired: number[][] } => {
  let state = 0x6105a9e3
  const uniform = (): number => {
    state ^= state << 13
    state ^= state >>> 17
    state ^= state << 5
    return ((state >>> 8) & 0xffffff) / 16777216
  }
  const weight: number[][] = []
  const tired: number[][] = []
  for (let key = 0; key < 12; key++) {
    weight.push([])
    tired.push([])
    for (let octave = 0; octave < OCTAVES; octave++) {
      weight[key].push(0.25 - 1.25 * uniform())
      tired[key].push(uniform() ** 3)
    }
  }
  return { weight, tired }
})()

export interface GlowSettings {
  /** What the three stops pass on, as the device draws them. */
  stops: readonly [number, number, number]
  tab: number
  /** 0: the low keys play like the others; 1: a bass; 2: a bass and a chord. */
  lower: number
  chord: number
  lowerLevel: number
  attack: number
  release: number
  age: number
  rub: number
}

/** A stop is heard to grow evenly as it is drawn. */
export const drawn = (value: number): number => value * Math.sqrt(Math.max(0, value))
export const STOP_GAIN = [1, 1.25, 1.4] as const

export function glowSettings(view: Pick<DisplayView, 'value'>): GlowSettings {
  const { value } = view
  return {
    stops: [
      drawn(value('eight')) * STOP_GAIN[0],
      drawn(value('four')) * STOP_GAIN[1],
      drawn(value('two')) * STOP_GAIN[2],
    ],
    tab: clamp(Math.round(value('tab')), 0, GLOW_TABS.length - 1),
    lower: Math.round(value('lower')),
    chord: clamp(Math.round(value('chord')), 0, STEPS.length - 1),
    lowerLevel: value('lowerLevel'),
    attack: Math.max(0.001, value('attack')),
    release: Math.max(0.001, value('release')),
    age: value('age'),
    rub: value('rub'),
  }
}

/** How full the capacitor behind a contact is: it is aimed a quarter over the top, and full in the time Attack says. */
export const filled = (seconds: number, attack: number): number =>
  Math.min(1, 1.25 * (1 - Math.exp((-1.6094379 * Math.max(0, seconds)) / attack)))

/** How far a note is up now, 0..1: it fills while its key is down and empties by Release once it is let go. */
export function noteFill(note: DisplayNote, set: Pick<GlowSettings, 'attack' | 'release'>): number {
  if (note.released === null) return filled(note.age, set.attack)
  const full = filled(note.age - note.released, set.attack)
  return full * Math.exp((-6.9077553 * note.released) / set.release)
}

/** A tone that sounds: the key of its tube, what the contacts pass on of it, and that as it is heard behind the tab. */
export interface GlowTone {
  key: number
  passed: number
  heard: number
}

const isLower = (hz: number, set: GlowSettings): boolean => set.lower > 0 && hz < SPLIT_HZ

/** How hard a stop's contact is pressed at a touch: the later two hardly at all by a key half way down. */
const PRESSED = [
  [1, 0],
  [0.05, 1.36],
  [0, 1.43],
] as const
const RISE = [1, 1.1, 1.2] as const
export const levelOf = (touch: number): number => 0.45 + 0.55 * touch
/** What one stop passes on of a key, before its tab. */
export const stopPasses = (stop: number, touch: number): number =>
  levelOf(touch) * RISE[stop] * (PRESSED[stop][0] + PRESSED[stop][1] * touch)

/** Every tone one key closes its contacts on, with the capacitor behind them full. */
export function tonesOf(hz: number, touch: number, set: GlowSettings): GlowTone[] {
  const tones: GlowTone[] = []
  // Each divider has aged in its own way; a tired one lets the octave above through.
  const add = (toneHz: number, passed: number, heard: number): void => {
    const key = keyOfHz(toneHz)
    const octave = Math.floor(Math.log2(toneHz / LOWEST_HZ))
    if (octave < 0 || octave >= OCTAVES - 1) return
    const one = ((key % 12) + 12) % 12
    const through = set.age * TIRED * GLOW_YEARS.tired[one][octave]
    const weight = 10 ** ((set.age * WEIGHT_DB * GLOW_YEARS.weight[one][octave]) / 20)
    const own = weight * (1 - 0.6 * through)
    tones.push({ key, passed: passed * own, heard: heard * own })
    if (through > 0)
      tones.push({
        key: key + 12,
        passed: passed * weight * through,
        heard: heard * weight * through,
      })
  }
  if (isLower(hz, set)) {
    const bass = levelOf(touch) * 1.1 * set.lowerLevel
    add(hz, bass, bass)
    add(hz / 2, 0.9 * bass, 0.9 * bass)
    if (set.lower < 2) return tones
    const each = 1.3 * levelOf(touch) * 0.9 * set.lowerLevel
    for (const step of STEPS[set.chord]) {
      let tone = hz * 2 ** (step / 12)
      while (tone < CHORD_FROM_HZ) tone *= 2
      while (tone >= 2 * CHORD_FROM_HZ) tone /= 2
      add(tone, each, each)
    }
    return tones
  }
  const { hollow, taper } = GLOW_TABS[set.tab]
  const height = Math.log2(hz / 261.63)
  const tapered = 2 ** (taper * clamp(height > 0 ? height : 0.4 * height, -1, 2.5))
  const above = clamp(-0.5 * hollow + 1.3 * (touch - 0.7) * (1 - 0.7 * hollow), -0.6, 1.8)
  for (let stop = 0; stop < 3; stop++) {
    const heard = stopPasses(stop, touch) * set.stops[stop]
    if (heard <= 0) continue
    const passed = heard * tapered * 2 ** (0.65 * taper * stop)
    let up: number = stop
    while (up > 0 && hz * 2 ** up > FOLD_HZ) up--
    add(hz * 2 ** up, passed, heard)
    add(hz * 2 ** (up + 1), passed * above, heard * above)
  }
  return tones
}

/** What the supply leaves of the level when it sags so far: the part of Rub one hears first. */
export const sagLeaves = (rub: number, sag: number): number =>
  1 - 0.34 * Math.max(0, rub) ** 0.75 * clamp(sag, 0, 1)

/** How far the one slow wave swings at a place in its cycle, by how far Vibrato is up: nearly a sine, about -1..1. */
export function vibratoSwing(amount: number, phase: number): number {
  const turn = 2 * Math.PI
  const swing = Math.sin(turn * phase) + 0.08 * Math.sin(turn * (2 * phase + 0.2))
  return amount * (0.35 + 0.65 * amount) * swing
}
/** What that swing does to the pitch of every oscillator, in cents, and to the level. */
export const VIBRATO_CENTS = 32
export const VIBRATO_LIFT = 0.1

/** Where a key's oscillator stands after its years, Hz. */
export function creptHz(hz: number, age: number): number {
  const one = ((keyOfHz(hz) % 12) + 12) % 12
  return hz * 2 ** ((age * CREEP_CENTS * CREEP[one]) / 1200)
}

/** How two keys rub: how often a second their light swells, and how strongly, 0..1. */
export interface GlowBeat {
  rate: number
  share: number
}

const NEAR_CENTS = 40
/**
 * Two keys near a plain ratio beat where their partials meet: a fifth at three
 * times the lower against twice the upper. Two that meet nowhere low down beat
 * at their own difference. Octaves share one oscillator and never beat: null.
 */
export function beatOf(lowHz: number, highHz: number, age: number): GlowBeat | null {
  const apart = 1200 * Math.log2(highHz / lowHz)
  if (Math.abs(apart - 1200 * Math.round(apart / 1200)) < 3) return null
  const low = creptHz(lowHz, age)
  const high = creptHz(highHz, age)
  for (let sum = 3; sum <= 13; sum++) {
    for (let q = 1; q < sum - q; q++) {
      const p = sum - q
      if (Math.abs(apart - 1200 * Math.log2(p / q)) < NEAR_CENTS)
        return { rate: Math.abs(p * low - q * high), share: 0.4 + 0.6 / p }
    }
  }
  return { rate: high - low, share: 1 }
}
