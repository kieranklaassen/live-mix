// The tones of what rings on after a stroke, at another length and in phase with
// themselves.
//
// What rings on is laid in a few stretches. Each is as it was in the file, and
// lies a little later than it did there, or earlier. Where one gives way to the
// next the waves of the two do not agree, and what does not agree cancels. So
// each partial of the next is turned until it goes on from the one before. Only
// at the very end, up against the next stroke, does the ring change over to how it
// lay in the file, for that stroke is copied with what still rings under it. It is
// turned back in a few steps there, so that no partial is lost on the way.
//
// The partials are told apart in a piece of the ring that is as long as the ring
// allows and holds nothing of either stroke. Past the last such piece the ring
// goes on as it would have if no stroke had come: each partial goes on in its
// wave, and dies away as fast as it did, and faster where the note was let go.
//
// What is no tone is given back as it was. A partial is a tone or not by how far
// it stands above what lies about it, and a ring is split into the two where it
// has some of both.

import { noLouder, type Slice, type Stretch } from './fit-lay'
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

/** How long a piece is at most, what a transform of 8192 frames holds, and at least: a shorter one tells no two notes apart. */
const LONGEST_SECONDS = 0.17
const SHORTEST_SECONDS = 0.03
/** Its length goes by steps of four times this, so that slices nearly as long share a window. */
const STEP_SECONDS = 0.0025
/** What rings on is this many times as long as a piece: how a partial goes on shows from one piece to another. */
const ROOM = 1.25
/** The noise of a stroke is over so long after it. */
const STRUCK_SECONDS = 0.012
/** What leads up to the next stroke may be the start of it already: for so long before it no piece is read. */
const LEADS_SECONDS = 0.008
/**
 * Two stretches lie no further apart than this, and so each no more than half of
 * it from its even place. Two partials that are too near to each other to be told
 * apart come out of step where stretches meet, so a few long ones do better.
 */
const JUMP_SECONDS = 0.06
/** How long two stretches sound together. */
const FADE_SECONDS = 0.02
/** How long the last one takes to change over to the file, at least and at most. */
const SHORTEST_END_SECONDS = 0.002
const END_SECONDS = 0.01
/** So long before the next stroke that is done. */
const DONE_SECONDS = 0.003
/**
 * In so many steps each partial is turned back to where it lay in the file. Two
 * waves an eighth of a wave apart lose 0.7 dB where one gives way to the other.
 */
const STEPS_BACK = 4
/**
 * A tone stands so much above what lies about it, as a power: 12 dB. In 48 slices
 * of noise nothing did, and of what rings on after a note 89 parts in 100 or more.
 */
const STANDS = 10 ** 1.2
/** What lies about it: so many bins to each side, of a transform no longer than the piece. */
const ABOUT = 12
/** Of the tones and what is no tone, one that is 20 dB under the other goes along with it. */
const LEAST = 1e-2

/** What rings on in a slice. */
export interface Ring {
  /** Its tones, in the stretches they are laid in. */
  readonly stretches: readonly Stretch[]
  /** What is no tone, from the stroke on, or null where there is nothing of it to speak of. */
  readonly rest: readonly Float32Array[] | null
}

type Reader = ReturnType<typeof readerOf>

/** Where a piece can lie in a slice, counted from its stroke, and hold nothing of either stroke. */
interface Room {
  readonly lowest: number
  readonly highest: number
  /** How long a piece is. */
  readonly length: number
}

/** The tones of what rings on. */
interface Tones {
  /** Their bins as ones among noughts. */
  readonly mask: Float64Array
  /** Whether the rest is so little that it goes along with them. */
  readonly all: boolean
  /** The last piece that can be read, and the one a quarter of a piece before it. */
  readonly last: Spectra
  readonly before: Spectra
}

/** What finds the tones of what rings on in the slices of a loop: null for one that has none. */
export function ringer(audio: readonly Float32Array[], sampleRate: number) {
  const frames = (seconds: number): number => Math.round(seconds * sampleRate)
  const step = 4 * frames(STEP_SECONDS)
  const [struck, leads, done] = [STRUCK_SECONDS, LEADS_SECONDS, DONE_SECONDS].map(frames)
  const known = new Map<number, Frame>()
  const frameFor = (length: number): Frame => {
    const frame = known.get(length) ?? frameOf(2 ** Math.ceil(Math.log2(length)), length)
    known.set(length, frame)
    return frame
  }

  return ({ start, end, place, placeEnd, kept }: Slice): Ring | null => {
    // From here on a frame is counted from the stroke, in the file and as it is laid.
    const count = end - start
    const free = count - struck - leads
    const length = step * Math.floor(Math.min(frames(LONGEST_SECONDS), free / ROOM) / step)
    if (length < frames(SHORTEST_SECONDS)) return null
    const room = { lowest: struck + length / 2, highest: count - leads - length / 2, length }

    const wanted = placeEnd - place - kept
    const longer = placeEnd - place - count
    const jumps = Math.max(1, Math.ceil(Math.abs(longer) / frames(JUMP_SECONDS)))
    const part = wanted / jumps
    const fade = Math.floor(Math.min(frames(FADE_SECONDS), part / 3))
    const ending = Math.floor(Math.min(frames(END_SECONDS), (part - fade) / 2 - done))
    const from = (jump: number): number => kept + Math.round(part * (jump - 0.5) - fade / 2)
    const later = (jump: number): number => Math.round((longer * jump) / jumps)
    // Where there is no room for that, or a stretch would go back into the stroke.
    if (ending < frames(SHORTEST_END_SECONDS)) return null
    if (from(1) - later(1) < room.lowest - length / 4) return null

    const frame = frameFor(length)
    const sound = audio.map((x) => x.subarray(start, end))
    const reader = readerOf(sound, frame)
    const found = tonesOf(reader, room)
    if (found === null) return null
    const tones = goneOn(reader, sound, found, room, leads, sampleRate)
    const { goesOn, turnedBack } = turner(readerOf(tones, frame), room)
    const stretches: Stretch[] = [{ sound: tones, stroke: 0, later: 0, from: 0, fade: 0 }]
    for (let jump = 1; jump <= jumps; jump += 1) {
      const until = jump < jumps ? from(jump + 1) + fade : placeEnd - place
      stretches.push({
        sound: goesOn(from(jump) + (fade >> 1), later(jump - 1), later(jump), from(jump), until),
        stroke: 0,
        later: later(jump),
        from: from(jump),
        fade,
      })
    }
    // And back to how it lay in the file, a step at a time.
    const back = Math.floor(ending / STEPS_BACK)
    const ends = [...turnedBack(count - done - ending, count), found.all ? sound : tones]
    ends.forEach((sound, k) => {
      const at = placeEnd - place - done - ending + k * back
      stretches.push({ sound, stroke: 0, later: longer, from: at, fade: back })
    })
    return {
      stretches,
      rest: found.all ? null : sound.map((x, c) => x.map((value, i) => value - tones[c][i])),
    }
  }
}

/** The tones of what rings on, or null where there are none to speak of. */
function tonesOf({ empty, read }: Reader, { lowest, highest, length }: Room): Tones | null {
  const [other, before, last] = [empty(), empty(), empty()]
  const size = last.re[0].length
  const bins = size / 2 + 1
  const power = new Float64Array(bins)
  const sum = new Float64Array(bins)
  const look = (at: number, into: Spectra): void => {
    read(at, into)
    powerOf(into, power)
    for (let k = 0; k < bins; k += 1) sum[k] += power[k]
  }
  look(highest - length / 4, before)
  look(highest, last)
  // A long ring is looked at where it begins as well, and halfway.
  if (highest - lowest > length / 2) {
    look(lowest, other)
    look((lowest + highest) >> 1, other)
  }

  // The level about a bin, as the mean of the logarithms: the few loud bins of a tone weigh little in it.
  const logs = new Float64Array(bins + 1)
  for (let k = 0; k < bins; k += 1) logs[k + 1] = logs[k] + Math.log(sum[k] + 1e-30)
  const wide = Math.round((ABOUT * size) / length)
  const { begins, peaks } = partialsOf(sum)
  const mask = new Float64Array(bins)
  let tonal = 0
  let rest = 0
  peaks.forEach((peak, p) => {
    const to = p + 1 < begins.length ? begins[p + 1] : bins
    let its = 0
    for (let k = begins[p]; k < to; k += 1) its += sum[k]
    const [low, high] = [Math.max(0, peak - wide), Math.min(bins, peak + wide + 1)]
    if (sum[peak] >= STANDS * Math.exp((logs[high] - logs[low]) / (high - low))) {
      mask.fill(1, begins[p], to)
      tonal += its
    } else rest += its
  })
  const least = LEAST * (tonal + rest)
  return tonal <= least ? null : { mask, all: rest <= least, last, before }
}

/**
 * What lays pieces of a sound one over the other, each about the frame it was
 * read at, and tells what they make from frame `from` to `to`.
 */
function layer({ fft, window }: Reader, channels: number, from: number, to: number) {
  const size = window.length
  const out = Array.from({ length: channels }, () => new Float32Array(to))
  const weight = new Float64Array(to)
  return {
    /** Lays a piece, whose spectrum is gone by that. */
    lay: (at: number, { re, im }: Spectra): void => {
      const begins = at - size / 2
      const first = Math.max(0, from - begins)
      const last = Math.min(size, to - begins)
      for (let i = first; i < last; i += 1) weight[begins + i] += window[i] * window[i]
      re.forEach((real, pair) => {
        fft.inverse(real, im[pair])
        for (const [c, made] of [real, im[pair]].entries()) {
          if (2 * pair + c >= channels) continue
          const x = out[2 * pair + c]
          for (let i = first; i < last; i += 1) x[begins + i] += window[i] * made[i]
        }
      })
    },
    /** What was laid: silence where there was next to nothing. */
    made: (): Float32Array[] => {
      for (const x of out) {
        for (let i = from; i < to; i += 1) x[i] = weight[i] > 1e-3 ? x[i] / weight[i] : 0
      }
      return out
    },
  }
}

/**
 * The tones of a slice from its stroke on, and for a while past its end as if
 * the next stroke had not come.
 */
function goneOn(
  reader: Reader,
  sound: readonly Float32Array[],
  { mask, all, last, before }: Tones,
  { lowest, highest, length }: Room,
  leads: number,
  sampleRate: number,
): readonly Float32Array[] {
  const count = sound[0].length
  const { lay, made } = layer(reader, sound.length, 0, count + (length * 3) / 4)

  // How far each partial goes on in half a piece, and how much of it is left by then.
  const bins = mask.length
  const [is, was] = [new Float64Array(bins), new Float64Array(bins)]
  powerOf(last, is)
  powerOf(before, was)
  const { begins } = partialsOf(is)
  const { re, im } = movedOn(last, before, begins, begins)
  const turns = { cos: new Float64Array(begins.length), sin: new Float64Array(begins.length) }
  const left = new Float64Array(bins)
  begins.forEach((begin, p) => {
    const end = p + 1 < begins.length ? begins[p + 1] : bins
    let [now, then] = [0, 0]
    for (let k = begin; k < end; k += 1) {
      now += is[k]
      then += was[k]
    }
    const angle = 2 * Math.atan2(im[p], re[p])
    turns.cos[p] = Math.cos(angle)
    turns.sin[p] = Math.sin(angle)
    left.fill(now < then ? now / then : 1, begin, end)
  })

  const piece = reader.empty()
  if (!all) {
    const steps = Math.ceil((highest - lowest) / (length / 2))
    for (let m = 0; m <= steps; m += 1) {
      const at = Math.round(lowest + (m * (highest - lowest)) / steps)
      reader.read(at, piece)
      louder(piece, mask)
      lay(at, piece)
    }
    louder(last, mask)
  }
  for (let at = highest + length / 2; at < count + length / 2; at += length / 2) {
    turn(last, begins, turns)
    louder(last, left)
    copy(last, piece)
    lay(at, piece)
  }
  const tones = made()
  noLouder(tones, sound, highest, count - leads, sampleRate)
  if (all) {
    const from = count - 2 * leads
    tones.forEach((y, c) => {
      const x = sound[c]
      y.set(x.subarray(0, from))
      for (let i = 0; i < leads; i += 1) {
        const on = crossed(i, leads)
        y[from + i] = (1 - on) * x[from + i] + on * y[from + i]
      }
    })
  }
  return tones
}

/**
 * What makes the stretches of a sound one after the other, the partials of each
 * turned so that they go on from the stretch before.
 */
function turner(reader: Reader, { lowest, highest, length }: Room) {
  const { empty, read } = reader
  let [before, now] = [empty(), empty()]
  const bins = before.re[0].length / 2 + 1
  const power = new Float64Array(bins)
  /** The partials of the piece laid last, how they were turned, and about which frame it lies. */
  let last: { readonly partials: Partials; readonly turns: Turns } | null = null
  let centre = 0
  const partialsAt = (at: number): Partials => {
    read(at, now)
    powerOf(now, power)
    return partialsOf(power)
  }
  /** The turns of a piece that lies as it did beside the one laid last. */
  const alike = (partials: Partials): Turns => {
    if (last === null) return unturned(partials.begins.length)
    const moved = movedOn(now, now, last.partials.begins, partials.begins)
    return goingOn(last.partials, last.turns, { ...partials, ...moved }, bins)
  }

  /**
   * The stretch that lies `later` than it did, heard from `from` to `to` as it is
   * laid. It goes on at frame `at` from the one that lies `wasLater`.
   */
  const goesOn = (
    at: number,
    wasLater: number,
    later: number,
    from: number,
    to: number,
  ): readonly Float32Array[] => {
    // The two are held against each other where neither holds a stroke, as near to there as can be.
    const [one, other] = [at - wasLater, at - later]
    const back = Math.min(0, highest - Math.max(one, other))
    const shift = Math.max(back, lowest - Math.min(one, other))
    const partials = partialsAt(one + shift)
    const turns = alike(partials)
    ;[before, now] = [now, before]
    centre = other + shift
    const first = partialsAt(centre)
    const moved = movedOn(before, now, partials.begins, first.begins)
    last = { partials: first, turns: goingOn(partials, turns, { ...first, ...moved }, bins) }
    const { lay, made } = layer(reader, reader.channels, from - later, to - later)
    for (;;) {
      turn(now, last.partials.begins, last.turns)
      lay(centre, now)
      // This one is still heard a quarter of its length after its middle, and another would be read past the end.
      if (centre >= to - later - length / 4) return made()
      centre += length / 2
      const next = partialsAt(centre)
      last = { partials: next, turns: alike(next) }
    }
  }

  /** The end of the stretch made last, from frame `from` to `to` of the sound: each time turned back by a step more. */
  const turnedBack = (from: number, to: number): readonly (readonly Float32Array[])[] => {
    if (last === null) return []
    const { partials, turns } = last
    const step = unturned(partials.begins.length)
    turns.cos.forEach((cos, p) => {
      const angle = Math.atan2(turns.sin[p], cos) / STEPS_BACK
      step.cos[p] = Math.cos(angle)
      step.sin[p] = Math.sin(angle)
    })
    read(centre, now)
    const ends = Array.from({ length: STEPS_BACK - 1 }, () => {
      turn(now, partials.begins, step)
      copy(now, before)
      const { lay, made } = layer(reader, reader.channels, from, to)
      lay(centre, before)
      return made()
    })
    return ends.reverse()
  }
  return { goesOn, turnedBack }
}

function copy({ re, im }: Spectra, into: Spectra): void {
  re.forEach((part, pair) => into.re[pair].set(part))
  im.forEach((part, pair) => into.im[pair].set(part))
}

/** Makes every bin of a piece so much louder. */
function louder({ re, im }: Spectra, gains: Float64Array): void {
  const size = re[0].length
  for (const part of [...re, ...im]) {
    for (let k = 0; k < gains.length; k += 1) part[k] *= gains[k]
    for (let k = gains.length; k < size; k += 1) part[k] *= gains[size - k]
  }
}
