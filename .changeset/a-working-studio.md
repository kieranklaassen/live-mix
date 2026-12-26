---
'@kieranklaassen/live-mix': minor
---

Eighteen devices: nine instruments, two effects and seven mixing desks. Each is a spec device on `cpp/kit` with a native test that measures what it claims, presets of its own, a description of every control, and a plate of its own colour with a display that draws the device's own law. Every instrument has twenty presets or more in the bank, every effect a set of chains.

Instruments. Every note of them can have a finger of its own that bends, presses and slides:

- `ensemble-poly` (Ensemble Poly): six warm voices, an arpeggio that goes on by itself, and one row of buckets behind them that makes a string section of a few keys.
- `three-waves` (Three Waves): one voice of three oscillators, a mixer that can be pushed, and a round filter that gives up its bass for its singing.
- `step-line` (Step Line): one oscillator, a sub and a row of sixteen steps.
- `fingertip` (Fingertip): fingers on a surface over breath, string, throat, glass or skin.
- `solo-cello` (Solo Cello): four strings under a bow that grips and slips, a hand that slides and rolls, and a wooden body that rings along. No two joins between notes are alike.
- `two-gates` (Two Gates): two oscillators that bend each other, struck through gates of light.
- `ribbon` (Ribbon): one singing voice under one finger, with the loudness in the other hand.
- `glow-organ` (Glow Organ): a home organ of twelve oscillators whose keys share one amplifier.
- `struck-filters` (Struck Filters): drums made of filters on the edge of singing, hit by a pulse.

Effects:

- `channel-strip` (Channel Strip): filters that sing, an equaliser, a compressor and a drive, blended on three faders.
- `two-echoes` (Two Echoes): an old tape machine on one side and a clear new one on the other.
- `broadcast-desk`, `iron-desk`, `valve-desk`, `punch-desk`, `glue-desk`, `cassette-desk` and `club-mixer`: seven mixing desks. Each is a channel, a group or the sum of its desk (`place`), and its drive gives way slowly first, in the lows more than on top.

A whole mix can stand on one desk. `deskOperations` puts a strip of a desk on every channel, group and return of a score and its sum on the master, changes it for another, turns it up or takes it off, as one batch; `deskOf` reads which desk a score is on. A headless piece asks for it with `mix.desk`.

Nobody has listened to any of it yet but for a few early clips: `docs/devices.md` says for each device what measurement found weak.
