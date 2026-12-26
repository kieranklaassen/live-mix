// The truth of the Ensemble Poly display: its arithmetic and the device's readings
// against the compiled device played at 48 kHz, and the drawing against both.

import { describe, expect, it } from 'vitest'

import { ENSEMBLE_POLY_PARAMS } from '../../dsp/devices/ensemble-poly.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { ENSEMBLE_POLY_FACES } from '../components/displays/ensemble-poly'
import {
  POLY_CHORUS,
  POLY_ENSEMBLE,
  POLY_PHASE,
  polyComb,
  polyIsLow,
  polyLines,
  polyOpen,
  polyPhaseMs,
  polySweepHz,
} from '../components/displays/ensemble-poly-law'
import { polyLayout, polyX, polyY } from '../components/displays/ensemble-poly-strings'
import { displaySize, drawnPaths, runDisplay, viewOf } from './display-harness'

const RATE = 48000
const params = ENSEMBLE_POLY_PARAMS
type Name = keyof typeof params
const display = ENSEMBLE_POLY_FACES['ensemble-poly'].display
const at = polyLayout(displaySize(display))
const hz = (key: number): number => 440 * 2 ** ((key - 69) / 12)

/** Where the readings are: four of the whole, the newest voice, then four of each voice. */
const [SWEEP, NEWEST] = [2, 4]
const voiceMeter = (voice: number, which: 'key' | 'off' | 'open' | 'level'): number =>
  5 + 4 * voice + ['key', 'off', 'open', 'level'].indexOf(which)

async function player(values: Partial<Record<Name, number>> = {}) {
  const loaded = await loadWasmDevice('ensemble-poly', RATE)
  for (const [name, value] of Object.entries(values)) loaded.set(params[name as Name], value)
  return {
    ...loaded,
    down: (id: number, key: number, gain = 0.6) =>
      loaded.device.device_note_on?.(id, hz(key), gain),
    meter: (index: number) => loaded.device.device_meter?.(index) ?? NaN,
  }
}
const EVEN = { drift: 0, lfoAmount: 0, attack: 0.001, sustain: 1 }

describe('the voices of Ensemble Poly', () => {
  it('are open as far as the display works it out, at every key, level and setting', async () => {
    for (const set of [
      { cutoff: 620, envAmount: 0.44, keyFollow: 0.5 },
      { cutoff: 1500, envAmount: -0.3, keyFollow: 1 },
      { cutoff: 200, envAmount: 0, keyFollow: 0 },
    ]) {
      const it = await player({ ...EVEN, ...set })
      ;[40, 60, 79].forEach((key, id) => it.down(id, key))
      it.renderSilence(0.3)
      for (const [voice, key] of [40, 60, 79].entries()) {
        const open = Math.log2(it.meter(voiceMeter(voice, 'open')))
        const law = { cutoff: set.cutoff, contour: set.envAmount, follow: set.keyFollow }
        expect(open).toBeCloseTo(polyOpen(law, key, 1), 2)
        expect(it.meter(voiceMeter(voice, 'key'))).toBeCloseTo(key, 2)
        expect(it.meter(voiceMeter(voice, 'off'))).toBe(0)
      }
    }
  })

  it('say which was struck last, how loud each is, and the one key that is tuned low', async () => {
    const it = await player({ ...EVEN, lowKey: 5, lowCents: 30 })
    it.down(1, 60, 1)
    it.down(2, 64, 0.2)
    it.renderSilence(0.3)
    expect(it.meter(NEWEST)).toBe(2)
    expect(it.meter(voiceMeter(0, 'key'))).toBeCloseTo(60, 2)
    expect(it.meter(voiceMeter(1, 'key'))).toBeCloseTo(63.7, 2)
    expect([60, 64, 76].map((key) => polyIsLow(5, key))).toEqual([false, true, true])
    expect(it.meter(voiceMeter(0, 'level'))).toBeCloseTo(1, 1)
    expect(it.meter(voiceMeter(1, 'level'))).toBeLessThan(0.45)
    expect(it.meter(voiceMeter(2, 'level'))).toBe(0)
  })

  it('are swept as often as the display carries the sweep on between two readings', async () => {
    for (const effect of [POLY_CHORUS, POLY_PHASE, POLY_ENSEMBLE]) {
      const it = await player({ effect, effectAmount: 0.6 })
      it.down(1, 60)
      it.renderSilence(0.2)
      const from = it.meter(SWEEP)
      it.renderSilence(0.5)
      const gone = (it.meter(SWEEP) - from + 1) % 1
      expect(gone, `effect ${effect}`).toBeCloseTo(0.5 * polySweepHz(effect, 0.6), 2)
    }
  })
})

describe('what an effect makes of a string', () => {
  it('leaves nothing between two teeth of Phase at the top, and everything on one', () => {
    for (const turn of [0, 0.2, 0.5]) {
      const ms = polyPhaseMs(1, turn)
      expect(polyComb(1, ms, 500 / ms)).toBeLessThan(0.01)
      expect(polyComb(1, ms, 1000 / ms)).toBeCloseTo(1, 5)
    }
    expect(polyComb(0, 0.42, 1190)).toBe(1)
  })

  it('keeps the three players of an ensemble in balance, and chorus even on its two sides', () => {
    const sum = (effect: number, turn: number): number =>
      polyLines(effect, 0.95, turn, 3 * turn).reduce((all, line) => all + line.off, 0)
    for (const turn of [0, 0.13, 0.4, 0.77]) {
      expect(sum(POLY_ENSEMBLE, turn)).toBeCloseTo(0, 9)
      expect(sum(POLY_CHORUS, turn)).toBeCloseTo(0, 9)
    }
    expect(polyLines(0, 1, 0, 0)).toEqual([])
  })
})

describe('the drawing', () => {
  const meters = {
    newest: 2,
    sweep: 0.2,
    key1: 50,
    open1: 900,
    level1: 0.6,
    key2: 65,
    open2: 2600,
    level2: 0.9,
  }

  it('stands a string at its key, as tall as its filter is open, and lights the one an arpeggio plays', () => {
    const drawn = drawnPaths(
      runDisplay(display, params, 1, { meters, values: { play: 2, effect: 0 } }),
    )
    const strings = drawn.filter(({ kind, points }) => kind === 'stroke' && points.length > 30)
    const foot = at.field.y + at.field.h
    for (const [key, open, colour] of [
      [50, 900, PLAIN_COLOURS.ink],
      [65, 2600, PLAIN_COLOURS.accent],
    ] as const) {
      const string = strings.find(({ points }) => Math.abs(points[0][0] - polyX(at, key)) < 0.01)
      expect(string?.colour).toBe(colour)
      expect(string?.points[0][1]).toBeCloseTo(foot, 6)
      expect(string?.points.at(-1)?.[1]).toBeCloseTo(polyY(at, Math.log2(open)), 1)
    }
  })

  it('has two points: where the filter rests, and how far the contour opens it', () => {
    for (const rests of [60, 620, 9000]) {
      const values = { cutoff: rests, keyFollow: 1, envAmount: 0.8 }
      const view = viewOf(display, params, { values })
      const [cutoff, contour] = display.handles?.(view) ?? []
      expect(cutoff.drag(cutoff.x, cutoff.y).cutoff).toBeCloseTo(view.value('cutoff'), 3)
      expect(contour.drag(0, contour.y).envAmount).toBeCloseTo(view.value('envAmount'), 6)
    }
    const [cutoff, contour] = display.handles?.(viewOf(display, params)) ?? []
    const octave = at.field.h / Math.log2(300)
    expect(cutoff.drag(0, cutoff.y - octave).cutoff).toBeCloseTo(1240, 3)
    expect(contour.drag(0, contour.y - octave).envAmount).toBeCloseTo(0.64, 6)
    expect(contour.y).toBeLessThan(cutoff.y)
  })
})
