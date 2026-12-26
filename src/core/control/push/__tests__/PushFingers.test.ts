import { describe, expect, it } from 'vitest'

import { VirtualPush } from '../../../../testing/virtual-push'
import { type FingerEvent } from '../../fingers'
import { pushPadBend, type PushPadLayoutOptions, pushPadPitch } from '../layout'
import { PushDevice, findPushPorts } from '../PushDevice'
import { PushFingers } from '../PushFingers'

const MAJOR = { root: 0, steps: [0, 2, 4, 5, 7, 9, 11], octave: 3 }
const IN_KEY: PushPadLayoutOptions = { ...MAJOR, layout: 'in-key' }
const CHROMATIC: PushPadLayoutOptions = { ...MAJOR, layout: 'chromatic' }

describe('pushPadBend', () => {
  it('lands on the note of the pad the finger has come to', () => {
    for (const layout of [IN_KEY, CHROMATIC, { ...IN_KEY, rowSteps: 4 }]) {
      for (let to = 0; to < 8; to += 1) {
        const struck = pushPadPitch(layout, 2, 3)?.note ?? NaN
        const come = pushPadPitch(layout, 2, to)?.note ?? NaN
        expect(pushPadBend(layout, 2, 3, to - 3)).toBe(come - struck)
      }
    }
  })

  it('is between the notes of two pads between them, and goes on past the end of a row', () => {
    // C to D is two semitones, E to F one.
    expect(pushPadBend(IN_KEY, 0, 0, 0.25)).toBe(0.5)
    expect(pushPadBend(IN_KEY, 0, 2, 0.5)).toBe(0.5)
    expect(pushPadBend(IN_KEY, 0, 0, -1)).toBe(-1)
    expect(pushPadBend(IN_KEY, 0, 7, 7)).toBe(12)
    expect(pushPadBend(CHROMATIC, 0, 0, 0.25)).toBe(0.25)
  })
})

describe('PushFingers', () => {
  async function play(model: 2 | 3) {
    const push = new VirtualPush({ model })
    const ports = findPushPorts(push.midiAccess())
    if (!ports) throw new Error('no Push among the ports')
    const device = new PushDevice({ ...ports, replyTimeoutMs: 20 })
    let count = 0
    const fingers = new PushFingers({ layout: IN_KEY, nextFinger: () => (count += 1) })
    const heard: FingerEvent[] = []
    device.on((event) => heard.push(...fingers.read(event)))
    await device.open({ aftertouch: 'mpe' })
    return { push, fingers, heard }
  }

  it('makes notes of pads, and of a slide along them the notes on the way', async () => {
    const { push, heard } = await play(3)
    push.hitPad(0, 0, 127)
    push.hitPad(0, 2, 127)
    push.bendPad(0, 0, 1)
    push.slidePad(0, 2, 0)
    push.pressPad(0, 2, 1)
    push.releasePad(0, 0)
    push.turn('track1', 1)
    expect(heard).toEqual([
      { type: 'down', finger: 1, note: 48, velocity: 1 },
      { type: 'down', finger: 2, note: 52, velocity: 1 },
      { type: 'move', finger: 1, axis: 'bend', value: expect.closeTo(2, 2) as number },
      { type: 'move', finger: 2, axis: 'slide', value: 0 },
      { type: 'move', finger: 2, axis: 'press', value: 1 },
      { type: 'up', finger: 1, velocity: 0 },
    ])
  })

  it('keeps a held note in the scale it was struck in, and lifts all on release', async () => {
    const { push, fingers, heard } = await play(3)
    push.hitPad(0, 0, 127)
    fingers.layout = CHROMATIC
    push.bendPad(0, 0, 1)
    expect(heard.at(-1)).toMatchObject({ axis: 'bend', value: expect.closeTo(2, 2) as number })
    push.hitPad(0, 1, 127)
    expect(heard.at(-1)).toMatchObject({ type: 'down', note: 49 })
    expect(fingers.release()).toHaveLength(2)
    expect(fingers.release()).toEqual([])
  })

  it('has pressure alone on a Push 2', async () => {
    const { push, heard } = await play(2)
    push.hitPad(0, 0, 127)
    push.pressPad(0, 0, 1)
    push.bendPad(0, 0, 1)
    push.slidePad(0, 0, 1)
    expect(heard.slice(1)).toEqual([{ type: 'move', finger: 1, axis: 'press', value: 1 }])
  })
})
