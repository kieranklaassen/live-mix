// A loop with hits at another length. Each hit is moved and none is changed:
// its start and what is heard of it first are copied frame for frame, and only
// what rings on after it is made longer or shorter, up to the start of the next.
//
// What rings on is made longer by going back in it and shorter by going on, at
// a few places, each a short crossfade. Its tones are turned at each of them so
// that they go on in phase (fit-ring.ts). What is no tone has no phase to keep
// and stays as it was: there it is a small jump between two places where the
// waves lie alike. The last piece always runs into the next hit as it did in the
// file, so a hit's start is never faded and what led up to it still does.
//
// The same jump mends a loop whose file does not go round, cut just anywhere or
// eased in and out at its ends. A hit that begins right there stays as it is,
// and what rings on gives way to it.

import { alikeness, evened, layStretches, type Slice } from './fit-lay'
import { ringer } from './fit-ring'
import { around, crossed } from './fit-round'

/** What is copied of a hit, or half the way to the next one where that is less. */
const KEPT_SECONDS = 0.06
/** A crossfade from one piece to the next: a whole wave of 50 Hz. */
const FADE_SECONDS = 0.02
/** No jump in what rings on is longer than this: more of them, and not further ones. */
const JUMP_SECONDS = 0.04
/** How far from its place a piece may be taken to lie in phase: half a wave of 40 Hz. */
const REACH_SECONDS = 0.0125
/** How far an onset may be after the start of its hit, and before it: it is more often heard late. */
const LATE_SECONDS = 0.02
const EARLY_SECONDS = 0.012
/**
 * How much of the sound is compared on each side of where a hit may begin. The
 * shortest places it, and the longest, a whole wave of a low note, keeps every
 * edge of such a wave from being taken for a hit.
 */
const SIDES_SECONDS = [0.003, 0.01, 0.03]
/** A hit has begun when it is this much under what it comes to, as a power: 50 dB. */
const BEGUN = 1e-5
/** A hit stands out where the sound moves this much more in the longest side after it than before: 4.5 dB. */
const STRUCK = 2.8
/**
 * And it is taken from a hair before, for what of it is too soft to tell. Whoever
 * puts the hit itself in its place adds this again.
 */
export const BEFORE_SECONDS = 0.0005
/** A hit this near the loop's join begins at it: there is no room between the two to mend anything in. */
const NEAR_SECONDS = 0.005
/** A file that was eased in and out is whole again this far from its ends. */
const EASED_SECONDS = 0.01
/** What rings on is brought up to its level by no more than 12 dB: after a sound that breaks off there is only noise. */
const MOST_GAIN = 4
/** Its tones by no more than 9.5 dB: the faint noise that is turned with them has peaks up to a third higher by that. */
const MOST_OF_TONES = 3

/** A hit of a loop. */
export interface Hit {
  /** The frame it begins at. */
  readonly at: number
  /** Whether it stands out. A held sound cut out of a longer one has an onset at its start and no hit. */
  readonly struck: boolean
}

/**
 * The hits of a loop, in order: an onset says where a hit is to about 10 ms,
 * and the hit begins where there is most after it for what there is before it.
 * The loop goes round, so a hit may begin before its first frame.
 */
export function findHits(
  audio: readonly Float32Array[],
  sampleRate: number,
  onsetsSec: readonly number[],
): Hit[] {
  const length = audio[0].length
  const late = Math.round(LATE_SECONDS * sampleRate)
  const looked = late + Math.round(EARLY_SECONDS * sampleRate)
  const sides = SIDES_SECONDS.map((seconds) => Math.round(seconds * sampleRate))
  const widest = Math.max(...sides)
  // How much the sound has moved from frame to frame, added up from the first one looked at.
  // Movement and not level, so a low note that rings under a hit does not hide it.
  const moved = new Float64Array(looked + 2 * widest + 1)
  const beginning = (seconds: number): { at: number; rise: number } => {
    const from = Math.round(seconds * sampleRate) - late - widest
    for (let i = 0; i + 1 < moved.length; i += 1) {
      const at = around(from + i, length)
      let power = 0
      // The step from the loop's end to its start is the file's and not the sound's.
      for (const x of audio) if (at > 0) power += (x[at] - x[at - 1]) ** 2
      moved[i + 1] = moved[i] + power
    }
    const floors = sides.map((side) => {
      let most = 0
      for (let i = widest; i <= widest + looked; i += 1) {
        most = Math.max(most, moved[i + side] - moved[i])
      }
      return BEGUN * most
    })
    const rise = (i: number, s: number): number =>
      (moved[i + sides[s]] - moved[i]) / (moved[i] - moved[i - sides[s]] + floors[s])
    let best = widest + late
    let most = 0
    for (let i = widest; i <= widest + looked; i += 1) {
      let is = 1
      for (let s = 0; s < sides.length; s += 1) is *= rise(i, s)
      // One that is over within the shortest side has as much after it from a little before it on.
      if (is >= most) [most, best] = [is, i]
    }
    return {
      at: around(from + best - Math.round(BEFORE_SECONDS * sampleRate), length),
      rise: rise(best, sides.length - 1),
    }
  }
  const found = onsetsSec.map((seconds): Hit => {
    const { at, rise } = beginning(seconds)
    return { at, struck: rise > STRUCK || seconds > EARLY_SECONDS }
  })
  // Whoever heard the onsets heard the file from its start, and where the last hits still ring
  // there the first one is easily missed. Gone round it shows, as a rise that no hit heard makes.
  const first = beginning(0)
  const heard = found.some(({ at }) => around(at + late, length) <= looked + widest)
  if (!heard && first.rise > STRUCK) found.push({ at: first.at, struck: true })
  return found.sort((a, b) => a.at - b.at)
}

/** The best of the whole numbers `from` to `to`: every fourth is tried, then those beside the best. */
function bestOf(from: number, to: number, worth: (at: number, step: number) => number): number {
  let best = from
  let most = -Infinity
  const look = (first: number, last: number, by: number): void => {
    for (let at = first; at <= last; at += by) {
      const is = worth(at, by)
      if (is > most) [most, best] = [is, at]
    }
  }
  look(from, to, 4)
  most = -Infinity
  look(Math.max(from, best - 3), Math.min(to, best + 3), 1)
  return best
}

/** One hit, copied, and what rings on after it: its tones in phase, and what is no tone by jumps. */
function laySlice(
  audio: readonly Float32Array[],
  sampleRate: number,
  ring: ReturnType<typeof ringer>,
  out: readonly Float32Array[],
  [start, end]: readonly [number, number],
  [place, placeEnd]: readonly [number, number],
): void {
  if (placeEnd - place === end - start) {
    audio.forEach((x, c) => out[c].set(x.subarray(start, end), place))
    return
  }
  const kept = Math.min(
    Math.round(KEPT_SECONDS * sampleRate),
    (end - start) >> 1,
    // Made half as long it still has something to ring on in.
    Math.floor(((placeEnd - place) * 2) / 3),
  )
  const slice: Slice = { start, end, place, placeEnd, kept }
  const tones = ring(slice)
  if (tones === null) layByJumps(audio, sampleRate, slice, out)
  else {
    layStretches(tones.stretches, MOST_OF_TONES, sampleRate, slice, out)
    if (tones.rest) {
      const under = audio.map(() => new Float32Array(placeEnd - place))
      const alone = { start: 0, end: end - start, place: 0, placeEnd: placeEnd - place, kept }
      layByJumps(tones.rest, sampleRate, alone, under)
      under.forEach((x, c) => {
        for (let i = kept; i < x.length; i += 1) out[c][place + i] += x[i]
      })
    }
  }
  audio.forEach((x, c) => out[c].set(x.subarray(start, start + kept), place))
}

/** What rings on in a slice, laid by jumps between places where the waves lie alike. */
function layByJumps(
  audio: readonly Float32Array[],
  sampleRate: number,
  slice: Slice,
  out: readonly Float32Array[],
): void {
  const { start, end, place, placeEnd, kept } = slice
  const rings = end - start - kept
  const wanted = placeEnd - place - kept
  const longer = wanted - rings
  // From here on a frame of the slice is counted from its hit, in the file and as it is laid.
  const jumps = Math.max(
    2,
    Math.ceil(Math.abs(longer) / (JUMP_SECONDS * sampleRate)),
    // Where it is made more than twice as long, as many as keep each of them inside what rings on.
    Math.ceil((2 * longer) / rings),
  )
  const part = wanted / (jumps + 1)
  const fade = Math.floor(Math.min(FADE_SECONDS * sampleRate, part, rings / (jumps + 1)))
  const fadeAt = (jump: number): number => kept + Math.round(part * jump - fade / 2)
  const reach = Math.round(REACH_SECONDS * sampleRate)

  // Each piece is laid so many frames later than it was: none for the first, which goes on from
  // the hit, and all of `longer` for the last, which runs into the next.
  const later = new Array<number>(jumps + 1).fill(0)
  later[jumps] = longer
  const meet = (jump: number, a: number, b: number, step: number): number => {
    const at = start + fadeAt(jump)
    return alikeness(audio, at - a, audio, at - b, fade, step)
  }
  for (let piece = 1; piece < jumps; piece += 1) {
    const due = Math.round((longer * piece) / jumps)
    const least = Math.max(due - reach, fadeAt(piece + 1) + fade - (end - start))
    const most = Math.min(due + reach, fadeAt(piece) - kept)
    // The two last jumps share what is over of a wave, and the worse of them counts: left to one
    // of them, half a wave would cancel the note.
    later[piece] = bestOf(Math.min(least, due), Math.max(most, due), (at, step) => {
      const before = meet(piece, later[piece - 1], at, step)
      return piece + 1 < jumps ? before : Math.min(before, meet(jumps, at, longer, step))
    })
  }
  const stretches = later.map((frames, piece) => ({
    sound: audio,
    stroke: start,
    later: frames,
    from: piece === 0 ? kept : fadeAt(piece),
    fade: piece === 0 ? 0 : fade,
  }))
  layStretches(stretches, MOST_GAIN, sampleRate, slice, out)
}

/** The loop `x`, which goes round, begun at its frame `at`. */
function begunAt(x: Float32Array, at: number): Float32Array {
  const from = around(at, x.length)
  const y = new Float32Array(x.length)
  y.set(x.subarray(from))
  y.set(x.subarray(0, from), x.length - from)
  return y
}

/**
 * A loop at `frames` frames with its `hits` moved and what rings on between
 * them made to fit. Each hit's place is its old one by the ratio.
 */
export function cutLoop(
  audio: readonly Float32Array[],
  sampleRate: number,
  hits: readonly Hit[],
  frames: number,
): Float32Array[] {
  const length = audio[0].length
  const starts = hits.map(({ at }) => at)
  // A start is a hair before its hit, and it is the hit that has its place by the ratio.
  const before = Math.round(BEFORE_SECONDS * sampleRate)
  const places = starts.map((start) => Math.round(((start + before) * frames) / length) - before)
  // Begun at its first hit the loop ends where that one comes again, and no slice goes round.
  const begun = audio.map((x) => begunAt(x, starts[0]))
  const ring = ringer(begun, sampleRate)
  const out = audio.map(() => new Float32Array(frames))
  starts.forEach((start, i) => {
    const last = i + 1 === starts.length
    laySlice(
      begun,
      sampleRate,
      ring,
      out,
      [start - starts[0], last ? length : starts[i + 1] - starts[0]],
      [places[i] - places[0], last ? frames : places[i + 1] - places[0]],
    )
  })
  return out.map((y) => begunAt(y, -places[0]))
}

/**
 * How sharp a corner `x`, gone round, has at frame `i`: a third difference. A
 * step or a bend stands out of it by far, and a loud low note does not.
 */
function cornerAt(x: Float32Array, i: number): number {
  const at = (before: number): number => x[around(i - before, x.length)]
  return Math.abs(at(0) - 3 * at(1) + 3 * at(2) - at(3))
}

/**
 * Whether the end of `x` and its start, played one after the other, make a
 * corner far sharper than any from `back` frames before there to `on` after.
 */
function breaks(x: Float32Array, back: number, on: number): boolean {
  let join = 0
  let near = 0
  for (let i = -back; i < on; i += 1) {
    if (i >= 0 && i < 3) join = Math.max(join, cornerAt(x, i))
    else near = Math.max(near, cornerAt(x, i))
  }
  return join > 2 * near
}

/**
 * Whether a file was eased in and out at its ends, as an editor does it by
 * itself: the moment about the join is less than half as loud as any other of
 * the loop, `whole` frames and more from there. Where a sound comes and goes,
 * or has a gap before every note, there are others as soft.
 */
function wasEased(audio: readonly Float32Array[], whole: number): boolean {
  const length = audio[0].length
  const step = Math.ceil(whole / 20)
  const about = (at: number): number => {
    let power = 0
    for (const x of audio) {
      for (let i = at - 2 * step; i < at + 2 * step; i += 1) power += x[i < 0 ? i + length : i] ** 2
    }
    return power
  }
  const join = about(0)
  for (let at = whole; at <= length - whole; at += step) if (about(at) <= 2 * join) return false
  return true
}

/**
 * A loop with a hit at its join. The hit stays as it is, and where what rings
 * on before it breaks off, the last moment of that goes to where the hit
 * begins from. The last `wave` frames are a whole wave of what rings on.
 */
function givingWay(audio: readonly Float32Array[], wave: number): readonly Float32Array[] {
  const length = audio[0].length
  const powerAt = (i: number): number => audio.reduce((sum, x) => sum + x[i] * x[i], 0)
  let mean = 0
  let most = 0
  for (let i = length - wave; i < length; i += 1) {
    const power = powerAt(i)
    mean += power / wave
    most = Math.max(most, power)
  }
  const jump = audio.reduce((sum, x) => sum + cornerAt(x, 0) ** 2, 0)
  // The step is the hit's own where it is small beside what rings on, where it goes further than
  // that does, and where the hit goes on with others like it.
  if (jump < 0.001 * mean || powerAt(0) > most) return audio
  const frames = wave >> 2
  if (!audio.some((x) => breaks(x, frames, frames >> 2))) return audio
  return audio.map((x) => {
    const y = x.slice()
    for (let i = 0; i < frames; i += 1) {
      const at = length - frames + i
      const on = crossed(i, frames)
      y[at] = (1 - on) * x[at] + on * x[0]
    }
    return y
  })
}

/**
 * A loop that goes round. One whose file was cut anywhere has a step from its
 * end to its start, and one that was eased in and out there has a hole: a
 * piece of it that lies in phase with both is laid across, over its last
 * moment more than over its first. No hit is touched by that, and none is in
 * the piece, or it would be heard twice.
 */
export function mendJoin(
  audio: readonly Float32Array[],
  sampleRate: number,
  hits: readonly Hit[],
): readonly Float32Array[] {
  const length = audio[0].length
  const starts = hits.filter(({ struck }) => struck).map(({ at }) => at)
  const fade = Math.min(Math.round(FADE_SECONDS * sampleRate), length >> 3)
  if (fade < 4) return audio
  const near = Math.round(NEAR_SECONDS * sampleRate)
  if (starts.some((start) => around(start + near, length) < 2 * near)) {
    return givingWay(audio, fade)
  }

  // Half of what follows the last hit is that hit's own.
  const since = starts.length > 0 ? (length - starts[starts.length - 1]) >> 1 : length
  const left = starts[0] ?? length
  const before = Math.min(fade, since >> 1)
  const after = Math.min(before >> 2, left)
  // A hole is filled only where no hit is near enough to be laid over or laid again.
  const whole = Math.round(EASED_SECONDS * sampleRate)
  const room = Math.min(since >> 1, left) >= 4 * whole
  const hole = room && wasEased(audio, whole) ? whole : 0
  if (hole === 0 && !audio.some((x) => breaks(x, before >> 1, Math.min(before >> 1, left)))) {
    return audio
  }
  // The piece is laid so that its frame `at` comes where the loop begins again. It goes on alone
  // from the one side of a hole to the other.
  const reach = 2 * Math.round(REACH_SECONDS * sampleRate)
  const furthest = Math.min(2 * hole + before + reach, since - hole - before)
  const ending = (at: number, step: number): number =>
    alikeness(audio, length - hole - before, audio, at - hole - before, before, step)
  const starting = (at: number, step: number): number =>
    alikeness(audio, at + hole, audio, hole, after, step)
  const at = bestOf(
    length - furthest,
    length - 2 * hole - after,
    (place, step) => ending(place, step) + starting(place, step),
  )
  const leaves = ending(at, 1)
  const meets = starting(at, 1)
  return audio.map((x) => {
    const y = x.slice()
    for (let i = 0; i < before; i += 1) {
      const on = crossed(i, before)
      const as = i - hole - before
      y[length + as] = evened(on, leaves) * ((1 - on) * x[length + as] + on * x[at + as])
    }
    for (let i = -hole; i < hole; i += 1) y[around(i, length)] = x[at + i]
    for (let i = hole; i < hole + after; i += 1) {
      const on = crossed(i - hole, after)
      y[i] = evened(on, meets) * ((1 - on) * x[at + i] + on * x[i])
    }
    return y
  })
}
