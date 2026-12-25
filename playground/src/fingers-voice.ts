// A plain instrument with fingers for the page beside it: a rounded sawtooth
// for each note through a low-pass filter. Bend is its pitch, press its level
// and its light, slide how open it is. It stands in until a patch with an
// instrument of the library is wanted, and is made of the browser's own nodes,
// so the page needs nothing built.

import { type FingerAxis, type FingerPlayer } from '@kieranklaassen/live-mix'

interface Voice {
  source: OscillatorNode
  filter: BiquadFilterNode
  gain: GainNode
  frequency: number
  level: number
  press: number | null
  slide: number
}

/** A finger's values are smoothed for this long, in seconds. */
const SMOOTH = 0.008
const RELEASE = 0.25

export class FingerVoices implements FingerPlayer {
  private readonly voices = new Map<number, Voice>()
  private readonly out: GainNode

  constructor(readonly context: AudioContext) {
    this.out = context.createGain()
    this.out.gain.value = 0.16
    this.out.connect(context.destination)
  }

  noteOn(noteId: number, frequency: number, gain = 0.7): void {
    const { context } = this
    const source = context.createOscillator()
    source.type = 'sawtooth'
    source.frequency.value = frequency
    const filter = context.createBiquadFilter()
    filter.Q.value = 0.8
    const level = context.createGain()
    level.gain.value = 0
    source.connect(filter).connect(level).connect(this.out)
    source.start()
    const voice = { source, filter, gain: level, frequency, level: gain, press: null, slide: 0.5 }
    this.voices.set(noteId, voice)
    this.light(voice)
  }

  noteFinger(noteId: number, axis: FingerAxis, value: number): void {
    const voice = this.voices.get(noteId)
    if (!voice) return
    if (axis === 'bend') {
      voice.source.detune.setTargetAtTime(value * 100, this.context.currentTime, SMOOTH)
      return
    }
    voice[axis] = value
    this.light(voice)
  }

  noteOff(noteId: number): void {
    const voice = this.voices.get(noteId)
    if (!voice) return
    this.voices.delete(noteId)
    const now = this.context.currentTime
    voice.gain.gain.cancelScheduledValues(now)
    voice.gain.gain.setTargetAtTime(0, now, RELEASE / 5)
    voice.source.stop(now + RELEASE * 2)
    voice.source.onended = () => voice.gain.disconnect()
  }

  private light(voice: Voice): void {
    const { press, level, slide, frequency } = voice
    const now = this.context.currentTime
    // Until the finger presses, the note is as hard as it was struck.
    const hard = press === null ? level : 0.5 * level + press * (1 - 0.5 * level)
    voice.gain.gain.setTargetAtTime(hard * hard, now, SMOOTH)
    const open = Math.min(9000, frequency * 2 ** (0.5 + 2 * hard + 2.4 * (slide - 0.5)))
    voice.filter.frequency.setTargetAtTime(open, now, SMOOTH)
  }
}
