// The pads of a Push as an instrument's keys: what the driver says of a pad
// becomes finger events on the note the layout has there, so the pads go to an
// instrument the way an MPE controller and a sheet of glass do.

import { type FingerAxis } from '../../devices/Device'
import { type FingerEvent, nextFinger } from '../fingers'
import { pushPadBend, type PushPadLayoutOptions, pushPadPitch } from './layout'
import { type PushEvent } from './PushDevice'
import { PUSH_PAD_COLUMNS } from './protocol'

export interface PushFingersOptions {
  layout: PushPadLayoutOptions
  /** Where the fingers' numbers come from (default `nextFinger`). */
  nextFinger?: () => number
}

interface Held {
  readonly finger: number
  readonly row: number
  readonly column: number
  /** The layout as it was when the pad was struck: a held note keeps its scale. */
  readonly layout: PushPadLayoutOptions
}

export class PushFingers {
  /** What the pads play. A change is for the pads struck after it. */
  layout: PushPadLayoutOptions
  private readonly number: () => number
  private readonly held = new Map<number, Held>()

  constructor(options: PushFingersOptions) {
    this.layout = options.layout
    this.number = options.nextFinger ?? nextFinger
  }

  /** What an event of the driver is for the notes: nothing, for all that is no pad with a note. */
  read(event: PushEvent): FingerEvent[] {
    switch (event.type) {
      case 'pad':
        return event.on
          ? this.strike(event.row, event.column, event.velocity / 127)
          : this.lift(this.at(event))
      case 'pad-pressure':
        return this.move(this.at(event), 'press', event.pressure)
      case 'pad-slide':
        return this.move(this.at(event), 'slide', event.place)
      case 'pad-bend': {
        const pad = this.at(event)
        return pad
          ? this.move(pad, 'bend', pushPadBend(pad.layout, pad.row, pad.column, event.pads))
          : []
      }
      default:
        return []
    }
  }

  /** Lifts every finger: the pads were given another job, or the device is gone. */
  release(): FingerEvent[] {
    return [...this.held.values()].flatMap((pad) => this.lift(pad))
  }

  private at({ row, column }: { row: number; column: number }): Held | undefined {
    return this.held.get(row * PUSH_PAD_COLUMNS + column)
  }

  private strike(row: number, column: number, velocity: number): FingerEvent[] {
    const before = this.lift(this.at({ row, column }))
    const { layout } = this
    const pitch = pushPadPitch(layout, row, column)
    if (!pitch) return before
    const finger = this.number()
    this.held.set(row * PUSH_PAD_COLUMNS + column, { finger, row, column, layout })
    return [...before, { type: 'down', finger, note: pitch.note, velocity }]
  }

  private move(pad: Held | undefined, axis: FingerAxis, value: number): FingerEvent[] {
    return pad ? [{ type: 'move', finger: pad.finger, axis, value }] : []
  }

  private lift(pad: Held | undefined): FingerEvent[] {
    if (!pad) return []
    this.held.delete(pad.row * PUSH_PAD_COLUMNS + pad.column)
    return [{ type: 'up', finger: pad.finger, velocity: 0 }]
  }
}
