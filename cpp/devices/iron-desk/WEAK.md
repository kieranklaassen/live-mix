# What is weak in the Iron Desk

Listen first to a whole mix through `Sum` with `Gain` at 0, 8 and 16: the lows are to swell behind the kick, the top is to turn soft, and nothing is to have an edge.

- Nobody has heard this version. All that is known of it is measured.
- At home it is mild: a mix through a channel loses less than a decibel at 8 kHz.
- A channel that is pushed brings the middle forward and gives a decibel less from 60 to 250 Hz. If it sounds thin, raise `kBloom` in `transformers.h`.
- The slow hand comes in 9 ms and goes in 0.21 s. At `Gain` 8 a loud kick moves what plays beside it in a channel by some 3 dB. If it breathes, lower `kHolds`.
- Drums pushed into a channel stand out by up to a decibel more. A group and the sum round them.
- A 60 Hz note at full scale has a fifth harmonic at -56 dB in the sum: the core, not the pair.
