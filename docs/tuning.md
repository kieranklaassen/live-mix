# Tunings

A piece can be played in a tuning other than the even twelve steps, and so can one instrument
of it alone. A tuning says how far each of the twelve keys sounds above the root. The root
itself stays where it is in every one of them, so a drone on it is the same in all, and a piece
never drifts.

Notes stay the keys that they are. A document, a MIDI file and all that is said of the
harmony have whole keys, and only what sounds is moved.

- [The tunings](#the-tunings)
- [In a piece that is written](#in-a-piece-that-is-written)
- [In an app](#in-an-app)
- [What was checked, and what was not](#what-was-checked-and-what-was-not)

## In a piece that is written

`"tuning": "Just"` on a [piece](./pieces.md#tunings) puts all of it in that tuning, and on a part
that part alone. A tuning goes by its name in the tables below or by its id, however it is
spelled in capitals.

## In an app

```ts
import {
  KEY_TUNING_GROUPS,
  KEY_TUNING_LABELS,
  tuneKey,
  tuningOf,
} from '@kieranklaassen/live-mix/dsp'

const piece = { tuning: 'equal', root: 2 } as const // on D
const patch = { ...preset, tuning: 'neutral' } as const

const its = tuningOf(patch, piece) // { tuning: 'neutral', root: 2 }
const key = its ? tuneKey(66, its) : 66 // 65.47, half way between F and F sharp
```

| Name                    | What it is                                                                                              |
| ----------------------- | ------------------------------------------------------------------------------------------------------- |
| `KEY_TUNINGS`           | The ids, in the order of a menu                                                                         |
| `KEY_TUNING_LABELS`     | What a menu calls each of them, in twelve characters at most                                            |
| `KEY_TUNING_GROUPS`     | All of them in groups, each in one                                                                      |
| `KEY_TUNING_NOTES`      | What each is and suits, and where its twelve keys lie                                                   |
| `KEY_TUNING_SCALES`     | The scale that one of fewer than twelve tones is laid on, where a host has one of that name             |
| `KEY_TUNING_KEYS`       | The keys above the root that such a one is laid on                                                      |
| `tuningOf`              | The tuning a patch is played in: its own, or that of the piece. Nothing where its keys sound as written |
| `tuneKey`               | The key a key sounds at, with a fraction                                                                |
| `WHOLE_KEY_INSTRUMENTS` | The stock instruments that play whole keys alone                                                        |

`renderPatch`, `renderFactorySound` and `renderGeneratedSound` take the tuning of the piece as
`keyTuning`, and ask `tuningOf` themselves. An app that gives an instrument its notes asks it for
every key it plays, and gives `noteFrequency` what `tuneKey` answers.

- `Patch.tuning` is the tuning of a patch alone. It goes over that of the piece, on the root of
  the piece. `'equal'` keeps a patch equal in a piece that is tuned, and a patch without one is
  played in the piece's. So a piece that is itself in Equal still says its root.
- With By ear the piece also says the root of the chord that sounds, as `chordRoot`. A note takes
  the one that stands when it begins, and keeps its pitch for as long as it is held.
- A kit is never tuned: its keys pick drums.
- `felt-piano` and `thesis` play whole keys alone. In a tuning each of their notes goes to the
  key that is nearest to its pitch, which mostly is the one that is written. In `tines-over-felt`
  only the tines are tuned.
- A tuning of fewer than twelve tones is laid on some of the keys. Any other key takes the tone
  nearest to it. So two keys side by side can sound the same.
- In a [score](./score.md) the tuning of a patch stands on its instrument, and in the bank of a
  [game](./game-audio.md) on the patch, where the root is C.

## The tunings

The twelve keys are the root and the eleven above it. The figures say how far each sounds above
the root: as a ratio, or in cents (`c`), of which a half step of a piano has a hundred. Those of
By ear are above the root of the chord.

<!-- tunings: start -->

### Everyday

| Name   | Id       | What it is, and what it suits                                                                                                                          | Its twelve keys                                                                    |
| ------ | -------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------- |
| Equal  | `equal`  | Twelve even steps, so every key and every chord is as good as any other. For pieces that go through many keys.                                         | 0 c, 100 c, 200 c, 300 c, 400 c, 500 c, 600 c, 700 c, 800 c, 900 c, 1000 c, 1100 c |
| By ear | `by-ear` | Every note is pure above the root of the chord that sounds, as singers tune, and the root of the piece stays where it is. For slow chords that change. | 1/1, 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2, 8/5, 5/3, 9/5, 15/8                    |

### Pure

| Name        | Id            | What it is, and what it suits                                                                                                                                                                                                    | Its twelve keys                                                                        |
| ----------- | ------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Just        | `just`        | Pure fifths and pure thirds above the root, so the chord on it stands still. For drones and pieces that stay at home.                                                                                                            | 1/1, 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2, 8/5, 5/3, 9/5, 15/8                        |
| Pythagorean | `pythagorean` | Made of pure fifths alone, with major thirds that are wide and bright (81/64). For open fifths and single lines.                                                                                                                 | 1/1, 256/243, 9/8, 32/27, 81/64, 4/3, 729/512, 3/2, 128/81, 27/16, 16/9, 243/128       |
| Long piano  | `long-piano`  | Pure thirds and fifths, with a flat seventh two pure fourths up (16/9). For a piano that rings long, and patterns that turn slowly over a low root.                                                                              | 1/1, 16/15, 9/8, 6/5, 5/4, 4/3, 64/45, 3/2, 8/5, 5/3, 16/9, 15/8                       |
| Blue        | `blue`        | A flat third, a flat fifth and a flat seventh from the seventh overtone (7/6, 7/5, 7/4), beside a pure major third. For riffs, and for seventh chords that stand still.                                                          | 1/1, 16/15, 9/8, 7/6, 5/4, 4/3, 7/5, 3/2, 14/9, 5/3, 7/4, 15/8                         |
| Sevens      | `sevens`      | Made of threes and sevens alone, so it has no pure major third (5/4). It is not in order of pitch: a run up the keys turns back twice, at the fifth key above the root and at the tenth. For long tones and clusters on a piano. | 1/1, 567/512, 9/8, 147/128, 21/16, 1323/1024, 189/128, 3/2, 49/32, 7/4, 441/256, 63/32 |
| Neutral     | `neutral`     | A third, a sixth and a seventh between major and minor (11/9, 18/11, 11/6). For slow melodies that are to be neither bright nor dark.                                                                                            | 1/1, 12/11, 9/8, 7/6, 11/9, 4/3, 11/8, 3/2, 11/7, 18/11, 7/4, 11/6                     |
| Overtones   | `overtones`   | Each key is an overtone of one low root, from the 16th to the 30th. For bright chords that melt into one tone over a drone.                                                                                                      | 1/1, 17/16, 9/8, 19/16, 5/4, 21/16, 11/8, 3/2, 13/8, 27/16, 7/4, 15/8                  |
| Undertones  | `undertones`  | The overtones turned upside down: each key is a whole part of one high tone. Dark, with a pure fourth and a fifth that is 27 c wide. For low pads and bells.                                                                     | 1/1, 16/15, 8/7, 32/27, 16/13, 4/3, 32/23, 32/21, 8/5, 32/19, 16/9, 32/17              |

### Old keyboards

| Name        | Id            | What it is, and what it suits                                                                                                                                                                   | Its twelve keys                                                                   |
| ----------- | ------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Meantone    | `meantone`    | Pure major thirds, for fifths that are 5 c narrow. For chords in keys near the root.                                                                                                            | 0 c, 76 c, 193 c, 310 c, 386 c, 503 c, 580 c, 697 c, 773 c, 890 c, 1007 c, 1083 c |
| Old organ   | `well`        | Four of its fifths are 6 c narrow and the others pure, so all keys can be played and each has a colour: calm near the root, sharp far from it. For organs, plucked keys and pieces that wander. | 0 c, 90 c, 192 c, 294 c, 390 c, 498 c, 588 c, 696 c, 792 c, 888 c, 996 c, 1092 c  |
| Sixth comma | `sixth-comma` | Fifths that are 4 c narrow and major thirds that are 7 c wide: about half way from Meantone to Equal. For chords in keys near the root.                                                         | 0 c, 89 c, 197 c, 305 c, 393 c, 502 c, 590 c, 698 c, 787 c, 895 c, 1003 c, 1092 c |
| Third comma | `third-comma` | Pure minor thirds and pure major sixths, for fifths that are 7 c narrow. For soft minor chords near the root.                                                                                   | 0 c, 64 c, 190 c, 316 c, 379 c, 505 c, 569 c, 695 c, 758 c, 884 c, 1010 c, 1074 c |

### Even steps

| Name        | Id            | What it is, and what it suits                                                                                                         | Its twelve keys                                                                    |
| ----------- | ------------- | ------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Five equal  | `five-equal`  | Five even steps of 240 c, on the keys of a major pentatonic, so no note leans towards another. For bells, bars and patterns.          | 0 c, 0 c, 240 c, 240 c, 480 c, 480 c, 480 c, 720 c, 720 c, 960 c, 960 c, 1200 c    |
| Seven equal | `seven-equal` | Seven even steps of 171 c, on the keys of a major scale, with thirds between major and minor. For bars, plucked strings and patterns. | 0 c, 171 c, 171 c, 343 c, 343 c, 514 c, 514 c, 686 c, 857 c, 857 c, 1029 c, 1029 c |

### Gamelan

| Name    | Id        | What it is, and what it suits                                                                                                                         | Its twelve keys                                                                   |
| ------- | --------- | ----------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Slendro | `slendro` | Five nearly even steps of a gamelan, on the keys of a major pentatonic. One representative set: every gamelan has its own. For gongs, bars and bells. | 0 c, 0 c, 231 c, 231 c, 474 c, 474 c, 717 c, 717 c, 717 c, 955 c, 955 c, 1200 c   |
| Pelog   | `pelog`   | Seven uneven steps of a gamelan, on the keys of a minor scale in order. One representative set: every gamelan has its own. For gongs, bars and bells. | 0 c, 120 c, 120 c, 258 c, 539 c, 539 c, 539 c, 675 c, 785 c, 943 c, 943 c, 1200 c |

### Maqam and dastgah

| Name   | Id       | What it is, and what it suits                                                                                                                                                                               | Its twelve keys                                                                    |
| ------ | -------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Rast   | `rast`   | A third and a seventh that lie a quarter tone low, on a major scale. One representative set: players differ. For a melody over a drone.                                                                     | 0 c, 100 c, 200 c, 300 c, 350 c, 500 c, 600 c, 700 c, 800 c, 900 c, 1000 c, 1050 c |
| Bayati | `bayati` | A second that lies a quarter tone low, on a minor scale. One representative set: players differ. For a melody over a drone.                                                                                 | 0 c, 100 c, 150 c, 300 c, 400 c, 500 c, 600 c, 700 c, 800 c, 900 c, 1000 c, 1100 c |
| Hijaz  | `hijaz`  | A narrow step, a wide one and a narrow one under a pure fourth, on the keys 0 1 4 5 7 8 10 above the root. One representative set: players differ. For a melody over a drone.                               | 0 c, 113 c, 200 c, 300 c, 385 c, 498 c, 600 c, 702 c, 792 c, 900 c, 996 c, 1100 c  |
| Saba   | `saba`   | A low second and a fourth so low that it is nearly a major third, on the keys 0 2 3 4 7 8 10 above the root. One representative set: players differ. For a slow melody over a drone.                        | 0 c, 80 c, 160 c, 300 c, 395 c, 500 c, 600 c, 700 c, 800 c, 900 c, 1000 c, 1100 c  |
| Sikah  | `sikah`  | A second, a third, a fourth, a sixth and a seventh that lie between the keys of a piano, on the keys of a minor scale. One representative set: players differ. For a melody over a drone.                   | 0 c, 150 c, 150 c, 350 c, 350 c, 550 c, 550 c, 700 c, 850 c, 850 c, 1050 c, 1050 c |
| Shur   | `shur`   | A low second and a third a little under the minor one, as singers were measured, on the keys of a minor scale with a raised fourth beside it. One representative set: players differ. For free, slow lines. | 0 c, 137 c, 137 c, 285 c, 490 c, 490 c, 626 c, 700 c, 775 c, 980 c, 980 c, 1200 c  |

<!-- tunings: end -->

## What was checked, and what was not

`src/core/music/__tests__/tuning-table.test.ts` holds each key of the tunings on this page to
the ratios and steps they are made of, in every root, and what is said of them to those.
`tuning-page.test.ts` beside it holds the tables above to the code. A held organ was rendered in
seven of the tunings, and each tone lay within a cent of its ratio. The triad on the root was
rendered in Just and in Equal: the overtone that its first and third share rises and falls by 1
in a hundred in Just, and by 38 in Equal.

The sets of the gamelan and those of maqam and dastgah are one representative set each. Every
gamelan has its own, and players differ. Nobody has listened to the tunings here: what is said
of what each suits follows from its figures.
