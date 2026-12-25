// Fingers on glass, read: where the pointers of a touch screen, a pen or a
// mouse are on a surface of keys becomes finger events. No page is touched
// here: an app hands over its pointers and draws what it likes
// (playground/fingers.html is a bare one).
//
// - Bend is how far a finger has slid along the row, in keys, on the line of
//   the notes of those keys: on the middle of the key next door it is that
//   key's note, in a scale as well. A finger that only rolls does not bend. It
//   first has to leave a small zone, and the pitch goes on from where it was:
//   what the zone kept back is made good on the way.
// - Slide is the place across the key, from its lower edge to its upper one.
// - Press is what a pen or a screen that feels it says. One that does not is
//   read by how far the finger flattens after it landed, and how hard it
//   landed by how much of it was there at once, beside the touches before.

import { FINGER_AXES, type FingerAxis } from '../devices/Device'
import { clampFinger, FINGER_AT_REST, type FingerEvent, nextFinger } from './fingers'
import { type GlassKeys, glassPitch } from './glass-keys'

/** A pointer on the surface, in its pixels from the left and from the top. */
export interface GlassPointer {
  id: number
  x: number
  y: number
  timeMs: number
  kind?: 'touch' | 'pen' | 'mouse'
  /** 0..1 where it is felt. A screen that does not feel it says 0.5, or 0 or 1. */
  pressure?: number
  /** How large the contact is, in pixels; 1 or less is not known. */
  width?: number
  height?: number
}

/** The slice of a `PointerEvent` that is read. */
export interface PointerEventLike {
  readonly pointerId: number
  readonly pointerType: string
  readonly clientX: number
  readonly clientY: number
  readonly timeStamp: number
  readonly pressure: number
  readonly width: number
  readonly height: number
}

/** A page's pointer event on the surface whose top left corner is at `corner` (`getBoundingClientRect()`). */
export function glassPointer(
  event: PointerEventLike,
  corner: { readonly left: number; readonly top: number },
): GlassPointer {
  const { pointerType: kind, pressure, width, height } = event
  return {
    id: event.pointerId,
    x: event.clientX - corner.left,
    y: event.clientY - corner.top,
    timeMs: event.timeStamp,
    kind: kind === 'pen' || kind === 'mouse' ? kind : 'touch',
    ...{ pressure, width, height },
  }
}

export interface GlassSettle {
  /** How long a slid finger has to rest before it settles (default 120 ms). */
  afterMs?: number
  /** How long the way to the key then takes (default 160 ms). */
  overMs?: number
}

export interface GlassFingersOptions {
  keys: GlassKeys
  /** The surface in pixels. */
  width: number
  height: number
  /** How far a finger can roll before it bends, in keys (default 0.15). */
  deadZone?: number
  /**
   * A finger that slid and comes to rest settles onto the note of the key it
   * lies on. Off by default: the pitch stays where the finger is.
   */
  settle?: boolean | GlassSettle
  /** How hard a finger lands when nothing says so, 0..1 (default 0.7). */
  velocity?: number
  /** Where the fingers' numbers come from (default `nextFinger`). */
  nextFinger?: () => number
}

/** A finger on the glass, for a surface to draw. */
export interface GlassFinger {
  readonly finger: number
  readonly pointer: number
  /** The key it struck. */
  readonly row: number
  readonly column: number
  readonly note: number
  readonly x: number
  readonly y: number
  readonly bend: number
  readonly press: number
  readonly slide: number
}

interface Touch {
  readonly finger: number
  readonly pointer: number
  readonly keys: GlassKeys
  readonly row: number
  readonly column: number
  readonly note: number
  /** Where on its key it struck, 0..1 from the left. */
  readonly struck: number
  x: number
  y: number
  /** How far it is from where it struck, and how far its pitch is, in keys. */
  along: number
  bent: number
  /** Within its zone: what it does there is a roll. The middle of the zone is `rest`. */
  still: boolean
  rest: number
  /** What the pitch is behind the finger by, which is made good as it moves. */
  behind: number
  /** Where it last was when it was moving, and when. */
  paused: number
  pausedMs: number
  settling: { from: number; to: number; sinceMs: number } | null
  /** When it came down, and the size it had once it lay there; 0 is not known. */
  readonly downMs: number
  landed: number
  pressing: number
  pressed: number
  timeMs: number
  readonly said: Record<FingerAxis, number>
}

const DEAD_ZONE = 0.15
const SETTLE = { afterMs: 120, overMs: 160 } as const
const VELOCITY = 0.7
/** A finger is not all there at once: as large as it gets in this time is how it lies unpressed. */
const LANDING_MS = 60
/** A contact this many times as large as unpressed is pressed as hard as it goes. */
const FLATTEST = 1.7
/** How long what is read off the size of a contact is smoothed for: screens tell it in steps. */
const PRESS_MS = 25
/** What is made good of what the zone kept back, for each key's way. */
const MADE_GOOD = 0.5
/** How far a new touch moves the size that touches usually land with. */
const LEARNT = 0.2

/** What the pointers on a surface of keys do, finger by finger. */
export class GlassFingers {
  /** The keys. A change is for the fingers that land after it. */
  keys: GlassKeys
  private width: number
  private height: number
  private readonly deadZone: number
  private readonly settle: Required<GlassSettle> | null
  private readonly velocity: number
  private readonly number: () => number
  private readonly touches = new Map<number, Touch>()
  /** The screen has said a pressure that one without feeling would not. */
  private feels = false
  private usual = 0

  constructor(options: GlassFingersOptions) {
    const { settle } = options
    this.keys = options.keys
    this.width = options.width
    this.height = options.height
    this.deadZone = Math.min(0.9, Math.max(0, options.deadZone ?? DEAD_ZONE))
    this.settle = settle ? { ...SETTLE, ...(settle === true ? {} : settle) } : null
    this.velocity = options.velocity ?? VELOCITY
    this.number = options.nextFinger ?? nextFinger
  }

  /** The fingers on the glass, in the order they came. */
  get held(): readonly GlassFinger[] {
    return [...this.touches.values()].map((touch) => {
      const { finger, pointer, row, column, note, x, y, said } = touch
      return { finger, pointer, row, column, note, x, y, ...said }
    })
  }

  /** The surface has another size. Fingers on the old one are lifted. */
  resize(width: number, height: number): FingerEvent[] {
    if (width === this.width && height === this.height) return []
    this.width = width
    this.height = height
    return this.release()
  }

  /** A pointer came down. Nothing happens beside the keys, or on one no MIDI note names. */
  down(pointer: GlassPointer): FingerEvent[] {
    const before = this.lift(pointer.id, 0)
    const { keys } = this
    const across = this.across(keys, pointer.x)
    const up = this.upward(keys, pointer.y)
    const [column, row] = [Math.floor(across), Math.floor(up)]
    if (!(column >= 0 && column < keys.columns && row >= 0 && row < keys.rows)) return before
    const note = keys.noteAt(row, column)
    if (!(note >= 0 && note <= 127)) return before
    const landed = sizeOf(pointer)
    const velocity = this.landing(pointer, landed)
    const { id, x, y, timeMs } = pointer
    const touch: Touch = {
      ...{ finger: this.number(), pointer: id, keys, row, column, note },
      ...{ struck: across - column, x, y, along: 0, bent: 0, still: true, rest: 0, behind: 0 },
      ...{ paused: 0, pausedMs: timeMs, settling: null, landed, downMs: timeMs },
      ...{ pressing: 0, pressed: 0, timeMs },
      said: { ...FINGER_AT_REST },
    }
    this.touches.set(id, touch)
    return [...before, { type: 'down', finger: touch.finger, note, velocity }, ...this.say(touch)]
  }

  /** It moved, or lies on the glass otherwise. */
  move(pointer: GlassPointer): FingerEvent[] {
    const touch = this.touches.get(pointer.id)
    if (!touch) return []
    this.pass(touch, pointer.timeMs)
    touch.x = pointer.x
    touch.y = pointer.y
    this.slideTo(touch, this.across(touch.keys, pointer.x) - touch.column - touch.struck)
    this.press(touch, pointer)
    return this.say(touch)
  }

  /** It was lifted. */
  up(pointer: { id: number }): FingerEvent[] {
    return this.lift(pointer.id, 0.5)
  }

  /** The system took the pointer away (a gesture of its own, a call): its note ends. */
  cancel(pointer: { id: number }): FingerEvent[] {
    return this.lift(pointer.id, 0)
  }

  /** Lifts every finger, as when the page is hidden. */
  release(): FingerEvent[] {
    return [...this.touches.keys()].flatMap((id) => this.lift(id, 0))
  }

  /**
   * Time went by. A resting finger sends no pointer events, so this is called
   * on every frame that is drawn while fingers are down: it is what settles
   * them and what a press comes to rest by.
   */
  tick(timeMs: number): FingerEvent[] {
    return [...this.touches.values()].flatMap((touch) => {
      this.pass(touch, timeMs)
      return this.say(touch)
    })
  }

  // Where it is ----------------------------------------------------------------------

  private across(keys: GlassKeys, x: number): number {
    return (x / this.width) * keys.columns
  }

  private upward(keys: GlassKeys, y: number): number {
    // The lower edge is on the lowest row.
    return Math.min((1 - y / this.height) * keys.rows, y === 0 ? keys.rows - 1e-9 : Infinity)
  }

  private slideTo(touch: Touch, along: number): void {
    let from = touch.along
    touch.along = along
    if (touch.still) {
      const off = along - touch.rest
      if (Math.abs(off) <= this.deadZone) return
      // It leaves by the edge of its zone, however far this event has it already.
      from = touch.rest + Math.sign(off) * this.deadZone
      touch.still = false
      touch.settling = null
      touch.behind = from - touch.bent
    }
    const good = Math.min(Math.abs(touch.behind), Math.abs(along - from) * MADE_GOOD)
    touch.behind -= Math.sign(touch.behind) * good
    touch.bent = along - touch.behind
    if (Math.abs(along - touch.paused) > this.deadZone / 2) {
      touch.paused = along
      touch.pausedMs = touch.timeMs
    }
  }

  /** The key a finger lies on, in keys from the one it struck. */
  private under(touch: Touch): number {
    const place = touch.struck + touch.along
    const key = Math.floor(place)
    const beside = place - key < 0.5 ? key - 1 : key + 1
    const over = Math.min(place - key, key + 1 - place)
    // On the line between two keys it is the one its pitch is nearer to.
    const nearer = Math.abs(touch.bent - beside) < Math.abs(touch.bent - key)
    return over < this.deadZone && nearer ? beside : key
  }

  // What time does -------------------------------------------------------------------

  private pass(touch: Touch, timeMs: number): void {
    const went = Math.max(0, timeMs - touch.timeMs)
    touch.timeMs = Math.max(touch.timeMs, timeMs)
    if (touch.pressed !== touch.pressing) {
      touch.pressed += (touch.pressing - touch.pressed) * (1 - Math.exp(-went / PRESS_MS))
      if (Math.abs(touch.pressing - touch.pressed) < 0.002) touch.pressed = touch.pressing
    }
    if (!this.settle) return
    const { afterMs, overMs } = this.settle
    if (!touch.still && touch.timeMs - touch.pausedMs >= afterMs) {
      touch.still = true
      touch.rest = touch.along
      touch.settling = { from: touch.bent, to: this.under(touch), sinceMs: touch.timeMs }
    }
    const { settling } = touch
    if (!settling) return
    const way = overMs > 0 ? Math.min(1, (touch.timeMs - settling.sinceMs) / overMs) : 1
    touch.bent = settling.from + (settling.to - settling.from) * way * way * (3 - 2 * way)
    if (way === 1) {
      touch.bent = settling.to
      touch.settling = null
    }
  }

  // How hard -------------------------------------------------------------------------

  /** The pressure of a pointer that feels it. */
  private felt({ kind, pressure }: GlassPointer): number | null {
    if (pressure === undefined || kind === 'mouse') return null
    if (kind === 'pen') return pressure
    if (pressure !== 0 && pressure !== 0.5 && pressure !== 1) this.feels = true
    return this.feels ? pressure : null
  }

  private landing(pointer: GlassPointer, size: number): number {
    const felt = this.felt(pointer)
    if (felt !== null) return clampFinger('press', 0.35 + 0.65 * felt)
    if (size === 0) return this.velocity
    // The first touch is a usual one: there is nothing to hold it against.
    const usual = this.usual || size
    this.usual = usual + (size - usual) * LEARNT
    return Math.min(1, Math.max(0.2, this.velocity + 0.6 * Math.log2(size / usual)))
  }

  private press(touch: Touch, pointer: GlassPointer): void {
    const felt = this.felt(pointer)
    if (felt !== null) {
      touch.pressing = clampFinger('press', felt)
      touch.pressed = touch.pressing
      return
    }
    const size = sizeOf(pointer)
    if (size === 0 || touch.landed === 0) return
    if (pointer.timeMs - touch.downMs <= LANDING_MS) touch.landed = Math.max(touch.landed, size)
    const flattened = Math.log(size / touch.landed) / Math.log(FLATTEST)
    touch.pressing = clampFinger('press', flattened)
  }

  // What is said of it ---------------------------------------------------------------

  private say(touch: Touch): FingerEvent[] {
    const { finger, keys, row, column, note, said } = touch
    const now: Record<FingerAxis, number> = {
      bend: touch.bent === 0 ? 0 : glassPitch(keys, row, column + touch.bent) - note,
      press: touch.pressed,
      slide: this.upward(keys, touch.y) - row,
    }
    return FINGER_AXES.flatMap((axis): FingerEvent[] => {
      const value = clampFinger(axis, now[axis])
      if (value === said[axis]) return []
      said[axis] = value
      return [{ type: 'move', finger, axis, value }]
    })
  }

  private lift(id: number, velocity: number): FingerEvent[] {
    const touch = this.touches.get(id)
    if (!touch) return []
    this.touches.delete(id)
    return [{ type: 'up', finger: touch.finger, velocity }]
  }
}

/** The larger side of a contact, or 0 where it is not told. */
function sizeOf({ kind, width = 0, height = 0 }: GlassPointer): number {
  const size = Math.max(width, height)
  return kind !== 'mouse' && size > 1 ? size : 0
}
