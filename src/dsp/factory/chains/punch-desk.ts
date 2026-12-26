// Chains in which the punch desk is the main voice: its supply gives way
// slowly, so a front stands and what follows it is held.

import { type FactoryChain } from '../types'

export const PUNCH_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'punch-desk-drum-room',
    name: 'Drums in one fist',
    category: 'texture',
    description:
      'A group of drums held as one, its strokes standing clear, with a short dark spring under it; Snap sets how far they stand.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Drums as one', params: { output: 2 } },
      { deviceId: 'spring-reverb', preset: 'Hint of spring', params: { mix: 0.12 } },
    ],
  },
  {
    id: 'punch-desk-snare-slap',
    name: 'Crack and one echo',
    category: 'echo',
    description:
      'The stick is brought out on a channel of the desk and comes back once, dull and quiet; Middle sets how hard it cracks.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Snare crack', params: { output: -2 } },
      { deviceId: 'tape-echo', preset: 'Single slap', params: { mix: 0.18 } },
    ],
  },
  {
    id: 'punch-desk-guitar-front',
    name: 'Guitar steps forward',
    category: 'texture',
    description:
      'A guitar loses its boom, gains its nose and is doubled to the sides, so it stands before the rest; turn Gain to dig in.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Guitar in front' },
      { deviceId: 'chorus', preset: 'Loose double', params: { mix: 0.2 } },
    ],
  },
  {
    id: 'punch-desk-worn-loop',
    name: 'Loop off a hot desk',
    category: 'tape',
    description:
      'A group pushed until it grinds, then laid on a slow tape that rounds its top: for a loop that should sound found; try Gain.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Dirty drums', params: { gain: 15, output: 1 } },
      { deviceId: 'tape', preset: 'Warm thump', params: { hiss: 0 } },
    ],
  },
  {
    id: 'punch-desk-mix-on-its-feet',
    name: 'Mix on its feet',
    category: 'master',
    description:
      'The whole mix through the sum of the desk, a little hot, so that beats stand up in it, under a true-peak ceiling; Gain sets how hot.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Sum, a little hot' },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
  {
    id: 'punch-desk-low-end-hit',
    name: 'Iron under the mix',
    category: 'master',
    description:
      'The sum hits its output iron hard, which shortens and thickens the lows, and the bass is then drawn to the middle; try Iron.',
    effects: [
      { deviceId: 'punch-desk', preset: 'Sum, pushed', params: { output: -1 } },
      { deviceId: 'spread', preset: 'Firm bass' },
    ],
  },
]
