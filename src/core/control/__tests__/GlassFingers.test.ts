import { describe, expect, it } from 'vitest'

import { type FingerEvent } from '../fingers'
import { glassKeys, glassPitch } from '../glass-keys'
import {
  GlassFingers,
  type GlassFingersOptions,
  glassPointer,
  type GlassPointer,
} from '../GlassFingers'

const MAJOR = [0, 2, 4, 5, 7, 9, 11]

describe('glassKeys', () => {
  it('has every semitone, a fourth from row to row', () => {
    const keys = glassKeys({ columns: 8, rows: 4, lowest: 48 })
    expect([0, 1, 7].map((column) => keys.noteAt(0, column))).toEqual([48, 49, 55])
    expect(keys.noteAt(3, 0)).toBe(63)
    expect(keys.noteAt(0, -1)).toBe(47)
  })

  it('has only the notes of a scale, from the first one at the lowest key', () => {
    // A minor, asked for from C#3: D3 is its first note there.
    const keys = glassKeys({
      columns: 8,
      rows: 2,
      lowest: 49,
      root: 9,
      steps: [0, 2, 3, 5, 7, 8, 10],
    })
    const row = Array.from({ length: 8 }, (_, column) => keys.noteAt(0, column))
    expect(row).toEqual([50, 52, 53, 55, 57, 59, 60, 62])
    expect(keys.noteAt(1, 0)).toBe(55)
    expect(keys.noteAt(0, -1)).toBe(48)
  })

  it('has a pitch between two keys', () => {
    const keys = glassKeys({ columns: 8, lowest: 60, steps: MAJOR })
    expect(glassPitch(keys, 0, 0.5)).toBe(61)
    expect(glassPitch(keys, 0, 2.5)).toBe(64.5)
    expect(glassPitch(keys, 0, -0.5)).toBe(59.5)
  })
})

/** A ribbon of ten keys from C, each a hundred pixels wide, or what is asked for. */
function glass(options: Partial<GlassFingersOptions> = {}): GlassFingers {
  let last = 0
  return new GlassFingers({
    keys: glassKeys({ columns: 10, lowest: 60 }),
    ...{ width: 1000, height: 100, nextFinger: () => (last += 1) },
    ...options,
  })
}

const at = (x: number, y = 50, more: Partial<GlassPointer> = {}): GlassPointer => {
  return { id: 1, x, y, timeMs: 0, ...more }
}

/** The last value of an axis among events. */
const last = (events: FingerEvent[], axis: string): number | undefined =>
  events.flatMap((each) => (each.type === 'move' && each.axis === axis ? [each.value] : [])).at(-1)

describe('GlassFingers', () => {
  it('strikes the key it is on, says where across it, and lifts', () => {
    const surface = glass({ keys: glassKeys({ columns: 10, rows: 2, lowest: 60 }) })
    expect(surface.down(at(250, 25))).toEqual([
      { type: 'down', finger: 1, note: 67, velocity: 0.7 },
    ])
    expect(surface.down(at(950, 87.5, { id: 2 }))).toEqual([
      { type: 'down', finger: 2, note: 69, velocity: 0.7 },
      { type: 'move', finger: 2, axis: 'slide', value: 0.25 },
    ])
    // Off the key towards the next row it stays on its own, at the edge.
    expect(last(surface.move(at(950, 10, { id: 2 })), 'slide')).toBe(1)
    expect(surface.held.map(({ note, slide }) => [note, slide])).toEqual([
      [67, 0.5],
      [69, 1],
    ])
    expect(surface.up(at(250))).toEqual([{ type: 'up', finger: 1, velocity: 0.5 }])
    expect(surface.up(at(250))).toEqual([])
    expect(surface.move(at(250))).toEqual([])
  })

  it('takes its edges for part of it, and nothing beside it', () => {
    const surface = glass()
    expect(surface.down(at(0, 0))).toHaveLength(2)
    for (const [x, y] of [
      [-1, 50],
      [1000, 50],
      [500, -1],
      [500, 101],
    ]) {
      expect(surface.down(at(x, y, { id: 5 }))).toEqual([])
    }
    const high = glass({ keys: glassKeys({ columns: 10, lowest: 124 }) })
    expect(high.down(at(350))).toHaveLength(1)
    expect(high.down(at(450))).toEqual([{ type: 'up', finger: 1, velocity: 0 }])
  })

  it('does not bend while a finger rolls, and goes on without a jump once it slides', () => {
    const surface = glass()
    surface.down(at(250))
    for (const x of [255, 238, 264, 250]) expect(surface.move(at(x))).toEqual([])
    let before = 0
    let most = 0
    for (let x = 250; x <= 450; x += 1) {
      const bend = last(surface.move(at(x)), 'bend') ?? before
      expect(bend).toBeGreaterThanOrEqual(before)
      most = Math.max(most, bend - before)
      before = bend
      // Two keys on it is on the note there, and so is all beyond half a key.
      if (x >= 300) expect(bend).toBeCloseTo((x - 250) / 100, 9)
    }
    // One pixel is a hundredth of a key, and never more than one and a half on the way out.
    expect(most).toBeLessThan(0.0151)
    // The zone is behind it: a vibrato across the place it struck has no flat spot.
    expect(last(surface.move(at(251)), 'bend')).toBeCloseTo(0.01, 9)
    expect(last(surface.move(at(249)), 'bend')).toBeCloseTo(-0.01, 9)
  })

  it('does not jump either when one event takes it far out of its zone', () => {
    const surface = glass()
    surface.down(at(250))
    expect(last(surface.move(at(266)), 'bend')).toBeCloseTo(0.015, 9)
    const far = glass()
    far.down(at(250))
    expect(last(far.move(at(350)), 'bend')).toBeCloseTo(1, 9)
    const free = glass({ deadZone: 0 })
    free.down(at(250))
    expect(last(free.move(at(251)), 'bend')).toBeCloseTo(0.01, 9)
  })

  it('lands on the notes of the scale as it slides over their keys', () => {
    const surface = glass({ keys: glassKeys({ columns: 10, lowest: 60, steps: MAJOR }) })
    surface.down(at(50))
    const bends = [1, 2, 3, 4, 7].map((keys) => last(surface.move(at(50 + 100 * keys)), 'bend'))
    for (const [i, bend] of bends.entries()) expect(bend).toBeCloseTo([2, 4, 5, 7, 12][i], 9)
    // Past the end of the surface it goes on.
    expect(last(surface.move(at(1050)), 'bend')).toBeCloseTo(17, 9)
  })

  it('bends one finger and leaves the others', () => {
    const surface = glass()
    surface.down(at(250))
    surface.down(at(550, 50, { id: 2 }))
    const events = surface.move(at(700, 50, { id: 2 }))
    expect(events.every((event) => event.finger === 2)).toBe(true)
    expect(surface.held.map(({ bend }) => bend)).toEqual([0, expect.closeTo(1.5, 9)])
  })

  describe('that settles', () => {
    const slid = (to: number, settle: GlassFingersOptions['settle'] = true) => {
      const surface = glass({ settle })
      surface.down(at(250))
      for (let x = 250; x <= to; x += 5) surface.move(at(x, 50, { timeMs: x - 250 }))
      return surface
    }

    it('comes to the note of the key it rests on, over a while and not at once', () => {
      const surface = slid(380)
      const begun = surface.held[0].bend
      expect(begun).toBeCloseTo(1.3, 9)
      expect(surface.tick(200)).toEqual([])
      let before = begun
      for (let ms = 250; ms <= 450; ms += 10) {
        const bend = last(surface.tick(ms), 'bend') ?? before
        expect(before - bend).toBeGreaterThanOrEqual(0)
        expect(before - bend).toBeLessThan(0.05)
        before = bend
      }
      expect(before).toBe(1)
      expect(surface.tick(1000)).toEqual([])
    })

    it('stays there while the finger rolls, and slides on from there', () => {
      const surface = slid(380)
      surface.tick(250)
      surface.tick(500)
      expect(surface.move(at(390, 50, { timeMs: 510 }))).toEqual([])
      const bend = last(surface.move(at(400, 50, { timeMs: 520 })), 'bend')
      expect(bend).toBeGreaterThan(1)
      expect(bend).toBeLessThan(1.1)
      expect(last(surface.move(at(550, 50, { timeMs: 600 })), 'bend')).toBeCloseTo(3, 9)
    })

    it('leaves a finger alone that never slid, or that goes on moving', () => {
      const surface = glass({ settle: { afterMs: 50, overMs: 0 } })
      surface.down(at(290))
      surface.move(at(295, 50, { timeMs: 20 }))
      expect(surface.tick(5000)).toEqual([])
      for (let i = 0; i < 40; i += 1) {
        const x = 350 + 30 * Math.sin(i / 2)
        surface.move(at(x, 50, { timeMs: 5000 + i * 20 }))
        surface.tick(5010 + i * 20)
      }
      expect(surface.held[0].bend % 1).not.toBe(0)
      surface.tick(9000)
      expect(surface.held[0].bend % 1).toBe(0)
    })
  })

  describe('and how hard', () => {
    const touch = (size: number, timeMs: number, more: Partial<GlassPointer> = {}) =>
      at(250, 50, { kind: 'touch', pressure: 0.5, width: size, height: size - 2, timeMs, ...more })

    it('reads a press off a finger that flattens once it lies there', () => {
      const surface = glass()
      surface.down(touch(40, 0))
      // Still landing: this is how it lies.
      surface.move(touch(50, 30))
      expect(surface.held[0].press).toBe(0)
      surface.move(touch(65, 200))
      surface.tick(400)
      const half = surface.held[0].press
      expect(half).toBeGreaterThan(0.4)
      expect(half).toBeLessThan(0.6)
      surface.move(touch(90, 410))
      surface.tick(700)
      expect(surface.held[0].press).toBe(1)
      surface.move(touch(48, 710))
      surface.tick(1000)
      expect(surface.held[0].press).toBe(0)
    })

    it('does not step when the size does', () => {
      const surface = glass()
      surface.down(touch(40, 0))
      surface.move(touch(68, 200))
      surface.move(touch(68, 208))
      expect(surface.held[0].press).toBeLessThan(0.4)
    })

    it('lands harder with more of the finger at once, beside the touches before', () => {
      const surface = glass()
      const landing = (size: number) => {
        const [event] = surface.down(touch(size, 0))
        surface.up({ id: 1 })
        return event.type === 'down' ? event.velocity : NaN
      }
      expect(landing(40)).toBe(0.7)
      expect(landing(40)).toBe(0.7)
      expect(landing(55)).toBeGreaterThan(0.8)
      expect(landing(28)).toBeLessThan(0.5)
      expect(landing(4000)).toBe(1)
    })

    it('takes the pressure of a pen, and of a screen that feels it', () => {
      const pen = glass()
      const pressed = (pressure: number, more: Partial<GlassPointer> = {}) =>
        at(250, 50, { kind: 'pen', pressure, ...more })
      expect(pen.down(pressed(0.2))[0]).toMatchObject({ velocity: 0.48 })
      expect(last(pen.move(pressed(0.8)), 'press')).toBe(0.8)
      const screen = glass()
      screen.down(touch(40, 0, { pressure: 0.31 }))
      expect(last(screen.move(touch(40, 5, { pressure: 0.5 })), 'press')).toBe(0.5)
    })

    it('makes nothing of the constant of a screen that feels none, nor of a mouse', () => {
      const surface = glass()
      surface.down(touch(1, 0))
      expect(surface.move(touch(1, 100))).toEqual([])
      const mouse = glass()
      mouse.down(at(250, 50, { kind: 'mouse', pressure: 0.5, width: 20, height: 20 }))
      expect(mouse.move(at(250, 50, { kind: 'mouse', pressure: 0.3, width: 60 }))).toEqual([])
    })
  })

  it('ends the note of a touch the system takes away, and all of them on release or a new size', () => {
    const surface = glass()
    surface.down(at(250))
    expect(surface.cancel({ id: 1 })).toEqual([{ type: 'up', finger: 1, velocity: 0 }])
    surface.down(at(250))
    surface.down(at(550, 50, { id: 2 }))
    expect(surface.resize(1000, 100)).toEqual([])
    expect(surface.resize(500, 100).map(({ finger }) => finger)).toEqual([2, 3])
    // The same pointer down twice: the first was lifted unheard.
    surface.down(at(25))
    expect(surface.down(at(75)).map(({ type }) => type)).toEqual(['up', 'down'])
    expect(surface.release()).toHaveLength(1)
    expect(surface.held).toEqual([])
  })

  it('reads a page’s pointer events', () => {
    const event = {
      ...{ pointerId: 7, pointerType: 'touch', clientX: 110, clientY: 70, timeStamp: 5 },
      ...{ pressure: 0.5, width: 30, height: 20 },
    }
    expect(glassPointer(event, { left: 10, top: 20 })).toEqual({
      ...{ id: 7, x: 100, y: 50, timeMs: 5, kind: 'touch', pressure: 0.5, width: 30, height: 20 },
    })
    expect(glassPointer({ ...event, pointerType: '' }, { left: 0, top: 0 }).kind).toBe('touch')
  })
})
