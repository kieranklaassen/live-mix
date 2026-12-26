// Which tuning a patch is played in: its own, or the piece's. In a file of its
// own, so that whoever plays a patch by hand can ask without the renderer.

import { type Patch } from '../core/devices/patch'
import { type KeyTuning } from '../core/music/tuning'
import { isKitInstrument } from './factory/kits'

/**
 * The tuning the notes of a patch are played in: its own (`Patch.tuning`) where
 * it has one, and else the piece's. The root, and for By ear the root of the
 * chord, are the piece's in both. So a piece in Equal still says its root:
 * without one a patch of its own tuning is on C. Nothing where the notes sound
 * as they are written: in Equal, and on a kit, whose keys pick drums.
 *
 * Whatever plays a patch asks this: a render, and a host that plays its keys,
 * which hands each key and the answer to `tuneKey`.
 */
export function tuningOf(
  patch: Pick<Patch, 'instrument' | 'tuning'>,
  piece?: KeyTuning,
): KeyTuning | undefined {
  const tuning = patch.tuning ?? piece?.tuning ?? 'equal'
  if (tuning === 'equal' || isKitInstrument(patch.instrument?.deviceId ?? '')) return undefined
  return { root: 0, ...piece, tuning }
}

/**
 * The stock instruments that play whole keys alone: a pitch between two of
 * them sounds at the nearer. In a tuning such a one goes to the key nearest to
 * each pitch, which in most of them is the key that is written.
 */
export const WHOLE_KEY_INSTRUMENTS: readonly string[] = ['felt-piano', 'thesis']
