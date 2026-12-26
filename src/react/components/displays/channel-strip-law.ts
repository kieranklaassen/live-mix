// The arithmetic of Channel Strip that its display draws from: the two
// filters, the equaliser, the curve of the squeezer and the three stages of
// the drive, as `cpp/devices/channel-strip/` works them out. The names are
// the device's own.

import { clamp, lerp } from '../display-kit'
import { type DisplayView } from '../plate-display'
import { bellDb, gripQ, highShelfDb, lowShelfDb } from './desk-curve'

export const BASS_HZ = [50, 150, 300] as const
export const TREBLE_HZ = [5000, 10000, 15000] as const
/** The place on a filter's Peak where its damping is gone and it sings by itself. */
export const SINGS = 0.93
/** The sound whose level the squeezer gives back, in dBFS: what a display at rest supposes. */
export const USUAL_DB = -12
/** The width of the equaliser's two shelves. */
const SHELF_Q = 0.62

const smooth = (t: number): number => t * t * (3 - 2 * t)
const choice = (view: DisplayView, name: string, places: readonly number[]): number =>
  places[clamp(Math.round(view.value(name)), 0, places.length - 1)]

// --- The filters -------------------------------------------------------------------

/** The damping of a filter's ring for its Peak: √2 at none, nothing where it sings. */
export function dampingOf(peak: number): number {
  if (peak >= SINGS) return (-0.03 * (peak - SINGS)) / (1 - SINGS)
  return Math.SQRT2 * Math.pow(1 - peak / SINGS, 1.6)
}

/** How much of a filter is there `octaves` from the end of its range: none at the end with no peak. */
export function shareOf(octaves: number, peak: number): number {
  return smooth(Math.max(clamp(octaves / 0.4, 0, 1), clamp(peak * 12, 0, 1)))
}

export type Cut = 'high' | 'low'

/** A filter closes a little early near half the sample rate, which is taken as 48 kHz. */
const turnOf = (hz: number): number => Math.tan((Math.PI * Math.min(hz, 23000)) / 48000)

/**
 * What one of the filters does at `hz`, in dB. `held` is what the swing of
 * its own ring adds to the damping now, as the device reports it: a loud
 * sound is lifted less.
 */
export function cutDb(view: DisplayView, cut: Cut, hz: number, held = 0): number {
  const at = view.value(cut === 'high' ? 'highPass' : 'lowPass')
  const peak = view.value(cut === 'high' ? 'highPeak' : 'lowPeak')
  const spec = view.spec(cut === 'high' ? 'highPass' : 'lowPass')
  const end = (cut === 'high' ? spec?.min : spec?.max) ?? at
  const share = shareOf(Math.abs(Math.log2(at / end)), peak)
  if (share === 0) return 0
  // A ring that feeds itself has no height of its own: it is drawn at 32 dB.
  const k = Math.max(0.025, dampingOf(peak) + Math.max(0, held))
  const w = turnOf(hz) / turnOf(at)
  const real = 1 - w * w
  const across = k * w
  const size = real * real + across * across
  const top = cut === 'high' ? -w * w : 1
  // top / (1 - w² + jkw), mixed with the sound that passes beside it.
  const re = 1 + share * ((top * real) / size - 1)
  const im = (-share * top * across) / size
  return 10 * Math.log10(Math.max(1e-7, re * re + im * im))
}

/** What the shelves and the bell do at `hz`, in dB. */
export function toneDb(view: DisplayView, hz: number): number {
  const presence = view.value('presence')
  return (
    lowShelfDb(hz, choice(view, 'bassAt', BASS_HZ), view.value('bass'), SHELF_Q) +
    bellDb(hz, view.value('presenceAt'), presence, gripQ(2, presence, 12)) +
    highShelfDb(hz, choice(view, 'trebleAt', TREBLE_HZ), view.value('treble'), SHELF_Q)
  )
}

// --- The squeezer --------------------------------------------------------------------

/** How the output rises over the threshold, in dB for a dB: 0.72 at the easy end, -1 upside down. */
export function slopeOf(behaviour: number): number {
  const past = Math.max(behaviour - 0.5, 0)
  return 0.72 - 1.2 * behaviour - 2.08 * past * past
}

/** The dB taken from a steady sound of `level` dBFS. */
export function takenDb(level: number, threshold: number, behaviour: number): number {
  const slope = slopeOf(behaviour)
  const knee = 3 + 15 * (1 - behaviour) ** 2
  // Over its last 3 dB the threshold runs away from any sound.
  const over = level - (threshold + 5 * Math.max(threshold + 3, 0))
  if (2 * over <= -knee) return 0
  const into = 2 * over < knee ? (over + knee / 2) ** 2 / (2 * knee) : over
  const most = 54 + 18 * Math.min(slope, 0)
  const easy = 0.6 * most
  const asked = (1 - slope) * into
  return asked < easy ? asked : easy + (most - easy) * Math.tanh((asked - easy) / (most - easy))
}

/** The gain that gives a sound of ordinary level back what it loses, in dB. */
export const makeUpDb = (threshold: number, behaviour: number): number => {
  const drawn = threshold + 5 * Math.max(threshold + 3, 0)
  return Math.max(Math.min(0.8 * takenDb(USUAL_DB, threshold, behaviour), -8 - drawn), 0)
}

/**
 * How wide the ribbon is where it is squeezed, for `held` dB: 1 is untouched,
 * and the deeper a sound is in, the nearer it comes to the slope of the
 * curve. So an easy hold narrows it, a hard one pinches it to a thread, and
 * upside down it goes through itself and stands on its head.
 */
export function waistOf(held: number, behaviour: number): number {
  const slope = slopeOf(behaviour)
  const into = Math.max(0, held) / (1 - slope)
  return 1 - (1 - slope) * (1 - Math.exp(-into / 9))
}

// --- The drive ------------------------------------------------------------------------

/** The gain into the warm, the firm and the fuzz stage. */
export function gainsOf(drive: number): readonly [number, number, number] {
  const second = Math.max((drive - 0.25) / 0.75, 0)
  const third = Math.max((drive - 0.42) / 0.58, 0)
  return [9 * drive * Math.sqrt(drive), 18 * second * second, 0.0584 * (Math.exp(7 * third) - 1)]
}

/** How far a wave of that height is into a stage's bend, 0 to 1: half where it reaches 0.4 of the curve's own full scale. */
const into = (gain: number, peak: number): number => 1 - 1 / (1 + (2.5 * gain * peak) ** 1.5)
/** How much of `hz` lies under a corner of 6 dB an octave. */
const under = (hz: number, corner: number): number => 1 / Math.sqrt(1 + (hz / corner) ** 2)

/**
 * How much of a sound at `hz` is bent, 0 to 1, for a wave of height `peak`:
 * the warm stage bends only the lows (up to 380 Hz where Harmonics leans to
 * one side, 1500 where it bends both alike), the firm one what is under 2
 * kHz, the fuzz everything.
 */
export function bentOf(drive: number, harmonics: number, hz: number, peak: number): number {
  const [warm, firm, fuzz] = gainsOf(drive)
  const left =
    (1 - into(warm, peak) * under(hz, 380 * Math.pow(1500 / 380, harmonics))) *
    (1 - into(firm, peak) * under(hz, 2000)) *
    (1 - into(fuzz, peak))
  return 1 - left
}

/** The share of the overtones an octave up (the rest stand a twelfth up): all where it leans. */
export const octaveOf = (harmonics: number): number => lerp(1, 0.12, harmonics)
