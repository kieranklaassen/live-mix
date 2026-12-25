// What a hand does, whichever way it comes in: a finger is put down on a note,
// moves on it and is lifted. A MIDI controller (`MpeReader`), the pads of a
// Push (`PushFingers`) and a sheet of glass (`GlassFingers`) all say it in
// these events, and `playFingers` hands them to an instrument.

import { type FingerAxis } from '../devices/Device'

export type FingerEvent =
  /** A finger is on a note: a MIDI note number with a fraction where the keys have one, velocity 0..1. */
  | { type: 'down'; finger: number; note: number; velocity: number }
  /**
   * It moved: `bend` in semitones from the note, `press` and `slide` 0..1. A
   * finger that begins anywhere else than unbent, unpressed and in the middle
   * of its key moves there right after its `down`.
   */
  | { type: 'move'; finger: number; axis: FingerAxis; value: number }
  /** It is off again. Nothing more comes for this finger. */
  | { type: 'up'; finger: number; velocity: number }

/** Where a finger is that has done nothing yet but strike. */
export const FINGER_AT_REST: Readonly<Record<FingerAxis, number>> = {
  bend: 0,
  press: 0,
  slide: 0.5,
}

/** How far a note can be bent either way, in semitones. */
export const FINGER_BEND_MAX = 48

const AXIS_RANGE: Readonly<Record<FingerAxis, readonly [number, number]>> = {
  bend: [-FINGER_BEND_MAX, FINGER_BEND_MAX],
  press: [0, 1],
  slide: [0, 1],
}

/** `value` within what the axis can be. */
export function clampFinger(axis: FingerAxis, value: number): number {
  const [least, most] = AXIS_RANGE[axis]
  return Math.min(most, Math.max(least, value))
}

let lastFinger = 0

/**
 * A number no finger had before, on this page. The numbers double as note ids
 * on an instrument, so every reader draws from the one count: two of them on
 * one instrument never name each other's notes.
 */
export function nextFinger(): number {
  lastFinger = lastFinger >= 0x3fffffff ? 1 : lastFinger + 1
  return lastFinger
}

/** What plays fingers: a `NoteDevice` or an `InstrumentTrack`. */
export interface FingerPlayer {
  noteOn(noteId: number, frequency: number, gain?: number): void
  noteOff(noteId: number): void
  noteFinger?(noteId: number, axis: FingerAxis, value: number): void
}

/**
 * Hand finger events to an instrument, each finger's number as its note id. An
 * instrument without fingers plays the notes as they were struck.
 * `frequencyOf` is the tuning (default equal temperament at 440 Hz).
 */
export function playFingers(
  player: FingerPlayer,
  events: Iterable<FingerEvent>,
  frequencyOf: (note: number) => number = (note) => 440 * 2 ** ((note - 69) / 12),
): void {
  for (const event of events) {
    switch (event.type) {
      case 'down':
        player.noteOn(event.finger, frequencyOf(event.note), event.velocity)
        break
      case 'move':
        player.noteFinger?.(event.finger, event.axis, event.value)
        break
      case 'up':
        player.noteOff(event.finger)
        break
    }
  }
}
