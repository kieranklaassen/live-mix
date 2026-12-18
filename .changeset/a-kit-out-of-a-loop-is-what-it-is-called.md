---
'@kieranklaassen/live-mix': patch
---

The kit that `make_instrument` hands over out of a drum loop holds what it is called. Each stroke of
the loop is asked by itself what it is, once it is cut out: how much of it lies where a kick is, where
the skin of a snare is and where a hat is, and how much of that was not there right before it. What a
stroke is told as beside the others is no longer enough. That leaves out most of what was called wrong:
a kick that is told as a snare, the end of a kick that is told as a hat, a kick with a hat as loud over
it, and a low note of a bass. Out of 70 loops that were computed for it, and that nobody had looked at
before, 130 of 134 strokes are the drum by itself that they are called, where it was 121 of 176. A hat
is left out more often than it was: 36 of those loops give one that is right, where 46 did.

Where no stroke of a drum is surely that drum by itself, the kit does not have it and the answer says
so, as in `has no snare`. A tom is never in it, since a hand drum and a snare with its wires off cannot
be told from one surely. How often each drum is struck is no longer told. A kick and a snare are named
where they are heard in the loop, and any other drum only where a stroke of it is in the kit.

`find_sounds` says in one line which folders an older version has read, and so does `make_music` where
a part plays a sound out of one. Each folder is told of once for as long as the program runs. Until
now only `sound_folders` told it.
