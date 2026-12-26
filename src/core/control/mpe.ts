// MIDI Polyphonic Expression, read: the bytes of a controller that gives each
// finger a channel of its own become finger events. Written from "MIDI
// Polyphonic Expression", version 1.0 (the MIDI Manufacturers Association,
// 2018). What it comes to:
//
// - A zone is a master channel and the member channels beside it: the lower
//   zone has channel 1 and those above it, the upper zone channel 16 and those
//   below. A finger plays on a member channel, and what is sent on the master
//   is for the whole zone. RPN 6 on a master channel (the configuration
//   message) sets how many members its zone has, 0 for none, and takes from
//   the other zone what it needs.
// - Bend, channel pressure and controller 74 on a member are that finger's
//   bend, press and slide. The same on the master is added to every finger.
// - Bend goes 48 semitones each way on a member and 2 on a master, until RPN 0
//   says otherwise. Said on one member, it is so for all of its zone.
// - With more fingers than channels some share one, and with it what they do.
// - Once a finger is up nothing on its channel is its own any more, also while
//   the pedal holds its note: the channel may belong to the next finger.
//
// A channel in no zone is read as an ordinary keyboard's: what it does is for
// all of its notes.

import { FINGER_AXES, type FingerAxis } from '../devices/Device'
import { clampFinger, FINGER_AT_REST, type FingerEvent, nextFinger } from './fingers'
import { MIDI_14BIT_MAX, MidiSplitter } from './midi'

/** Semitones of a full bend on a member channel until the controller says otherwise. */
export const MPE_BEND_RANGE = 48
/** The same on a master channel, and on a channel in no zone. */
export const MPE_MASTER_BEND_RANGE = 2
/** The most member channels a zone can have. */
export const MPE_MOST_MEMBERS = 15

export interface MpeReaderOptions {
  /**
   * Member channels of the lower zone, from channel 2 up, and of the upper
   * zone, from channel 15 down, until the controller sends a configuration
   * message. With neither given the lower zone has all 15, which is taken for
   * a guess: the first message from the controller replaces it whole. 0 and 0
   * is an ordinary keyboard.
   */
  lower?: number
  upper?: number
  /** Semitones of a full bend on a member channel (default 48) and on a master (default 2). */
  bendRange?: number
  masterBendRange?: number
  /**
   * What the sustain pedal does: `'hold'` (default) keeps a lifted finger's
   * note until the pedal comes up, `'pass'` leaves the pedal to the app.
   */
  pedal?: 'hold' | 'pass'
  /** Where the fingers' numbers come from (default `nextFinger`). */
  nextFinger?: () => number
}

export interface MpeZones {
  /** Member channels of each zone; 0 means there is no such zone. */
  lower: number
  upper: number
}

type Hand = Record<FingerAxis, number>

interface Note {
  readonly finger: number
  readonly key: number
  readonly channel: number
  /** Pressure sent for this key alone, which stands in for its channel's. */
  keyPress: number | null
  /** What its finger last did, once the finger is up and the pedal holds the note. */
  left: { hand: Hand; velocity: number } | null
  /** What was last said of it. */
  readonly said: Hand
}

interface Channel {
  /** The wheel, -1 to 1. */
  bend: number
  press: number
  slide: number
  pedal: boolean
  /** Semitones of a full bend. */
  range: number
  /** The two halves of the registered parameter that data entry goes to; both 127 for none. */
  parameter: number
  parameterFine: number
}

const LOWER_MASTER = 1
const UPPER_MASTER = 16
const CONTROLLER = {
  dataEntry: 6,
  dataEntryFine: 38,
  pedal: 64,
  slide: 74,
  otherParameterFine: 98,
  otherParameter: 99,
  parameterFine: 100,
  parameter: 101,
  allSoundOff: 120,
  resetAll: 121,
  allNotesOff: 123,
} as const
const NO_PARAMETER = 127
const PARAMETER = { bendRange: 0, zone: 6 } as const

function members(count: number | undefined): number {
  if (count === undefined || !Number.isFinite(count)) return 0
  return Math.min(MPE_MOST_MEMBERS, Math.max(0, Math.round(count)))
}

/** 0..127 on 0..1 with 64, the middle of a key, on 0.5. */
function slideOf(value: number): number {
  return value <= 64 ? value / 128 : 0.5 + (value - 64) / 126
}

/** 0..16383 on -1..1 with 8192, the wheel let go, on 0. */
function wheelOf(value: number): number {
  return value <= 8192 ? value / 8192 - 1 : (value - 8192) / (MIDI_14BIT_MAX - 8192)
}

/** What each finger on an MPE controller does. One reader to a port. */
export class MpeReader {
  private readonly splitter = new MidiSplitter()
  private readonly number: () => number
  private channels: Channel[] = []
  private notes: Note[] = []
  private zoneSizes: MpeZones = { lower: 0, upper: 0 }
  private guessed = false
  private out: FingerEvent[] = []

  constructor(private readonly options: MpeReaderOptions = {}) {
    this.number = options.nextFinger ?? nextFinger
    this.begin()
  }

  /** The zones as they are now. */
  get zones(): Readonly<MpeZones> {
    return { ...this.zoneSizes }
  }

  /** The fingers whose notes have not ended, held by hand or by the pedal. */
  get fingers(): readonly number[] {
    return this.notes.map(({ finger }) => finger)
  }

  /** Takes bytes as a port delivers them, and says what the fingers did. */
  read(data: ArrayLike<number>): FingerEvent[] {
    for (const [status, first, second = 0] of this.splitter.split(data)) {
      this.message(status & 0xf0, (status & 0x0f) + 1, first, second)
    }
    return this.taken()
  }

  /** Ends every note, as when the page is left. The zones stay as the controller set them. */
  release(): FingerEvent[] {
    this.end(() => true)
    for (const channel of this.channels) channel.pedal = false
    this.channels.forEach((_, channel) => this.settle(channel))
    return this.taken()
  }

  /** Ends every note and forgets what the controller said: it was unplugged, or is another one. */
  reset(): FingerEvent[] {
    const ended = this.release()
    this.splitter.reset()
    this.begin()
    return ended
  }

  private begin(): void {
    const { lower, upper, bendRange, masterBendRange } = this.options
    this.guessed = lower === undefined && upper === undefined
    const below = this.guessed ? MPE_MOST_MEMBERS : members(lower)
    this.zoneSizes = { lower: below, upper: Math.min(members(upper), this.roomBeside(below)) }
    this.channels = Array.from({ length: 17 }, (_, channel) => ({
      ...{ bend: 0, press: 0, slide: FINGER_AT_REST.slide, pedal: false },
      range:
        this.masterOf(channel) === null
          ? (masterBendRange ?? MPE_MASTER_BEND_RANGE)
          : (bendRange ?? MPE_BEND_RANGE),
      ...{ parameter: NO_PARAMETER, parameterFine: NO_PARAMETER },
    }))
  }

  private taken(): FingerEvent[] {
    const { out } = this
    this.out = []
    return out
  }

  // The zones ------------------------------------------------------------------------

  /** How many members the other zone can have beside one of `size`: two zones share the 14 channels between their masters. */
  private roomBeside(size: number): number {
    return size === 0 ? MPE_MOST_MEMBERS : Math.max(0, MPE_MOST_MEMBERS - 1 - size)
  }

  /** The master channel of a member; null for a master and for a channel in no zone. */
  private masterOf(channel: number): number | null {
    const { lower, upper } = this.zoneSizes
    if (channel > LOWER_MASTER && channel <= LOWER_MASTER + lower) return LOWER_MASTER
    if (channel < UPPER_MASTER && channel >= UPPER_MASTER - upper) return UPPER_MASTER
    return null
  }

  /** What a channel is to the zones: this changing means it enters or leaves one. */
  private placeOf(channel: number): string {
    const master = this.masterOf(channel)
    if (master !== null) return `member of ${master}`
    if (channel === LOWER_MASTER && this.zoneSizes.lower > 0) return 'master'
    return channel === UPPER_MASTER && this.zoneSizes.upper > 0 ? 'master' : 'none'
  }

  private configure(master: number, size: number): void {
    if (size > MPE_MOST_MEMBERS) return
    const all = Array.from({ length: 16 }, (_, i) => i + 1)
    const before = all.map((channel) => this.placeOf(channel))
    const [mine, other]: (keyof MpeZones)[] =
      master === LOWER_MASTER ? ['lower', 'upper'] : ['upper', 'lower']
    const there = this.guessed ? 0 : this.zoneSizes[other]
    this.guessed = false
    this.zoneSizes = {
      ...this.zoneSizes,
      [mine]: size,
      [other]: Math.min(there, this.roomBeside(size)),
    }
    const moved = new Set(all.filter((channel, i) => this.placeOf(channel) !== before[i]))
    // A note on a channel that enters or leaves a zone ends, and the channel starts afresh.
    this.end(({ channel }) => moved.has(channel))
    for (const channel of all) {
      const state = this.channels[channel]
      const zone = this.masterOf(channel) ?? channel
      if (moved.has(channel)) {
        Object.assign(state, { bend: 0, press: 0, slide: FINGER_AT_REST.slide, pedal: false })
      }
      if (moved.has(channel) || zone === master) {
        state.range = this.masterOf(channel) === null ? MPE_MASTER_BEND_RANGE : MPE_BEND_RANGE
      }
    }
    this.say(master)
  }

  // The messages ---------------------------------------------------------------------

  private message(command: number, channel: number, first: number, second: number): void {
    const state = this.channels[channel]
    switch (command) {
      case 0x90:
        if (second > 0) this.strike(channel, first, second / 127)
        else this.lift(channel, first, 0)
        return
      case 0x80:
        this.lift(channel, first, second / 127)
        return
      case 0xa0:
        for (const note of this.notes) {
          if (note.channel === channel && note.key === first && !note.left) {
            note.keyPress = second / 127
          }
        }
        break
      case 0xd0:
        state.press = first / 127
        for (const note of this.notes) if (note.channel === channel) note.keyPress = null
        break
      case 0xe0:
        state.bend = wheelOf((second << 7) | first)
        break
      case 0xb0:
        this.controller(channel, first, second)
        return
      default:
        return
    }
    this.say(channel)
  }

  private controller(channel: number, controller: number, value: number): void {
    const state = this.channels[channel]
    switch (controller) {
      case CONTROLLER.slide:
        state.slide = slideOf(value)
        this.say(channel)
        return
      case CONTROLLER.pedal:
        // The pedal is the zone's: on a member it means nothing.
        if (this.options.pedal === 'pass' || this.masterOf(channel) !== null) return
        state.pedal = value >= 64
        if (!state.pedal) this.end((note) => note.left !== null && this.hand(note) === channel)
        return
      case CONTROLLER.parameter:
        state.parameter = value
        return
      case CONTROLLER.parameterFine:
        state.parameterFine = value
        return
      case CONTROLLER.otherParameter:
      case CONTROLLER.otherParameterFine:
        state.parameter = NO_PARAMETER
        state.parameterFine = NO_PARAMETER
        return
      case CONTROLLER.dataEntry:
        this.dataEntry(channel, value)
        return
      case CONTROLLER.dataEntryFine:
        if (this.parameterOf(channel) === PARAMETER.bendRange) {
          this.setRange(channel, Math.floor(state.range) + Math.min(99, value) / 100)
        }
        return
      case CONTROLLER.resetAll:
        Object.assign(state, { bend: 0, press: 0 })
        for (const note of this.notes) if (note.channel === channel) note.keyPress = null
        this.controller(channel, CONTROLLER.pedal, 0)
        this.say(channel)
        return
      case CONTROLLER.allSoundOff:
      case CONTROLLER.allNotesOff:
        this.end((note) => note.channel === channel || this.hand(note) === channel)
        this.channels.forEach((_, each) => {
          if (each === channel || this.masterOf(each) === channel) this.settle(each)
        })
        return
      default:
        return
    }
  }

  /** The parameter picked on a channel. Its halves come in either order. */
  private parameterOf(channel: number): number {
    const { parameter, parameterFine } = this.channels[channel]
    return parameter * 128 + parameterFine
  }

  private dataEntry(channel: number, value: number): void {
    const parameter = this.parameterOf(channel)
    if (parameter === PARAMETER.bendRange) this.setRange(channel, value)
    if (parameter === PARAMETER.zone && (channel === LOWER_MASTER || channel === UPPER_MASTER)) {
      this.configure(channel, value)
    }
  }

  private setRange(channel: number, semitones: number): void {
    const master = this.masterOf(channel)
    this.channels.forEach((state, each) => {
      if (each === channel || (master !== null && this.masterOf(each) === master)) {
        state.range = semitones
      }
    })
    this.say(master ?? channel)
  }

  // The notes ------------------------------------------------------------------------

  /** The channel whose pedal, and whose wheel if it is not the note's own, a note answers to. */
  private hand(note: Note): number {
    return this.masterOf(note.channel) ?? note.channel
  }

  private strike(channel: number, key: number, velocity: number): void {
    const hand = this.masterOf(channel) ?? channel
    this.end((note) => {
      if (note.key !== key) return false
      // The key can only come down again once it was up, whether or not that was heard.
      if (!note.left) return note.channel === channel
      // One the pedal holds is struck anew, as a string is, unless it was bent to another pitch.
      return this.hand(note) === hand && Math.abs(note.left.hand.bend) < 0.5
    })
    const finger = this.number()
    const said = { ...FINGER_AT_REST }
    this.notes.push({ finger, key, channel, keyPress: null, left: null, said })
    this.out.push({ type: 'down', finger, note: key, velocity })
    this.say(channel)
  }

  private lift(channel: number, key: number, velocity: number): void {
    const note = this.notes.find(
      (each) => each.channel === channel && each.key === key && !each.left,
    )
    if (!note) return
    if (this.channels[this.hand(note)].pedal) note.left = { hand: this.own(note), velocity }
    else this.end((each) => each === note, velocity)
    this.settle(channel)
  }

  /**
   * The last finger off a member channel takes its bend and its press along. The slide stays
   * where it is: a controller may leave out one that has not changed since.
   */
  private settle(channel: number): void {
    if (this.masterOf(channel) === null) return
    if (this.notes.some((each) => each.channel === channel && !each.left)) return
    Object.assign(this.channels[channel], { bend: 0, press: 0 })
  }

  private end(which: (note: Note) => boolean, velocity = 0): void {
    const kept: Note[] = []
    for (const note of this.notes) {
      if (!which(note)) kept.push(note)
      else {
        const { finger, left } = note
        this.out.push({ type: 'up', finger, velocity: left?.velocity ?? velocity })
      }
    }
    this.notes = kept
  }

  /** What a note's own finger does, the zone left out. */
  private own(note: Note): Hand {
    // The wheel and the pressure of a channel in no zone are for all it plays, held or left.
    if (note.left && this.masterOf(note.channel) !== null) return note.left.hand
    const { bend, range, press, slide } = this.channels[note.channel]
    return { bend: bend * range, press: note.keyPress ?? press, slide }
  }

  /** What its finger and its zone come to together. */
  private together(note: Note): Hand {
    const own = this.own(note)
    const master = this.masterOf(note.channel)
    if (master === null) return own
    const all = this.channels[master]
    return {
      bend: own.bend + all.bend * all.range,
      press: Math.max(own.press, all.press),
      slide: own.slide + all.slide - FINGER_AT_REST.slide,
    }
  }

  /** Says what has changed about the notes of a channel, and of its zone where it is a master. */
  private say(channel: number): void {
    for (const note of this.notes) {
      if (note.channel !== channel && this.hand(note) !== channel) continue
      const now = this.together(note)
      for (const axis of FINGER_AXES) {
        const value = clampFinger(axis, now[axis])
        if (value === note.said[axis]) continue
        note.said[axis] = value
        this.out.push({ type: 'move', finger: note.finger, axis, value })
      }
    }
  }
}
