---
title: Nine Instruments, Three Effects and Six Mixers of a Working Studio - Plan
type: feat
date: 2026-12-25
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-plan-bootstrap
execution: code
---

# Nine Instruments, Three Effects and Six Mixers of a Working Studio - Plan

## Goal Capsule

- Objective: whoever plays or writes with live-mix has the instruments of one well-used studio, each modelled as deep as real time allows: how its circuit, string or tape works, how a hand plays it, and what is wrong with it that people keep it for.
- Means: eighteen new spec devices on the kit, on five shared blocks that the kit does not have yet (KTD2), a way to lay a whole mix on one desk (KTD8), each device built by one worker, measured and mended by another, then given its plate, its display and its bank presets (KTD3).
- Authority: the owner's request ("model all these instruments to the details we can get, super deep and nice", and of the same evening "add 6 different mixer stuff like real analog modeled mixer"), then this plan's Requirements, then `AGENTS.md`, then `docs/recipes/adding-a-spec-device.md`, then the Planning Contract. A unit's sound is binding; its signal flow is a proposal that the builder may better, and says so.
- Stop conditions: a device that exists would have to sound different; `pnpm check` cannot pass without skipping or weakening a test.
- Execution profile: one delivery on one branch, `claude/project-thread-05da0d`. No pull request (KTD1). The shared blocks first (U1, U15), then the devices side by side (U2 to U13, U16 to U21), then the whole mix on a desk (U22) and the join (U14), then the app (U23).
- Nobody can listen in this environment. The work measures what it makes and says so.

---

## Product Contract

### Summary

Eighteen devices. Twelve are the studio: a six-voice ensemble synthesizer, a three-oscillator lead, a one-oscillator line synthesizer with a row of steps, a fingertip surface, a solo cello, a duophonic pair of gates, a ribbon, a glow-tube organ, filters struck as drums, a channel strip, a broadcast desk, and two tape echoes side by side. Six are mixers, each another circuit and another way it leans, bends and holds together, and a mix can be laid on any of them whole: a channel on every track, no two channels quite alike, and the sum at the end. None is named after a real instrument or compared with one.

### Problem Frame

The library has 125 instruments and effects, and leans to pads, bells and things that do not exist elsewhere. What it lacks is the plain working set of a studio: a polysynth that sounds of its chorus, a lead that growls, a line that walks by itself, a cello one can play a tune on, an organ whose keys rub against each other, and the desk, the channel and the echoes that glue it. A mix made here is added up without error, which is not how any record of the last century was made. The nearest devices each miss the point of these: `dusk` has no arpeggio and one chorus, `ladder-bass` two oscillators for bass, `bowed-string` one string without a body's wolf or a neighbour's ring, `tape-echo` one machine.

### Requirements

**The eighteen**

- R1. Each of the eighteen does what its unit under "What it must do" says, and a test measures each of those lines.
- R2. What an instrument does wrong is modelled and has a control that goes down to none: drift, a lowered key, a wolf, click, hum, bleed, worn tape.
- R3. What a hand does is modelled: slides, vibrato that starts late and is not even, touch that changes the tone and not only the level, a sostenuto that catches what is held.
- R4. A device that runs by itself (arpeggio, row of steps, pulse) keeps its own time in beats a minute, restarts with the first key after silence, and gives the same notes at any block size.

**Depth and quality**

- R5. Every knob is heard over its whole range, and each choice is far from the next: 3 dB of print distance or more between two choices, measured at the defaults with the control that brings the choice into play turned up (a band's gain, a slow wave's amount, the way of playing). A choice of a key, a pitch or a corner is measured by that pitch or corner instead.
- R6. The rules and known faults of the recipe hold, checked by someone who did not build the device.
- R7. Eight held notes, or a full mix for an effect, cost under 5 % of real time in WebAssembly.

**The mixers**

- R15. The seven desks (the six and the broadcast desk) are told apart by what they do to tone, to peaks, to level and to width, and by the equaliser each has, not by a curve and a colour of noise.
- R16. Every desk knows its place: a channel, a group or the sum. As a channel it is its input, equaliser and fader stage; as a group or sum it is what a real one does there: a summing stage, a bus amplifier, its iron, and where the design has one a compressor on the bus.
- R17. Every desk has a strip number from 1 to 32. Two strips differ as two channels of one desk do, in gain by up to 0.3 dB, in corner frequencies by up to 3 %, in where they begin to bend, and the same number is the same strip every time.
- R18. A whole mix is laid on a desk in one step and taken off in one step, by an app through the score and by a model through the piece it writes, and with a desk's amount at none the mix is the one it was within 0.1 dB.

**What comes with each**

- R8. Every control has a description of what turning it does; each device has sixteen own presets; each instrument has twenty bank presets and each effect six chains.
- R9. The presets cover the ways of playing the owner's list names: held just chords, bass lines, arpeggios, a solo over notes held by sostenuto, two voices of one pair, ribbon glides, boogie-woogie, clusters, struck filters as drums, slow score cues, long drones.
- R10. Each device has a plate in a colour of its own and a display that draws what it does from its own arithmetic.
- R11. The headless engine's catalogue, its families and its roles know the devices, and the music skill's page on the orchestra names what each is for.
- R12. The docs say what is modelled, what is measured, and that nobody has heard it.

**In the app**

- R19. In Ambient Town every one of the devices is found, played, saved and opened again: instruments in the picker of the keys, effects and desks in the chain's browser under a group where one looks for them, presets in the browser, plates drawn; the whole mix goes onto a desk and off it from the mixer, with one undo, an information entry and an agent tool.

**What stays**

- R13. No device, preset or saved piece that exists sounds different.
- R14. No word of code, manifest, docs, test, changeset or commit names a product, a brand, a maker, an artist or a track, or compares with one.

### Scope Boundaries

- A set of five hundred presets for each instrument is not part of this; the twenty-five instruments of November have such sets, and these can have them later.
- No new entry point of the device interface: expression comes through notes, controls and automation as today.
- The app (kieranklaassen/ambient-live) gets all of it in the same delivery, after the merge here (R19). Putting that version on the live site and into a Mac build stay the owner's to ask for.

---

## Planning Contract

### Key Technical Decisions

- KTD1. The work is merged into `main` from its branch once `pnpm check` passes, with no pull request. (session-settled: user-directed — chosen over a draft pull request: the owner's standing rule of 30 October, in `AGENTS.md`.)
- KTD2. Five blocks are used by two or more of the devices and go into the kit first: a player of steps, a four-pole filter with two characters, a bucket-brigade line, a spring tank and the parts of a desk. The recipe keeps a helper local until a second device needs it, and here the second is known beforehand. Existing devices keep the code they have (R13).
- KTD3. One worktree and one branch for each device. Three workers follow each other on it: the builder; a checker who writes measuring programs of their own and mends what they find; one who makes plate, display and bank presets. In earlier rounds the checker found 5 to 13 real faults a device.
- KTD4. All twelve of the studio are modelled, none left out for being near an existing one. (session-settled: user-directed — chosen over only those that are missing: "model all these instruments".) A device near an existing one is held to be a different instrument: print distance over 6 dB between the two defaults on the same notes.
- KTD5. Slides without per-note bend. The interface has only note on and note off, so a slide is read from the hand: a key pressed while another has been down for longer than 60 ms is the same finger moving, a key within 60 ms is another finger of a chord. This holds for Fingertip (`fingers`), Solo Cello (`leftHand`: new finger, slides) and Ribbon (`second` off is one finger that slides, on takes a second key as a second finger); each says so in its description and has a choice under which an added key never moves a held one. Three Waves, Step Line and Two Gates glide as one-voice synthesizers do, by their units. The window has the name `kChordSeconds` (0.06) in every device that slides and the count of voices one of the names `piece-ringing.test.ts` reads, and both are told to the headless engine in `src/headless/piece/voices.ts`, with the control that turns the slide off (`JOINS_WHERE`): it holds a note into the next one of a phrase, which such a device would otherwise turn into a slide nobody wrote.
- KTD6. Tuning stays the piece's own: devices take the frequency they are given and never quantise it, so just and other tunings of a score reach every instrument here. Where a device needs to know which of twelve keys was meant (the lowered key of U2, the age of an oscillator of U9), the nearest key decides the offset only. A device's own lowered key (U2) is on top of that.
- KTD7. Oversampling only where something is bent: filter drives, folders, clippers at twice the rate through `kit::Halfband2x`; oscillators are band-limited by themselves.

- KTD8. Six mixers come on top of the broadcast desk. (session-settled: user-directed — chosen over counting the broadcast desk as one of six: "add 6 different mixer stuff".) They are effects with a place and a strip number rather than one device with many inputs: the graph of the engine already adds tracks up, levels and pans them, and a device with thirty-two inputs would need a new device interface. What is lost is bleed between two tracks; bleed between left and right is kept.
- KTD9. A desk is laid on a mix by plain operations of the score (insert the desk last on every track and group and first on the sum, with places and strip numbers), so undo, saved pieces and every host work with no new kind of object.

### High-Level Technical Design

```
cpp/kit/steps.h      held keys -> which note, when, how long   (U2, U4, U7, U10)
cpp/kit/four_pole.h  round and biting four-pole low-pass       (U2, U3, U4)
cpp/kit/bucket.h     clocked bucket line: delay, dark, soft    (U2, U13)
cpp/kit/tank.h       spring tank: chirp, two springs           (U7, U9, U13)
cpp/kit/desk.h       iron, stages, strips, sums, bleed, hiss   (U11, U12, U16 to U21)

cpp/devices/<id>/device.json, <snake>.h ; cpp/test/<snake>_test.cpp
   -> generated: params.gen.h, <id>.gen.ts, <id>.wasm
src/react/components/displays/<id>.ts + test
src/dsp/factory/presets/<id>.ts
shared lists: plate-palettes, device-skins, displays/index, presets/index, families, roles, facts.gen, docs
```

### Assumptions

- Figures of real circuits come from published specifications and papers, read on 25 December 2026, and are given in the units as ranges and not as claims about a particular machine. Where the sources are silent (stage gains, wow, noise) the figure is voiced by measurement.
- The Emscripten build here gives the committed bytes for a device that exists, checked with `west-coast`.

---

## Implementation Units

Each of U2 to U13 and U16 to U21 delivers the same files: `cpp/devices/<id>/device.json`, `cpp/devices/<id>/<snake>.h` (more headers beside it when it passes 700 lines), `cpp/test/<snake>_test.cpp`, `src/react/components/displays/<id>.ts`, `src/react/__tests__/displays.<id>.test.ts`, for an instrument `src/dsp/factory/presets/<id>.ts`, for an effect `src/dsp/factory/chains/<id>.ts`, and what the generators write. Patterns: `cpp/devices/west-coast/`, `dusk`, `ladder-bass`, `organ`, `bowed-string`, `tape-echo`. Dependencies of each on U1 are named. Test scenarios common to all: conformance; every line under "What it must do" measured; every knob swept while sounding with no click; keys A, B, A with one id and one off; block sizes 1, 128 and 2048 alike across a silence; 44.1, 48 and 96 kHz alike; cost.

### U1. Shared blocks of the kit

- **Goal:** the four headers of KTD2, documented at their definitions as the kit is, with their test `cpp/test/studio_kit_test.cpp`.
- **Files:** `cpp/kit/steps.h`, `cpp/kit/four_pole.h`, `cpp/kit/bucket.h`, `cpp/kit/tank.h`, `cpp/test/studio_kit_test.cpp`, `scripts/test-native.sh`. Not added to `cpp/kit/kit.h`, so that no existing build changes.
- **Approach:**
  - `steps.h`: `StepPlayer<MaxKeys>`: keeps the held keys with id, frequency and gain in the order pressed; `set_mode` (keys, up, down, up and down, as played, chance), `set_octaves`, `set_row` (up to 16 steps, each play, hold on, or rest, with an offset in keys of the chord, an accent and a chance of its own to sound, drawn from a seed), `set_chance` over all steps, `set_rate(bpm, steps a beat)`, `set_gate`, `set_swing`, `set_latch`; a tick a sample gives an event (note on with frequency, gain, accent and step number, note off) at sample accuracy from a double phase. First key after silence starts at step one at once. A key let go inside its step ends the step. Seeded chance.
  - `four_pole.h`: `RoundPole` (a transistor ladder: tanh pair at the input and gentle at each stage, passband that thins as resonance rises, loop to 1.1 times the singing point) and `BitingPole` (four transconductance stages, each saturating on its difference, resonance that keeps the bass, sings cleanly). Both trapezoidal, cutoff smoothed between control ticks, tracking within 5 cents of an octave from 40 Hz to 8 kHz at 48 kHz when they sing, stable with cutoff moved at audio rate. Run at twice the rate by the caller.
  - `bucket.h`: `BucketLine<Size>`: a delay set by a clock whose stages are fixed (512 to 4096), so bandwidth falls as delay grows: low-pass before and after at a share of the clock, soft bend of the input, small loss, clock noise at a level that can be 0; three read taps at own modulation for an ensemble.
  - `tank.h`: `SpringTank`: two springs of 29 and 37 ms or as set, chirp by a chain of stretched allpasses under 4 kHz, reflections with loss, slow drift, `set_size`, `set_decay`, `set_dark`; under 0.5 % of real time; exact zero at the end.
- **Test scenarios:** step times to the sample over a minute at three rates and block sizes; note order for each mode with 1 to 6 keys and keys added or let go in flight; rests and holds; the singing pitch of both poles over eight octaves; how much bass each loses at full resonance (over 6 dB for the round, under 3 dB for the biting); harmonics at a hot input; aliasing below -60 dB with the caller's oversampling; the bucket's bandwidth at two delays; the tank's chirp (low frequencies late) and decay; no allocation; denormals.
- **Verification:** `g++ -std=c++17 -O1 -g -ffp-contract=off -fno-exceptions -fno-rtti -Wall -Wextra -fsanitize=address,undefined cpp/test/studio_kit_test.cpp` builds and its program exits 0, and the test stands in `scripts/test-native.sh` beside `kit_test`.
- **Dependencies:** none.

### U2. Ensemble Poly (`ensemble-poly`)

- **Goal:** a six-voice polysynth, one oscillator a voice, that lives on its three bucket-line effects and its arpeggio.
- **Plate:** #006efa.
- **What it must do:** six voices, warm low middle, a filter that sings; chorus, phase and ensemble each clearly themselves, the ensemble wide and stringlike with no flutter; unison that stacks six drifting oscillators on one key; an arpeggio one can leave running; one key of twelve lowered by a few cents to a quarter tone while the others stay ("Lower key"), so a chord with that key rubs and one without it does not.
- **Approach:** saw, square, narrow pulse, or a pulse moved by a slow oscillator of its own; a square one or two octaves down locked to the same phase; per-voice drift of pitch, cutoff and envelope time as parts vary; `BitingPole` at 24 dB an octave, gently driven by the mixer; one ADSR to the filter (up or down) and to the level, or a plain gate for the level; attack 1 ms to 18 s, decay and release 2 ms to 25 s. Slow oscillator to pitch, filter or level. Then one `BucketLine` chain: chorus (one line, dry beside it, one side turned over), phase (short sweep with feedback through zero-ish times), ensemble (three taps, two rates near 0.6 and 6 Hz at thirds of a turn). Play: chords, unison, arpeggio up, down, up and down over the range of the hand and one octave more, 0.2 to 20 steps a second written in beats a minute.
- **Knobs:** wave, subOctave, sub, cutoff, resonance, envAmount, keyFollow, attack, decay, sustain, release, ampShape, lfoRate, lfoAmount, lfoTo, drift, effect, effectAmount, play, rate, lowKey, lowCents, volume.
- **Bank directions:** ensemble strings; brass that opens; slow score pad; just chords with one low key; arpeggio in the hall; unison lead; hollow pulse keys; phase organ; plucked bright; dark drone.
- **Test scenarios:** the lowered key is lowered by its cents in every octave and no other key moves; arpeggio order and times; unison width of beating; sub locked in phase; each effect's sidebands and its mono fold-down.
- **Dependencies:** U1.

### U3. Three Waves (`three-waves`)

- **Goal:** a one-voice lead and bass of three oscillators that feels played: it answers, growls, sings and is never quite still.
- **Plate:** #160a04.
- **What it must do:** three oscillators beating slowly against each other; a mixer that thickens and then growls as it is pushed, before the filter; a round ladder whose bass thins as it sings; the third oscillator taken away from the sound to bend pitch and filter, down to a slow wave or up to audio rate; short envelopes that thump; glide with a constant time feel; legato that does not restart the envelope.
- **Approach:** waves of an analogue kind each with its own slight imperfection (triangle, a triangle and saw between, saw, square, wide and narrow pulse); drift of each oscillator by slow noise plus a hair of pitch droop at the start of a loud note; mixer saturation asymmetric, and a loop from the output back into it (`push` over the middle); `RoundPole` twice over at 2x; filter and loudness contours of the attack, decay, sustain kind with the release equal to the decay; output stage with a soft bend and a hair of filter leak.
- **Knobs:** wave1, wave2, wave3, tune2, tune3, beat, level2, level3, noise, push, cutoff, resonance, contour, attack, filterDecay, filterSustain, decay, sustain, glide, modTo, modDepth, drift, volume.
- **Bank directions:** round bass; growling lead; whistling solo; funk pluck; slow drone of three; brass line; hollow flute lead; audio-rate bells; sub with a thump; torn feedback.
- **Test scenarios:** beating rate follows `beat`; harmonics of `push` rise steadily with no jump; bass lost at resonance; glide time from any interval; last-note priority, legato and return to a held key; modulation at audio rate gives sidebands at the third's frequency.
- **Dependencies:** U1.

### U4. Step Line (`step-line`)

- **Goal:** a one-oscillator bass and line synthesizer with a row of steps, that is a little out of tune and better for it.
- **Plate:** #00fa8c.
- **What it must do:** one oscillator split four ways and mixed: saw, pulse, a sub that is a square one or two octaves down or a thin pulse two down, and noise; a snappy envelope from 1.5 ms; a filter that squelches and whistles without losing the bass; a row of up to sixteen steps with rests and held steps, played on the keys that are down; the one rate that clocks the row also turning the slow wave; tuning that is off by an own amount each time a note starts and wanders after.
- **Approach:** all shapes from one phase; width by hand, by envelope or by slow wave; `BitingPole` driven by the mixer sum; envelope or gate for level; slides only between keys that overlap, or always. Rows as choices with plain names: at least eight, among them straight, with rests, off the beat, long and short, held in threes, sixteen wide.
- **Knobs:** saw, pulse, width, widthBy, sub, subShape, noise, cutoff, resonance, envAmount, wobble, keyFollow, attack, decay, sustain, release, glide, play, row, rate, gate, offTune, volume.
- **Bank directions:** walking bass; rubber bass; squelching row; arpeggio of glass; sub only; noise hats in a row; slow solo with slides; broken and out of tune; plastic organ; long held row.
- **Test scenarios:** every row gives its rests and holds exactly; a held step joins with no new attack; slow wave locked to the clock; off-tune spread in cents and its mean near none; sub's octave; the filter's bass at full resonance.
- **Dependencies:** U1.

### U5. Fingertip (`fingertip`)

- **Goal:** a surface under the fingertips: every note is a finger that can slide, shake, press and move from back to front, on materials that answer.
- **Plate:** #965adc.
- **What it must do:** the slightest touch already sounds; pressing harder opens the tone along with the level; moving front to back changes what the material is, not just its brightness; a finger slides between keys and lands a little off, then settles as much as `settle` says; vibrato is a finger's: late, uneven, wider in pitch when slow, and it colours the tone; the sostenuto catches the keys that are down when it is switched on, holds them for as long as it is on, and lets new playing go on top.
- **Approach:** per voice a finger (position, pressure, front to back, each with inertia of a hand), an exciter (breath noise and reed-like valve; bow friction; glottal pulse; mallet and rub) and a body (24 to 48 modes or a waveguide with modes, with spectral centre, spread and ring), five materials as choices with inner morphs. Up to 10 voices. KTD5's slide rule with the choice of each finger its own, the nearest finger slides, or one finger. `Hold` has three choices: off; caught (the keys that are down when it is switched on); first chord (the keys that go down within `kChordSeconds` of the first key after silence are caught and stay until it is switched off, and everything later goes on top). The third is what a preset can carry, since a preset is set before the first note.
- **Knobs:** material, front, press, touch, attack, release, fingers, slide, settle, vibrato, vibratoRate, vibratoDelay, hold, caughtLevel, body, ring, air, life, width, volume.
- **Bank directions:** solo over caught chord; singing saw; blown bottle; bowed glass; throat; struck and pressed; cello-like slide; slow swarm; whispered touch; deep breath bass.
- **Test scenarios:** sostenuto by order of events (keys before, after, let go before and after, off again, sleep); slide path and its landing error; chord within 60 ms does not slide; vibrato onset and unevenness; print distance along `front` over 6 dB end to end for each material; level against press monotone; caught notes stay while new ones slide; a patch loaded with first chord before any note holds that chord under a later line.
- **Dependencies:** none.

### U6. Solo Cello (`solo-cello`)

- **Goal:** one cello played by one player, good enough to carry a slow line in front of a mix.
- **Plate:** #ff3c14.
- **What it must do:** speak within 60 to 200 ms with the scratch and settling of a real start; lines that slide from hand positions; vibrato that begins after the note and lies mostly under it; a body that colours each note differently; the strings not played ringing along; a wolf near the body's main resonance that can be tamed to nothing; plucked, tremolo and short strokes; two and three notes at once as the strings allow.
- **Approach:** four strings C2, G2, D3, A3 with transverse impedances near 1.5, 1.0, 0.7 and 0.55 kg/s, bending stiffness and losses by string; two waveguide segments around the bow point with a hyperbolic or heat-softened friction curve solved each sample at 2x (static near 0.8, sliding near 0.3), torsion as a loss at the contact, noise of the hair and the rosin tied to slip; bow force kept inside the playable wedge for its speed and place, with the wedge's edges reachable at the ends of `press` (whisper and crunch); bridge into a body of 12 to 20 modes (air near 95 Hz, main plates near 175 and 220 Hz, a cluster at 300 to 600 Hz, bridge hill near 2 to 2.5 kHz) radiating differently to left and right; wolf as two-way coupling of the string to the mode near 175 Hz, beating at 3 to 8 Hz. String chosen by the hand: nearest position, or fixed by a choice. Voices are the four strings.
- **Knobs:** stroke, press, speed, place, attack, release, vibrato, vibratoRate, vibratoDelay, leftHand, slide, string, sympathy, wolf, rosin, body, mute, room, touch, hand (small errors of intonation and timing of the left hand), volume.
- **Bank directions:** slow solo; low drone on open C; whispered at the bridge; flautando over the board; plucked bass line; tremolo cue; short strokes; double stops; muted lullaby; wolf let loose.
- **Test scenarios:** Helmholtz motion (one slip a period) at defaults over C2 to A4 with touch 0.3 to 1; tuning within 3 cents after 300 ms with vibrato at none; wolf beating found at the body's note and gone at `wolf` none; an open string rings when its octave is played; string choice changes the spectrum of the same note; no note fails to speak in 200 random plausible settings.
- **Dependencies:** none.

### U7. Two Gates (`two-gates`)

- **Goal:** two oscillators that are one instrument or two players: they bend each other, fold, and are struck through gates that close slowly like a hand drum's skin.
- **Plate:** #f00096.
- **What it must do:** a sine that is folded into brass and glass by one control; a second oscillator that bends the first in pitch or level, down to slow and up to audio rate; gates that dim as they fade, stay warm from the stroke before and get brighter when struck fast; two keys at once play the two oscillators each its own note; a pulse that repeats, a row of five steps, and a random value new at each stroke; a spring behind it all.
- **Approach:** wavefolder of five or more stages, band-limited by antiderivatives at 2x, with a shape control that mixes in a pulse, square or triangle; mutual frequency and ring modulation, phases kept so nothing drifts by rounding; light-dependent gate model with a fast rise (near 2 ms), a two-stage fall that depends on how long and how brightly it was lit, with a choice of level, tone (12 dB an octave) or both; envelope of attack, hold and decay that may repeat itself; `StepPlayer` row of five; `SpringTank`. Duophony: with `voices` at two, the lower held key goes to the first, the higher to the second; one key goes to both; each keeps its pitch while its gate falls.
- **Knobs:** shape, fold, foldMotion, second, tune2, level2, bend, ring, gate, memory, attack, hold, decay, play, rate, row, chance, voices, glide, spring, drift, volume.
- **Bank directions:** wooden pluck; two-voice counterpoint; folded brass; bongo row; metal bells; repeating pulse; bird calls; slow fold drone; spring drips; random garden.
- **Test scenarios:** fold's harmonics grow in order and aliasing is under -60 dB at C6; gate's fall is longer after a longer light; second stroke within 80 ms is brighter; note assignment for all orders of two and three keys; five-step order; sidebands at sums and differences.
- **Dependencies:** U1.

### U8. Ribbon (`ribbon`)

- **Goal:** a ribbon under one finger, with a hand that never stands quite still, played into a pedal that shifts its pitch.
- **Plate:** #fbf8ff.
- **What it must do:** pitch without steps over ten octaves, a finger that slides with the speed-up and slow-down of an arm, overshoots a hair and settles; vibrato by rolling the finger; loudness from a key under the other hand, never from an envelope's edge; two oscillators between triangle and saw that may bend each other; a filter that is round and open; the pedal: a fixed interval blended or swept to, with the grain and the small delay of such a pedal, hit through an input that warms when loud.
- **Approach:** arm model for position (minimum-jerk path whose time grows with the distance, with `glide` its scale), tremor of hand near 8 Hz at a cent or two, slow wander; expression key as a smoothed follower of touch with own rise and fall; two-pole low-pass opened by the expression; second oscillator at an interval or at a fixed distance in hertz, or following a second finger; pedal as a two-head pitch shifter with a window that is audible on purpose, sweep time by foot, choices of octave up, two up, octave down, fifth up, fourth down, second down (dive), and `pedalMove`: still, on each note, slowly up and down.
- **Knobs:** shape, second, secondLevel, bend, cutoff, resonance, open, glide, settle, vibrato, vibratoRate, tremor, swell, release, pedal, pedalFoot, pedalMove, pedalMix, warmth, volume.
- **Bank directions:** wordless singer; slow score line; octave pedal lead; dive; two fingers in fifths; low growl; whistle; siren row; beating pair; far lament.
- **Test scenarios:** slide path smooth to its second difference and its time by interval; settles within 3 cents unless told not to; no click at any key order; pedal intervals within 5 cents and its mix; expression has no edge faster than its rise.
- **Dependencies:** none.

### U9. Glow Organ (`glow-organ`)

- **Goal:** a small home organ of twelve oscillators and glowing divider tubes, whose keys rub against each other in its own amplifier.
- **Plate:** #00be00.
- **What it must do:** every key of the board at once with no stealing; octaves of a key locked in phase, other keys free, each of the twelve a little off by its age; a cluster in which one hears notes bend each other; stops at eight, four and two feet and five tone tabs; a click of contacts that is not the same twice; a vibrato common to all; a bass on the low keys and chords from one key; a spring in the cabinet.
- **Approach:** master phases, one for each pitch in use folded into one octave, divided by two down the octaves with the staircase and flyback shape of a relaxation divider, softened by its coupling, with a droop at low notes. A key joins a master that runs when its frequency is within 3 cents of a whole number of octaves from it, and otherwise takes a master of its own at exactly the frequency given: twelve in equal temperament, more where a tuning asks for them. On top of that: gate for every key and footage with contact bounce of 1 to 4 ms; bus filters for the five tabs (soft, hollow, reed, bright, full); preamp whose bend makes sums and differences of all keys (`rub`), and a supply that sags and shakes with load so that keys push each other's level and pitch by cents; `SpringTank`; cabinet as a choice (line, small box, large box); hum at twice the mains that goes to none. One-finger chords: the lowest octave plays major, minor or seventh on the root pressed. No key is ever stolen; 32 keys down is the load that headroom and cost are tested at.
- **Knobs:** eight, four, two, tab, lower (off, bass, bass and chord), chord, lowerLevel, vibrato, vibratoRate, attack, release, click, age, rub, drive, tone, spring, cabinet, hum, swell, volume.
- **Bank directions:** cluster slowly changing; boogie-woogie left hand; church of a small room; beating fifths; one-finger waltz; long drone of two feet; reed solo; overdriven comping; hum and dust; soft carol.
- **Test scenarios:** phase of octaves constant for a minute; beating of a fifth as its tuning says; sum and difference tones at the level `rub` says and none at zero; 32 keys under the clip's knee and under budget; clicks differ and stay under their level; chord notes for each root and kind; tabs over 4 dB apart.
- **Dependencies:** U1.

### U10. Struck Filters (`struck-filters`)

- **Goal:** drums and small percussion from filters on the edge of singing, hit by a pulse: mostly very low, round and dry, able to turn to wood, metal and drops.
- **Plate:** #0000d2.
- **What it must do:** a bass drum one feels at once; ring that is longer for low notes as in a real resonator, set as time; pitch that starts high and falls; harder strokes start higher, ring louder and grittier; two filters struck together that shake each other; a pulse of its own with chance, accents and swing; every key its own pitch, so a pattern of drums is a chord.
- **Approach:** per voice two trapezoidal state-variable resonators with a bend in the state (limits like an automatic gain, never a runaway), excited by a pulse of set width and curve and a breath of noise through the same filter; envelope into the cutoff; tap between low, band and high; first filter's output moving the second's cutoff at audio rate; grit after the filter at 2x; ring in seconds converted to damping at each pitch. Eight voices. `StepPlayer` for pulse with rows and seeded chance.
- **Knobs:** tune, ring, bend, bendTime, hit, noise, tap, second, secondLevel, shake, grit, touch, choke, play, row, rate, chance, swing, spread, drift, volume.
- **Bank directions:** deep kick; soft tom row; wooden clave; conga hands; metal drop; dripping cave; bass line of drums; hats from noise; broken machine; heartbeat.
- **Test scenarios:** ring to 60 dB as set at four pitches; pitch bend size and time; energy under 120 Hz at defaults; two filters' sidebands; accents' brightness; clock with chance is the same twice; choke ends a ring with no click; no runaway at any setting.
- **Dependencies:** U1 for the pulse; the voice can begin without it.

### U11. Channel Strip (`channel-strip`)

- **Goal:** one channel for a sound or a whole mix, from hardly there to destroyed: filters, equaliser, compressor and three kinds of drive, with three feeds blended at the end.
- **Plate:** #000000 (or the nearest that the plates allow).
- **What it must do:** gentle on a master with no harm to the lows; filters that peak and sing; a compressor whose behaviour goes from easy to hard to upside down, where loud goes softer than quiet; drive that starts as warmth, then grit, then fuzz; dry, compressed and driven sound each on a fader, in phase with each other.
- **Approach:** order: input gain, high-pass 20 Hz to 4.7 kHz and low-pass 220 Hz to 22 kHz each with peak to singing, bass shelf (50, 150, 300 Hz, 18 dB), presence bell (260 Hz to 12 kHz, 12 dB, narrower as it grows), treble shelf (5, 10, 15 kHz, 15 dB), compressor (gain computed in decibels, stereo linked, peak or slow average with program-dependent release, listening before the filters or after the equaliser, optionally with the lows taken out under 220 Hz), then drive of three stages in falling headroom (second harmonic or third, hard and tight, buzzing) with the lows eased before and given back after; feeds; ceiling limiter. All feeds delayed alike for the oversampler, the count reported.
- **Knobs:** gain, highPass, highPeak, lowPass, lowPeak, bass, bassAt, presence, presenceAt, treble, trebleAt, threshold, behaviour, speed, listen, drive, harmonics, dryFeed, squashedFeed, drivenFeed, ceiling, output. Meter: reduction.
- **Preset directions:** master glue; warm bus; drum crush beside dry; singing sweep; telephone; upside-down pump; bass weight; broken speaker; vocal ready; air only.
- **Test scenarios:** flat within 0.1 dB and in phase with everything at rest; each filter's corner and peak; bell and shelves' gains; static curve for five behaviours, the last falling; times of each speed; harmonic order by kind; feeds null when they should; ceiling holds; aliasing.
- **Dependencies:** U15 for its stages.

### U12. Broadcast Desk (`broadcast-desk`)

- **Goal:** the sound of a line through a good old broadcast desk: iron at the input, a plain and very useful equaliser, a sum that leans together.
- **Plate:** #008200.
- **What it must do:** weight and slight bloom in the lows from iron that bends low notes first; an equaliser of broad shelves and one bell that never sounds harsh; low cut; bleed between the sides and a sum that softens with level; a protective limiter that breathes gently; noise that goes to none.
- **Approach:** input transformer as flux (integrated signal) through a soft saturating curve with a trace of hysteresis, so distortion rises as frequency falls (about 1 % third harmonic at 31.5 Hz near the top of its range), and a small resonance over 20 kHz; class-A stage with second harmonic; low cut at 75 Hz with 12 dB an octave or off; bass shelf 15 dB, presence or absence bell 150 Hz to 7 kHz 11 dB with broad and narrow, treble shelf 15 dB; summing stage; output transformer; bleed rising with frequency; limiter with ratios to 20, two attacks, own release; hiss near -90 dBFS scaled by gain.
- **Knobs:** place, strip, gain, iron, lowCut, bass, presence, presenceAt, narrow, treble, lean, bleed, limit, release, width, hiss, mix, output. Meters: reduction.
- **Preset directions:** voice for the evening; warmer keys; drums with weight; soft master; radio hour; old line; thin and near; dark room; pushed iron; clean and wide.
- **Test scenarios:** harmonics against frequency and level; equaliser's figures and that boost and cut mirror; bleed by frequency; limiter static and in time; flat within 0.2 dB from 30 Hz to 16 kHz at rest with iron at none; mono stays mono with bleed.
- **Dependencies:** U15. The desk has `place` and `strip` as U15 says.

### U13. Two Echoes (`two-echoes`)

- **Goal:** two tape machines at once: an old one whose input bends beautifully on one side, a crisp new one that throws its repeats about on the other.
- **Plate:** #c80082.
- **What it must do:** both hear the same sound and answer at their own times; the old one dark, moving, thick at the input, with a chorus and a spring of its own; the new one clear, with heads thrown left and right; each ages by a control of its own, the new one turning into an old one; speed changes that glide like a motor and bend what is on the tape; repeats that run up to singing and stay there without running away; cross-feeding from one to the other.
- **Approach:** per machine one mono tape line (up to 2 s) with three heads at fixed distances (about 1 : 2.1 : 3.4), head sets as choices, record stage (pre-emphasis, bias-like soft hysteresis, level-dependent highs), playback losses that depend on speed, wow, flutter and scrape as three rates with noise, splice bump each turn of the loop when old, erase leftover; motor inertia for time changes; loop through tone, bend and hiss. Old: 40 to 720 ms per head range, input stage that bends asymmetrically, `BucketLine` chorus of 2 to 12 ms, `SpringTank`. New: 56 to 800 ms, wide band, three heads each panned. `sides`: old left and new right, the other way round, both in the middle, both wide. `tie`: each its own time, or the new at a musical share of the old (equal, two thirds, three quarters, half, one and a half).
- **Knobs:** oldTime, oldHeads, oldRepeats, oldInput, oldAge, oldTone, newTime, newHeads, newRepeats, newThrow, newAge, newTone, tie, balance, cross, sides, chorus, spring, mix, output.
- **Preset directions:** one each side; slap pair; dub that sings; ping across; worn lullaby; crisp dotted; cross-fed cloud; chorus and spring only; short room of heads; runaway held.
- **Test scenarios:** head times for each set; the tie's shares; which side each is on; speed change bends pitch and lands on time; repeats at full stay bounded for a minute; distortion of old over new; wow in cents by age; mono-in mixes to mono without cancelling at defaults.
- **Dependencies:** U1.

### U15. The parts of a desk

- **Goal:** `cpp/kit/desk.h`: what seven desks and the channel strip share, each part documented and proven once.
- **Files:** `cpp/kit/desk.h`, `cpp/test/desk_test.cpp`, `scripts/test-native.sh`. Not in `kit.h`.
- **Approach:**
  - `Iron`: a transformer as flux: input integrated with a leak, a saturating curve on the flux with a trace of hysteresis, differentiated back, so that bending grows by 6 dB for each octave down; a small bump at the low corner (12 to 30 Hz) and a damped resonance above 20 kHz; size and core as settings (steel bends early and soft, nickel late and clean).
  - `Stage`: one amplifier stage with an asymmetry, a knee from gentle (valve) to abrupt (operational amplifier with much feedback), a slew limit, and recovery after overload (bias that shifts and comes back over 20 to 200 ms) as options; bent by antiderivatives or at twice the rate; exactly linear at no amount.
  - `StripTolerance`: from a strip number 1 to 32 a fixed set of small errors (gain, two corners, knee, bias, left against right), drawn once from a seeded table; strip 1 is near the middle, never exactly on it.
  - `Sum`: adding stages: into a virtual earth, or passive with make-up, each with its headroom, its softness and its bleed.
  - `Bleed`: a share of the other side that rises by 6 dB an octave over a corner. `Hiss`: seeded noise with a tilt, scaled for the rate, none at none.
  - `places()`: the common choices Channel, Group, Sum and what each switches.
- **Test scenarios:** iron's third harmonic doubles for each octave down at one level and hysteresis has the right sign; a stage at none is the identity to -120 dB; recovery times; strips repeat and differ within R17; aliasing under -70 dB at 5 kHz and 0 dBFS; bleed by frequency; cost of each part.
- **Dependencies:** none.

**What the six mixers have in common.** Each is an effect with `place`, `strip`, `gain` into the desk with the fader stage giving it back, its own equaliser, `amount` (0 is no desk: clean and flat, whatever else is set for bending; the equaliser is apart from it), `width` where the design has it, `hiss`, `output`. Reference level: -18 dBFS is where each desk is at home, and there is 18 to 24 dB above it. Sixteen presets each, for channels, groups and sums. Every one is flat within 0.5 dB from 40 Hz to 15 kHz at its home level with the equaliser at rest, unless its unit says what it does to tone. Their defaults are 2 dB or more of print distance apart on a mix that is 10 dB over home, and each pair is told apart by a figure named in its harness. Test scenarios common to all: harmonics by frequency and level against the unit; the place's differences; the strip's differences; a sum of eight strips against eight plain ones; a transient's peak and its first 5 ms; equaliser figures; cost under 3 % at each place, since a mix has many.

### U16. Iron Desk (`iron-desk`)

- **Goal:** the thick one: transistors in class A between two pieces of iron, with an equaliser of coils.
- **Plate:** #6e8c96.
- **What it must do:** lows bloom and hold their note as level rises; the middle comes forward when pushed; transients are rounded a little and never hard; the equaliser can be turned far and stays musical.
- **Approach:** steel input `Iron`, a two-transistor class-A `Stage` with even harmonics first and odd ones as it nears its rail, coil and capacitor equaliser: high shelf at 12 kHz of 16 dB, middle bell at 360 Hz, 700 Hz, 1.6, 3.2, 4.8 or 7.2 kHz of 18 dB with the width that a coil gives (broader low, narrower high), low shelf at 35, 60, 110 or 220 Hz of 16 dB with the dip above it, low cut 18 dB an octave at 50, 80, 160 or 300 Hz; the coil itself bends at high boost; output `Iron` driven harder at the sum.
- **Knobs:** place, strip, gain, amount, lowCut, low, lowAt, middle, middleAt, high, iron, hiss, output.
- **Dependencies:** U15.

### U17. Valve Desk (`valve-desk`)

- **Goal:** the soft one: a mixer of the time when every stage glowed, wide and round, that leans back when it is loud.
- **Plate:** #c8b478.
- **What it must do:** peaks are taken down softly and come back slowly, so it levels as it warms; second harmonic that grows smoothly with level; an equaliser on which lows can be boosted and cut at once for a tight weight; highs that open without edge.
- **Approach:** triode `Stage`s with bias that shifts under level (recovery near 100 ms) and grid conduction at the top, cathode follower, light output `Iron` of nickel; passive equaliser with separate boost and cut at 30, 60 or 100 Hz and an air boost at 8, 12 or 16 kHz with its own width, make-up by a valve; supply that sags at the sum so the whole mix breathes by up to 1.5 dB.
- **Knobs:** place, strip, gain, amount, lowBoost, lowCut, lowAt, air, airAt, soften, sag, hiss, output.
- **Dependencies:** U15.

### U18. Punch Desk (`punch-desk`)

- **Goal:** the quick one: small hot amplifiers and hard-hitting output iron, for drums and guitars that jump out.
- **Plate:** #fa0050.
- **What it must do:** strokes keep or gain their front while the body thickens; third harmonic more than second; an equaliser that is gentle for small moves and grips for large ones; tight lows.
- **Approach:** discrete operational amplifier as a `Stage` with fast slew, a late and firm knee and short overload; output `Iron` with a step-up that saturates in the middle lows and an overshoot damped at 5 to 10 kHz; three bands with steps: low 50 to 400 Hz, middle 400 Hz to 5 kHz, high 5 to 20 kHz, 12 dB each, width shrinking as gain grows, boost and cut mirrored, outer bands bell or shelf; sum with the same amplifier hit harder.
- **Knobs:** place, strip, gain, amount, low, lowAt, middle, middleAt, high, highAt, shelves, snap, hiss, output.
- **Dependencies:** U15.

### U19. Glue Desk (`glue-desk`)

- **Goal:** the big one: long clean channels with an equaliser for surgery, and a bus compressor that makes one record of a mix.
- **Plate:** #3c5a46.
- **What it must do:** clean and forward until pushed, then hard and a little bright; as a sum its compressor holds a mix together by 1 to 4 dB with slow fronts let through; channel compression that grabs; an equaliser that reaches everything.
- **Approach:** integrated amplifier `Stage`s with abrupt knee and slight slew, voltage-controlled fader with a trace of second harmonic that depends on gain; four bands: shelves at each end that may be bells, two swept bells with width, 15 dB; at Channel a compressor with a fast front and a release that depends on programme; at Group and Sum the bus compressor: peak-fed feedback-then-forward detector, ratios 2, 4, 10, attack 0.1 to 30 ms, release 0.1 to 1.2 s or by itself with two time constants, stereo linked by the louder. Meter: reduction.
- **Knobs:** place, strip, gain, amount, low, lowMid, lowMidAt, highMid, highMidAt, high, threshold, ratio, attack, release, makeup, hiss, output.
- **Dependencies:** U15.

### U20. Cassette Desk (`cassette-desk`)

- **Goal:** the small one on the bedroom floor: four tracks on a cassette with a mixer built around it.
- **Plate:** #a0a0ff.
- **What it must do:** cheap inputs that crunch in a way people look for; a narrow, warm band with a bump in the lows; pitch that is never still; noise reduction that breathes and dulls when it is wrong; tracks that leak into each other; bouncing down again and again wears it out.
- **Approach:** input `Stage` of a low-voltage operational amplifier with hard asymmetrical clipping and high gain; two-band equaliser (100 Hz and 10 kHz, 10 dB) as shelves; a compander at 2 : 1 round the tape with its own mistracking (level error, slow attack that lets strokes through, noise that rises behind them); cassette tape at two speeds: saturation that eats highs first, head bump, gap loss, wow, flutter and scrape, dropouts by age, leak of the neighbour track; `bounces` from none to four repeats the tape's losses and noise by their law and not by running it four times when the budget says so. At the sum the tape is off by default and the stereo output stage remains.
- **Knobs:** place, strip, gain, amount, low, high, speed, breathing, wow, wear, bounces, leak, hiss, output.
- **Dependencies:** U15.

### U21. Club Mixer (`club-mixer`)

- **Goal:** the one to play: a mixer with rotary faders and three big isolators, for hands on a whole track.
- **Plate:** #aaff00.
- **What it must do:** lows, middle and highs each turned from gone to 9 dB up, adding up to exactly what went in when they stand in the middle; a filter to sweep; a boost of the whole that stays smooth when all is loud; every move free of zipper and click at the speed of a hand.
- **Approach:** three-way split of 24 dB an octave whose sum is flat in level (`kit/band.h`) at two movable corners (default 300 Hz and 4 kHz), gains with the law of a rotary; master `Stage` of transistors with soft odd bending and a light `Iron`; a two-pole sweep filter with one knob, low-pass to the left and high-pass to the right with gentle resonance; a kill choice for each band by automation of the same gains; at Sum a booth-like limiter that is slow and shallow.
- **Knobs:** place, strip, gain, amount, lows, middle, highs, lowCorner, highCorner, sweep, sweepPeak, push, hiss, output.
- **Dependencies:** U15.

### U22. A whole mix on one desk

- **Goal:** a mix is laid on a desk, or lifted off, in one step (R18, KTD9).
- **Files:** `src/score/desk.ts` with its tests in `src/score/__tests__/desk.test.ts`; `src/headless/piece/` where a piece's `mix` is read, checked and compiled, and its change (`change-mix.ts`), with tests beside the present ones; the sheet's schema and guide page; `skills/make-music/references/` where mixing is told; `docs/mixing` or the page that tells of a piece's mix; `node scripts/gen-guide.mjs`.
- **Approach:** `deskOperations(score, { desk, amount?, params? })` returns the operations: on every track the desk last in its inserts with place Channel and strip numbers in order of the tracks, on every group place Group, first on the master place Sum; replaces a desk that stands there; `null` takes it off. A device put there carries an id that says so, so that a person's own desk elsewhere is left alone. In a piece: `mix: { desk: 'iron-desk' }` or an object with amount and settings, expanded to the parts' and the whole's effects before anything is compiled, so everything after (levels, reports, latency) sees plain effects. The seven desks' ids are one list, taken from the category or named once.
- **Test scenarios:** laid, changed for another and lifted gives the score from before; tracks added later get a strip when it is laid again; numbers over 32 begin again; amount none within 0.1 dB of the mix without; a piece with a desk renders, reports and can be changed; an unknown desk is refused with the names there are; tool descriptions stay within their limits.
- **Dependencies:** U12, U16 to U21.

### U14. The join

- **Goal:** the eighteen in one checkout, in every list, and in the docs.
- **Files:** `src/react/components/plate-palettes.ts`, `device-skins.tsx`, `displays/index.ts`, `src/dsp/factory/presets/index.ts`, `src/dsp/factory/chains/index.ts`, `src/dsp/factory/packs/__tests__/support.ts`, `src/react/__tests__/control-math.test.ts`, `src/dsp/__tests__/shipped-presets.json`, `src/headless/catalogue/families.ts`, `src/headless/piece/roles.ts`, `src/headless/piece/fading.ts`, `src/headless/piece/voices.ts` and `src/headless/__tests__/piece-ringing.test.ts` (KTD5), `src/headless/piece/whose-hand.ts`, `src/headless/catalogue/facts.gen.ts`, `docs/devices.md`, `docs/factory.md`, `skills/make-music/references/orchestra.md`, `.changeset/a-working-studio.md`, generated lists.
- **Approach:** copy each device's own files from its branch, enter it with the script that the November instruments used (kept outside the repository, `/mnt/project-files/ambient-live/instruments-25/tools/enter.mjs <checkout> <id>`; it reads the `tmp/entries/<id>.json` that the third worker of a device leaves, and fills palettes, skins, the display and preset indexes, the packs' support list and the counted knobs). The headless lists, the chains' index and the docs are written by hand, once. Then a cross-check of all eighteen side by side: levels at defaults, distance from their nearest existing device (KTD4), and three short pieces that use them together, one of them on each of the seven desks in turn with a table of what each did to it.
- **Test scenarios:** `pnpm check` whole; `node scripts/same-sound.mjs` for a sample of existing devices; the guide regenerated.
- **Verification:** exit code 0 of `pnpm check` with `main` brought in.
- **Dependencies:** all others.

---

### U23. Ambient Town

- **Goal:** R19, in the repository `kieranklaassen/ambient-live`, on its branch `claude/project-thread-05da0d`.
- **Files (there):** `package.json` and `package-lock.json` (the pin, to the merge commit of this work), the lists by family that its tests hold (`app/frontend/audio/families.test.ts` and what it reads), the mixer's page under `app/frontend/pages/live/`, `app/frontend/agent/tools/`, `agent/coverage.ts`, `agent/station-routes.ts`, `docs/agent-native.md` (generated part), `app/frontend/pages/welcome/copy.ts` where a count moved, a doc page for desks, tests in `app/frontend/test/`.
- **Approach:** the desk control in the mixer calls `deskOperations` through the app's own write path and undo; a menu of the seven desks and none, and an amount; strips say on which desk they stand. A tool of the same power, reached through `use_tool`. What a piece saved with a new device does on an older build is what that build does with any device it does not know: keeps it.
- **Test scenarios:** a piece with a desk is saved, opened and exported; taking it off gives the piece from before; a new track on a desk gets its strip; undo takes one step; every new control has its information entry; the agent's tool and the control do the same.
- **Verification:** that repository's checks: `npm run check`, `npm test`, `bin/rails test`, `bin/rubocop`, `npm run standalone`, `npm run desktop:test` as far as it runs here, and a look at the built page in a browser.
- **Dependencies:** U14 merged.

## Verification Contract

- V1. Each device: `CXX=g++ bash scripts/dev-device.sh <id>` passes, the committed `.wasm` is what the pinned compiler makes.
- V2. Each instrument: `src/dsp/__tests__/instrument-presets.test.ts` for its id; each effect: `effect-presets*.test.ts` for its id; `param-descriptions.test.ts`; the bank's report for its presets; the display's tests.
- V3. Each device was measured by somebody who did not build it, and `cpp/devices/<id>/WEAK.md` says what stays weak.
- V4. `src/__tests__/own-words.test.ts` passes, with the names of this studio's real counterparts added to `site/scripts/wording-names.txt` where they are missing.
- V5. `pnpm check` exits 0 on the branch with `main` in it.
- V6. A picture of each plate is looked at.

## Definition of Done

- All twenty-three units are done, V1 to V6 hold, and the branches are merged into the `main` of both repositories and pushed.
- A short rendered example of each instrument and each effect exists as a file for the owner to hear, with the plain statement that nobody has heard it.
- Leftover worktrees, measuring programs and temporary files are gone from the repository.
