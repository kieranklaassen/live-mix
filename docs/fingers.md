# Fingers on a note

A key says when it was struck and when it was let go. A finger does more: while
the note sounds it can bend it, press into it and slide along the key. Here each
note has a finger of its own, so one note of a chord can be bent while the others
stand still.

Everything below is exported from the package's root. Nothing in it touches the
page, and all of it runs in Node.

## The three axes

`FINGER_AXES` in [`Device.ts`](../src/core/devices/Device.ts):

| Axis    | What the finger does | Range                                            | At rest |
| ------- | -------------------- | ------------------------------------------------ | ------- |
| `bend`  | moves to the side    | semitones from the strike, 48 at most either way | 0       |
| `press` | leans on the key     | 0 to 1                                           | 0       |
| `slide` | moves along the key  | 0 (the near edge) to 1 (the far one)             | 0.5     |

An instrument takes them in `noteFinger(noteId, axis, value)`. The bend is always
the pitch. What a press and a slide do is the instrument's own affair, and its
page says so. An instrument without fingers takes no notice and plays the notes as
they were struck. Every compiled device has the method, so ask its descriptor
whether it has fingers ([which instruments](#which-instruments)).

`noteFinger` has a meaning only for a note that sounds. A finger that begins
bent, pressed or off the middle is told right after the `noteOn`.

## Every way in

Each reader turns what it is given into the same `FingerEvent`s: `down` with a
note and a velocity, `move` with an axis and a value, and `up`. `playFingers`
hands them to an instrument or to an instrument track:

```ts
import { MpeReader, playFingers } from '@kieranklaassen/live-mix'

const reader = new MpeReader()
input.onmidimessage = ({ data }) => playFingers(track, reader.read(data))
```

A finger's number is the note's id on the instrument. All readers count
together (`nextFinger`), so a controller and a sheet of glass can play one
instrument at once. The third argument of `playFingers` is the tuning: a function
from a note number, which may have a fraction, to a frequency.

### A MIDI controller with a channel per finger

`MpeReader` takes whole MIDI messages. With `MidiInput`, use
`onBytes(listener)`, which gives every message as it came.

- It follows the lower and the upper zone. A controller that announces its zones
  is taken at its word. Before that, the reader takes all sixteen channels for
  one lower zone, whose master is channel 1.
- Bend ranges are read from the controller (RPN 0), for the zone's notes and for
  its master channel. Until then they are 48 and 2 semitones. `bendRange` and
  `masterBendRange` are for a controller that says neither.
- The slide is controller 74, and the press is the channel's pressure. Pressure
  sent for a key is read as well.
- The master channel's bend, pressure and slide are laid over every note of the
  zone, and its sustain pedal holds them. `pedal: 'pass'` leaves the pedal out.
- A plain keyboard on one channel works: its notes are fingers that share a bend.
- `release()` lifts every finger, for a cable that was pulled. `reset()` forgets
  the zones too.

`MpeWriter` is the way back: notes and fingers to MIDI, with a channel for each.
A hosted plug-in is played through it (see
[Who passes it on](#who-passes-it-on)).

### The pads of a Push

```ts
const pads = new PushFingers({ layout: { layout: 'in-key', root: 0, steps, octave: 3 } })
push.on((event) => playFingers(track, pads.read(event)))
await push.open({ aftertouch: 'mpe' })
```

A Push 3 opened this way tells the bend, the press and the slide of each pad.
A finger on the pad next door has the note of that pad, in a scale too. A
Push 2 has pressure alone. [push.md](./push.md#fingers-on-the-pads) says what the
device sends and how that is known.

### Glass

`GlassFingers` reads pointers on a surface of keys, on a tablet, a phone or with a
mouse. `glassKeys` lays the keys: every semitone or the notes of a scale, in rows
or in one row as a ribbon.

```ts
const surface = new GlassFingers({
  keys: glassKeys({ columns: 10, rows: 4, lowest: 50, root: 2, steps: [0, 2, 3, 5, 7, 8, 10] }),
  width: element.clientWidth,
  height: element.clientHeight,
})
const at = (event) => glassPointer(event, element.getBoundingClientRect())

element.onpointerdown = (event) => {
  element.setPointerCapture(event.pointerId)
  playFingers(track, surface.down(at(event)))
}
element.onpointermove = (event) => playFingers(track, surface.move(at(event)))
element.onpointerup = (event) => playFingers(track, surface.up(at(event)))
element.onpointercancel = (event) => playFingers(track, surface.cancel(at(event)))
```

The element needs `touch-action: none`, or the browser takes a moving finger for
a scroll and cancels it.

- **Bend.** Halfway to the next key is halfway to its note. A finger that only
  rolls does not bend: it first has to leave a small zone (`deadZone`, 0.15 of a
  key), and what the zone kept back is made good as it moves.
- **Settling.** With `settle`, a finger that slid and then rests glides onto the
  note of the key under it. Call `tick(timeMs)` at each frame for that. Without
  `settle` the pitch stays where the finger is.
- **Slide.** The place on the key from its lower edge to its upper one.
- **Press.** A pen's pressure, or that of a screen that feels it. On other
  screens it is how far the finger flattens once it lies there. A screen that
  gives neither a pressure nor a size sends no press. Chromium tells a new size
  only when the finger also moves, if by a pixel.
- **How hard it lands.** The velocity is how much of the finger is there at
  once, beside the touches before it. Where no size is given it is `velocity`
  (0.7).
- `held` is every finger on the surface with its place and its values, to draw.
- `resize`, `keys` and `release` are for a surface that changes. A finger that is
  down keeps the keys it struck.

`playground/fingers.html` (`pnpm playground`, then `/fingers.html`) is a bare
surface on a canvas with a plain voice, which draws what each finger says. Its
button lets MIDI in, for a controller or a Push.

## Kept playing

A note of a phrase (`PhraseNote`) can carry `fingers`: for each axis a line
through points, each a time in seconds from the note's start and a value.

```ts
const notes = [
  {
    atSec: 0,
    durSec: 2,
    note: 57,
    fingers: {
      bend: [
        [0.4, 0],
        [0.9, 2],
      ],
      press: [
        [0, 0.2],
        [2, 1],
      ],
    },
  },
]
```

Between two points the line is straight. Before the first the axis is at rest, and
after the last it stays, through the note's release too. `renderPatch` follows the
lines at every block of 128 frames. `phraseAtTempo` stretches them with the notes.

`FingerTake` writes such notes from what a hand played:

```ts
const take = new FingerTake()
take.add(reader.read(data), context.currentTime - startedAt)
const notes = take.notes(context.currentTime - startedAt)
```

A hand sends hundreds of values a second. `thinFingers` keeps the fewest points
whose line stays within 2 cents of every bend that was sent, and within 0.01 of
every press and slide (`FINGER_TOLERANCE`). `FingerTake` thins as it writes.
`FingerWalk` follows kept lines beside a clock, for an app that plays a phrase live.

**A score has no place for them, because it has none for notes.** Its instrument
tracks hold devices, and its clips hold sound. The saved form and its `format` are
unchanged. An app that keeps a phrase in a score puts it in the free `meta` of a
clip or of the score, and `fingers` is plain JSON that goes with it. The notes of a
game's bank are read strictly and have no fingers either. Neither has a
[piece](./pieces.md): a part of one is played by its ways of playing and its moves,
and nothing there writes a finger for one note.

## Which instruments

A device has fingers when its descriptor says `fingers: true` (`DeviceDescriptor`).
Ask the registry, not this page:

```ts
const withFingers = registry.list().filter(({ fingers }) => fingers)
```

An instrument of your own gets them by `fingers: true` in its `device.json` and
`device_note_finger` in its C++
([devices](./concepts/devices.md#wasm-devices-and-the-c-abi)).

## Who passes it on

| What                                         | `noteFinger`                                                       |
| -------------------------------------------- | ------------------------------------------------------------------ |
| `WasmDevice`                                 | passed to the instrument, when it has fingers                      |
| `InstrumentTrack`                            | passed to its device                                               |
| `renderPatch`                                | played from `PhraseNote.fingers`                                   |
| `WamDevice`, `NativeDevice`                  | with `mpe: true`, as MIDI on a channel per note; absent without it |
| The stand-in for a plug-in that is not there | absent: it plays nothing                                           |
| Note makers                                  | absent: they write notes of their own from the ones held           |
| The engine of a game                         | absent: its notes have no fingers                                  |
| Racks                                        | they are effects and take no notes                                 |

Say `mpe: true` only of a plug-in that reads MPE. What another makes of notes on
many channels is its own affair.

## What has been tried, and where

- The readers, the writer, the take and the thinning: unit tests in Node, with
  messages written from the published MPE standard. The reader is also held
  against thousands of random messages.
- The Push: tests against `VirtualPush`.
- The renders: tests with a stand-in instrument that notes what it was told. Four
  instruments rendered a phrase without fingers to the same samples as before.
- The glass: unit tests, and the bare page in headless Chromium with two touches
  at once, made by the browser and not by a hand (`browser-tests/specs/fingers.spec.ts`).

What nobody has tried:

- **A tablet or a phone.** Whether an iPad's browser tells the size of a finger,
  and how it grows under a press, is not known here. If it tells none, there is
  no press and every note lands at `velocity`. The zone, the flattening and the
  landing time are figures nobody has felt under a finger.
- **An MPE controller.** None has been plugged in.
- **A Push**, of either kind.
- **A plug-in that reads MPE**, in either host.
- Browsers on iPad and iPhone have no Web MIDI, so there the glass is the way in.
