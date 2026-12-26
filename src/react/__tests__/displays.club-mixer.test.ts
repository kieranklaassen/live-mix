// The truth of the Club Mixer display, held to the compiled device at 48 kHz:
// the curve against the sound of one click, the heavy line against tones the
// desk holds back, what is drawn from the readings, and the blocks, the
// curtains and the strip that can be taken hold of.

import { describe, expect, it } from 'vitest'

import { CLUB_MIXER_PARAMS } from '../../dsp/devices/club-mixer.gen'
import { loadWasmDevice } from '../../dsp/__tests__/wasm-device-harness'
import { fft } from '../../dsp/__tests__/render-support'
import { PLAIN_COLOURS } from '../components/display-kit'
import { CLUB_MIXER_FACES, clubBlockPlace, clubBlockY } from '../components/displays/club-mixer'
import {
  CLUB_REGIONS,
  clubCurveDb,
  clubGain,
  clubNowDb,
  clubPlace,
  peakDb,
} from '../components/displays/club-mixer-law'
import { deskLayout, deskX, deskY } from '../components/displays/desk-parts'
import { REGION_METERS } from '../components/displays/desk-regions'
import { balanceDb } from './desk-balance'
import { drawnPaths, runDisplay, testSignal, viewOf } from './display-harness'

const RATE = 48000
const BLOCK = 128
const { display } = CLUB_MIXER_FACES['club-mixer']
const params = CLUB_MIXER_PARAMS
type Values = Partial<Record<keyof typeof params, number>>
const view = (values: Values = {}) => viewOf(display, params, { values })
const NAMES = [
  ...['held', 'lowsHeld', 'middleHeld', 'highsHeld', 'turn', 'swell', 'damped', 'bent'],
  ...REGION_METERS,
]
const REST = Object.fromEntries(NAMES.map((name) => [name, 0]))
const { field } = deskLayout({ width: 128, height: 100 })

/** The left side of the device on a sound, and its readings at the end. */
async function played(values: Values, seconds: number, sound: (frame: number) => number) {
  const loaded = await loadWasmDevice('club-mixer', RATE)
  const { device } = loaded
  for (const [name, value] of Object.entries(values))
    loaded.set(params[name as keyof typeof params], value)
  const out = new Float64Array(Math.ceil((seconds * RATE) / BLOCK) * BLOCK)
  for (let done = 0; done < out.length; done += BLOCK) {
    for (const side of [device.device_in_left(), device.device_in_right()])
      loaded.view(side, BLOCK).set(Array.from({ length: BLOCK }, (_, i) => sound(done + i)))
    device.device_process(BLOCK)
    out.set(loaded.view(device.device_out_left(), BLOCK), done)
  }
  const meters = Object.fromEntries(
    NAMES.map((name, index) => [name, device.device_meter?.(index) ?? 0]),
  )
  return { out, meters }
}

describe('club-mixer: the curve', () => {
  it.each<Values>([
    { lows: 0.6, middle: -0.4, highs: 0.3 },
    { lows: -1, middle: 0.2, highs: -0.3, lowCorner: 160, highCorner: 2500 },
    { middle: -1, lows: 0.3, sweep: -0.35, sweepPeak: 0.8 },
    { sweep: 0.55, sweepPeak: 0.2, highs: -0.25 },
  ])('is what the sound goes through: %o', async (values) => {
    // With none of the desk but its filters, one click is the curve.
    const { out } = await played({ ...values, amount: 0 }, 0.7, (n) => (n === 0 ? 0.5 : 0))
    const re = out.slice(0, 32768).map((value) => value * 2)
    const im = new Float64Array(32768)
    fft(re, im)
    for (const hz of [40, 80, 160, 300, 700, 1200, 2500, 4000, 6000, 9000]) {
      const bin = Math.round((hz * 32768) / RATE)
      // The field ends 15 dB down: what is under it is only off the picture.
      const heard = Math.max(-16, 20 * Math.log10(Math.hypot(re[bin], im[bin])))
      const drawn = Math.max(-16, clubCurveDb(view(values), (bin * RATE) / 32768))
      expect(Math.abs(heard - drawn), `${hz} Hz: ${heard} ${drawn}`).toBeLessThan(0.8)
    }
  })

  it.each<[number, Values]>([
    [72, { gain: 6, place: 2 }],
    [1100, { gain: 6, place: 2, hold: 1 }],
    [9000, { gain: 8, hold: 0.8 }],
    [800, { sweep: -0.63, sweepPeak: 0.7 }],
  ])('and the heavy line is what it makes of a loud tone at %i Hz', async (hz, values) => {
    const size = 0.5
    const { out, meters } = await played(
      values,
      3,
      (n) => size * Math.sin((n * hz * 6.283185307) / RATE),
    )
    let power = 0
    for (let n = out.length - RATE; n < out.length; n++) power += out[n] ** 2
    const heard = 20 * Math.log10(Math.sqrt((2 * power) / RATE) / size)
    const { lowsHeld, middleHeld, highsHeld, turn, swell, damped } = meters
    const held = [lowsHeld, middleHeld, highsHeld] as const
    const drawn =
      clubNowDb(view(values), hz, { held, turn, swell, damped }) +
      balanceDb(hz, CLUB_REGIONS, meters)
    expect(Math.abs(drawn - clubCurveDb(view(values), hz)), 'it moves').toBeGreaterThan(0.3)
    expect(Math.abs(heard - drawn), `heard ${heard} drawn ${drawn}`).toBeLessThan(0.8)
  })
})

describe('club-mixer: what is drawn', () => {
  const drawn = (values: Values, meters: Record<string, number>) =>
    drawnPaths(runDisplay(display, params, 1, { values, meters, signal: testSignal() }))
  const caps = (values: Values, meters: Record<string, number>) =>
    drawn(values, meters).filter(({ kind, width }) => kind === 'stroke' && width === 2.5)

  it('is three blocks, parted at the corners, each held down by its own amplifier', () => {
    const three = caps({}, { ...REST, middleHeld: 4 })
    expect(three).toHaveLength(3)
    expect(three[1].points[0][0]).toBeCloseTo(deskX(300, field) + 1.5, 1)
    expect(three[2].points[0][0]).toBeCloseTo(deskX(4000, field) + 1.5, 1)
    const middle = three[1].points[Math.floor(three[1].points.length / 2)]
    expect(middle[1]).toBeCloseTo(deskY(-4, field), 0)
    expect(three[0].points[0][1]).toBeCloseTo(deskY(0, field), 0)
  })

  it('takes a block that is thrown out off the field', () => {
    const [lows] = caps({ lows: -1 }, REST)
    const left = lows.points.slice(0, Math.floor(lows.points.length / 2))
    expect(Math.min(...left.map(([, y]) => y))).toBeGreaterThan(field.y + field.h)
  })

  it('fills what is held back in the second ink', () => {
    const wide = (meters: Record<string, number>) =>
      Math.max(
        ...drawn({}, meters)
          .filter(({ kind, colour }) => kind === 'fill' && colour === PLAIN_COLOURS.accent)
          .flatMap(({ points }) =>
            points.map(([, y], n) => Math.abs(y - points[points.length - 1 - n][1])),
          ),
      )
    expect(wide(REST)).toBeLessThan(0.1)
    expect(wide({ ...REST, highsHeld: 5 })).toBeGreaterThan(10)
  })
})

describe('club-mixer: what can be dragged', () => {
  const at = (key: string, values: Values = {}) => {
    const found = display.handles?.(view(values)).find((one) => one.key === key)
    if (!found) throw new Error(`no point ${key}`)
    return found
  }
  it('throws a block to the floor and to its full height, and drops into the middle', () => {
    expect(at('lows').drag(at('lows').x, field.y + field.h, {})).toEqual({ lows: -1 })
    expect(clubBlockPlace(field.y, field)).toBe(1)
    expect(clubBlockPlace(deskY(0.4, field), field)).toBe(0)
    for (const place of [-0.9, -0.5, -0.2, 0.4, 0.9]) {
      expect(clubBlockPlace(clubBlockY(place, field), field)).toBeCloseTo(place, 4)
      expect(clubPlace(20 * Math.log10(clubGain(place)))).toBeCloseTo(place, 6)
    }
  })
  it('moves a corner only once the hand goes across', () => {
    const highs = at('highs')
    const hold = {}
    expect(highs.drag(highs.x - 4, 60, hold)).not.toHaveProperty('highCorner')
    const moved = highs.drag(at('highs', { highCorner: 2000 }).x - 7, 60, hold)
    expect(moved.highCorner).toBeCloseTo(2000, 0)
  })
  it('draws one curtain at a time, its hem as high as the filter sings', () => {
    const wanted = at('close', { sweep: -0.5, sweepPeak: 0.8 })
    const set = at('close').drag(wanted.x, wanted.y, {})
    expect(set.sweep).toBeCloseTo(-0.5, 2)
    expect(set.sweepPeak).toBeCloseTo(0.8, 2)
    expect(wanted.y).toBeCloseTo(deskY(peakDb(0.8), field), 1)
    expect(() => at('empty', { sweep: -0.5 })).toThrow()
    expect(at('empty').drag(at('empty', { sweep: 0.4 }).x, 40, {}).sweep).toBeCloseTo(0.4, 2)
  })
})
