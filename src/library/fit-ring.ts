// What rings on after a stroke at another length. It goes on as it did, frame for
// frame and at its own pace, for a drum falls and a string dies away as fast in
// every tempo, and there is a joint in it only where it has to be.
//
// Made shorter it is copied up to the next stroke, and only right before that goes
// over to what led up to it in the file. Made longer it goes back once, by as much as
// is missing, and its last moment is the file's own. Both ways the next stroke comes
// in over what rang under it in the file. A held note that is let go before that has a
// joint before its end, which has its place on the beat, and another in the gap after it.
// With no room for that it has the one before its end, and is let go as long before the
// next stroke as it was. A short one stays as long as it was, and what goes back does so
// after it is gone. Else its end would be heard twice.
//
// The two sides of a joint are two moments of the same tones, and what of them stands
// against each other cancels. Noise hides that, and right before a stroke it is soon over.
// A low tone would knock there, so its joint is as long as a wave of it. Where nothing
// sounds but tones they are turned until they go on (fit-turn.ts). Made longer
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
/** And both as long as a wave of what sounds there, or a low tone would knock: up to one of 50 Hz. */
const WAVE_SECONDS = 0.02
/** For so long before the next stroke, at least, nothing but the file is laid, or the stroke would begin with a corner. */
const OWN_SECONDS = 0.003
/** Two sides of a joint are held against each other for so long, a whole wave of 40 Hz. */
const ALIKE_SECONDS = 0.025
/** Two that are less alike than this lose more than 1 dB where one gives way to the other. */
const ALIKE = 0.9
/** A note that was let go is heard twice where it goes back so far that it falls by 14 dB on the way, in 45 ms or less. */
const AGAIN = 10 ** 1.4
const FALLS_SECONDS = 0.045
/** One that is let go so soon after its stroke stays as long as it was, as one with more room behind it does (fit-moments.ts). */
const SHORT_SECONDS = 0.13
/** But where it is so much softer than what sounds from one stroke to the next that is no matter: 40 dB. */
const SOFT = 10 ** -4
/** And how loud it is is told in so long. */
const HEARD_SECONDS = 0.01
/** In so many steps a tone is turned to where it lies in the file. Two that are a third of half a wave apart lose no more than 1.3 dB. */
const STEPS = 3
/** A note that slides late, or is let go right after its joint, is turned so long before the end of that. */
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
  const [last, fade, short, longest] = [
    LAST_SECONDS,
    JOINT_SECONDS,
    OVER_SECONDS,
    WAVE_SECONDS,
  ].map(frames)
  const [own, wide, slack, along, heard] = [
    OWN_SECONDS,
    ALIKE_SECONDS,
    END_SECONDS,
    ALONG_SECONDS,
    HEARD_SECONDS,
  ].map(frames)
  const turned = turner(sampleRate)

  /**
   * How many frames a joint takes that ends at frame `to` of a sound: `least` or a wave of what
   * sounds before it, if there are `most` for that. A tone moves by its level times its pitch from
   * frame to frame, so where there is noise or anything high as well a wave is short.
   */
  const fadeAt = (
    sound: readonly Float32Array[],
    to: number,
    least: number,
    most: number,
  ): number => {
    let [level, moves] = [0, 0]
    for (const x of sound) {
      for (let i = Math.max(1, to - wide); i < to; i += 1) {
        level += x[i] ** 2
        moves += (x[i] - x[i - 1]) ** 2
      }
    }
    const wave = moves > 0 ? Math.round(2 * Math.PI * Math.sqrt(level / moves)) : 0
    return Math.max(least, Math.min(wave, longest, most))
  }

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
    const its = fadeAt(out, long - early, Math.min(short, (long - kept) >> 2), (long - kept) >> 2)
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
    const longer = long - sound[0].length
    // The gap has room for no more than this to be put in or left out, and the end makes up for the rest.
    const room = Math.max(0, sound[0].length - after.at - early - short)
    const due = Math.max(longer - room, Math.min(longer + room, before.place - before.at))
    if (beforeEnd(before.at, due, kept).from - due - slack < kept >> 1) return null
    const [least, most] = [
      Math.max(due - slack, longer - room),
      Math.min(due + slack, longer + room),
    ]
    const later = bestOf(least, most, (by, step) => {
      const joint = beforeEnd(before.at, by, kept)
      return alikeness(sound, joint.from, sound, joint.from - by, joint.fade, step)
    })
    // The gap is mended as soon as the note is over in both, so that the last moment is the
    // file's own. Where it is too short for that it is mended right before the stroke.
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

  /** How loud a sound is in the 10 ms before frame `at` of it, as a power. */
  const powerAt = (sound: readonly Float32Array[], at: number): number =>
    sound.reduce(
      (all, x) => x.subarray(Math.max(0, at - heard), at).reduce((sum, v) => sum + v * v, all),
      0,
    )

  /**
   * The frame by which a slice goes over to its last moment, the file's own. One that is made
   * longer goes back there. Where a note that was let go would be heard twice for that, it goes
   * back before the note begins to fall, and `gone` is the frame from which on that is over.
   */
  const goesOver = (
    sound: readonly Float32Array[],
    { long, kept }: Slice,
    early: number,
  ): { readonly over: number; readonly gone: number | null } => {
    const count = sound[0].length
    const later = long - count
    const over = Math.min(count - early, long - Math.min(last, long >> 2))
    if (later < 0) return { over, gone: null }

    const all = sound.reduce((most, x) => x.reduce((sum, v) => sum + v * v, most), 0)
    const least = (SOFT * all * heard) / count
    const within = Math.min(later, frames(FALLS_SECONDS))
    const isLetGo = (at: number): boolean => {
      const then = powerAt(sound, Math.min(at + within, count - early))
      return powerAt(sound, at) > Math.max(least, AGAIN * then)
    }
    let falls = Math.max(kept, over - later)
    while (falls < over && !isLetGo(falls)) falls += heard >> 1
    if (falls >= over) return { over, gone: null }

    const loud = powerAt(sound, falls)
    let gone = falls
    while (gone < count && AGAIN * powerAt(sound, gone) > loud) {
      if (2 * powerAt(sound, gone) > loud) falls = gone
      gone += heard >> 1
    }
    return { over: falls, gone }
  }

  /**
   * Where the one joint is, in a slice that is not on its way anywhere: before a note is let
   * go that goes along with the next stroke, right before that stroke where the slice is made
   * shorter, and before its last moment, from frame `over` on, where it is made longer.
   */
  const jointOf = (
    sound: readonly Float32Array[],
    { long, kept }: Slice,
    early: number,
    ends: readonly Knot[],
    over: number,
    isLate: boolean,
  ): Joint => {
    const count = sound[0].length
    const later = long - count
    if (ends.length > 0) return beforeEnd(ends[0].at, later, kept)
    if (later < 0 && !isLate) {
      const to = long - early
      const its = fadeAt(sound, to, Math.min(short, (to - kept) >> 1), (to - kept) >> 1)
      return { from: to - its, fade: its }
    }
    const back = kept + Math.max(0, later)
    const its = fadeAt(sound, over, Math.min(fade, long >> 3), over - back)
    // A tone that slides late does so after the joint, and only once.
    return { from: isLate ? (back + over - its) >> 1 : over - its, fade: its }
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
    // stroke. Else one note is turned where the joint is, and so it is where it is let go after that.
    const isLetGo = powerAt(sound, to) > AGAIN * powerAt(sound, sound[0].length - early)
    const isThere = isNote && (later < 0 || isLate || isLetGo)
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
    const { over, gone } = goesOver(sound, slice, early)
    // A short note stays as long as it was, and the silence after it is made longer evenly. A
    // longer one goes along with the next stroke, and so does one with next to no silence after it.
    const isShort = over < Math.max(frames(SHORT_SECONDS), kept + later + fade)
    if (gone !== null && isShort && gone + heard + early < end - start) {
      return evenly(sound, { ...slice, kept: gone }, early, false)
    }
    const laid = (isLate: boolean): Float32Array[] | null =>
      once(sound, slice, early, jointOf(sound, slice, early, ends, over, isLate), isLate)
    return (
      (slide === 'late' ? laid(true) : null) ?? laid(false) ?? evenly(sound, slice, early, false)
    )
  }
}
