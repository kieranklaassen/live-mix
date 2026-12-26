// The truth of the Channel Strip display, held to the compiled device at 48
// kHz: what its filters and equaliser do to a click, what its compressor takes
// from a steady tone, how the ribbon is cut, squeezed, crossed and warmed, and
// the points that can be taken hold of.

import { describe, expect, it } from 'vitest'

import { CHANNEL_STRIP_PARAMS } from '../../dsp/devices/channel-strip.gen'
import { fft } from '../../dsp/__tests__/render-support'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { PLAIN_COLOURS } from '../components/display-kit'
import { CHANNEL_STRIP_FACES } from '../components/displays/channel-strip'
import {
  bentOf,
  cutDb,
  slopeOf,
  takenDb,
  toneDb,
  waistOf,
} from '../components/displays/channel-strip-law'
import { THREADS } from '../components/displays/channel-strip-sound'
import { drawDisplay, drawnPaths, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = CHANNEL_STRIP_FACES['channel-strip']
const params = CHANNEL_STRIP_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values) => viewOf(display, params, { values })

/** The left side of the device on a sound, and how much it says it takes at the end. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('channel-strip', RATE)
  const { device } = loaded
  for (const [name, value] of Object.entries(values))
    loaded.set(params[name as keyof typeof params], value)
  const out = new Float64Array(Math.ceil((seconds * RATE) / BLOCK) * BLOCK)
  let lowHeld = 0
  for (let done = 0; done < out.length; done += BLOCK) {
    for (const side of [device.device_in_left(), device.device_in_right()])
      loaded.view(side, BLOCK).set(Array.from({ length: BLOCK }, (_, i) => sound(done + i)))
    device.device_process(BLOCK)
    out.set(loaded.view(device.device_out_left(), BLOCK), done)
    lowHeld = device.device_meter?.(5) ?? 0
  }
  return { out, taken: -(device.device_meter?.(0) ?? 0), lowHeld }
}
const tone = (hz: number, peak: number) => (frame: number) =>
  peak * Math.sin((2 * Math.PI * hz * frame) / RATE)
/** The strip with nothing in it but its filters and its equaliser. */
const SHAPE: Values = { threshold: 0, drive: 0 }

describe('channel-strip: the arithmetic of the ribbon', () => {
  it.each<Values>([
    { highPass: 480, highPeak: 0.3, lowPass: 2700, lowPeak: 0.35, presence: 6, presenceAt: 1500 },
    { bass: 12, bassAt: 0, treble: -9, trebleAt: 0, highPass: 60, highPeak: 0.5 },
    { bass: -8, bassAt: 2, presence: -10, presenceAt: 700, treble: 8, lowPass: 9000 },
  ])('shapes the sound as the device does: %o', async (values) => {
    // Quiet, so that no peak is let down by its own swing.
    const { out } = await played({ ...SHAPE, ...values }, 0.4, (n) => (n === 0 ? 0.01 : 0))
    const re = out.slice(0, 16384).map((value) => value * 100)
    const im = new Float64Array(16384)
    fft(re, im)
    for (const near of [50, 100, 250, 480, 900, 1500, 2700, 5000, 9000]) {
      const bin = Math.round((near * 16384) / RATE)
      const hz = (bin * RATE) / 16384
      const heard = 20 * Math.log10(Math.hypot(re[bin], im[bin]))
      const drawn =
        cutDb(view(values), 'high', hz) + cutDb(view(values), 'low', hz) + toneDb(view(values), hz)
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} drawn ${drawn}`).toBeLessThan(1)
    }
  })

  it('lets a peak down by the swing the device reports', async () => {
    const values = { lowPass: 880, lowPeak: 0.8 }
    const { out, lowHeld } = await played({ ...SHAPE, ...values }, 1.5, tone(880, 0.3))
    const heard = 20 * Math.log10(Math.max(...out.slice(-4800).map(Math.abs)) / 0.3)
    expect(lowHeld).toBeGreaterThan(0.02)
    expect(cutDb(view(values), 'low', 880, lowHeld)).toBeCloseTo(heard, 0)
    expect(cutDb(view(values), 'low', 880)).toBeGreaterThan(heard + 2)
  })

  it.each([
    [-24, 0.3, 0.25],
    [-40, 0.6, 0.5],
    [-24, 1, 0.4],
    [-12, 0, 0.7],
  ])(
    'takes what the squeezer takes: threshold %f, behaviour %f',
    async (threshold, behaviour, peak) => {
      const { taken } = await played({ threshold, behaviour, drive: 0 }, 1.5, tone(500, peak))
      expect(Math.abs(takenDb(20 * Math.log10(peak), threshold, behaviour) - taken)).toBeLessThan(
        0.6,
      )
    },
  )

  it('narrows to the slope of the curve, and through itself upside down', () => {
    expect(waistOf(0, 0.3)).toBe(1)
    expect(waistOf(12, 0.3)).toBeLessThan(waistOf(4, 0.3))
    expect(waistOf(60, 0.3)).toBeCloseTo(slopeOf(0.3), 1)
    expect(waistOf(24, 1)).toBeLessThan(0)
  })

  it('bends the lows first, and everything at the end of the knob', () => {
    expect(bentOf(0, 0, 100, 0.25)).toBe(0)
    expect(bentOf(0.4, 0, 100, 0.25)).toBeGreaterThan(3 * bentOf(0.4, 0, 5000, 0.25))
    expect(bentOf(1, 0, 10000, 0.25)).toBeGreaterThan(0.9)
  })
})

describe('channel-strip: the ribbon', () => {
  /** The threads at rest: the second set of ink fills, after the light round them. */
  const threads = (values: Values) =>
    drawnPaths(drawDisplay(display, params, { values }))
      .filter(
        ({ kind, colour, points }) =>
          kind === 'fill' && colour === PLAIN_COLOURS.ink && points.length > 20,
      )
      .slice(THREADS, 2 * THREADS)
      .map(({ points }) => (part: number) => {
        const index = Math.round(part * (points.length / 2 - 1))
        const [upper, lower] = [points[index][1], points[points.length - 1 - index][1]]
        return { y: (upper + lower) / 2, wide: lower - upper }
      })
  it('has a thread cut off where a filter cuts, and the lows at the foot', () => {
    const cut = threads({ lowPass: 1000 })
    expect(cut[0](0).y).toBeGreaterThan(cut[THREADS - 1](0).y)
    expect(cut[THREADS - 1](0.05).wide).toBeGreaterThan(0.3)
    expect(cut[THREADS - 1](0.5).wide).toBeCloseTo(0, 5)
    expect(cut[4](0.4).wide).toBeGreaterThan(0.3)
  })
  it('is narrow in the squeeze, and stands on its head there when it is upside down', () => {
    const height = (values: Values, part: number) => {
      const all = threads(values)
      return all[0](part).y - all[THREADS - 1](part).y
    }
    expect(height({ threshold: -40 }, 0.575)).toBeLessThan(0.7 * height({ threshold: 0 }, 0.575))
    expect(height({ behaviour: 1, threshold: -40 }, 0.575)).toBeLessThan(0)
    expect(height({ behaviour: 1, threshold: -40 }, 0.8)).toBeGreaterThan(40)
  })
})

describe('channel-strip: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it('sets a corner up and down, its peak across, and the threshold by the jaw', () => {
    const wanted = at('lowPass', { lowPass: 880, lowPeak: 0.86 })
    const set = at('lowPass').drag(wanted.x, wanted.y)
    expect(set.lowPass).toBeCloseTo(880, 0)
    expect(set.lowPeak).toBeCloseTo(0.86, 5)
    expect(at('highPass').drag(0, at('highPass', { highPass: 300 }).y).highPass).toBeCloseTo(300, 0)
    const jaw = at('threshold', { threshold: -36 })
    expect(at('threshold').drag(0, jaw.y).threshold).toBeCloseTo(-36, 5)
  })
})
