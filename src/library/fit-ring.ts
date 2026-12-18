// What rings on after a stroke at another length: every piece of it from the
// place in the file that is due there, and in phase with the piece before.
//
// The ring is laid in overlapping pieces. Each is read in the file where the
// change of length puts it, so a glide goes the whole way it went, and a note
// that ends is over where it is to end. Two pieces read so no longer agree on
// where in its wave each tone is, and what does not agree cancels. So a piece is
// split into its partials, and each is turned until it goes on from the piece
// before. How far it would have moved on by itself is told by the file.
//
// About the two strokes the ring lies as it did. No piece holds anything of the
// noise of a stroke, and past the end of the slice the ring is read as it would
// have gone on if no other stroke had come. Up against the next stroke it
// changes over to how it lay in the file, for that stroke is copied with what
// still rings under it: it is turned back in a few steps, so that no partial is
// lost on the way. What is no tone is laid by jumps, as it was.

import { byJumps, type Slice } from './fit-lay'
import { leveller } from './fit-level'
import { type Knot, through } from './fit-moments'
import {
  type Frame,
  frameOf,
  goingOn,
  type Moved,
  movedOn,
  partialAt,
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
  type Room,
  tonesOf,
} from './fit-tones'

/**
 * How long a piece is at most, what a transform of 8192 frames holds. Two
 * partials some 25 Hz apart are told from each other in it, and nearer ones are
 * turned as one.
 */
export const LONG_PIECE_SECONDS = 0.17
/** And where a tone glides or trembles so fast that it is no one tone in a piece as long as that. */
export const SHORT_PIECE_SECONDS = 0.09
/** At least it is so long: a shorter one tells no two notes apart. */
const SHORTEST_SECONDS = 0.03
/** Its length goes by steps of four times this: slices nearly as long share a window, and a fourth of it is a whole number of frames. */
const STEP_SECONDS = 0.0025
/** What rings on is this many times as long as a piece: how a partial goes on shows from one piece to another. */
const ROOM = 1.25
/** So many pieces sound at once. With three, nine strokes in ten kept within 2.7 cents of their path, with four within 2.3. */
const OVERLAP = 4
/** What goes on past the end of a slice is told by a piece no longer than this: of what glides, the end. */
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
/**
 * A part of the way back each partial goes before that, piece by piece, and is
 * no further out of tune by it than a cent and a half. With a cent, a high one
 * was still so far off at the end that it came out 1.8 dB softer there.
 */
const OUT_OF_TUNE = 2 ** (1.5 / 1200) - 1
/** Partials as near as this may be of one tone that glides: so many bins of a transform no longer than the piece. */
const BESIDE = 8
/** The stroke goes over into its ring so long after what is copied of it, and within so long. */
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
 * What makes the rings of a loop: `ring` is what a slice sounds like from its
 * stroke to the next, or null where its ring has no tone, and `lengthOf` how
 * long its pieces are when they are to be no longer than so many seconds.
 */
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
  const lengthOf = ({ start, end, long }: Slice, longest: number): number => {
    // The first piece and the last one have their place as it is read and as it is laid.
    const free = Math.min(end - start, long) - frames(STRUCK_SECONDS) - leads
    return step * Math.floor(Math.min(frames(longest), free / ROOM) / step)
  }

  const ring = (slice: Slice, ends: readonly Knot[], longest: number): Float32Array[] | null => {
    const { start, end, long, kept } = slice
    const count = end - start
    const longer = long - count
    const length = lengthOf(slice, longest)
    if (length < frames(SHORTEST_SECONDS)) return null
    const room = {
      lowest: frames(STRUCK_SECONDS) + length / 2,
      highest: count - leads - length / 2,
      length,
    }
    const frame = frameFor(length)
    const sound = audio.map((x) => x.subarray(start, end))
    const mask = tonesOf(readerOf(sound, frame), sampleRate, room)
    if (mask === null) return null

    // The file up to where the next stroke is heard, and from there as it would have gone on.
    const short = Math.max(
      frames(SHORTEST_SECONDS),
      lengthOf(slice, Math.min(longest, GOES_ON_SECONDS)),
    )
    const on = goneOn(sound, frameFor(short), short, leads, (length * 3) / 4)
    const heard = heardEarly(sound, on, frames(LOOK_SECONDS), frames(EARLY_SECONDS))
    const own = Math.max(frames(DONE_SECONDS), heard)
    const ending = Math.min(frames(END_SECONDS), Math.floor((long - kept) / 4) - own)
    if (ending < frames(SHORTEST_END_SECONDS)) return null
    const joins = count - Math.max(frames(LOOK_SECONDS), heard)
    const ahead = joined(sound, on, joins, frames(0.002), frames(LET_GO_SECONDS))
    const isTonal = mask.every((value) => value === 1)
    const tones = isTonal
      ? ahead
      : onlyTones(readerOf(ahead, frame), mask, room, Math.ceil(count + length / 2))

    // Each piece is read where it is due, and about the two strokes and an end as it lies there. Where
    // an end comes late nothing rings after it, and only what changes over to the file lies as it did.
    const first = { at: room.lowest, place: room.lowest }
    const lasts = [room.highest, count - own - ending].map((at) => ({ at, place: at + longer }))
    const isAfter = (knot: Knot, other: Knot): boolean =>
      knot.at > other.at && knot.place > other.place
    const found = lasts.find((knot) =>
      ends.every((end) => isAfter(end, first) && isAfter(knot, end)),
    )
    const last = found ?? lasts[0]
    const readAt = through([first, ...(found ? ends : []), last])
    // Made longer it is read a little before what is due up against the next stroke, and is not softer for that.
    const isLed = longer > 0 && ends.length === 0
    const dueAt = through([
      { at: kept, place: kept },
      ...ends,
      isLed ? last : { at: count, place: long },
    ])
    const { rings, turnedBack } = turner(readerOf(tones, frame), room)
    const level = leveller(tones, sampleRate)
    const ring = rings(long, length / OVERLAP, readAt)
    level(ring, [kept, long], readAt, dueAt)
    const back = Math.floor(ending / STEPS_BACK)
    const backs = turnedBack([count - own - ending, count])
    const asItLies = (at: number): number => at
    for (const laid of backs) level(laid, [count - own - ending, count], asItLies, asItLies)

    // What is no tone goes under all of them, where it was laid.
    if (!isTonal) {
      const rest = sound.map((x, c) => x.map((value, i) => value - tones[c][i]))
      const under = byJumps(rest, sampleRate, { start: 0, end: count, long, kept })
      const withRest = (made: readonly Float32Array[], from: number, later: number): void =>
        made.forEach((x, c) => {
          for (let i = from; i + later < long && i < x.length; i += 1) x[i] += under[c][i + later]
        })
      withRest(ring, kept, 0)
      // Past an end the tones and the rest have a tail each. As they lie in the file one cancels the other.
      leveller(sound, sampleRate)(ring, [kept, long], dueAt, dueAt)
      for (const laid of backs) withRest(laid, count - own - ending, longer)
    }
    const changes = long - own - ending
    return layersOver(
      [
        { sound, later: 0, from: 0, fade: 0 },
        {
          sound: ring,
          later: 0,
          from: kept + frames(BEGINS_SECONDS),
          fade: frames(BEGINS_FADE_SECONDS),
        },
        ...[...backs, sound].map((laid, k) => ({
          sound: laid,
          later: longer,
          from: changes + k * back,
          fade: back,
        })),
      ],
      long,
    )
  }
  return { lengthOf, ring }
}

/** A piece of a ring: where it is laid, where it was read, what it is made of, and what led to that from the piece before. */
interface Piece {
  readonly place: number
  readonly centre: number
  readonly spectra: Spectra
  readonly partials: Partials
  readonly steps: readonly (Partials & Moved)[]
}

/**
 * How far each partial of each piece is still to be turned back until the last
 * piece, read from the end: it is to arrive there as it lies in the file. What
 * lies beside a stronger partial goes the same way round as that, for it may be
 * of the same tone.
 */
function stillToTurn(pieces: readonly Piece[], last: Turns, beside: number): Float64Array[] {
  const { partials, spectra } = pieces[pieces.length - 1]
  const { peaks } = partials
  const power = new Float64Array(spectra.re[0].length / 2 + 1)
  powerOf(spectra, power)
  const angles = last.cos.map((cos, p) => Math.atan2(last.sin[p], cos))
  const off: Float64Array[] = []
  off[pieces.length - 1] = angles.map((angle, p) => {
    let by = p
    for (const way of [-1, 1]) {
      for (let q = p + way; Math.abs(peaks[q] - peaks[p]) <= beside; q += way) {
        if (power[peaks[q]] > power[peaks[by]]) by = q
      }
    }
    return angle - 2 * Math.PI * Math.round((angle - angles[by]) / (2 * Math.PI))
  })
  for (let j = pieces.length - 2; j >= 0; j -= 1) {
    const { begins } = pieces[j + 1].partials
    off[j] = Float64Array.from(
      pieces[j].partials.peaks,
      (bin) => off[j + 1][partialAt(begins, bin)],
    )
  }
  return off
}

/**
 * What lays the pieces of a sound, the partials of each turned so that they go
 * on from the piece before.
 */
function turner(reader: Reader, { lowest, length }: Room) {
  const { empty, read } = reader
  const size = reader.window.length
  const bins = size / 2 + 1
  const power = new Float64Array(bins)
  const pieceAt = (at: number): Partials & { readonly spectra: Spectra } => {
    const spectra = empty()
    read(at, spectra)
    powerOf(spectra, power)
    return { ...partialsOf(power), spectra }
  }
  /** The turns of a piece, from those of the piece before. */
  const turnsOf = ({ steps }: Piece, before: Partials, turns: Turns): Turns => {
    let [from, now] = [before, turns]
    for (const step of steps) {
      now = goingOn(from, now, step, bins)
      from = step
    }
    return now
  }
  let last: { readonly piece: Piece; readonly turns: Turns } | null = null

  /** The ring up to frame `to`: the first piece as it is, and every `hop` frames another, read at `readAt`. */
  const rings = (
    to: number,
    hop: number,
    readAt: (place: number) => number,
  ): readonly Float32Array[] => {
    const first = pieceAt(lowest)
    const pieces: Piece[] = [
      { place: lowest, centre: lowest, spectra: first.spectra, partials: first, steps: [] },
    ]
    for (let place = lowest + hop; place < to + hop - length / 4; place += hop) {
      // Where the piece before would have gone on by itself its partials are the same, and tell which is which.
      const { centre: before, partials } = pieces[pieces.length - 1]
      const by = before + hop
      const centre = Math.round(readAt(place))
      const { spectra: went, ...goes } = pieceAt(by)
      const same = { ...goes, ...movedOn(went, went, partials.begins, goes.begins) }
      if (Math.abs(by - centre) < 2) {
        pieces.push({ place, centre: by, spectra: went, partials: goes, steps: [same] })
        continue
      }
      const piece = pieceAt(centre)
      const moved = movedOn(went, piece.spectra, goes.begins, piece.begins)
      const steps = [same, { ...piece, ...moved }]
      pieces.push({ place, centre, spectra: piece.spectra, partials: piece, steps })
    }

    // Once through as it comes, to see where each partial arrives, and once more with a part of the way back.
    let turns = unturned(first.begins.length)
    for (let j = 1; j < pieces.length; j += 1) {
      turns = turnsOf(pieces[j], pieces[j - 1].partials, turns)
    }
    const off = stillToTurn(pieces, turns, (BESIDE * size) / length)
    const { lay, made } = layer(reader, 0, to)
    turns = unturned(first.begins.length)
    let done = new Float64Array(first.begins.length)
    pieces.forEach((piece, j) => {
      const { place, spectra, partials } = piece
      if (j > 0) {
        const before = pieces[j - 1].partials
        const was = done
        turns = turnsOf(piece, before, turns)
        const { cos, sin } = turns
        done = Float64Array.from(partials.peaks, (bin, p) => {
          const back = was[partialAt(before.begins, bin)]
          const most = (2 * Math.PI * bin * hop * OUT_OF_TUNE) / size
          const by = (-off[j][p] - back) / (pieces.length - j)
          const turned = Math.min(most, Math.max(-most, by))
          const angle = Math.atan2(sin[p], cos[p]) + turned
          cos[p] = Math.cos(angle)
          sin[p] = Math.sin(angle)
          return back + turned
        })
      }
      last = { piece, turns }
      const laid = empty()
      copyPiece(spectra, laid)
      turn(laid, partials.begins, turns)
      lay(place, laid)
    })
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
      turn(piece.spectra, piece.partials.begins, step)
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
