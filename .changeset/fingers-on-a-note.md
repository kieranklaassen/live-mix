---
'@kieranklaassen/live-mix': patch
---

Every note can have a finger of its own that bends it, presses it and slides along its key.

- `playFingers` hands an instrument what a hand does. It comes from a MIDI controller with a channel per finger (`MpeReader`, fed by `MidiInput.onBytes`), from the pads of a Push (`PushFingers`, with the new events `pad-bend` and `pad-slide` on Push 3) or from pointers on a surface of keys (`GlassFingers`, `glassKeys`, `glassPointer`).
- A phrase keeps it: `PhraseNote.fingers` holds a line for each axis and `renderPatch` follows it. `FingerTake` writes such notes from what was played, thinned to the points that say it (`thinFingers`). `FingerWalk` follows them beside a clock.
- `InstrumentTrack` passes `noteFinger` to its instrument. `WamDevice` and `NativeDevice` have it with `mpe: true`, for a plug-in that reads MPE.

No tablet, no controller and no Push has been tried yet; see `docs/fingers.md`.
