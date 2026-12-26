// What the display of Channel Strip hears: how loud each half octave is, going
// in and coming out, over the time that light takes along the ribbon.

import { biquad, clamp, follow, gainToDb, lerp } from '../display-kit'
import { type DisplayFrame, type DisplayLevel } from '../plate-display'

/** One thread for each half octave from 20 Hz. */
export const THREADS = 21
export const hzOf = (thread: number): number => 20 * 2 ** (thread / 2)

/** How long light takes along the whole ribbon, in seconds, and how finely it is kept. */
export const TRAVEL = 0.3
export const SLOTS = 10

/** A thread along the ribbon: its middle and its two inks, half as wide as they are thick. */
export interface Thread {
  y: Float32Array
  /** The same without its trembling. */
  calm: Float32Array
  ink: Float32Array
  warm: Float32Array
}

export interface State {
  /** The last few readings of each thread, going in and coming out, in dB. */
  came: Float32Array[]
  left: Float32Array[]
  head: number
  last: number
  /** 1 while there is sound, back to 0 when it has gone. */
  awake: number
  held: number
  /** The threads as they were last drawn, written again on every frame. */
  threads: Thread[]
}

/** How loud each half octave of a wave is, in dB. */
function levelsOf({ wave }: DisplayLevel, rate: number, out: Float32Array): void {
  const settle = 400
  for (let i = 0; i < THREADS; i++) {
    const { b0, a1, a2 } = biquad('bandpass', Math.min(hzOf(i), 19000), 2.2, 0, rate)
    let x1 = 0
    let x2 = 0
    let y1 = 0
    let y2 = 0
    let sum = 0
    for (let n = 0; n < wave.length; n++) {
      const x = wave[n]
      const y = b0 * (x - x2) - a1 * y1 - a2 * y2
      x2 = x1
      x1 = x
      y2 = y1
      y1 = y
      if (n >= settle) sum += y * y
    }
    const db = gainToDb(Math.sqrt(sum / Math.max(1, wave.length - settle)))
    out[i] = Number.isFinite(db) ? db : -120
  }
}

/** Reads the sound once a slot, and settles what stands still between two sounds. */
export function listen(frame: DisplayFrame<State>): void {
  const { state, signal, dt } = frame
  const input = signal ? (signal.input ?? signal.output) : null
  const sounds =
    frame.powered && signal !== null && Math.max(input?.peak ?? 0, signal.output.peak) > 3e-4
  state.awake = follow(state.awake, sounds ? 1 : 0, dt, 0.06, 0.6)
  if (!frame.powered) state.awake = 0
  state.held = follow(state.held, Math.max(0, -frame.meter('reduction')), dt, 0.02, 0.05)
  const slot = Math.floor((frame.now / TRAVEL) * SLOTS)
  if (slot === state.last || !signal || !input) return
  state.last = slot
  state.head = (state.head + 1) % SLOTS
  levelsOf(input, frame.sampleRate, state.came[state.head])
  levelsOf(signal.output, frame.sampleRate, state.left[state.head])
}

/** What a thread read `ago` slots before now. */
export function readAt(
  kept: readonly Float32Array[],
  head: number,
  thread: number,
  ago: number,
): number {
  const at = clamp(ago, 0, SLOTS - 1.001)
  const whole = Math.floor(at)
  const newer = kept[(head - whole + 2 * SLOTS) % SLOTS][thread]
  const older = kept[(head - whole - 1 + 2 * SLOTS) % SLOTS][thread]
  return lerp(newer, older, at - whole)
}

/** How bright a level is, 0 to 1 and a little over. */
export const lightOf = (db: number): number => clamp((db + 58) / 40, 0, 1.2) ** 1.7

export function newState(): State {
  const levels = () => Array.from({ length: SLOTS }, () => new Float32Array(THREADS).fill(-120))
  return { came: levels(), left: levels(), head: 0, last: -1, awake: 0, held: 0, threads: [] }
}
