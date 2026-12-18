// How loud what rings on after a stroke is to be where it is laid, which is
// another place than the one it was read at.
//
// What is held against each other is how much there still is to come, up to the
// next stroke, and not how loud it is at the moment. Two partials that beat are
// softer at times than each of them, and no note was let go for that. Where a
// note dies away or is let go there is less still to come, and it stays less.

/** How finely the level of a ring is looked at: a note that is let go is gone in a few of these. */
const LEVEL_SECONDS = 0.005
/**
 * What is laid may be so much louder than it was, as a power: 3 dB. Partials
 * that beat meet at other moments than they did.
 */
const LET_GO = 2

/** The power of the sound from `start` to `end` in steps, and from each step on the most there still is. */
export function stillToCome(
  audio: readonly Float32Array[],
  start: number,
  end: number,
  step: number,
): Float64Array {
  const count = Math.max(1, Math.ceil((end - start) / step))
  const most = new Float64Array(count)
  for (let k = count - 1; k >= 0; k -= 1) {
    const from = start + k * step
    const to = Math.min(end, from + step)
    let power = 0
    for (const x of audio) for (let i = from; i < to; i += 1) power += x[i] * x[i]
    const mean = power / Math.max(1, to - from)
    most[k] = k + 1 < count ? Math.max(mean, most[k + 1]) : mean
  }
  return most
}

/** `steps` read at `at`, a place between two of its middles, with no corner: it would be one in the sound. */
export function between(steps: Float64Array, at: number): number {
  const place = Math.min(steps.length - 1, Math.max(0, at - 0.5))
  const below = Math.floor(place)
  const above = Math.min(steps.length - 1, below + 1)
  const on = place - below
  return steps[below] + on * on * (3 - 2 * on) * (steps[above] - steps[below])
}

/** How much of a sound is left when there is to be `wanted` of it and there is `is`, never more than all. */
const left = (wanted: number, is: number): number =>
  is > 0 ? Math.min(1, Math.sqrt(wanted / is)) : 1

/**
 * What brings what is laid down to the level that is due there, by that of
 * `sound`, the ring as it was. Each frame of `made` from `from` to `to` was read
 * at `readAt` of it, and `dueAt` of it is what is due.
 */
export function leveller(sound: readonly Float32Array[], sampleRate: number) {
  const step = Math.round(LEVEL_SECONDS * sampleRate)
  const still = stillToCome(sound, 0, sound[0].length, step)
  return (
    made: readonly Float32Array[],
    [from, to]: readonly [number, number],
    readAt: (place: number) => number,
    dueAt: (place: number) => number,
  ): void => {
    // First what it has by the place it was read at.
    for (let i = from; i < to; i += 1) {
      const gain = left(between(still, dueAt(i) / step), between(still, readAt(i) / step))
      for (const x of made) x[i] *= gain
    }
    // And then what a piece brought along from beyond the end of a note.
    const is = stillToCome(made, from, to, step)
    for (let i = from; i < to; i += 1) {
      const gain = left(LET_GO * between(still, dueAt(i) / step), between(is, (i - from) / step))
      for (const x of made) x[i] *= gain
    }
  }
}
