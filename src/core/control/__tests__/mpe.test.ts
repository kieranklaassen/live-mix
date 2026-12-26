// Byte lists written from "MIDI Polyphonic Expression", version 1.0, and what
// the fingers behind them did.

import { describe, expect, it } from 'vitest'

import { MidiInput } from '../MidiInput'
import { type FingerEvent, playFingers } from '../fingers'
import { MpeReader, type MpeReaderOptions } from '../mpe'

/** The configuration message, in the order of the standard's own table: the fine half first. */
const zone = (master: number, members: number): number[] => [
  ...[0xb0 | (master - 1), 100, 6],
  ...[0xb0 | (master - 1), 101, 0],
  ...[0xb0 | (master - 1), 6, members],
]
const bendRange = (channel: number, semitones: number, cents?: number): number[] => {
  const status = 0xb0 | (channel - 1)
  const fine = cents === undefined ? [] : [status, 38, cents]
  return [status, 101, 0, status, 100, 0, status, 6, semitones, ...fine]
}
const on = (channel: number, key: number, velocity = 127) => [0x90 | (channel - 1), key, velocity]
const off = (channel: number, key: number, velocity = 0) => [0x80 | (channel - 1), key, velocity]
const bend = (channel: number, value: number) => [0xe0 | (channel - 1), value & 127, value >> 7]
const press = (channel: number, value: number) => [0xd0 | (channel - 1), value]
const slide = (channel: number, value: number) => [0xb0 | (channel - 1), 74, value]
const pedal = (channel: number, value: number) => [0xb0 | (channel - 1), 64, value]

const FULL = 16383

function reader(options: MpeReaderOptions = {}): MpeReader {
  let count = 0
  return new MpeReader({ nextFinger: () => (count += 1), ...options })
}

const down = (finger: number, note: number, velocity = 1): FingerEvent => {
  return { type: 'down', finger, note, velocity }
}
const move = (finger: number, axis: 'bend' | 'press' | 'slide', value: number): FingerEvent => {
  return { type: 'move', finger, axis, value }
}
const up = (finger: number, velocity = 0): FingerEvent => ({ type: 'up', finger, velocity })

describe('MpeReader', () => {
  it('says what one finger does on a channel of its own', () => {
    const mpe = reader()
    expect(mpe.zones).toEqual({ lower: 15, upper: 0 })
    expect(mpe.read(on(2, 60))).toEqual([down(1, 60)])
    expect(mpe.read(bend(2, FULL))).toEqual([move(1, 'bend', 48)])
    expect(mpe.read(bend(2, 0))).toEqual([move(1, 'bend', -48)])
    expect(mpe.read(bend(2, 8192))).toEqual([move(1, 'bend', 0)])
    expect(mpe.read(press(2, 127))).toEqual([move(1, 'press', 1)])
    expect(mpe.read(slide(2, 127))).toEqual([move(1, 'slide', 1)])
    expect(mpe.read(slide(2, 64))).toEqual([move(1, 'slide', 0.5)])
    expect(mpe.read(slide(2, 0))).toEqual([move(1, 'slide', 0)])
    expect(mpe.read(off(2, 60, 127))).toEqual([up(1, 1)])
    expect(mpe.fingers).toEqual([])
  })

  it('moves one finger of a chord and leaves the others', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...on(3, 64), ...on(4, 67)])
    expect(mpe.read([...bend(3, FULL), ...press(4, 127)])).toEqual([
      move(2, 'bend', 48),
      move(3, 'press', 1),
    ])
  })

  it('starts a note where its channel was put before it', () => {
    const mpe = reader()
    expect(mpe.read([...bend(5, FULL), ...press(5, 127), ...slide(5, 0)])).toEqual([])
    expect(mpe.read(on(5, 60))).toEqual([
      down(1, 60),
      move(1, 'bend', 48),
      move(1, 'press', 1),
      move(1, 'slide', 0),
    ])
  })

  it('hands nothing on to the next note of a channel but where the slide was', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...bend(2, 3000), ...press(2, 90), ...slide(2, 0), ...off(2, 60)])
    expect(mpe.read(on(2, 62))).toEqual([down(2, 62), move(2, 'slide', 0)])
    expect(mpe.read(off(2, 62))).toEqual([up(2)])
    // Nor to one that begins with the same finger's channel never having slid.
    expect(mpe.read(on(3, 62))).toEqual([down(3, 62)])
  })

  it('moves every note of a shared channel, and a new one begins as the channel is', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...bend(2, FULL)])
    expect(mpe.read(on(2, 64))).toEqual([down(2, 64), move(2, 'bend', 48)])
    expect(mpe.read(press(2, 127))).toEqual([move(1, 'press', 1), move(2, 'press', 1)])
    // One of the two lifts: the channel is still the other's.
    expect(mpe.read(off(2, 60))).toEqual([up(1)])
    expect(mpe.read(bend(2, 8192))).toEqual([move(2, 'bend', 0)])
  })

  it('takes pressure sent key by key in place of the channel’s', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...on(2, 64)])
    expect(mpe.read([0xa1, 64, 127])).toEqual([move(2, 'press', 1)])
    expect(mpe.read([0xa1, 61, 127])).toEqual([])
    expect(mpe.read([0xa1, 64, 0])).toEqual([move(2, 'press', 0)])
    // On the master as well, where a controller plays for those without fingers.
    mpe.read(on(1, 48))
    expect(mpe.read([0xa0, 48, 127])).toEqual([move(3, 'press', 1)])
  })

  it('adds the master’s bend, press and slide to every finger of its zone', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...on(3, 64), ...bend(2, 0)])
    expect(mpe.read(bend(1, FULL))).toEqual([move(1, 'bend', -46), move(2, 'bend', 2)])
    expect(mpe.read(press(1, 127))).toEqual([move(1, 'press', 1), move(2, 'press', 1)])
    expect(mpe.read(slide(1, 0))).toEqual([move(1, 'slide', 0), move(2, 'slide', 0)])
    // It stays for the next finger too, since it is not a finger's.
    expect(mpe.read(on(4, 67))).toEqual([
      down(3, 67),
      move(3, 'bend', 2),
      move(3, 'press', 1),
      move(3, 'slide', 0),
    ])
  })

  it('takes the bend range from RPN 0: of one member for all of them, of the master for it alone', () => {
    const mpe = reader()
    mpe.read([...bendRange(3, 24), ...on(2, 60), ...on(3, 64)])
    expect(mpe.read(bend(2, FULL))).toEqual([move(1, 'bend', 24)])
    mpe.read(bendRange(1, 12, 50))
    expect(mpe.read(bend(1, FULL))).toEqual([move(1, 'bend', 36.5), move(2, 'bend', 12.5)])
    // Off again: data entry without a parameter picked is nobody's.
    mpe.read([0xb1, 101, 127, 0xb1, 100, 127])
    expect(mpe.read([0xb1, 6, 2])).toEqual([])
    // Nor is it for a parameter of the other kind.
    mpe.read([0xb1, 99, 0, 0xb1, 98, 0])
    expect(mpe.read([0xb1, 6, 2])).toEqual([])
  })

  it('sets the zones the controller names, in either order of the two halves', () => {
    const mpe = reader()
    mpe.read(zone(1, 7))
    expect(mpe.zones).toEqual({ lower: 7, upper: 0 })
    mpe.read([0xbf, 101, 0, 0xbf, 100, 6, 0xbf, 6, 5])
    expect(mpe.zones).toEqual({ lower: 7, upper: 5 })
    // The later one takes what it needs from the earlier.
    mpe.read(zone(16, 10))
    expect(mpe.zones).toEqual({ lower: 4, upper: 10 })
    mpe.read(zone(1, 14))
    expect(mpe.zones).toEqual({ lower: 14, upper: 0 })
    mpe.read(zone(1, 0))
    expect(mpe.zones).toEqual({ lower: 0, upper: 0 })
    // On a channel that can be no master, and for more members than there are, it is no message.
    mpe.read([...zone(3, 4), ...zone(1, 16)])
    expect(mpe.zones).toEqual({ lower: 0, upper: 0 })
  })

  it('drops its guess of a lower zone when the controller has an upper one only', () => {
    const mpe = reader()
    mpe.read(zone(16, 7))
    expect(mpe.zones).toEqual({ lower: 0, upper: 7 })
    mpe.read([...on(15, 60), ...on(9, 62), ...on(2, 64)])
    // Channel 15 and 9 are members, channel 2 an ordinary one.
    expect(mpe.read([...bend(16, FULL)])).toEqual([move(1, 'bend', 2), move(2, 'bend', 2)])
    expect(mpe.read(bend(2, FULL))).toEqual([move(3, 'bend', 2)])
  })

  it('ends the notes of channels that enter or leave a zone, and of no others', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...on(12, 62), ...bend(12, FULL)])
    expect(mpe.read(zone(1, 7))).toEqual([up(2)])
    expect(mpe.fingers).toEqual([1])
    expect(mpe.read(on(12, 62))).toEqual([down(3, 62)])
    // A configuration puts the ranges back to the standard's.
    mpe.read([...bendRange(2, 12), ...zone(1, 7)])
    expect(mpe.read(bend(2, FULL))).toEqual([move(1, 'bend', 48)])
  })

  it('holds lifted notes under the zone’s pedal: the hand is off them, the master is not', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...bend(2, FULL), ...pedal(1, 127)])
    expect(mpe.read(off(2, 60, 64))).toEqual([])
    // The channel is the next finger's now.
    expect(mpe.read([...bend(2, 0), ...on(2, 62)])).toEqual([down(2, 62), move(2, 'bend', -48)])
    expect(mpe.read(bend(1, 0))).toEqual([move(1, 'bend', 46)])
    expect(mpe.read(pedal(1, 0))).toEqual([up(1, 64 / 127)])
    expect(mpe.fingers).toEqual([2])
    // On a member the pedal is no message.
    mpe.read(pedal(2, 127))
    expect(mpe.read(off(2, 62))).toEqual([up(2)])
  })

  it('strikes a note the pedal holds anew, but not one that was bent away', () => {
    const mpe = reader()
    mpe.read([...pedal(1, 127), ...on(2, 60), ...off(2, 60)])
    expect(mpe.read(on(3, 60))).toEqual([up(1), down(2, 60)])
    mpe.read([...bend(3, FULL), ...off(3, 60)])
    expect(mpe.read(on(4, 60))).toEqual([down(3, 60)])
    expect(mpe.fingers).toEqual([2, 3])
  })

  it('leaves the pedal to the app when asked to', () => {
    const mpe = reader({ pedal: 'pass' })
    mpe.read([...pedal(1, 127), ...on(2, 60)])
    expect(mpe.read(off(2, 60))).toEqual([up(1)])
  })

  it('reads an ordinary keyboard on a channel without a zone', () => {
    const mpe = reader({ lower: 0, upper: 0 })
    mpe.read([...on(3, 60), ...on(3, 64), ...pedal(3, 127), ...off(3, 60)])
    // The wheel is for all of its notes, the one the pedal holds too, and stays for the next.
    expect(mpe.read(bend(3, FULL))).toEqual([move(1, 'bend', 2), move(2, 'bend', 2)])
    expect(mpe.read(on(3, 67))).toEqual([down(3, 67), move(3, 'bend', 2)])
    expect(mpe.read(pedal(3, 0))).toEqual([up(1)])
  })

  it('begins the next note of a channel straight, after all were ended at once', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...bend(2, FULL), ...press(2, 127)])
    expect(mpe.release()).toEqual([up(1)])
    expect(mpe.read(on(2, 62))).toEqual([down(2, 62)])
    mpe.read(bend(2, 0))
    expect(mpe.read([0xb0, 123, 0])).toEqual([up(2)])
    expect(mpe.read(on(2, 64))).toEqual([down(3, 64)])
  })

  it('ends a key struck twice, takes a note on of no velocity for a note off, and all notes off', () => {
    const mpe = reader()
    mpe.read(on(2, 60))
    expect(mpe.read(on(2, 60))).toEqual([up(1), down(2, 60)])
    expect(mpe.read(on(2, 60, 0))).toEqual([up(2)])
    expect(mpe.read(off(2, 60))).toEqual([])
    mpe.read([...on(2, 60), ...on(3, 62), ...on(4, 64)])
    expect(mpe.read([0xb1, 123, 0])).toEqual([up(3)])
    expect(mpe.read([0xb0, 123, 0])).toEqual([up(4), up(5)])
  })

  it('puts the controls back on reset all controllers', () => {
    const mpe = reader()
    mpe.read([...on(2, 60), ...bend(2, FULL), ...press(2, 127), ...pedal(1, 127), ...on(3, 62)])
    mpe.read(off(3, 62))
    expect(mpe.read([0xb1, 121, 0])).toEqual([move(1, 'bend', 0), move(1, 'press', 0)])
    expect(mpe.read([0xb0, 121, 0])).toEqual([up(2)])
  })

  it('takes a stream in pieces, with running status and clock in between', () => {
    const mpe = reader()
    expect(mpe.read([0x91, 60])).toEqual([])
    expect(mpe.read([0xf8, 127, 64, 127])).toEqual([down(1, 60), down(2, 64)])
    expect(mpe.read([0xf0, 1, 2, 0xf7, 5, 5])).toEqual([])
  })

  it('ends everything on release, and on reset forgets the zones as well', () => {
    const mpe = reader()
    mpe.read([...zone(1, 5), ...on(2, 60), ...pedal(1, 127), ...off(2, 60), ...on(3, 62)])
    expect(mpe.release()).toEqual([up(1), up(2)])
    expect(mpe.zones).toEqual({ lower: 5, upper: 0 })
    mpe.read(on(2, 60))
    expect(mpe.reset()).toEqual([up(3)])
    expect(mpe.zones).toEqual({ lower: 15, upper: 0 })
  })

  it('stays within what an axis can be, and leaves no finger behind, whatever comes', () => {
    const mpe = reader()
    let seed = 7
    const next = (most: number) => {
      seed = (seed * 16807) % 2147483647
      return seed % most
    }
    const held = new Set<number>()
    // Counted and asked for once: there are a great many of them.
    const wrong: FingerEvent[] = []
    const take = (events: FingerEvent[]) => {
      for (const event of events) {
        if (event.type === 'down') held.add(event.finger)
        else if (!held.has(event.finger)) wrong.push(event)
        if (event.type === 'up') held.delete(event.finger)
        if (event.type !== 'move') continue
        const [least, most] = event.axis === 'bend' ? [-48, 48] : [0, 1]
        if (!(event.value >= least && event.value <= most)) wrong.push(event)
      }
    }
    for (let i = 0; i < 8000; i += 1) take(mpe.read([next(256), next(128)]))
    expect(wrong).toEqual([])
    expect([...held].sort()).toEqual([...mpe.fingers].sort())
    take(mpe.release())
    expect(held.size).toBe(0)
  })
})

describe('the way to an instrument', () => {
  it('plays the bytes of a port on an instrument, each finger a note', () => {
    const midi = new MidiInput()
    const mpe = reader()
    const calls: unknown[][] = []
    const player = {
      noteOn: (...args: unknown[]) => void calls.push(['on', ...args]),
      noteOff: (...args: unknown[]) => void calls.push(['off', ...args]),
      noteFinger: (...args: unknown[]) => void calls.push(['finger', ...args]),
    }
    midi.onBytes((data) => playFingers(player, mpe.read(data)))
    midi.feed([...on(2, 69), ...bend(2, FULL), 0xa1, 69, 127, ...off(2, 69)])
    expect(calls).toEqual([
      ['on', 1, 440, 1],
      ['finger', 1, 'bend', 48],
      ['finger', 1, 'press', 1],
      ['off', 1],
    ])
    // One without fingers plays the notes as struck.
    const plain = { noteOn: player.noteOn, noteOff: player.noteOff }
    calls.length = 0
    playFingers(plain, [down(9, 57), move(9, 'bend', 1), up(9)], () => 100)
    expect(calls).toEqual([
      ['on', 9, 100, 1],
      ['off', 9],
    ])
  })
})
