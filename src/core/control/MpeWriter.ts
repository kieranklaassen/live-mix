// The other way round from ./mpe.ts: notes with fingers become the bytes an
// MPE instrument reads, for a hosted plug-in that takes MIDI and nothing else.
// Each note gets a member channel of the lower zone to itself, and with it its
// exact pitch: what a key number leaves out is in the channel's bend.

import { type FingerAxis } from '../devices/Device'
import { clampFinger, FINGER_AT_REST } from './fingers'
import { MIDI_14BIT_MAX } from './midi'
import { MPE_BEND_RANGE, MPE_MOST_MEMBERS } from './mpe'

interface Written {
  readonly key: number
  /** What the key's number leaves of the pitch, in semitones. */
  readonly rest: number
  readonly channel: number
}

/** 0..1 on 0..127 with 0.5, the middle of a key, on 64. */
function slideByte(place: number): number {
  return Math.round(place <= 0.5 ? place * 128 : 64 + (place - 0.5) * 126)
}

export class MpeWriter {
  private readonly notes = new Map<number, Written>()
  /** Member channels as MIDI counts them on the wire, the one longest unused first. */
  private readonly channels = Array.from({ length: MPE_MOST_MEMBERS }, (_, i) => i + 1)

  /** `send` takes one message at a time. */
  constructor(private readonly send: (bytes: readonly number[]) => void) {}

  /** Says that there is a zone of 15 members: once the instrument is there to hear it, before any note. */
  announce(): void {
    const { send } = this
    send([0xb0, 100, 6])
    send([0xb0, 101, 0])
    send([0xb0, 6, MPE_MOST_MEMBERS])
    // The parameter is let go of, so no later data entry is taken for it.
    send([0xb0, 100, 127])
    send([0xb0, 101, 127])
  }

  noteOn(noteId: number, frequency: number, gain: number): void {
    this.noteOff(noteId)
    if (!(frequency > 0)) return
    const pitch = 69 + 12 * Math.log2(frequency / 440)
    const key = Math.min(127, Math.max(0, Math.round(pitch)))
    const level = Math.min(1, Math.max(0, gain))
    const busy = new Map<number, number>()
    for (const { channel } of this.notes.values()) {
      busy.set(channel, (busy.get(channel) ?? 0) + 1)
    }
    // A free channel, or the one that is shared by the fewest: the first of these is the longest unused.
    const least = Math.min(...this.channels.map((channel) => busy.get(channel) ?? 0))
    const channel = this.channels.find((each) => (busy.get(each) ?? 0) === least) ?? 1
    this.used(channel)
    const note = { key, rest: pitch - key, channel }
    this.notes.set(noteId, note)
    // Where the finger starts goes before the note, so nothing is heard to go there.
    this.bend(note, 0)
    this.send([0xd0 | channel, 0])
    this.send([0xb0 | channel, 74, slideByte(FINGER_AT_REST.slide)])
    this.send([0x90 | channel, key, Math.max(1, Math.round(level * 127))])
  }

  /** Moves a held note. Once its key is up the channel is not the note's any more. */
  noteFinger(noteId: number, axis: FingerAxis, value: number): void {
    const note = this.notes.get(noteId)
    if (!note || !Number.isFinite(value)) return
    const to = clampFinger(axis, value)
    if (axis === 'bend') this.bend(note, to)
    else if (axis === 'press') this.send([0xd0 | note.channel, Math.round(to * 127)])
    else this.send([0xb0 | note.channel, 74, slideByte(to)])
  }

  noteOff(noteId: number): void {
    const note = this.notes.get(noteId)
    if (!note) return
    this.notes.delete(noteId)
    this.used(note.channel)
    this.send([0x80 | note.channel, note.key, 0])
  }

  private used(channel: number): void {
    this.channels.splice(this.channels.indexOf(channel), 1)
    this.channels.push(channel)
  }

  private bend({ rest, channel }: Written, semitones: number): void {
    const of = clampFinger('bend', rest + semitones) / MPE_BEND_RANGE
    const wheel = Math.min(MIDI_14BIT_MAX, Math.round(8192 + of * 8192))
    this.send([0xe0 | channel, wheel & 0x7f, wheel >> 7])
  }
}
