# The score: document, operations, undo, rendering (U28)

The score is the source of truth for arrangement, automation and device
graphs (plan KTD8 / KTD16, approach C). It is plain JSON with a format
version; everything that edits it is an `Operation`; every operation is
logged with its author and time; undo and redo apply stored inverses; and a
`ScoreRenderer` makes a live `Engine` follow the document through nothing
but the engine's public API. Live input and in-flight gestures stay live —
the document declares them, it does not carry their audio.

```ts
import { createEngine, ScoreDocument, loadScore, parseScore } from '@kieranklaassen/live-mix'

const engine = createEngine({ context })
const document = ScoreDocument.parse(json, { devices: engine.devices })
const renderer = loadScore(engine, document) // the graph now follows the document

document.apply({ type: 'strip.set', owner: 'kick', param: 'level', value: 0.6 }, { author })
document.apply({ type: 'clip.move', track: 'kick', id: 'b1', startSec: 6 })
document.undo() // one step, even for a whole fader drag
renderer.liveInput('voice').attach(stream) // live audio is the app's

localStorage.setItem('score', document.serialize())
```

## Schema (`format: 3`)

Seconds are the only time unit; the tempo map is a view on them. Every id is
a string chosen by the author; `'master'` is reserved. Track, element track,
group and return ids share one namespace (they are also the engine names);
device instance ids share another; clip ids are unique per track.

Format history: **1** (U28) — everything below except `tempo` and
`elementTracks`; **2** (U33) — adds them, migration `1 → 2` fills defaults
(120 BPM, no element tracks). U31 takes `format: 3` for scenes and slots.

```
Score
├─ format: 3, id, name
├─ meta?       JsonObject                              the host application's own annotations
├─ transport.loop { enabled, lengthSec | null }       null = no end
├─ transport.quantize: LaunchQuantize                 session launch grid (U31), default 'bar'
├─ transport.seed?: number                            what every clip chance is drawn from; absent = 0
├─ tempo[]     TempoSegment { atSec, bpm, beatsPerBar? }  ascending, first at 0 → engine.tempo (TempoMap)
├─ master { level, inserts: ScoreDevice[] }
├─ sources[]   { id, url?, durationSec?, analysis?, meta? }  what clips reference
├─ tracks[]    kind 'audio' | 'live' | 'instrument'
│    { id, name, destination, strip, …
│      audio:      lookaheadSec?, preloadSec?, stretch?, clips: Clip[]   stretch → StretchTrack (needs createStretch)
│                  loopLengthSec?   the track's own loop: clips and lanes repeat at it, whatever the transport's loop does
│      live:       (declared only — audio attached by the app)
│      instrument: device: ScoreDevice (a NoteDevice in the registry) }
├─ elementTracks[] { id, name, destination, lookaheadSec?, preloadSec?, clips: Clip[] }
│                  streamed beds (U18 ElementTrack): no strip, clips need a source with a url
├─ groups[]    { id, name, destination, strip }        summing strips; a forest
├─ returns[]   { id, name, destination, strip, device: ScoreDevice }
├─ lanes[]     { id, target: ParamTarget, defaultValue?, breakpoints: Breakpoint[] }
├─ modulators[] { id, kind: 'lfo' | 'random' | 'macro' | 'external-phase', … }
├─ routes[]    { id, source: modulatorId, target: ParamTarget, depth, polarity }
├─ scenes[]    { id, name }                            session grid rows (U31)
└─ slots[]     { id, track, scene, clip: SlotClip | null, quantize?, launchMode, legato, follow? }

ScoreDestination  { kind: 'master' } | { kind: 'group', id }
ScoreStrip        { level, pan, inputGain, mute, solo, soloSafe, inserts: ScoreDevice[], sends: ScoreSend[] }
ScoreDevice       { id, deviceId (registry id), preset?, params: { name: number }, bypass, state?, tuning? }
ScoreSend         { target: returnId, level: number | null }   null = direct connection
ParamTarget       { kind: 'strip', owner: id | 'master', param: 'level' | 'pan' | 'inputGain' }
                | { kind: 'device', device: instanceId, param: name }
Clip              the core `Clip` record (id, sourceId, startSec, offsetSec, durationSec, fades, gainDb, loop?, loopStartSec?, loopEndSec?, warp?, semitones?, muted?, reversed?, chance?, turns?, pan?, lowpassHz?, spaceDb?, meta?)
Breakpoint        the core `Breakpoint` (timeSec, value, curve?)
```

A device's effective parameters are the descriptor defaults, overlaid by
the named `preset` (if any), overlaid by `params`. Unknown params are
ignored on render; a registry-aware validation (`validateScore(score, {
devices })`, which the renderer runs before touching the graph) reports
them.

A clip with `muted: true` keeps its place in the document and is never
started; muting one that is sounding stops it. A clip with a `chance` below 1
sounds on that share of the loop's passes, the same ones every time for one
`transport.seed` ([time](./concepts/time.md)). A clip with `turns`
(`{ sourceIds, every? }`) plays another source each time its start comes
round: `sourceIds[floor(pass / every) % sourceIds.length]`, counted on the
same passes, so pass 14 plays the same source every time, in a bounce as on
a device. Every source it names is one of the score's, `source.remove`
refuses while a clip's turns still name it, and `clip.update` takes
`turns: null` to play the clip's own `sourceId` again. A slot's clip keeps
its turns the same way, and a launch puts them on the clip it places. Audio
tracks only: a stretch or element track plays `sourceId`. A clip with `reversed: true`
plays its slice of the source backwards on an audio track: one pass reads
from the far end of the slice back to `offsetSec`, and a looping clip cycles
backwards over its region. `mirrorSlice` and `reversedSourceSec` are that
mapping as plain numbers, for a drawing that has to match the sound; the
fades stay where they are on the clip.

A clip can say where it sits, apart from the other clips on its track:
`pan` (−1 left … 1 right, ahead of the track's own pan), `lowpassHz` (a
low-pass on this clip alone) and `spaceDb` (how much of it is sent into the
track's space, in dB against the clip's own level after `gainDb`). A clip
with any of the three is _placed_: on an audio track it plays through a
trim, a low-pass and a panner of its own into the strip, so two clips of one
source on one track can sound in different places at the same moment, and
its `gainDb` reaches down to −60 dB instead of the ±12 dB of a loudness
trim. The space is a long dark room with no early slap (`space.ts`:
generated noise that swells in, falls 60 dB over five seconds and dulls as
it goes), convolved per track ahead of the strip, so the track's inserts,
fader and mute act on it as they do on the dry clips; every track of an
engine reads the same impulse (`createEngine({ space })`,
`engine.spaceImpulse()`), so they sound as if they shared one room. The
room's level is set in the low mids (150 Hz to 1.5 kHz): a steady sound
there sent at 0 dB comes back as loud as it went in, and hiss comes back
quieter, since the room's top end is gone early.

The room has a character, and it can change while it sounds. Beyond its
length and colour (`decaySec`, `predelaySec`, `attackSec`, `brightHz`,
`darkHz`, `lowCutHz`), `SpaceOptions` takes `levelDb` (how loud it comes
back, −24 to 12 dB, so a room can be put nearer or further without touching
any clip), `grain` (0 smooth … 1 rough: the tail thins from dense noise to
separate echoes, about 120 a second at 1, with the same loudness),
`driveDb` (0 to 36 dB of drive into a saturator ahead of the room, so what
is sent there goes in distorted; the level is held for a steady sound at
−18 dBFS, and at 0 there is no saturator in the path) and `driftCents` with
`driftHz` (the tail's pitch wanders by up to that much either way, from a
short delay after the room moved by two slow sines that never line up; at 0
there is no delay). `engine.setSpace(options)` puts every audio track in
another room: what only changes the level, the drive or the drift is ramped
in place, and a room with another impulse, or one that gains or loses its
saturator or its drift, takes over the sends at once while the old room
rings out and is then taken down, so nothing is cut off and nothing clicks.
`engine.space` is the room as it stands, and `spaceColour`, `spaceDrift`,
`spaceDriveGains` and `grainEchoesPerSec` give the same numbers a drawing or
a test needs. An offline engine takes the same options, so a render is in
the same room.

With `spaceKernel` an engine convolves its rooms itself, in WebAssembly on
the audio thread (`SpaceKernel`), in place of a `ConvolverNode` each. The
node's cost grows with the length of the impulse: a room of five seconds in
stereo took 280 µs of a 2.9 ms block in Chromium 141 on Linux, and the
kernel's 15 to 20 µs, with what the two put out 130 dB apart. The impulse is
cut into parts of 128, 1,024 and 8,192 samples, so a room is as immediate as
the node's, and the rooms of one impulse share its spectra. A room that has
rung out leaves the graph until something is sent into it. It takes a
live context on a page that is cross-origin isolated; a render and any other
page have the node. Safari and Firefox have not been tried.

A change to a placed clip's `pan`, `lowpassHz`, `spaceDb` or
`gainDb` is heard while the clip sounds (`AudioTrack.place`): the level and
the send glide there in 40 ms, the pan and the low-pass approach. A clip
that names none of them is wired as before, and while it sounds it follows
its `gainDb` and nothing else: one that comes to name a place takes it at
its next start (`place` returns false, for a host that would rather enter
it afresh, `Scheduler.rejoin`). In a `clip.update`, `null` takes a placement
field off the clip; a `pan` of 0 is kept, because it still says the clip is
placed. Stretch and element tracks play placed clips unplaced.

A clip that is turned down has already filled the room at its old level,
and the room rings for seconds: left at that, the clip is heard to fade
with the room and not with the edit. So a track's own room is turned down
with what its sounding clips send into it (`SpaceRoom.tilt`): a gain after
the convolver comes down by the change, weighed by each clip's share of
what the track sends, and a gain ahead of it goes up by as much, so what is
ringing drops at once and what is sent from then on comes back as loud as
it should. Both gains return to 1 over the following seconds, far slower
than the room dies away. A clip that is turned up fills the room as fast as
the room fills, and no faster. A room shared between tracks
(`sharedSpace`) holds the other tracks' sound too and is not turned: there
a clip, a fader or a mute that comes down leaves its room ringing, which is
the price of the one convolver.

`meta` on a clip, a source or the
document itself is the host application's own annotation: any plain JSON
object (a display name, a colour, where a painted stroke sits on screen; on
the document, what the host keeps beside the arrangement and wants saved and
undone with it, such as a key or a chord loop, one entry per concern). The
library validates that it is JSON, stores it with sorted keys, carries it
through operations and undo, and never reads it; a change to `meta` alone
does not touch the audio graph.

- `createScore({ id, name })` — an empty document.
- `validateScore(input, { devices? })` → `ScoreIssue[]` (path + message);
  `assertValidScore` throws `ScoreValidationError`.
- `parseScore(json | object, { devices? })` — migrate → validate →
  normalise. `serializeScore(score)` is stable (canonical field order, clips
  sorted by start, `curve: 'linear'`, `loop: false`, `muted: false`, `reversed: false` and an
  empty `meta` dropped), so equal
  documents serialise identically and diff well.
- `migrateScore(raw)` — migrations by format, applied in order (`1 → 2`:
  `elementTracks: []`, `tempo: defaultTempo()`; `2 → 3`: `scenes: []`,
  `slots: []`, `transport.quantize: 'bar'`). Newer formats throw.
- Lookups: `findTrack/findElementTrack/findGroup/findReturn/findStripHost`,
  `stripHosts`, `allDevices`, `findDevice`, `targetKey`; `normaliseTempo`,
  `sameTempo`; `findScene`, `findSlot`, `slotAt`.

## Operations

Plain JSON records with a stable `type` — the vocabulary the agent API (U29)
will expose. `apply(score, op)` is pure and returns a new score (untouched
branches are shared); `invert(score, op)` computes the undo against the
pre-state; `applyWithInverse` does both. Anything that does not fit the
score throws `ScoreOperationError`, so a failed operation changes nothing.

| Group                                                             | Operations                                                                                                                                                                                 |
| ----------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Document                                                          | `score.rename`, `score.setMeta` (`patch`: a value sets an entry of `meta`, `null` removes it), `transport.loop`, `transport.seed`                                                          |
| Sources                                                           | `source.add`, `source.update` (`url`, `durationSec`, `analysis`, `meta`; `null` clears), `source.remove` (refused while a clip uses it)                                                    |
| Tracks                                                            | `track.add`, `track.remove`, `track.move`, `track.loop` (`lengthSec`: an audio track's own loop length, `null` for the transport's loop)                                                   |
| Groups                                                            | `group.add`, `group.remove` (members re-route to where it fed), `group.move`                                                                                                               |
| Returns                                                           | `return.add`, `return.remove` (sends to it are dropped), `return.move`                                                                                                                     |
| Strips (any track/group/return; `'master'` for level and inserts) | `strip.rename`, `strip.route`, `strip.set` (level/pan/inputGain), `strip.mute`, `strip.solo`, `strip.soloSafe`                                                                             |
| Clips                                                             | `clip.add`, `clip.remove`, `clip.move`, `clip.trim`, `clip.update`, `clip.replaceFrom` (Breathwork Live's steer: drop everything from `fromSec`, add the new plan)                         |
| Devices (by instance id)                                          | `device.add`, `device.remove`, `device.move`, `device.setParam`, `device.setParams` (`null` clears), `device.preset`, `device.bypass`, `device.setState` (`null` clears), `device.replace` |
| Sends                                                             | `send.add`, `send.remove`, `send.set`                                                                                                                                                      |
| Lanes                                                             | `lane.add` (one per parameter), `lane.remove`, `lane.setBreakpoints`, `lane.addBreakpoint`, `lane.removeBreakpoint`                                                                        |
| Modulators                                                        | `modulator.add`, `modulator.remove` (routes go with it), `modulator.update`                                                                                                                |
| Routes                                                            | `route.add`, `route.remove`, `route.update`                                                                                                                                                |
| Session grid (U31, [`docs/session.md`](./session.md))             | `transport.quantize`, `scene.add`, `scene.remove` (its slots go with it), `scene.move`, `scene.rename`, `slot.add`, `slot.remove`, `slot.update`                                           |
| Composite                                                         | `batch { ops, label? }` — one step; inverse is the reversed inverses                                                                                                                       |
| Whole document (U30)                                              | `score.replace { score, label? }` — a version restored: validated on apply, inverse carries the previous document                                                                          |

Removals cascade: a track takes the lanes and routes on its strip and
devices with it (and its session slots), a group re-routes its members, a
return drops the sends that fed it, a device drops its lanes and routes, a
modulator its routes, a scene its slots.
Their inverses are `batch` operations that restore every piece at its
original index, so `apply(invert(op), apply(op)) ≡ score` for every
operation — the property test in `operations.test.ts` applies 150 random
operations per seed and checks undo, redo and the inverse of the inverse.

`device.replace { id, device }` puts another device where one is. An insert
keeps its place in the chain; an instrument track or a return gets a new
device of its own and keeps its strip, which `device.remove` cannot do for
them. Lanes and routes on the old device go with it and come back on undo,
unless the new one is the same instance (`id`) of the same registry device
with other settings, in which case everything bound to it stays.
`patchInstrumentOps` (in [`docs/factory.md`](./factory.md)) builds on it to
load an instrument preset as one undo step.

`device.setState { device, state }` keeps what a device holds besides its
parameters: `ScoreDevice.state`, opaque text only the device can read (a
hosted plug-in's own chunk as base64, see [`docs/native.md`](./native.md)).
A device is created from its state with its `params` on top.

`ScoreDevice.tuning` is the tuning of its own that an instrument is played in, as a patch has it
([the tunings](./tuning.md)), and `patchInstrumentOps` puts it there. The score only keeps it:
whoever gives the instrument its notes tunes them, by `tuningOf` and `tuneKey`.

### A whole mix on one desk

`deskOperations(score, { desk: 'iron-desk', params })` gives the operations that mix all of a
score on one desk: a strip of it last on every track and every group, and its sum first on the
master. `DESKS` lists the desks. Every strip has the instance id `deskDeviceId(owner)`, its
`place` (0 a channel, 1 a group, 2 the sum) and a `strip` number of its own from 1 to 32, from which
the device draws how far its parts are off. `null` in place of the desk takes all of it off again.

- The same desk laid again adds the strips of tracks that came since, and leaves alone what a hand
  or a lane set on the others. It gives no operation where nothing is to change.
- Another desk takes the place of the one there is, strip by strip, with `device.replace`. What was
  bound to the old one goes with it and comes back on undo.
- `deskOf(score)` says which desk a score is on.

Apply them as one `batch` for one step of undo.

`OPERATION_TYPES` lists the vocabulary, `isOperation` recognises a record,
`describeOperation` gives a short label for history lists.

## Log and history

`OperationLog` is append-only: every `apply`, `undo` and `redo` becomes an
entry `{ seq, op, inverse, author: { id, kind: 'human' | 'controller' |
'agent' | 'automation' | 'system' }, atMs, kind, ref?, gesture?, label? }`
(the kinds are the arbitration classes of
[`docs/arbitration.md`](./arbitration.md)). Undo does not rewind the log —
it appends the inverse (with `ref` to the entry it undoes), so the log is a
complete transcript for feedback loops. Checkpoints (full score snapshots,
every 50 entries by default, plus seq 0) make `scoreAt(seq)` a bounded
replay. `serializeLog` / `parseLog` round-trip it.

`History` holds the undo and redo stacks over that log. `ScoreDocument` ties
score, log and history together and notifies listeners.

### Undo granularity for continuous gestures (decision)

One undo step per gesture. A fader drag, a knob turn, a clip drag or a lane
paint stroke emits many operations; consecutive operations with the same
`coalesceKey` (same operation type and same target — `strip.set` on one
strip parameter, `device.setParam` on one device parameter, `send.set`,
`clip.move`, `clip.trim`, `lane.setBreakpoints`, `modulator.update`,
`route.update`) from the same author fold into one history step while they
belong to the same gesture:

- tagged: `document.apply(op, { gesture: 'drag-42' })` — operations with the
  same id coalesce regardless of timing; a different id, or a tagged op after
  an untagged one, starts a new step;
- untagged: operations arriving within `coalesceWindowMs` (default 500 ms)
  of the previous one coalesce; a longer gap starts a new step;
- `document.endGesture()` (pointer-up, an agent turn boundary) and any undo
  or redo end the current step.

The step keeps the _first_ inverse and the _latest_ operation, so undo lands
where the hand started and redo where it let go. Discrete edits (add,
remove, route, mute, preset, batch) never coalesce on their own.

A gesture that an application tags is one step whatever it is made of.
Operations with the same explicit `gesture` id from the same author join
the step on top of the undo stack even when their types or targets differ:
a painted stroke that adds a clip, stretches it and rewrites the fades of
its neighbours undoes in one go. The joined step is a `batch` of the
operations (a run on one target keeps only its latest) whose inverse is the
inverses in reverse. Untagged operations never join, so two quick discrete
edits stay two steps.

`document.apply(op, { history: false })` is an amendment: the operation is
applied, logged and rendered like any other, but it is not an undo step and
it leaves the redo stack alone. It is for facts the application learns
rather than edits the user makes (a decoded file's real length, a value
re-derived after an undo). An amendment must commute with the steps on the
stacks, because undo will later apply their stored inverses on top of it:
amend fields no undoable step writes, or re-derive after every undo. The log still records
every intermediate operation. 500 ms is the default because it separates
"the hand moved again" from "the hand came back": UIs that know their
pointer lifecycle should tag gestures instead. The `Arbiter`
([`docs/arbitration.md`](./arbitration.md)) layers controller arbitration
(human vs agent vs automation) on top of this, and `VersionHistory`
([`docs/versions.md`](./versions.md)) names snapshots that restore as one
`score.replace` step.

## Rendering: the graph follows the document

`loadScore(engine, scoreOrDocument, options)` installs a `ScoreRenderer`
(one per engine; `scoreRendererOf(engine)`, `unloadScore(engine)`). Given a
document it renders on every change (bursts fold into one pass); given a
plain score it renders once. `renderer.render(score)` is serialised — a
request during a pass lands afterwards with the latest score — and
`whenIdle()` resolves when the engine reflects the last request. The
renderer validates against the device registry before touching the graph,
so an unknown device or preset never leaves the engine half-changed
(`onError` receives failures from document-driven renders).

The renderer diffs the previously rendered score against the next one and
issues exactly the calls an app would make by hand: `addGroup` (parents
first) → `addReturnTrack` → `addAudioTrack` / `addLiveInputTrack` /
`addInstrumentTrack` → `strip.connectTo` → `setLevel/setPan/setInputGain/
setMute/setSolo` → `addInsert`/`removeInsert` + `setParam`/`bypass` →
`strip.sends.add/remove` → `clips.set` → lanes and routes. Defaults are never
written, so an untouched strip stays node-free and Phase 0 node order holds.
The golden test (`golden.test.ts`) builds the same arrangement through the
document and by hand and asserts identical node kinds, creation order,
connections and AudioParam event streams — before playback, after six
seconds of ticks, and after a burst of edits (operations on one side,
imperative calls on the other).

Handles: `renderer.audioTrack(id)`, `liveInput(id)`, `instrument(id)`,
`group(id)`, `returnTrack(id)`, `device(instanceId)`, `lane(id)`,
`modulator(id)`, `rendered`.

An instrument track whose own device is replaced is not rebuilt: the new
instrument goes onto the track that is there (`InstrumentTrack.setDevice`),
so its strip, inserts, sends and handle stay, held notes are released on the
instrument that leaves, and that one stays wired for `instrumentTailSec`
(default 10 s) so its release is heard, then is disposed. A device that
implements `StatefulDevice` and is given another `state` by the document
loads it, and the document's parameter values are applied again after it;
`whenIdle()` waits for that too.

### Parameter ownership

On one parameter: **routes** (`ModMatrix`, base = the lane if there is one,
else the static value) **> lane** (`LaneWriter`, sample-accurate) **> static
value**. A parameter with a lane or a route is owned by that binding — the
renderer does not also write its static value (`strip.set` on an automated
fader updates the document, and the base of a matrix binding, but not the
fader itself); when the last lane/route goes, the parameter is handed back
at the document's static value. A lane on a `NodeDevice` parameter runs
through `nodeDeviceParam` and a `LaneWriter`; on any other device it runs
through the matrix at control rate. Modulation ranges for strip parameters
are `STRIP_PARAM_RANGES` (level 0..2, pan −1..1, inputGain 0..2). LFOs are
anchored at audio-clock zero so a re-render lands on the same phase.

Routes alone (no lane) onto a parameter of a device that moves its own
(`isModulatedDevice`: a WASM device on the stock processor), from `lfo` and
`random` modulators only, are not given to the matrix: the renderer hands
the device their numbers (`device.modulate`) and the worklet works the value
out on the audio thread, so it is smooth live and present in an offline
render ([automation.md](./concepts/automation.md#a-device-that-moves-its-own-parameters)).
One `macro` or `external-phase` route on the parameter, or a lane under it,
and the whole parameter is the matrix's again. The document is the same
either way, and a build from before this plays the same routes through the
matrix. A host that builds devices by hand for a render of its own asks
`scoreDeviceModulations(score, deviceId)` for what to make each one with
(`registry.create(id, context, { params, modulations })`).

### What stays live

- **Live input**: `kind: 'live'` tracks are created with their strip,
  inserts, sends and routing; the app attaches the `MediaStream` or node
  (`renderer.liveInput(id).attach(...)`). Nothing about the stream is in the
  document.
- **External phase**: an `external-phase` modulator's phase is driven by the
  app (`(renderer.modulator(id) as ExternalPhase).setPhase(p)`); only its
  offset, depth and shape are in the document.
- **Gestures in flight**: KTD8 says direct gesture writes bypass the score
  until the gesture ends. U28 gives that a home — apply the operations as the
  gesture goes (they coalesce into one undo step) or write the engine
  directly and commit one operation on release; the arbitration rule between
  human, agent and automation is the `Arbiter` (U30,
  [`docs/arbitration.md`](./arbitration.md)), which the hooks' `touch` /
  `release` and the control surface's write hook plug into.

### Bouncing a score (U33)

`renderScore(score, { durationSec, sampleRate, … })` loads the document on an
offline engine and renders it (`renderScoreStems` per track id). What cannot
render offline is dropped first (`renderableScore`): live-input tracks and
element tracks (media elements play in real time only), with any lanes and
routes on them.

A render starts every strip where the score has it. A level, pan, input gain,
mute or solo that the document gives a track, a group or a return, and the
master's level, are written for the first sample: a muted track is out of the
file from its first sample, a track at half level is at half from there, and
with a track soloed the file holds that track alone. A stem is its track
soloed in place, so the same goes for it. Playback eases to a value
instead: an engine that plays approaches each one over the strip's time
constant (5 ms), so that a move made while sound passes is never a step.
Before a render begins no sound passes, and an approach from the first sample
would leave the first 60 ms of the file on their way. A score changed once a
render is under way is approached as it is live.

A device the score marks bypassed is made bypassed, in a render and on a
playing engine alike, so in a render it passes its input as late as it
reports from the first sample
([render.md](./concepts/render.md#a-bypassed-device-and-an-aligned-strip)).

Where a strip starts is the one place where a render and live playback are
told different things. The score-driven golden renders a document offline and
compares every source start/stop and `AudioParam` event with a live engine
following the same document, the starting values of the strips written as each of the two writes
them. What the samples of a real render hold from the first one on is measured
in a browser (`browser-tests/specs/render-starts-strips.spec.ts`).

## Not in this unit

- Buses as score destinations, per-send lanes, markers/locators, version
  history and structural diff (U30), score-level presets/fragments. Element
  tracks and the tempo map arrived with format 2 (U33): operations
  `tempo.set`, `elementTrack.add/remove/route/setClips`; the renderer creates
  element tracks through `createElementSource` (default `<audio>` elements)
  and keeps `engine.tempo` in step. The session grid arrived with format 3
  (U31, [`docs/session.md`](./session.md)).
- Engine hooks added for the renderer, all additive: `engine.onDispose`,
  `removeLiveInputTrack` / `liveInputs`, `removeReturnTrack` /
  `returnTracks`, `removeInstrumentTrack` / `instruments`.
