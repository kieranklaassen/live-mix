// Whether a stroke is on its note from its beginning. A finger that slides onto a
// fret, a string that is bent and let go, a breath that finds its note: each of
// them begins beside it, and that is over within a tenth of a second or two. In
// the take it is an ornament. On a key it is in every note that is played there.
//
// So short a time is too short for a spectrum. The wave is laid on itself some
// periods later, and how much later it fits the best says how long a period is.

/** It is asked at these moments of a stroke, in seconds, and each time for so long, or for so many periods of a low note. */
const MOMENTS = [0.015, 0.035, 0.055, 0.075, 0.095]
const [LOOK_SEC, LOOK_PERIODS] = [0.03, 2.5]
/** The wave is laid on itself about so many seconds later: over several periods, a small difference adds up. With more periods than this it would fit as well one of them too far. */
const [LATER_SEC, MOST_PERIODS] = [0.011, 10]
/** So far to either side of the note it is looked for, in cents. */
const REACH = 80
/** How well the two have to fit, 1 being wholly. What else sounds, and the noise of a finger, make it less. */
const FITS = 0.85
/** From so many Hz on a note is looked at without its third tone and what lies over that. In a bar of metal those are no partials of it, and they are the loudest at first. */
const BARE_HZ = 400
/** So much of a stroke is looked at in all, in seconds. */
const ALL_SEC = 0.2

/** How many cents a stroke lies over its note in its first tenth of a second. Undefined where nobody can tell. */
export function startsOffIn(
  mix: Float32Array,
  sampleRate: number,
  { from, to, note }: { readonly from: number; readonly to: number; readonly note: number },
): number | undefined {
  const hz = 440 * 2 ** ((note - 69) / 12)
  const own = mix.subarray(from, Math.min(to, from + Math.round(ALL_SEC * sampleRate)))
  const wave = hz < BARE_HZ ? own : meanOver(own, Math.round(sampleRate / hz / 3))
  const found = MOMENTS.flatMap((sec) => {
    const off = offAt(wave.subarray(Math.round(sec * sampleRate)), sampleRate, hz)
    return off === undefined ? [] : [off]
  }).sort((a, b) => a - b)
  return found.length > MOMENTS.length / 2 ? found[found.length >> 1] : undefined
}

/** A wave with each sample the mean of so many: a tone with a whole number of waves in that is gone. */
function meanOver(wave: Float32Array, count: number): Float32Array {
  let sum = 0
  return wave.map((value, i) => {
    sum += value - (i < count ? 0 : wave[i - count])
    return sum / count
  })
}

/** How many cents a wave lies over a tone where it begins. */
function offAt(wave: Float32Array, sampleRate: number, hz: number): number | undefined {
  const periods = Math.min(MOST_PERIODS, Math.max(1, Math.floor(LATER_SEC * hz)))
  const later = (periods * sampleRate) / hz
  const size = Math.round(Math.max(LOOK_SEC, LOOK_PERIODS / hz) * sampleRate)
  const reach = 2 ** (REACH / 1200)
  const [first, last] = [Math.floor(later / reach) - 1, Math.ceil(later * reach) + 1]
  if (wave.length < size + last) return undefined
  let own = 0
  for (let i = 0; i < size; i += 1) own += wave[i] * wave[i]
  const fits: number[] = []
  let [best, at] = [0, -1]
  for (let lag = first; lag <= last; lag += 1) {
    let [both, other] = [0, 0]
    for (let i = 0; i < size; i += 1) {
      both += wave[i] * wave[i + lag]
      other += wave[i + lag] * wave[i + lag]
    }
    const fit = both / Math.sqrt(own * other + 1e-20)
    fits.push(fit)
    if (fit > best) [best, at] = [fit, fits.length - 1]
  }
  if (best < FITS || at < 1 || at > fits.length - 2) return undefined
  const [a, b, c] = fits.slice(at - 1, at + 2)
  const beside = (a - c) / (2 * (a - 2 * b + c))
  return 1200 * Math.log2(later / (first + at + beside))
}
