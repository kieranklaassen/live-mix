// What a whole desk does to the balance of a sound, for the displays of the
// desks. It is the device's own arithmetic (`cpp/kit/regions.h` and the law of
// each desk): four broad regions that lie over each other, parted by slopes of
// 6 dB an octave, each turned a little up or down. While a sound plays the
// device tells the four figures; before one they are those of the place.

import { clamp, dbToGain, follow, gainToDb } from '../display-kit'
import { type DisplayFrame, type DisplayView } from '../plate-display'

/** What the lows, the low middle, the middle and the highs are turned by, in dB. */
export type RegionGains = readonly [number, number, number, number]

/** Where the regions of a desk part, and how they stand at rest in a channel, a group and the sum. */
export interface DeskRegions {
  corners: readonly [number, number, number]
  rest: readonly [RegionGains, RegionGains, RegionGains]
}

/** The readings of the device, in the order of the regions. */
export const REGION_METERS = ['deepBy', 'thickBy', 'middleBy', 'topBy'] as const

/** The most a reading can be; past it something is wrong. */
const MOST = 24

/** How the regions stand before a sound: a table of the desk, as much of it as Amount has. */
export function regionsAtRest(view: DisplayView, desk: DeskRegions): RegionGains {
  const place = clamp(Math.round(view.value('place')), 0, 2)
  const share = Math.min(view.value('amount'), 1)
  return desk.rest[place].map((db) =>
    gainToDb(1 + share * (dbToGain(db) - 1)),
  ) as unknown as RegionGains
}

/** What the four of them make of the level at `hz`, in dB: they add up as sounds do, in step and across it. */
export function regionsDb(hz: number, desk: DeskRegions, gains: RegionGains): number {
  let real = 1
  let turned = 0
  let [underReal, underTurned] = [0, 0]
  gains.forEach((db, region) => {
    const by = dbToGain(db) - 1
    const f = region < 3 ? hz / desk.corners[region] : 0
    const [toReal, toTurned] = [1 / (1 + f * f), -f / (1 + f * f)]
    real += by * (toReal - underReal)
    turned += by * (toTurned - underTurned)
    ;[underReal, underTurned] = [toReal, toTurned]
  })
  return gainToDb(Math.hypot(real, turned))
}

/**
 * Moves `state` to where the regions are: what the device reports while there is
 * sound, what they are at rest before one, and nothing with the power off.
 */
export function followRegions(
  state: number[],
  frame: DisplayFrame<unknown>,
  desk: DeskRegions,
): RegionGains {
  const { signal, powered, dt } = frame
  const sounds = powered && ((signal?.input ?? signal?.output)?.peak ?? 0) > 0.001
  const rest = regionsAtRest(frame, desk)
  REGION_METERS.forEach((name, region) => {
    const read = sounds ? frame.meter(name) : rest[region]
    const to = powered && Number.isFinite(read) ? clamp(read, -MOST, MOST) : 0
    state[region] = follow(state[region] ?? to, to, dt, 0.03, 0.03)
  })
  return state as unknown as RegionGains
}
