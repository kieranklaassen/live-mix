// Chains in which the club mixer is the main voice: parts of the sound thrown
// out, a sweep that stands and sings, and lows that swell as it is leaned on.

import { type FactoryChain } from '../types'

export const CLUB_MIXER_CHAINS: readonly FactoryChain[] = [
  {
    id: 'club-mixer-late-floor',
    name: 'Floor at four',
    category: 'master',
    description:
      'The whole mix on a warm sum whose lows swell, the rest turned down for tired ears, under a true-peak ceiling; Gain leans on it.',
    effects: [
      {
        deviceId: 'club-mixer',
        preset: 'Warm floor',
        params: { gain: 11, lows: 0.6, middle: -0.35, highs: -0.6, hold: 0.7, output: 1 },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
  {
    id: 'club-mixer-bass-waits',
    name: 'The bass waits outside',
    category: 'echo',
    description:
      'The lows are thrown out and what is left leaves a dark trail of echoes, for the bars before a drop; bring Lows back on the beat.',
    effects: [
      { deviceId: 'club-mixer', preset: 'The bass drops out', params: { sweep: 0.2, output: 2 } },
      { deviceId: 'tape-echo', preset: 'Long dark trail', params: { mix: 0.28 } },
    ],
  },
  {
    id: 'club-mixer-through-the-wall',
    name: 'Party through the wall',
    category: 'space',
    description:
      'The curtain is drawn nearly shut and a room stands behind it, so a mix is heard from the stairs; open Sweep to walk in.',
    effects: [
      { deviceId: 'club-mixer', preset: 'Next room', params: { sweep: -0.58, output: -1 } },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.24 } },
    ],
  },
  {
    id: 'club-mixer-diver',
    name: 'Diver under the floor',
    category: 'motion',
    description:
      'The sweep sings low down, along with the notes it passes, and a slow deep chorus moves the water; Sweep peak sets how it sings.',
    effects: [
      { deviceId: 'club-mixer', preset: 'Under water', params: { sweep: -0.72, output: -3 } },
      { deviceId: 'chorus', preset: 'Deep sea', params: { mix: 0.35 } },
    ],
  },
  {
    id: 'club-mixer-hot-keys',
    name: 'Keys on a hot channel',
    category: 'texture',
    description:
      'Keys driven deep into one channel, thick in the middle and round on top, then doubled loosely to the sides; Gain sets the heat.',
    effects: [
      { deviceId: 'club-mixer', preset: 'Keys run warm', params: { middle: 0.15, output: 2 } },
      { deviceId: 'chorus', preset: 'Loose double', params: { mix: 0.25 } },
    ],
  },
  {
    id: 'club-mixer-booth-tape',
    name: 'Night taped at the booth',
    category: 'tape',
    description:
      'A hot old booth with its middle up front, recorded on a slow machine that rounds what is left of the top; Middle sets how near it is.',
    effects: [
      {
        deviceId: 'club-mixer',
        preset: 'Old booth',
        params: { hiss: 0, lows: -0.4, middle: 0.75, highs: -0.3, output: 2.5 },
      },
      { deviceId: 'tape', preset: 'Warm thump', params: { hiss: 0 } },
    ],
  },
]
