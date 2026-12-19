// What rings on after a stroke at another length. It goes on as it did, frame for
// frame, as far as it can (fit-moments.ts), and what is missing or too much is
// made up for in the last moment before the next stroke.
//
// That moment is laid in overlapping pieces, each read in the file at the place
// that is due there. Two pieces read so no longer agree on where in its wave
// each tone is, and what does not agree cancels. So a piece is split into its
// partials, and each is turned until it goes on from the piece before. How far it
// would have moved on by itself is told by the file.
//
// Up against the next stroke the ring changes over to how it lay in the file, for
// that stroke is copied with what still rings under it: it is turned back in a few
// steps, so that no partial is lost on the way. No piece holds anything of that
// stroke, for past the end of the slice the ring is read as it would have gone on
// if no other had come. What is no tone has no phase to keep. It goes on at its
// own pace too, and what is missing or too much of it is made up for by jumps.

import { byJumps, type Slice } from './fit-lay'
import { leveller } from './fit-level'
import { endOf, type Knot, ownUpTo, slides, swells, through } from './fit-moments'
import {
  type Frame,
  frameOf,
  goingOn,
  movedOn,
  type Partials,
  partialsOf,
  powerOf,
  readerOf,
  type Spectra,
  turn,
  type Turns,
  unturned,
} from './fit-partials'
import { crossed } from './fit-round'
import {
  copyPiece,
  goneOn,
  heardEarly,
  joined,
  layer,
  onlyTones,
  type Reader,
  tonesOf,
} from './fit-tones'

/**
 * How long a piece is. What it is laid in is short, and so is what it holds of the
 * moment before and after: with pieces of 45 ms or of 80 ms more strokes were off
 * by more than 3 dB there. It is longer where two tones lie so near to each other
 * that it would take them for one: so many waves of the difference of the two.
 */
const PIECE_SECONDS = 0.06
const WAVES_BETWEEN = 3.5
/** What is a tone is told in longer moments, what a transform of 8192 frames holds: tones some 25 Hz apart are two in it. */
const MOMENT_SECONDS = 0.17
/** At least it is so long: a shorter one tells no two notes apart. */
const SHORTEST_SECONDS = 0.03
/** Its length goes by steps of four times this: slices nearly as long share a window, and a fourth of it is a whole number of frames. */
const STEP_SECONDS = 0.0025
/** What rings on is this many times as long as a piece: how a partial goes on shows from one piece to another. */
const ROOM = 1.25
/** So many pieces sound at once. */
const OVERLAP = 4
/** What goes on past the end of a slice is told by a piece no longer than this where its tones do not need it: of what glides, the end. */
const GOES_ON_SECONDS = 0.08
/** The noise of a stroke is over so long after it. */
const STRUCK_SECONDS = 0.012
/** What leads up to the next stroke may be the start of it already: for so long before it no piece is read. */
const LEADS_SECONDS = 0.008
/** The next stroke is looked for from so long before the place where it was found, by steps of this. */
const EARLY_SECONDS = 0.014
const LOOK_SECONDS = 0.001
/** What was let go shows in the last so many seconds before that. */
const LET_GO_SECONDS = 0.01
/** How long the ring takes to change over to the file, at least and at most, and how long before the next stroke that is done. */
const SHORTEST_END_SECONDS = 0.002
const END_SECONDS = 0.01
const DONE_SECONDS = 0.003
/**
 * In so many steps each partial is turned back to where it lay in the file. Two
 * waves an eighth of a wave apart lose 0.7 dB where one gives way to the other.
 */
const STEPS_BACK = 4
/** The file goes over into its ring so long after what is copied of it, and within so long. */
const BEGINS_SECONDS = 0.004
const BEGINS_FADE_SECONDS = 0.003

/** One of the sounds a slice is laid of, one after the other. */
interface Layer {
  readonly sound: readonly Float32Array[]
  /** How many frames later it is laid than it lies in that. */
  readonly later: number
  /** The frame it takes over at, and for how many it does so. */
  readonly from: number
  readonly fade: number
}

/** Lays each sound from where it takes over up to where the next one has. */
function layersOver(layers: readonly Layer[], frames: number): Float32Array[] {
  return layers[0].sound.map((_, c) => {
    const y = new Float32Array(frames)
    layers.forEach(({ sound, later, from, fade }, k) => {
      const next = layers[k + 1]
      const to = next ? next.from + next.fade : frames
      for (let i = from; i < to; i += 1) {
        const on = i < from + fade ? crossed(i - from, fade) : 1
        y[i] = on * sound[c][i - later] + (1 - on) * y[i]
      }
    })
    return y
  })
}

/**
 * What is no tone after a stroke, at its own pace up to frame `own` and from
 * there on by jumps: up to where the sound ends, if it does, and from there to
 * the next stroke.
 */
function jumpsOver(
  sound: readonly Float32Array[],
  sampleRate: number,
  long: number,
  own: number,
  ends: readonly Knot[],
): Float32Array[] {
  const out = sound.map(() => new Float32Array(long))
  const [before, after] = ends
  const stops = [
    { at: 0, place: 0, kept: own },
    ...(before ? [{ ...before, kept: after.at - before.at }] : []),
    { at: sound[0].length, place: long, kept: 0 },
  ]
  stops.slice(1).forEach((to, k) => {
    const { at, place, kept } = stops[k]
    const slice = { start: at, end: to.at, long: to.place - place, kept }
    byJumps(sound, sampleRate, slice).forEach((x, c) => {
      x.set(sound[c].subarray(at, at + kept))
      out[c].set(x, place)
    })
  })
  return out
}

/** What makes a slice of a loop as long as it is to be, from its stroke to the next. */
export function ringer(audio: readonly Float32Array[], sampleRate: number) {
  const frames = (seconds: number): number => Math.round(seconds * sampleRate)
  const step = 4 * frames(STEP_SECONDS)
  const known = new Map<number, Frame>()
  const frameFor = (length: number): Frame => {
    const frame = known.get(length) ?? frameOf(2 ** Math.ceil(Math.log2(length)), length)
    known.set(length, frame)
    return frame
  }
  const leads = frames(LEADS_SECONDS)
  const begins = frames(BEGINS_SECONDS)
  const beginsFade = frames(BEGINS_FADE_SECONDS)
  /** How long a piece of a slice is that is to be no longer than so many seconds. */
  const lengthOf = ({ start, end, long }: Slice, longest: number): number => {
    // The first piece and the last one have their place as it is read and as it is laid.
    const free = Math.min(end - start, long) - frames(STRUCK_SECONDS) - leads
    return step * Math.floor(Math.min(frames(longest), free / ROOM) / step)
  }

  /**
   * The tones of a slice, which go on past its end as if no other stroke came,
   * what is none, if there is any, how long the pieces are they are laid in, and
   * the frames before the next stroke in which they change over to the file: `own`
   * as it lies there and `ending` on the way. Null where there is no tone, or no
   * room for it.
   */
  const split = (slice: Slice, sound: readonly Float32Array[]) => {
    const count = sound[0].length
    if (lengthOf(slice, PIECE_SECONDS) < frames(SHORTEST_SECONDS)) return null
    const moment = lengthOf(slice, MOMENT_SECONDS)
    const room = {
      lowest: frames(STRUCK_SECONDS) + moment / 2,
      highest: count - leads - moment / 2,
      length: moment,
    }
    const frame = frameFor(moment)
    const told = tonesOf(readerOf(sound, frame), sampleRate, room)
    if (told === null) return null
    const { mask, apart } = told
    const needed = Math.min(MOMENT_SECONDS, WAVES_BETWEEN / apart)
    const length = lengthOf(slice, Math.max(PIECE_SECONDS, needed))

    // The file up to where the next stroke is heard, and from there as it would have gone on.
    const looked = lengthOf(slice, Math.max(GOES_ON_SECONDS, needed))
    const short = Math.max(frames(SHORTEST_SECONDS), looked)
    const on = goneOn(sound, frameFor(short), short, leads, (moment * 3) / 4)
    const heard = heardEarly(sound, on, frames(LOOK_SECONDS), frames(EARLY_SECONDS))
    const own = Math.max(frames(DONE_SECONDS), heard)
    const free = slice.long - slice.kept - begins - beginsFade
    const ending = Math.min(frames(END_SECONDS), free - own)
    if (ending < frames(SHORTEST_END_SECONDS)) return null
    const joins = count - Math.max(frames(LOOK_SECONDS), heard)
    const ahead = joined(sound, on, joins, frames(0.002), frames(LET_GO_SECONDS))
    if (mask.every((value) => value === 1)) return { tones: ahead, rest: null, length, own, ending }
    const tones = onlyTones(readerOf(ahead, frame), mask, room, Math.ceil(count + length / 2))
    const rest = sound.map((x, c) => x.map((value, i) => value - tones[c][i]))
    return { tones, rest, length, own, ending }
  }

  return (slice: Slice): Float32Array[] => {
    const { start, end, long, kept } = slice
    const count = end - start
    const longer = long - count
    const sound = audio.map((x) => x.subarray(start, end))
    const ends = endOf(sound, sampleRate, slice)
    // What is on its way to the next stroke has to get there, and goes the whole way evenly.
    const ownOf = (isOnItsWay: boolean): number =>
      isOnItsWay && ends.length === 0 ? kept : ownUpTo(sampleRate, slice, ends)
    const parts = split(slice, sound)
    if (parts === null) {
      return jumpsOver(sound, sampleRate, long, ownOf(swells(sound, sampleRate, kept)), ends)
    }

    // The tones and the rest go on at their own pace, each as far as it can, and what is of both is copied.
    const { tones, rest, length, own, ending } = parts
    const last = { at: count - own - ending, place: long - own - ending }
    const until = tones.map((x) => x.subarray(0, count))
    const ofTones = Math.min(
      ownOf(swells(until, sampleRate, kept) || slides(until, sampleRate, kept)),
      last.place - begins - beginsFade,
    )
    const ofRest = rest ? ownOf(swells(rest, sampleRate, kept)) : ofTones
    const copied = Math.min(ofTones, ofRest)

    // From there on each piece is read where it is due, and about the next stroke and an end as it lies
    // there. Where an end comes late nothing rings after it, and only what changes over lies as it did.
    const lowest = frames(STRUCK_SECONDS) + length / 2
    const first = { at: Math.max(lowest, ofTones), place: Math.max(lowest, ofTones) }
    const isAfter = (knot: Knot, other: Knot): boolean =>
      knot.at > other.at && knot.place > other.place
    const isRoom = ends.every((knot) => isAfter(knot, first) && isAfter(last, knot))
    const readAt = through([first, ...(isRoom ? ends : []), last])
    // Made longer it is read a little before what is due up against the next stroke, and is not softer for that.
    const isLed = longer > 0 && ends.length === 0
    const dueAt = through([
      { at: ofTones, place: ofTones },
      ...ends,
      isLed ? last : { at: count, place: long },
    ])
    // The last piece lies where the ring changes over to the file, and as much later than there.
    const from = Math.max(lowest, copied - length / OVERLAP)
    const many = Math.ceil((last.place - from) / (length / OVERLAP))
    const hop = Math.floor((last.place - from) / many)
    const { rings, turnedBack } = turner(readerOf(tones, frameFor(length)))
    const ring = rings(last.place - many * hop, many, hop, readAt, long)
    // Each is levelled where it is heard, and what a window leaves past that counts for nothing.
    const back = Math.floor(ending / STEPS_BACK)
    const heard = [copied, last.place + back] as const
    const level = leveller(tones, sampleRate)
    level(ring, heard, readAt, dueAt)
    const backs = turnedBack([last.at, count])
    const asItLies = (at: number): number => at
    for (const laid of backs) level(laid, [last.at, last.at + ending], asItLies, asItLies)

    // What is no tone goes under all of them, where it was laid.
    if (rest) {
      const under = jumpsOver(rest, sampleRate, long, ofRest, ends)
      const withRest = (made: readonly Float32Array[], begin: number, later: number): void =>
        made.forEach((x, c) => {
          for (let i = begin; i + later < long && i < x.length; i += 1) x[i] += under[c][i + later]
        })
      withRest(ring, copied, 0)
      // Past an end the tones and the rest have a tail each. As they lie in the file one cancels the other.
      leveller(sound, sampleRate)(ring, heard, dueAt, dueAt)
      for (const laid of backs) withRest(laid, last.at, longer)
    }
    return layersOver(
      [
        { sound, later: 0, from: 0, fade: 0 },
        { sound: ring, later: 0, from: copied + begins, fade: beginsFade },
        ...[...backs, sound].map((laid, k) => ({
          sound: laid,
          later: longer,
          from: last.place + k * back,
          fade: back,
        })),
      ],
      long,
    )
  }
}

/** A piece of a ring: where it was read and what it is made of. */
interface Piece extends Partials {
  readonly centre: number
  readonly spectra: Spectra
}

/** What lays the pieces of a sound, the partials of each turned so that they go on from the piece before. */
function turner(reader: Reader) {
  const { empty, read } = reader
  const bins = reader.window.length / 2 + 1
  const power = new Float64Array(bins)
  const pieceAt = (centre: number): Piece => {
    const spectra = empty()
    read(centre, spectra)
    powerOf(spectra, power)
    return { ...partialsOf(power), centre, spectra }
  }
  let last: { readonly piece: Piece; readonly turns: Turns } | null = null

  /** The ring up to frame `to`: a piece at frame `from` as it is, and `many` more every `hop` frames, each read at `readAt`. */
  const rings = (
    from: number,
    many: number,
    hop: number,
    readAt: (place: number) => number,
    to: number,
  ): readonly Float32Array[] => {
    const { lay, made } = layer(reader, 0, to)
    let piece = pieceAt(from)
    let turns = unturned(piece.begins.length)
    for (let k = 0; k <= many; k += 1) {
      const place = from + k * hop
      if (k > 0) {
        // Where the piece before would have gone on by itself its partials are the same, and tell which is which.
        const goes = pieceAt(piece.centre + hop)
        const same = movedOn(goes.spectra, goes.spectra, piece.begins, goes.begins)
        turns = goingOn(piece, turns, { ...goes, ...same }, bins)
        const centre = Math.round(readAt(place))
        piece = Math.abs(goes.centre - centre) < 2 ? goes : pieceAt(centre)
        if (piece !== goes) {
          const moved = movedOn(goes.spectra, piece.spectra, goes.begins, piece.begins)
          turns = goingOn(goes, turns, { ...piece, ...moved }, bins)
        }
      }
      const laid = empty()
      copyPiece(piece.spectra, laid)
      turn(laid, piece.begins, turns)
      lay(place, laid)
    }
    last = { piece, turns }
    return made()
  }

  /** The last piece again, from frame `from` to `to` of the file, turned back step by step to how it lies there. */
  const turnedBack = ([from, to]: readonly [number, number]): (readonly Float32Array[])[] => {
    if (last === null) return []
    const { piece, turns } = last
    const step = unturned(turns.cos.length)
    turns.cos.forEach((cos, p) => {
      const angle = Math.atan2(turns.sin[p], cos) / STEPS_BACK
      step.cos[p] = Math.cos(angle)
      step.sin[p] = Math.sin(angle)
    })
    const backs = Array.from({ length: STEPS_BACK - 1 }, () => {
      turn(piece.spectra, piece.begins, step)
      const laid = empty()
      copyPiece(piece.spectra, laid)
      const { lay, made } = layer(reader, from, to)
      lay(piece.centre, laid)
      return made()
    })
    return backs.reverse()
  }
  return { rings, turnedBack }
}
