// The display of Glow Organ: the front of a small organ whose pipes are glow
// tubes, over its keys.
//
// There is one tube for every tone the dividers make, each over its own key. A
// key closes contacts on tones and makes none itself, so what lights is not
// only the tube over it but those one and two octaves up, each as high as its
// stop is drawn and as the touch presses its contact; two keys that want one
// tone fill one tube. The light comes up in the time Attack says and dies in
// the time Release says, and the glass stays warm for a moment behind it. The
// tab is the glass the light is seen through.
//
// All keys share one amplifier. Where two of them rub, an arch of light stands
// between their tubes and swells as often as the two beat: a fifth breathes,
// two neighbours shiver. When the supply sags, every light sinks with it.
//
// The device reports its supply and how much sounds on each of its twelve
// oscillators, so a finger that presses on, or a sound that is cut off, is
// seen as it is; which tubes are lit is worked out from the keys that are down.
//
// Four points can be dragged: the light of the three stops on the tubes of a
// middle C, and the row of tabs.

import { clamp, dbToGain, follow, ground } from '../display-kit'
import { plateDisplay, type DisplayFrame, type PlateFace } from '../plate-display'
import {
  GLOW_TOP,
  drawArch,
  drawCase,
  drawKeys,
  drawTubes,
  glowLayout,
  lightOf,
  tubeLength,
  type GlowLayout,
} from './glow-organ-case'
import { drawContact, drawLight } from './glow-organ-lamps'
import {
  GLOW_READ,
  beatOf,
  glowSettings,
  noteFill,
  sagLeaves,
  tonesOf,
  VIBRATO_CENTS,
  VIBRATO_LIFT,
  vibratoSwing,
  type GlowSettings,
} from './glow-organ-law'
import { REST_KEY, REST_TOUCH, drawStops, drawTabs, glowHandles } from './glow-organ-stops'
import { hzOfKey, keyOfHz, levelFoot, meanOutShare, type HeardLevel } from './instrument-parts'

const PARAMS = [
  'eight',
  'four',
  'two',
  'tab',
  'lower',
  'chord',
  'lowerLevel',
  'vibrato',
  'vibratoRate',
  'attack',
  'release',
  'click',
  'age',
  'rub',
  'swell',
] as const
const TWELVE = ['C', 'Cis', 'D', 'Dis', 'E', 'F', 'Fis', 'G', 'Gis', 'A', 'Ais', 'B']
const REST_LOW_KEY = 36
const LEVEL_SEC = 1
/** Faster than this an eye no longer follows an arch that swells, and it stands. */
const SEEN_HZ = 5

interface GlowState extends HeardLevel {
  /** The light in each tube by its key, 0..1, and the warmth its glass keeps. */
  light: Float32Array
  warm: Float32Array
  /** Where each pair of keys is in its beat, by the two. */
  beats: Map<string, number>
  vibrato: number
  /** How much of the picture at rest is seen: it steps back while keys are down. */
  rest: number
}

/** What each tube should show now: the tones of all keys together, at the level the device reports for its oscillator. */
function lightTubes(frame: DisplayFrame<GlowState>, set: GlowSettings): void {
  const { state, dt } = frame
  const passed = new Float32Array(128)
  const heard = new Float32Array(128)
  const live = frame.powered && frame.signal !== null
  if (live)
    for (const note of frame.notes) {
      const fill = noteFill(note, set)
      if (fill < 0.0005) continue
      for (const tone of tonesOf(note.frequency, note.gain, set)) {
        if (tone.key < 0 || tone.key > 127) continue
        passed[tone.key] += fill * tone.passed
        heard[tone.key] += fill * tone.heard
      }
    }
  state.vibrato = (state.vibrato + dt * frame.value('vibratoRate')) % 1
  const leaves =
    sagLeaves(set.rub, frame.meter('supply')) +
    VIBRATO_LIFT * vibratoSwing(frame.value('vibrato'), state.vibrato)
  for (let one = 0; one < 12; one++) {
    let sum = 0
    for (let key = one; key < 128; key += 12) sum += Math.abs(passed[key])
    const drawnHere = Math.min(1, GLOW_READ * sum)
    const read = clamp(frame.meter(`glow${TWELVE[one]}`), 0, 1)
    const share = drawnHere > 1e-4 ? clamp(read / drawnHere, 0, 1.6) : 0
    for (let key = one; key < 128; key += 12) {
      const to = lightOf(Math.abs(heard[key]) * share * leaves)
      state.light[key] = follow(state.light[key], to, dt, 0.015, 0.03)
      state.warm[key] = follow(state.warm[key], Math.sqrt(to), dt, 0.1, 0.55)
    }
  }
}

/** The arches between each key that sounds and the next one up. */
function drawBeats(frame: DisplayFrame<GlowState>, at: GlowLayout, set: GlowSettings): void {
  const { state, dt } = frame
  if (!frame.powered || !frame.signal) return
  const up = new Map<number, { hz: number; fill: number }>()
  for (const note of frame.notes) {
    const key = keyOfHz(note.frequency)
    const fill = noteFill(note, set)
    if (fill > 0.02 && fill > (up.get(key)?.fill ?? 0)) up.set(key, { hz: note.frequency, fill })
  }
  const keys = [...up].sort((a, b) => a[0] - b[0])
  const seen = new Map<string, number>()
  for (let i = 1; i < keys.length; i++) {
    const [low, one] = keys[i - 1]
    const [high, other] = keys[i]
    const beat = beatOf(one.hz, other.hz, set.age)
    if (!beat) continue
    const pair = `${low} ${high}`
    const phase = ((state.beats.get(pair) ?? 0) + beat.rate * dt) % 1
    seen.set(pair, phase)
    const followed = 1 / (1 + (beat.rate / SEEN_HZ) ** 2)
    const swells = 1 - followed * 0.8 * (0.5 - 0.5 * Math.cos(2 * Math.PI * phase))
    const both = Math.min(one.fill, other.fill) * Math.max(0, set.rub) ** 0.75
    const rise = Math.min(0.92, 1.3 * both * beat.share)
    drawArch(frame, at, low, high, rise * swells * tubeLength(high, at))
  }
  state.beats = seen
}

/** What a key that nobody holds would light: middle C, and one low key where the low keys play a bass. */
function drawRest(
  frame: DisplayFrame<GlowState>,
  at: GlowLayout,
  set: GlowSettings,
  sway: number,
  open: number,
): void {
  const { state } = frame
  if (state.rest < 0.02) return
  const look = {
    tab: set.tab,
    burns: false,
    strength: state.rest * open,
    sway,
  }
  const show = (key: number): void => {
    for (const tone of tonesOf(hzOfKey(key), REST_TOUCH, set))
      drawLight(frame, at, tone.key, lightOf(tone.heard), look)
  }
  show(REST_KEY)
  if (set.lower > 0) show(REST_LOW_KEY)
}

const glowOrgan = plateDisplay<GlowState>({
  place: 'window',
  columns: 2,
  params: PARAMS,
  live: { meters: true, signal: true, notes: true },
  info: 'One glow tube for every tone, over its key. A key lights its own tube and those one and two octaves up, as high as the three stops are drawn: drag their points on the tubes of middle C. The arches between keys swell as the two beat. The tab is the glass the light is seen through.',
  init: () => ({
    light: new Float32Array(128),
    warm: new Float32Array(128),
    beats: new Map(),
    vibrato: 0,
    rest: 1,
    heard: [],
    shown: 0,
  }),
  draw(frame) {
    const { ctx, state, dt } = frame
    ground(frame)
    const set = glowSettings(frame)
    const at = glowLayout(frame, set.lower)
    lightTubes(frame, set)
    drawCase(frame, at)
    drawTubes(frame, at)
    let most = 0
    for (let key = at.from; key <= GLOW_TOP; key++) most = Math.max(most, state.light[key])
    state.rest = follow(state.rest, most > 0.03 ? 0 : 1, dt, 0.8, 0.06)
    // The vibrato bends all twelve at once, so all the light leans together: as far as it bends the pitch.
    const swing = vibratoSwing(frame.value('vibrato'), state.vibrato)
    const sway = (VIBRATO_CENTS / 100) * swing * at.pitch
    // The pedal opens level and light together, over 23 dB; half of that in decibels is as far as light can follow.
    const open = 0.5 + 0.5 * dbToGain(-11.5 * (1 - frame.value('swell')))
    drawRest(frame, at, set, sway, open)
    drawBeats(frame, at, set)
    for (let key = at.from; key <= GLOW_TOP; key++) {
      const warm = state.warm[key]
      if (warm > 0.02) drawLight(frame, at, key, 1, { tab: 4, burns: true, strength: 0.3 * warm })
    }
    const look = { tab: set.tab, burns: true, strength: open, halo: open, sway }
    for (let key = at.from; key <= GLOW_TOP; key++)
      if (state.light[key] > 0.01) drawLight(frame, at, key, state.light[key], look)
    ctx.lineCap = 'butt'
    const down = new Map<number, number>()
    if (frame.powered && frame.signal)
      for (const note of frame.notes) {
        const key = keyOfHz(note.frequency)
        const held = note.released === null
        if (held) down.set(key, Math.max(down.get(key) ?? 0, note.gain))
        drawContact(frame, at, key, note.released ?? note.age, held, frame.value('click'))
      }
    drawKeys(frame, at, down, set.lower)
    drawStops(frame, at)
    drawTabs(frame, set.tab)
    levelFoot(frame, at.bar, meanOutShare(state, frame, LEVEL_SEC))
  },
  handles: glowHandles,
})

export const GLOW_ORGAN_FACES: Readonly<Record<string, PlateFace>> = {
  'glow-organ': {
    display: glowOrgan,
    face: ['tab', 'attack', 'rub', 'tone'],
    labels: {
      eight: '8 foot',
      four: '4 foot',
      two: '2 foot',
      lower: 'Low keys',
      lowerLevel: 'Low level',
      vibratoRate: 'Vib rate',
    },
    sections: [
      ['eight', 'four', 'two', 'tab', 'tone', 'swell'],
      ['lower', 'chord', 'lowerLevel'],
      ['attack', 'release', 'click', 'rub', 'vibrato', 'vibratoRate', 'age', 'drive'],
      ['spring', 'cabinet', 'hum'],
      ['volume'],
    ],
  },
}
