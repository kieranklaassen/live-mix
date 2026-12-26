import { type Phrase } from '../types'

// What one person with a bow plays in a preview: keys that overlap where the
// left hand goes on in one bow, and a rest where the bow leaves the string.

export type Tone = readonly [beat: number, beats: number, note: number, gain: number]

/** A tune for one player, at so many seconds a beat. */
export const tune = /* @__NO_SIDE_EFFECTS__ */ (
  beatSec: number,
  tones: readonly Tone[],
): Phrase => ({
  notes: tones.map(([beat, beats, note, gain]) => ({
    atSec: beat * beatSec,
    durSec: beats * beatSec,
    note,
    gain,
  })),
})

/** The same few beats for notes that are all as long as each other; a note of zero is a rest. */
export const steps = /* @__NO_SIDE_EFFECTS__ */ (
  beatSec: number,
  beats: number,
  notes: readonly (readonly [note: number, gain: number])[],
): Phrase =>
  tune(
    beatSec,
    notes.map(([note, gain], at) => [at, beats, note, gain] as const).filter(([, , note]) => note),
  )
