// The balance of a whole desk as its device reads it out, for the tests that
// hold a desk's display to its device.

import {
  REGION_METERS,
  regionsDb,
  type DeskRegions,
  type RegionGains,
} from '../components/displays/desk-regions'

/** What the four regions are turned by, out of the readings of a device. */
export const gainsOf = (readings: Readonly<Record<string, number>>): RegionGains =>
  REGION_METERS.map((name) => readings[name]) as unknown as RegionGains

/** What the balance makes of the level at `hz`, in dB. */
export const balanceDb = (
  hz: number,
  desk: DeskRegions,
  readings: Readonly<Record<string, number>>,
): number => regionsDb(hz, desk, gainsOf(readings))
