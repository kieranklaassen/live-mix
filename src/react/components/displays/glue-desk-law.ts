// The arithmetic of the Glue Desk display, which is the device's own
// (`cpp/devices/glue-desk/`; the constants carry its names): the low cut and
// the four bands, what the desk gives back for the hold a mix at home would
// meet, how far the compressor of each place holds a level that stays, and
// how the top goes round the cell that holds the rest. All that the drawing
// knows of the sound is here, so a change of the sound is a change of this file.

import { clamp, dbToGain, gainToDb } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, highShelfDb, lowShelfDb } from './desk-curve'
import { type DeskRegions } from './desk-regions'

// --- The device's numbers ------------------------------------------------------

/** `LowCut::kOffHz`: under this the low cut is not there, and a third of an octave brings it in. */
const CUT_OFF_HZ = 16
/** `Band`: the two ends as shelves, and as bells so many octaves wide. */
const SHELF_Q = 0.75
const END_OCTAVES = 1.4
/** `GlueDesk::kLoudAtHome`, the peaks of a loud passage of a mix at home in dBFS, and `kGivenBack`. */
export const GLUE_HOME_DB = -8.6
const GIVEN_BACK = 0.5
/** `FaderCell`: over which pitch the top goes round the cell, and how much of what the cell takes. */
const ROUND_HZ = 5200
const ROUND = 0.24
/** `ChannelHold::kKneeDb` and `BusHold::kMostOver`. */
const KNEE_DB = 10.5
const MOST_OVER = 4

// --- The equaliser ----------------------------------------------------------------

/** `q_of`: the q of a bell so many octaves wide between its points of half the gain. */
export const glueQ = (octaves: number): number => 2 ** (octaves / 2) / (2 ** octaves - 1)

/** 18 dB an octave under `at`, as much of it as the knob has brought in, in dB at `hz`. */
export function glueCutDb(hz: number, at: number): number {
  const part = clamp(3 * Math.log2(at / CUT_OFF_HZ), 0, 1)
  if (part === 0) return 0
  // One pole, then two at the same corner with a q of one: s³ over (1 + s)(1 + s + s²), s = jf.
  const f = hz / at
  const [real, turned] = [1 - 2 * f * f, f * (2 - f * f)]
  const size = real * real + turned * turned
  const cubed = -(f ** 3)
  return (
    10 *
    Math.log10(
      (1 - part + (part * cubed * turned) / size) ** 2 + ((part * cubed * real) / size) ** 2,
    )
  )
}

/** How much of its gain the curve has at the place of `low` or `high`: half of a shelf, all of a bell. */
export const glueEndShare = (view: DisplayView): number => (view.value('ends') >= 0.5 ? 1 : 0.5)

/** The whole equaliser at `hz`, in dB; `without` leaves one band out. */
export function glueCurveDb(view: DisplayView, hz: number, without = ''): number {
  const db = (band: string): number => (band === without ? 0 : view.value(band))
  const at = (name: string): number => Math.max(10, view.value(name))
  const middle = (band: string): number =>
    bellDb(hz, at(`${band}At`), db(band), glueQ(Math.max(0.05, view.value(`${band}Width`))))
  const bells = glueEndShare(view) === 1
  const end = glueQ(END_OCTAVES)
  return (
    glueCutDb(hz, at('lowCut')) +
    (bells
      ? bellDb(hz, at('lowAt'), db('low'), end)
      : lowShelfDb(hz, at('lowAt'), db('low'), SHELF_Q)) +
    middle('lowMid') +
    middle('highMid') +
    (bells
      ? bellDb(hz, at('highAt'), db('high'), end)
      : highShelfDb(hz, at('highAt'), db('high'), SHELF_Q))
  )
}

// --- What the compressor does --------------------------------------------------------

/** `present_`: how much of the holding is there. */
const present = (view: DisplayView): number => clamp(4 * view.value('amount'), 0, 1)
/** The level in the desk over the level at the input, in dB. */
export const glueDriveDb = (view: DisplayView): number =>
  view.value('gain') + gainToDb(Math.max(view.value('amount'), 1e-4))

/** `set_makeup`: what is given back, in dB, which is what a quiet sound comes up by. */
export function glueMadeDb(view: DisplayView): number {
  const over = GLUE_HOME_DB - view.value('threshold')
  const drive = glueDriveDb(view)
  const alone = Math.max(0, over + Math.min(drive, 0))
  const pushed = Math.max(0, over + drive)
  return (
    Math.min(view.value('amount'), 1) * view.value('makeup') +
    (GIVEN_BACK * alone + pushed - alone) * (1 - 1 / view.value('ratio'))
  )
}

/** A corner rounded off: nothing up to half a knee under it, all of `over` from half a knee past it. */
const past = (over: number, half: number): number =>
  over >= half ? over : over > -half ? (over + half) ** 2 / (4 * half) : 0

/** What the compressor of the place holds of a tone of `peakDb` at the input that stays, in dB. */
export function glueHoldDb(view: DisplayView, peakDb: number): number {
  const over = peakDb + glueDriveDb(view) - view.value('threshold')
  const ratio = view.value('ratio')
  // A channel's works in dB, and hears what goes in.
  if (Math.round(view.value('place')) < 1)
    return present(view) * (1 - 1 / ratio) * past(over, KNEE_DB / 2)
  // A bus's works in volts, and hears what a copy of its own cell leaves.
  const slope = 8.6859 * (ratio - 1)
  const knee = 0.5 / (0.5 + 0.5 * ratio)
  let low = 0
  let high = slope * (MOST_OVER - 1)
  for (let n = 0; n < 26; n++) {
    const held = (low + high) / 2
    if (slope * past(Math.min(dbToGain(over - held), MOST_OVER) - 1, knee) > held) low = held
    else high = held
  }
  return present(view) * low
}

/**
 * What the desk makes of `hz` behind its equaliser, in dB, when it gives back
 * `made` and holds `hold`: over some kHz a little of what is held goes round.
 */
export function glueTurnDb(hz: number, made: number, hold: number): number {
  const down = dbToGain(-Math.max(0, hold))
  const round = ROUND * (1 - down)
  const f2 = (hz / ROUND_HZ) ** 2
  const share = f2 / (1 + f2)
  // A pole of the first order over ROUND_HZ is `share` in step with the sound and the rest across it.
  return made + 10 * Math.log10((down + round * share) ** 2 + round ** 2 * share * (1 - share))
}

// --- The balance of the whole ----------------------------------------------------------

/** `Together`: where its regions part, and `kPlaces` at rest. */
export const GLUE_REGIONS: DeskRegions = {
  corners: [120, 520, 5000],
  rest: [
    [-0.1, -1.4, -0.3, 1.5],
    [1.6, 1.3, 0.6, 1.3],
    [3.3, -1.5, -1.1, 1.9],
  ],
}
