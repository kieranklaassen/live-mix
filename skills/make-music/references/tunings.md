# Tunings

A piece, or one instrument of it, in another tuning than the twelve even steps of a piano.

`"tuning"` stands on the piece, on a part, or on both: that of a part goes first. Notes are written as ever, and only what sounds is moved.

```json piece
{
  "title": "Low lamp",
  "tempo": 60,
  "key": "D major",
  "tuning": "Just",
  "parts": {
    "reeds": { "sound": "organ", "role": "drone", "send": "room" },
    "pipe": { "sound": "clarinet", "role": "lead", "tuning": "Rast", "send": "room" }
  },
  "spaces": {
    "room": { "device": "expanse", "params": { "size": 0.3, "decay": 2, "lowCut": 280 } }
  },
  "sections": {
    "A": {
      "bars": 4,
      "play": {
        "reeds": { "hold": ["D3", "A3"] },
        "pipe": "D4:1.5 E4:.5 F#4:2 | G4:1.5 F#4:.5 E4:2 | A4:1 G4 F#4:2 | E4:1 D4:3"
      }
    }
  },
  "mix": { "loudness": -24 }
}
```

- It stands on the root of the `key`, which sounds as it always does, or on that of a section with a `key` of its own. Without one it stands on C, and the answer says so.
- `By ear` needs `chords` on its sections: each note is pure over the root of the chord it begins in, and keeps that pitch while it is held.
- Most can be heard where notes are long, plain and few: an organ, a pad, bowls, a low drone. A chorus, a vibrato or a detuned synth hides them.
- Drums and loops keep their pitch, so a loop with chords in it rubs against a part that is tuned far from it.
- `felt-piano` and `thesis` have whole keys alone. For a piano that is to be tuned take one of the library, or `tine-piano`. In `tines-over-felt` the tines alone are tuned.
- One bell or one drone in a tuning of its own, over a band that has none, is often enough. `"tuning": "Equal"` keeps a part out of that of the piece.

## Which one

For chords:

- `By ear`: slow chords that change. `Just`: one chord, over a drone, that stands still.
- `Meantone`, `Sixth comma`: sweet thirds in keys near the root. `Third comma`: soft minor chords. `Old organ`: every key can be played, and each has a colour.
- `Overtones`: bright chords that melt into one tone over a drone. `Undertones`: the same turned upside down, dark.
- `Blue`: riffs, and seventh chords that stand still.

For lines, patterns and long tones:

- `Pythagorean`: open fifths and single lines, with bright thirds.
- `Long piano`: patterns that turn slowly over a low root.
- `Sevens`: clusters and long tones. Its keys are not in order of pitch: the one five half steps over the root sounds under the one that is four over it, and the tenth under the ninth.
- `Neutral`: a slow melody, neither bright nor dark.
- `Five equal`, `Seven equal`: even steps for bells, bars and patterns.

Sets that are laid on some of the keys. Write for those alone, counted in half steps over the root. Any other key takes the tone nearest to it, so two can sound the same:

- `Slendro`, and `Five equal`: 0 2 4 7 9. `Pelog`: 0 2 3 5 7 8 10. `Seven equal`: 0 2 4 5 7 9 11. The two of the gamelan are for gongs, bars and bells.
- `Sikah`: 0 2 3 5 7 8 10. `Shur`: the same and 6.

Over a drone, for a melody. Their own notes are on these keys, and the others are those of a piano:

- `Rast`: 0 2 4 5 7 9 11. `Bayati`: 0 2 3 5 7 8 10. `Hijaz`: 0 1 4 5 7 8 10. `Saba`: 0 2 3 4 7 8 10.

The sets of gamelan, maqam and dastgah are one of many each: every gamelan has its own, and players differ. Say so where the person knows that music, and ask what they play.
