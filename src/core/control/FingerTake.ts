// What a hand played, kept as notes: the finger events of a reader with their
// times go in, and a phrase comes out, each note with the lines its finger
// drew, thinned to the points that say it.

import { type FingerAxis } from '../devices/Device'
import { type FingerPoint, type NoteFingers, thinFingers } from '../devices/finger-lines'
import { type FingerEvent } from './fingers'

/** A note as a phrase has it (`PhraseNote`). */
export interface TakenNote {
  atSec: number
  durSec: number
  note: number
  gain: number
  fingers?: NoteFingers
}

/**
 * A hand sends nothing while it is still. After a pause longer than this the
 * old value is written once more just before the new one, or a line would
 * drift all through the pause.
 */
const STILL_SEC = 0.03
const JUST_BEFORE_SEC = 0.005
/** The shortest a note is written: a key that came down and up at one moment was played. */
const SHORTEST_SEC = 0.001

interface Taking {
  readonly note: TakenNote
  readonly lines: Partial<Record<FingerAxis, FingerPoint[]>>
  ended: boolean
}

export class FingerTake {
  private readonly taken: Taking[] = []
  private readonly open = new Map<number, Taking>()

  /** Adds what fingers did at `atSec`, on the clock the notes are to be written on. */
  add(events: Iterable<FingerEvent>, atSec: number): void {
    for (const event of events) {
      if (event.type === 'down') {
        const note = { atSec, durSec: 0, note: event.note, gain: event.velocity }
        const taking: Taking = { note, lines: {}, ended: false }
        this.open.set(event.finger, taking)
        this.taken.push(taking)
        continue
      }
      const taking = this.open.get(event.finger)
      if (!taking) continue
      const since = Math.max(0, atSec - taking.note.atSec)
      if (event.type === 'up') {
        this.open.delete(event.finger)
        taking.note.durSec = Math.max(SHORTEST_SEC, since)
        taking.ended = true
        continue
      }
      const line = (taking.lines[event.axis] ??= [])
      const last = line.at(-1)
      if (last && since - last[0] > STILL_SEC) line.push([since - JUST_BEFORE_SEC, last[1]])
      line.push([since, event.value])
    }
  }

  /** The notes so far, in the order they began. One still held is written up to `atSec`. */
  notes(atSec: number, tolerance?: Partial<Record<FingerAxis, number>>): TakenNote[] {
    return this.taken.map(({ note, lines, ended }) => {
      const fingers = thinFingers(lines, tolerance)
      const written = { ...note }
      if (!ended) written.durSec = Math.max(SHORTEST_SEC, atSec - note.atSec)
      if (Object.keys(fingers).length > 0) written.fingers = fingers
      return written
    })
  }

  /** Forgets everything, a held finger's note too. */
  clear(): void {
    this.taken.length = 0
    this.open.clear()
  }
}
