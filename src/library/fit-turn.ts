// The last of what rings on after a stroke, with each of its tones turned so that it
// goes on from another moment of the same ring.
//
// Two moments of a chord lie alike nowhere near each other, for each note is at
// another place in its wave. One shift in time could bring one note together with
// itself, and a chord needs a turn for each partial. Each is turned by the same angle
// all the way, so it stays as high as it was and dies away as fast as it did. How far
// is told by the two moments themselves.
//
// No piece may hold anything of the next stroke, so past the end of the ring it is
// read as it would have gone on if no other had come (fit-tones.ts).

import {
  type Frame,
  frameOf,
  movedOn,
  partialsOf,
  powerOf,
  readerOf,
  turn,
  type Turns,
} from './fit-partials'
import { goneOn, joined, layer, tonesOf } from './fit-tones'

/** No tone is turned that is lower than this: a wave of it takes longer than there is time to turn it back in. */
const LOWEST_HZ = 90
/** The partials of one note lie as far from each other as the lowest of them is high, or nearly so. */
const ITS_OWN = 0.9
/** Two moments of one note that are more alike than this are less than a quarter of a wave off, and keep their level as they are (evened in fit-lay.ts). */
const QUARTER = 0.2
/** How long a piece is that is turned: longer where two tones lie so near to each other that it would take them for one. */
const PIECE_SECONDS = 0.06
/** So many waves of the difference of the two. */
const WAVES_BETWEEN = 3.5
/** What is a tone is told in longer moments, what a transform of 8192 frames holds: tones some 25 Hz apart are two in it. */
const MOMENT_SECONDS = 0.17
/** At least it is so long: a shorter one tells no two notes apart. */
const SHORTEST_SECONDS = 0.03
/** Its length goes by steps of four times this: slices nearly as long share a window, and a fourth of it is a whole number of frames. */
const STEP_SECONDS = 0.0025
/** So many pieces sound at once. */
const OVERLAP = 4
/** What goes on past the end of a ring is told by a piece at least so long: it has to tell its tones apart too. */
const GOES_ON_SECONDS = 0.08
/** The noise of a stroke is over so long after it. */
const STRUCK_SECONDS = 0.012
/** What leads up to the next stroke may be the start of it already: for so long before it no piece is read. */
const LEADS_SECONDS = 0.008
/** The ring changes over to what would have gone on within so long. */
const FADE_SECONDS = 0.002

/** A ring whose tones can be turned. */
interface Turned {
  /** Whether they are the partials of one note. */
  readonly isNote: boolean
  /** The end of the ring with each of them turned by this part of its way. */
  readonly turnedBy: (part: number) => readonly Float32Array[]
}

/** What turns the tones of a ring. */
export function turner(sampleRate: number) {
  const frames = (seconds: number): number => Math.round(seconds * sampleRate)
  const step = OVERLAP * frames(STEP_SECONDS)
  const leads = frames(LEADS_SECONDS)
  const known = new Map<number, Frame>()
  const frameFor = (length: number): Frame => {
    const frame = known.get(length) ?? frameOf(2 ** Math.ceil(Math.log2(length)), length)
    known.set(length, frame)
    return frame
  }

  /**
   * The tones of a ring, to be turned from where they are `later` frames before frame `at`
   * of it to where they are at `at`: what gives its end with each of them turned by a part
   * of that way. The next stroke is heard `early` frames before that end. Null where the ring
   * is not nothing but tones, is too short or too low, or has its joint right before the next stroke,
   * where there is no time for a chord and none is needed for one note that lies `alike` enough.
   */
  return (
    sound: readonly Float32Array[],
    at: number,
    later: number,
    early: number,
    alike: number,
  ): Turned | null => {
    const count = sound[0].length
    const free = count - frames(STRUCK_SECONDS) - leads
    const lengthOf = (longest: number): number =>
      step * Math.floor(Math.min(frames(longest), free) / step)
    const moment = lengthOf(MOMENT_SECONDS)
    if (moment < frames(SHORTEST_SECONDS)) return null
    const told = tonesOf(readerOf(sound, frameFor(moment)), sampleRate, {
      lowest: frames(STRUCK_SECONDS) + moment / 2,
      highest: count - leads - moment / 2,
      length: moment,
    })
    if (!told?.isAll || told.lowest < LOWEST_HZ) return null
    const isNote = told.apart > ITS_OWN * told.lowest
    const isLast = at - later > count - early - leads
    if (isLast && (!isNote || alike > QUARTER)) return null
    const needed = WAVES_BETWEEN / told.apart
    const length = lengthOf(Math.max(PIECE_SECONDS, Math.min(MOMENT_SECONDS, needed)))

    const goes = lengthOf(Math.max(GOES_ON_SECONDS, Math.min(MOMENT_SECONDS, needed)))
    const on = goneOn(sound, frameFor(goes), goes, leads, length)
    const ring = joined(sound, on, count - early, frames(FADE_SECONDS))

    // The partials of both moments together, so that each has one stretch of the spectrum in both.
    const reader = readerOf(ring, frameFor(length))
    const [here, there] = [reader.empty(), reader.empty()]
    reader.read(at, here)
    reader.read(at - later, there)
    const bins = here.re[0].length / 2 + 1
    const [power, other] = [new Float64Array(bins), new Float64Array(bins)]
    powerOf(here, power)
    powerOf(there, other)
    const { begins } = partialsOf(power.map((value, k) => value + other[k]))
    const { re, im } = movedOn(here, there, begins, begins)
    const angles = Array.from(begins, (_, p) => Math.atan2(im[p], re[p]))
    const hop = length / OVERLAP
    const from = Math.max(0, at - later - length / 2)
    const turnedBy = (part: number): readonly Float32Array[] => {
      const turns: Turns = {
        cos: Float64Array.from(angles, (angle) => Math.cos(part * angle)),
        sin: Float64Array.from(angles, (angle) => Math.sin(part * angle)),
      }
      const { lay, made } = layer(reader, from, count)
      for (let centre = at - later - 2 * hop; centre <= count + hop; centre += hop) {
        reader.read(centre, there)
        turn(there, begins, turns)
        lay(centre, there)
      }
      return made()
    }
    return { isNote, turnedBy }
  }
}
