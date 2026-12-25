// What a finger does to a note, followed in a render. The instrument is a
// stand-in written here, a sine for each note that counts what it is sent, so
// the renderer is tested on its own and not an instrument.

import { afterEach, describe, expect, it, vi } from 'vitest'

import { type DeviceDescriptor } from '../../core/devices'
import { type NoteFingers } from '../../core/devices/finger-lines'
import { type Patch } from '../../core/devices/patch'
import { type PhraseNote, renderPatch, type RenderPatchOptions } from '../patch-render'
import { compileFromDisk } from './render-support'

const RATE = 48000
const FRAMES = 128

interface Told {
  frame: number
  id: number
  axis: number
  value: number
}

interface Sine {
  hz: number
  phase: number
  bend: number
  press: number
  held: boolean
  level: number
}

/** The exports of a device module, played in this file. */
function sines(told: Told[], withFingers: boolean) {
  const memory = new WebAssembly.Memory({ initial: 1 })
  const buses = [1024, 2048, 3072, 4096]
  const [left, right] = buses.slice(2).map((at) => new Float32Array(memory.buffer, at, FRAMES))
  const notes = new Map<number, Sine>()
  let frame = 0
  return {
    memory,
    device_init() {},
    device_set_param() {},
    device_in_left: () => buses[0],
    device_in_right: () => buses[1],
    device_out_left: () => buses[2],
    device_out_right: () => buses[3],
    device_max_block_frames: () => FRAMES,
    device_note_on(id: number, hz: number, level: number) {
      notes.set(id, { hz, phase: 0, bend: 0, press: 1, held: true, level })
    },
    device_note_off(id: number) {
      const note = notes.get(id)
      if (note) note.held = false
    },
    ...(withFingers && {
      device_note_finger(id: number, axis: number, value: number) {
        told.push({ frame, id, axis, value })
        const note = notes.get(id)
        if (note && axis === 0) note.bend = value
        if (note && axis === 1) note.press = value
      },
    }),
    device_process(count: number) {
      left.fill(0)
      for (const note of notes.values()) {
        const step = (note.hz * 2 ** (note.bend / 12)) / RATE
        for (let i = 0; i < count; i += 1) {
          note.phase += step
          if (!note.held) note.level *= 0.9999
          left[i] += note.level * note.press * Math.sin(2 * Math.PI * note.phase)
        }
      }
      right.set(left)
      frame += count
    },
  }
}

const PATCH: Patch = {
  ...{ id: 'sines', name: 'Sines', category: 'keys', description: 'A stand-in.', effects: [] },
  instrument: { deviceId: 'sines' },
}

const DESCRIPTOR = {
  ...{ id: 'sines', name: 'Sines', kind: 'wasm', version: 1, params: {} },
  definition: { wasm: () => new URL('file:///sines.wasm'), params: {} },
} as unknown as DeviceDescriptor

afterEach(() => vi.restoreAllMocks())

async function render(
  notes: PhraseNote[],
  options: Partial<RenderPatchOptions> = {},
  withFingers = true,
) {
  const told: Told[] = []
  const instance = { exports: sines(told, withFingers) }
  const spied = vi.spyOn(WebAssembly, 'instantiate') as unknown as {
    mockResolvedValueOnce(value: unknown): void
  }
  spied.mockResolvedValueOnce(instance)
  const audio = await renderPatch(PATCH, {
    describe: () => DESCRIPTOR,
    compile: () => Promise.resolve({} as WebAssembly.Module),
    ...{ sliceMs: 0, durationSec: 2, phrase: { notes } },
    ...options,
  })
  return { audio, told, left: audio.channels[0] }
}

/** The pitch of a stretch, from the time between its first and its last way up through nothing. */
function hzOf(channel: Float32Array, fromSec: number, toSec: number): number {
  const ups: number[] = []
  for (let i = Math.round(fromSec * RATE) + 1; i < toSec * RATE; i += 1) {
    const [before, now] = [channel[i - 1], channel[i]]
    if (before < 0 && now >= 0) ups.push(i - now / (now - before))
  }
  return (RATE * (ups.length - 1)) / (ups[ups.length - 1] - ups[0])
}

const cents = (hz: number, of: number) => 1200 * Math.log2(hz / of)

describe('a phrase whose notes have fingers', () => {
  const OCTAVE: NoteFingers = {
    bend: [
      [0.5, 0],
      [1, 12],
    ],
  }

  it('bends a note along its line and leaves the note beside it alone', async () => {
    const { left, told } = await render([{ atSec: 0, durSec: 2, note: 69, fingers: OCTAVE }])
    expect(Math.abs(cents(hzOf(left, 0.1, 0.5), 440))).toBeLessThan(1)
    // Half way up over a tenth of a second is 6 semitones on the average.
    expect(Math.abs(cents(hzOf(left, 0.7, 0.8), 440 * 2 ** 0.5))).toBeLessThan(30)
    expect(Math.abs(cents(hzOf(left, 1.1, 2), 880))).toBeLessThan(1)
    expect(told.at(-1)).toMatchObject({ axis: 0, value: 12 })

    const both = await render([
      { atSec: 0, durSec: 2, note: 69, fingers: OCTAVE },
      { atSec: 0, durSec: 2, note: 57 },
    ])
    const alone = await render([{ atSec: 0, durSec: 2, note: 57 }])
    const rest = both.left.map((value, i) => value - left[i])
    expect(Math.max(...rest.map((value, i) => Math.abs(value - alone.left[i])))).toBeLessThan(1e-6)
    expect(new Set(both.told.map(({ id }) => id))).toEqual(new Set([0]))
  })

  it('sets each axis at a block’s start, never more than 128 frames late, from the note’s own start', async () => {
    const atSec = 0.3337
    const { told } = await render([
      {
        ...{ atSec, durSec: 0.5, note: 60 },
        fingers: {
          bend: [
            [0, 1],
            [0.1, 3],
          ],
          press: [[0.05, 0.25]],
          slide: [[0.05, 0.75]],
        },
      },
    ])
    const start = Math.round(atSec * RATE)
    expect(told[0]).toEqual({ frame: start, id: 0, axis: 0, value: 1 })
    for (const axis of [1, 2]) {
      const [only, ...more] = told.filter((each) => each.axis === axis)
      expect(more).toEqual([])
      expect(only.value).toBe(axis === 1 ? 0.25 : 0.75)
      expect(only.frame).toBeGreaterThanOrEqual(start + 0.05 * RATE)
      expect(only.frame).toBeLessThan(start + 0.05 * RATE + 128)
    }
    const bends = told.filter(({ axis }) => axis === 0)
    expect(bends).toHaveLength(Math.ceil((0.1 * RATE) / 128) + 1)
    for (const { frame, value } of bends) {
      expect(value).toBeCloseTo(Math.min(3, 1 + (20 * (frame - start)) / RATE), 9)
    }
    expect(bends.at(-1)?.value).toBe(3)
  })

  it('goes on after the key is let go', async () => {
    const { left } = await render([{ atSec: 0, durSec: 0.25, note: 69, fingers: OCTAVE }])
    expect(Math.abs(cents(hzOf(left, 1.1, 1.4), 880))).toBeLessThan(1)
  })

  it('sends nothing to an instrument without fingers, which sounds as it did', async () => {
    const plain = { atSec: 0.1, durSec: 1, note: 64 }
    const struck = await render([plain], {}, false)
    expect((await render([{ ...plain, fingers: OCTAVE }], {}, false)).left).toEqual(struck.left)
    // And a note with no lines, or empty ones, is sent none.
    for (const fingers of [undefined, {}, { bend: [] }]) {
      const none = await render([{ ...plain, fingers }])
      expect(none.told).toEqual([])
      expect(none.left).toEqual(struck.left)
    }
  })

  it('is the same on every render, and on one of the library’s own instruments changes no sample', async () => {
    const notes = [{ atSec: 0, durSec: 1, note: 60, fingers: OCTAVE }]
    expect((await render(notes)).left).toEqual((await render(notes, { sliceMs: 1 })).left)
    vi.restoreAllMocks()
    const bell: Patch = { ...PATCH, id: 'bell', instrument: { deviceId: 'modal-bells' } }
    const [with_, without] = await Promise.all(
      [notes, notes.map((note) => ({ ...note, fingers: undefined }))].map((each) =>
        renderPatch(bell, {
          ...{ compile: compileFromDisk, sliceMs: 0, durationSec: 1 },
          phrase: { notes: each },
        }),
      ),
    )
    expect(with_.channels).toEqual(without.channels)
  })
})
