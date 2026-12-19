// What rings on after a stroke at another length. It goes on as it did, frame for
// frame and at its own pace, for a drum falls and a string dies away as fast in
// every tempo, and there is a joint in it only where it has to be.
//
// Made shorter it is copied up to the next stroke, and only right before that goes
// over to what led up to it in the file. Made longer it goes back once, by as much as
// is missing, and its last moment is the file's own. Both ways the next stroke comes
// in over what rang under it in the file. A held note that is let go before that has a
// joint before its end, which has its place on the beat, and another in the gap after it.
//
// The two sides of a joint are two moments of the same tones, and what of them stands
// against each other cancels. Noise hides that, and right before a stroke it is soon over.
// Where nothing sounds but tones they are turned until they go on (fit-turn.ts). Made longer
// they go on so from the joint up to the next stroke, and right before that are turned back
// in a few steps. Those of one note that is made shorter are turned there in as few.
//
// What is on its way to the next stroke, a swell or a slide, goes the whole way
// evenly, by jumps (fit-lay.ts). So does what is made so much longer that one jump
// back would reach into the stroke.

import { alikeness, byJumps, bestOf, evened, type Slice } from './fit-lay'
import { endOf, heardEarly, type Knot, slideOf, swells } from './fit-moments'
import { crossed } from './fit-round'
import { turner } from './fit-turn'

/** The last moment before the next stroke is the file's own where there is a joint before it: so long, or a quarter of what is laid. */
const LAST_SECONDS = 0.06
/** How long one side of a joint takes to give way to the other. */
const JOINT_SECONDS = 0.012
/** And right before the next stroke, where it is heard for as long as it takes: no longer than a click needs to be none. */
const OVER_SECONDS = 0.005
/** For so long before the next stroke, at least, nothing but the file is laid, or the stroke would begin with a corner. */
const OWN_SECONDS = 0.003
/** Two sides of a joint are held against each other for so long, a whole wave of 40 Hz. */
const ALIKE_SECONDS = 0.025
/** Two that are less alike than this lose more than 1 dB where one gives way to the other. */
const ALIKE = 0.9
/** In so many steps a tone is turned to where it lies in the file. Two that are a third of half a wave apart lose no more than 1.3 dB. */
const STEPS = 3
/** A note that slides late is turned so long before the end of its joint. */
const BEFORE_SECONDS = 0.02
/** Right before the next stroke there is less time: for a chord, of which not every tone has far to go, and for one note. */
const BACK_SECONDS = [0.007, 0.01]
/** The end of a held note may be this far from its place on the beat for the sake of the joint before it. */
const END_SECONDS = 0.002
/** And where it goes along with the next stroke it may be so far from there. */
const ALONG_SECONDS = 0.005

/** The frame at which one sound begins to give way to another, and for how many it does so. */
interface Joint {
  readonly from: number
  readonly fade: number
}

/** One of the sounds a slice is laid of, one after the other, with the joint from the one before. */
interface Layer extends Joint {
  readonly sound: readonly Float32Array[]
  /** How many frames later it is laid than it lies in that. */
  readonly later: number
}

/** Lays each sound from where it takes over up to where the next one does. */
function layersOver(layers: readonly Layer[], frames: number): Float32Array[] {
  const out = layers[0].sound.map(() => new Float32Array(frames))
  layers.forEach(({ sound, later, from, fade }, k) => {
    const before = layers[k - 1]
    const to = layers[k + 1]?.from ?? frames
    const alike = before
      ? alikeness(before.sound, from - before.later, sound, from - later, fade, 1)
      : 1
    out.forEach((y, c) => {
      for (let i = from; i < from + fade; i += 1) {
        const on = crossed(i - from, fade)
        const was = before.sound[c][i - before.later]
        y[i] = evened(on, alike) * ((1 - on) * was + on * sound[c][i - later])
      }
      y.set(sound[c].subarray(from + fade - later, to - later), from + fade)
    })
  })
  return out
}

/** What makes a slice of a loop as long as it is to be, from its stroke to the next. */
export function ringer(audio: readonly Float32Array[], sampleRate: number) {
  const frames = (seconds: number): number => Math.round(seconds * sampleRate)
  const [last, fade, short] = [LAST_SECONDS, JOINT_SECONDS, OVER_SECONDS].map(frames)
  const [own, wide, slack, along] = [OWN_SECONDS, ALIKE_SECONDS, END_SECONDS, ALONG_SECONDS].map(
    frames,
  )
  const turned = turner(sampleRate)

  /**
   * By jumps, every part of it as much longer or shorter as any other. The last of what
   * slides comes from up to a wave ahead, and right before the next stroke it is as it was.
   */
  const evenly = (
    sound: readonly Float32Array[],
    slice: Slice,
    early: number,
    slides: boolean,
  ): Float32Array[] => {
    const { long, kept } = slice
    const out = byJumps(audio, sampleRate, slice, slides ? wide : 0)
    out.forEach((y, c) => y.set(sound[c].subarray(0, kept)))
    const its = Math.min(short, (long - kept) >> 2)
    const own = { sound, later: long - sound[0].length, from: long - early - its, fade: its }
    return layersOver([{ sound: out, later: 0, from: 0, fade: 0 }, own], long)
  }

  /** The joint before a note is let go at frame `at`, for what is laid `later` frames later from there on. */
  const beforeEnd = (at: number, later: number, kept: number): Joint => {
    const to = Math.min(at, at + later)
    const its = Math.min(fade, (to - kept) >> 1)
    return { from: to - its, fade: its }
  }

  /**
   * A note that is let go before the next stroke. It comes to its end so much later or
   * earlier as the beat does, by a joint before that, and what is still missing or too
   * much is put in or left out in the gap after it. Null where there is no room for that.
   */
  const ended = (
    sound: readonly Float32Array[],
    { long, kept }: Slice,
    [before, after]: readonly Knot[],
    early: number,
  ): Float32Array[] | null => {
    const due = before.place - before.at
    if (beforeEnd(before.at, due, kept).from - due - slack < kept >> 1) return null
    const later = bestOf(due - slack, due + slack, (by, step) => {
      const joint = beforeEnd(before.at, by, kept)
      return alikeness(sound, joint.from, sound, joint.from - by, joint.fade, step)
    })
    // The gap is mended as soon as the note is over in both, so that the last moment is the
    // file's own. Where it is too short for that it is mended right before the stroke.
    const longer = long - sound[0].length
    const over = after.at + Math.max(later, longer)
    const isSoon = over + fade <= long - last
    const gap = isSoon
      ? { from: over, fade }
      : { from: long - early + Math.min(0, later - longer) - short, fade: short }
    if (gap.from < over) return null
    const first = { sound, later: 0, from: 0, fade: 0 }
    const end = { sound, later, ...beforeEnd(before.at, later, kept) }
    return layersOver([first, end, { sound, later: longer, ...gap }], long)
  }

  /**
   * Where the one joint is, in a slice that is not on its way anywhere: before a note is let
   * go that goes along with the next stroke, right before that stroke where the slice is made
   * shorter, and before its last moment where it is made longer.
   */
  const jointOf = (
    { start, end, long, kept }: Slice,
    early: number,
    ends: readonly Knot[],
    isLate: boolean,
  ): Joint => {
    const count = end - start
    const later = long - count
    if (ends.length > 0) return beforeEnd(ends[0].at, later, kept)
    if (later < 0 && !isLate) {
      const its = Math.min(short, (long - kept) >> 1)
      return { from: long - early - its, fade: its }
    }
    const its = Math.min(fade, long >> 3)
    const from = Math.min(count - early, long - Math.min(last, long >> 2)) - its
    // A tone that slides late does so after the joint, and only once.
    return { from: isLate ? (kept + Math.max(0, later) + from) >> 1 : from, fade: its }
  }

  /**
   * With one joint. Null where it would go back into the stroke, and where it is in the middle
   * of a tone that slides late and its two sides stand against each other.
   */
  const once = (
    sound: readonly Float32Array[],
    { long, kept }: Slice,
    early: number,
    joint: Joint,
    isLate: boolean,
  ): Float32Array[] | null => {
    const later = long - sound[0].length
    if (joint.from < kept + Math.max(0, later)) return null
    const to = joint.from + joint.fade
    const looked = Math.min(wide, kept)
    const alike = alikeness(sound, to - looked, sound, to - looked - later, looked, 1)
    const tones =
      alike < ALIKE ? turned(sound, joint.from + (joint.fade >> 1), later, early, alike) : null
    const first = { sound, later: 0, from: 0, fade: 0 }
    if (tones === null) {
      return isLate && alike < ALIKE ? null : layersOver([first, { sound, later, ...joint }], long)
    }

    const { isNote, turnedBy } = tones
    // Made longer they go on in phase from the joint on and are turned back right before the next
    // stroke. Else one note is turned where the joint is.
    const isThere = isNote && (later < 0 || isLate)
    const until = isThere ? to : long - early
    const time = frames(until < long - early ? BEFORE_SECONDS : BACK_SECONDS[+isNote])
    const its = Math.floor(Math.min(time, (until - kept) >> 1) / STEPS)
    const steps = Array.from({ length: STEPS }, (_, k) => {
      const left = 1 - (k + 1) / STEPS
      const from = until - (STEPS - k) * its
      return { sound: left > 0 ? turnedBy(left) : sound, later, from, fade: its }
    })
    const whole = isThere ? [] : [{ sound: turnedBy(1), later, ...joint }]
    return layersOver([first, ...whole, ...steps], long)
  }

  /** A slice at as many frames as it is to have. */
  return (slice: Slice): Float32Array[] => {
    const { start, end, long, kept } = slice
    const later = long - (end - start)
    const sound = audio.map((x) => x.subarray(start, end))
    if (later === 0) return sound.map((x) => x.slice())

    const room = Math.min(end - start, long) - kept
    const early = Math.min(Math.max(own, heardEarly(sound, sampleRate)), room >> 1)
    const ends = endOf(sound, sampleRate, slice)
    // A note that is let go nearly on the beat where it goes along with the next stroke does so.
    const isAlong = ends.every(({ at, place }) => Math.abs(later - (place - at)) < along)
    if (!isAlong) return ended(sound, slice, ends, early) ?? evenly(sound, slice, early, false)

    const slide = slideOf(sound, sampleRate, kept)
    const slides = slide === 'whole'
    if (slides || swells(sound, sampleRate, kept)) return evenly(sound, slice, early, slides)
    const laid = (isLate: boolean): Float32Array[] | null =>
      once(sound, slice, early, jointOf(slice, early, ends, isLate), isLate)
    return (
      (slide === 'late' ? laid(true) : null) ?? laid(false) ?? evenly(sound, slice, early, false)
    )
  }
}
