// A piece that is mixed on a desk. Its document says which one in one word,
// `"mix": {"desk": "iron-desk"}`, and what reads the document puts a strip of
// it at the end of each part's effects and each group's, and its sum before
// those of the mix. From there on they are effects like any other: rendered,
// measured, moved and counted as those are. The document keeps the one word,
// so another desk is another word.

import { type PatchDevice } from '../../core/devices/patch'
import { type JsonValue } from '../../core/json'
import { DESK_PLACE, DESK_STRIPS, type DeskId, DESKS, isDesk } from '../../score/desk'
import { type KnownDevices, readEffect } from '../devices'
import { type FieldReader, inside, isMap } from '../fields'
import { listed, nearestNames, sameName } from '../names'
import { quoted } from '../say'
import { MIX, type PieceGroup, type PieceMix, type PiecePart } from './format'

/** What of a desk is told by where it stands, and not by whoever asks for it. */
const GIVEN = ['place', 'strip']
const PATH = inside(MIX, 'desk')

/** A desk as a piece asks for it: which, and what is set on all of it alike. */
export interface PieceDesk {
  readonly desk: DeskId
  readonly params?: Readonly<Record<string, number>>
}

const DESKS_SAID = listed(DESKS.map(quoted), 'or')

/** Reads what stands in "desk": the name of one, or one with settings for all of its strips. */
export function readDesk(
  written: JsonValue | undefined,
  devices: KnownDevices,
  reader: FieldReader,
): PieceDesk | undefined {
  if (written === undefined) return undefined
  const name = isMap(written) ? written.device : written
  if (typeof name !== 'string') {
    reader.wrong(PATH, `says which desk the piece is mixed on: ${DESKS_SAID}`)
    return undefined
  }
  const at = isMap(written) ? inside(PATH, 'device') : PATH
  const desk = sameName(name, DESKS)
  if (desk === undefined || !isDesk(desk)) {
    const near = (): string[] => nearestNames(name, DESKS)
    reader.wrong(at, `there is no desk ${quoted(name)}`, near, `. There are ${listed(DESKS)}`)
    return undefined
  }
  if (isMap(written)) {
    reader.only(written, PATH, ['device', 'params'], (field) =>
      field === 'preset'
        ? 'a preset is of one strip, and this is all of them: set what they share in "params"'
        : undefined,
    )
    const params = isMap(written.params) ? written.params : {}
    for (const given of GIVEN.filter((each) => Object.hasOwn(params, each))) {
      reader.wrong(inside(inside(PATH, 'params'), given), 'is given to each strip by its place')
    }
  }
  const params = readEffect(
    isMap(written) ? { device: desk, params: written.params } : desk,
    PATH,
    devices,
    reader,
  )?.params
  return { desk, ...(params && { params }) }
}

/** The parts, the groups and the mix with their strips and the sum of a desk among their effects. */
export function onDesk(
  { desk, params }: PieceDesk,
  parts: readonly PiecePart[],
  groups: readonly PieceGroup[],
): { parts: PiecePart[]; groups: PieceGroup[]; sum: PatchDevice } {
  const at = (place: number, n: number): PatchDevice => ({
    deviceId: desk,
    params: { ...params, place, strip: (n % DESK_STRIPS) + 1 },
  })
  return {
    parts: parts.map((part, n) => ({
      ...part,
      effects: [...part.effects, at(DESK_PLACE.channel, n)],
    })),
    groups: groups.map((group, n) => ({
      ...group,
      effects: [...group.effects, at(DESK_PLACE.group, parts.length + n)],
    })),
    sum: at(DESK_PLACE.sum, 0),
  }
}

/** The effects of a mix without the sum of its desk: those its document lists. */
export const listedEffects = ({ effects, desk }: PieceMix): readonly PatchDevice[] =>
  desk === undefined ? effects : effects.slice(1)
