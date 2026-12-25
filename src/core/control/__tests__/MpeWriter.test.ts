import { describe, expect, it } from 'vitest'

import { type FingerEvent, playFingers } from '../fingers'
import { MpeReader } from '../mpe'
import { MpeWriter } from '../MpeWriter'

const key = (note: number) => 440 * 2 ** ((note - 69) / 12)

function wire() {
  const sent: number[][] = []
  const writer = new MpeWriter((bytes) => void sent.push([...bytes]))
  writer.announce()
  return { sent, writer }
}

describe('MpeWriter', () => {
  it('says there is a zone, and puts a finger where it starts before its note', () => {
    const { sent, writer } = wire()
    expect(sent.splice(0)).toEqual([
      [0xb0, 100, 6],
      [0xb0, 101, 0],
      [0xb0, 6, 15],
      [0xb0, 100, 127],
      [0xb0, 101, 127],
    ])
    writer.noteOn(40, key(60), 1)
    writer.noteFinger(40, 'bend', 48)
    writer.noteFinger(40, 'press', 1)
    writer.noteFinger(40, 'slide', 0)
    writer.noteFinger(40, 'slide', NaN)
    writer.noteOff(40)
    writer.noteFinger(40, 'press', 0)
    writer.noteOff(40)
    expect(sent).toEqual([
      ...[
        [0xe1, 0, 64],
        [0xd1, 0],
        [0xb1, 74, 64],
        [0x91, 60, 127],
      ],
      ...[
        [0xe1, 127, 127],
        [0xd1, 127],
        [0xb1, 74, 0],
        [0x81, 60, 0],
      ],
    ])
  })

  it('is read back as it was played, chords and pitches between two keys too', () => {
    const { sent, writer } = wire()
    let count = 0
    const reader = new MpeReader({ nextFinger: () => (count += 1) })
    playFingers(writer, [
      { type: 'down', finger: 1, note: 60.25, velocity: 1 },
      { type: 'down', finger: 2, note: 64, velocity: 1 },
      { type: 'move', finger: 2, axis: 'bend', value: -2.5 },
      { type: 'move', finger: 2, axis: 'slide', value: 1 },
      { type: 'move', finger: 1, axis: 'press', value: 1 },
      { type: 'up', finger: 1, velocity: 0 },
    ])
    const near = (value: number) => expect.closeTo(value, 2) as number
    const expected: FingerEvent[] = [
      { type: 'down', finger: 1, note: 60, velocity: 1 },
      { type: 'move', finger: 1, axis: 'bend', value: near(0.25) },
      { type: 'down', finger: 2, note: 64, velocity: 1 },
      { type: 'move', finger: 2, axis: 'bend', value: near(-2.5) },
      { type: 'move', finger: 2, axis: 'slide', value: 1 },
      { type: 'move', finger: 1, axis: 'press', value: 1 },
      { type: 'up', finger: 1, velocity: 0 },
    ]
    expect(reader.read(sent.flat())).toEqual(expected)
  })

  it('gives a note the channel longest unused, and shares one when there is none', () => {
    const { sent, writer } = wire()
    const channelOf = (id: number) => {
      writer.noteOn(id, key(40 + id), 0.5)
      return (sent.at(-1)?.[0] ?? 0) & 15
    }
    expect([1, 2, 3].map(channelOf)).toEqual([1, 2, 3])
    writer.noteOff(1)
    writer.noteOff(2)
    // A note that rings on keeps its channel's bend for as long as it can.
    expect(channelOf(4)).toBe(4)
    for (let id = 5; id <= 17; id += 1) channelOf(id)
    expect(channelOf(18)).toBe(3)
    // The same id again is a new note, and the old one ends.
    writer.noteOn(18, key(70), 1)
    expect(sent.slice(-5)[0]).toEqual([0x83, 58, 0])
  })
})
