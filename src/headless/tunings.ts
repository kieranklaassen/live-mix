// The name of a tuning in a document: its id or what a menu calls it, however
// it is spelled in capitals and signs.

import { KEY_TUNING_LABELS, KEY_TUNINGS, type KeyTuningId } from '../core/music/tuning'
import { type FieldReader } from './fields'
import { nearestNames, sameName } from './names'
import { quoted } from './say'

const LABELS = Object.values(KEY_TUNING_LABELS)

/** The tuning that is called so. */
export function tuningNamed(asked: string): KeyTuningId | undefined {
  const label = sameName(asked, LABELS)
  return sameName(asked, KEY_TUNINGS) ?? KEY_TUNINGS.find((id) => KEY_TUNING_LABELS[id] === label)
}

/** What a menu calls a tuning. */
export const tuningName = (id: KeyTuningId): string => KEY_TUNING_LABELS[id]

/** A tuning as a document writes it. */
export function readTuning(
  value: unknown,
  path: string,
  reader: FieldReader,
): KeyTuningId | undefined {
  const asked = reader.text(value, path, 'the name of a tuning')
  if (asked === undefined) return undefined
  const found = tuningNamed(asked)
  if (found === undefined) {
    const near = () => nearestNames(asked, LABELS, 3, true)
    reader.wrong(path, `there is no tuning ${quoted(asked)}`, near)
  }
  return found
}
