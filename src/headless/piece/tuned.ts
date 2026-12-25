// A piece in a tuning. Its notes are whole keys wherever they are read, written
// and held against each other: in the document, in the MIDI file and in all that
// is said of its harmony. What an instrument plays of them is another pitch, and
// that is worked out here, once it is known when each of them begins.

import {
  type KeyTuning,
  type KeyTuningFrom,
  type KeyTuningId,
  tuneKey,
} from '../../core/music/tuning'
import { playsMaker } from '../../dsp/patch-render'
import { tuningOf, WHOLE_KEY_INSTRUMENTS } from '../../dsp/tuning-of'
import { type FieldReader, inside } from '../fields'
import { quoted } from '../say'
import { tuningName } from '../tunings'
import { type PartSound, type Piece, type PiecePart } from './format'
import { type HeldNote, type PlayedNote, type PlayedPart } from './perform'
import { groupOf } from './roles'
import { type PlacedSection, type Timeline } from './timeline'

/** The key that a note sounds at: the one that is written, or a pitch between two of them. */
export const soundingNote = ({ note, tuned = note }: Pick<PlayedNote, 'note' | 'tuned'>): number =>
  tuned

/**
 * The tuning a part is played in, where that is not Equal: the one its document
 * gives it, or its sound has of its own, or that of the piece. Drums have none,
 * and neither has a loop, which is fitted to its key as it was recorded.
 */
export function tuningOfPart(
  { sound: { plays, drums }, tuning, role }: PiecePart,
  piece?: KeyTuningId,
): KeyTuningId | undefined {
  if (drums) return undefined
  if (plays.kind === 'recording') {
    // One that is struck as a drum keeps the pitch it has, unless its part says a tuning.
    const its = tuning ?? (groupOf(role) === groupOf('drums') ? undefined : piece)
    return plays.note === null || plays.loop !== undefined || its === 'equal' ? undefined : its
  }
  const { instrument, tuning: own } = plays.patch
  return tuningOf({ instrument, tuning: tuning ?? own ?? piece })?.tuning
}

/** Two beats this near are the same one. */
const NEAR = 1e-6

/** The section that a beat of the piece is in. Before the first there is the first, and after the last the last. */
function placeAt(beat: number, { places }: Timeline): PlacedSection | undefined {
  return places.filter((place) => place.beat <= beat + NEAR).at(-1) ?? places.at(0)
}

/** What a note is tuned against that begins on a beat: the root of its key, and that of the chord which stands there. */
function rootsAt(beat: number, timeline: Timeline, own?: PlacedSection): Omit<KeyTuning, 'tuning'> {
  const place = placeAt(beat, timeline)
  const inPlace = beat - (place?.beat ?? 0) + NEAR
  const stands = place?.section.chords.find(
    (each) => each.beat <= inPlace && inPlace < each.beat + each.beats,
  )
  const chordRoot = stands?.chord?.root
  const root = (own ?? place)?.section.key?.root ?? 0
  return { root, ...(chordRoot !== undefined && { chordRoot }) }
}

/** The key a note sounds at in a tuning, on what plays it: some instruments have whole keys alone. */
export function keyIn({ plays }: PartSound, note: number, context: KeyTuning): number {
  const key = tuneKey(note, context)
  const isWhole =
    plays.kind === 'instrument' && WHOLE_KEY_INSTRUMENTS.includes(plays.patch.instrument.deviceId)
  return isWhole ? Math.round(key) : key
}

/** The parts with every note at the pitch that its tuning gives it. A piece in Equal is as it was. */
export function tunedParts(
  parts: readonly PlayedPart[],
  piece: Piece,
  timeline: Timeline,
): PlayedPart[] {
  return parts.map((played) => {
    const tuning = tuningOfPart(played.part, piece.tuning)
    if (tuning === undefined) return played
    const { plays } = played.part.sound
    // What a note maker makes is tuned, and not what it is given.
    if (plays.kind === 'instrument' && playsMaker(plays.patch)) {
      return { ...played, tunings: tuningsIn(tuning, timeline) }
    }
    const tunedAt = (note: number, beat: number, own?: PlacedSection): number =>
      keyIn(played.part.sound, note, { tuning, ...rootsAt(beat, timeline, own) })
    const at = (each: PlayedNote): number => {
      // The hits of a recording are at its own pitch, which can lie between two keys.
      if (each.cut || !Number.isInteger(each.note)) return each.note
      const own = each.leadsInto === undefined ? undefined : timeline.places[each.leadsInto]
      return tunedAt(each.note, each.beat, own)
    }
    const notes = played.notes.map((each) => withPitch(played, each, at(each)))
    const held = played.held.map((each: HeldNote) =>
      withPitch(
        played,
        each,
        Number.isInteger(each.note) ? tunedAt(each.note, timeline.beatAt(each.atSec)) : each.note,
      ),
    )
    return { ...played, notes, held }
  })
}

/** Two lengths this near are the same one, in seconds. */
const SAME_SEC = 1e-6

/** A note at its pitch. A recording that rings to its end is longer where it is played lower. */
function withPitch<Note extends PlayedNote | HeldNote>(
  { part: { sound } }: PlayedPart,
  note: Note,
  tuned: number,
): Note {
  if (tuned === note.note) return note
  if (sound.plays.kind !== 'recording') return { ...note, tuned }
  const { seconds, note: own } = sound.plays
  const lasts = (key: number): number => seconds / 2 ** ((key - (own ?? key)) / 12)
  const isWhole = Math.abs(note.durSec - lasts(note.note)) < SAME_SEC
  return { ...note, tuned, ...(isWhole && { durSec: lasts(tuned) }) }
}

/** A tuning over the whole piece, anew where the key changes, and with By ear where the chord does. */
function tuningsIn(tuning: KeyTuningId, timeline: Timeline): KeyTuningFrom[] {
  const beats = timeline.places.flatMap(({ beat, section: { chords } }) => [
    beat,
    ...(tuning === 'by-ear' ? chords.map((each) => beat + each.beat) : []),
  ])
  const all = [...new Set(beats)]
    .sort((a, b) => a - b)
    .map((beat) => ({ tuning, ...rootsAt(beat, timeline), fromSec: timeline.secondsAt(beat) }))
  return all.filter(({ root, chordRoot }, i) => {
    const before = all[i - 1] as KeyTuningFrom | undefined
    return before?.root !== root || before.chordRoot !== chordRoot
  })
}

/** Says what a tuning of the piece or of a part cannot do. */
export function tellTuning(piece: Piece, reader: FieldReader): void {
  const { tuning, parts, form, key } = piece
  const tuned = parts.flatMap((part) => {
    const its = tuningOfPart(part, tuning)
    return its === undefined ? [] : [{ part, its }]
  })
  const [first] = tuned
  if (first && !key && form.some((section) => !section.key)) {
    const isOne = first.part.tuning !== undefined
    reader.mended(
      isOne ? inside(inside('parts', first.part.name), 'tuning') : 'tuning',
      `stands on the root of the key, and the piece names none, so it stands on C. "key": "D minor" puts it on D`,
    )
  }
  for (const part of parts) {
    const path = inside(inside('parts', part.name), 'tuning')
    const { plays } = part.sound
    const its = tuningOfPart(part, tuning)
    if (its === undefined && part.tuning !== undefined && part.tuning !== 'equal') {
      const why =
        part.sound.drums || plays.kind === 'instrument'
          ? 'its keys are drums'
          : 'it is a recording that has no key to go by'
      reader.mended(path, `is not heard, since ${why}`)
    }
    if (its === undefined || plays.kind !== 'instrument') continue
    const { instrument, maker } = plays.patch
    for (const { deviceId } of [instrument, ...Object.values(maker?.parts ?? {})]) {
      if (!WHOLE_KEY_INSTRUMENTS.includes(deviceId)) continue
      const which = deviceId === instrument.deviceId ? '' : ', which plays with it,'
      reader.mended(
        path,
        `${quoted(deviceId)}${which} plays the keys of a piano and nothing between them, so in ${tuningName(its)} each of its notes goes to the nearest one`,
      )
    }
  }
}
