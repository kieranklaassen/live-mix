---
'@kieranklaassen/live-mix': minor
---

There are fifteen more tunings in `KEY_TUNINGS`, `KEY_TUNING_GROUPS` puts all of them in groups for a menu, and `KEY_TUNING_NOTES` says of each what it is, what it suits and where its twelve keys lie. A patch can have a tuning of its own (`Patch.tuning`) whatever its piece is in, and a headless piece takes `tuning`, as does each of its parts. The pitches of the nine tunings before are the same.

An app that plays the keys of a patch itself asks `tuningOf(patch, { tuning, root, chordRoot })` for the tuning they are in and gives each key and the answer to `tuneKey`. A piece in Equal says its root there as well, since a patch with a tuning of its own stands on it. `renderPatch`, `renderFactorySound` and `renderGeneratedSound` do so by themselves, and `keyTunings` of `renderPatch` is for a phrase whose key or whose chord changes.

The tuning goes with a patch wherever it is kept: `capturePatch`, `validatePatch`, `patchInstrumentOps` and the patches of a game's bank. In a score it stands on the instrument as `ScoreDevice.tuning`, an optional field.
