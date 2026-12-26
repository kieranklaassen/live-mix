// Chains in which the valve desk is the main voice: it leans back when a sound
// is loud, its lows least and its highs most, and comes back slowly.

import { type FactoryChain } from '../types'

export const VALVE_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'valve-desk-close-voice',
    name: 'Voice by a warm lamp',
    category: 'texture',
    description:
      'A voice levelled by valves, its boom taken out and its breath opened, with one coil of spring behind it; Soften sets how near it stays.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Round voice', params: { lowCut: 9, air: 6, output: 1 } },
      { deviceId: 'spring-reverb', preset: 'Hint of spring', params: { mix: 0.1 } },
    ],
  },
  {
    id: 'valve-desk-glowing-keys',
    name: 'Keys in amber',
    category: 'motion',
    description:
      'Keys through valves that glow at their brightest, the top closed, swaying slowly from side to side; turn Gain for more of the octave.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Glowing keys', params: { gain: 8, air: -6, output: -4 } },
      { deviceId: 'tremolo', preset: 'Slow pan', params: { depth: 0.45 } },
    ],
  },
  {
    id: 'valve-desk-swell-echo',
    name: 'Swell after the phrase',
    category: 'echo',
    description:
      'What is loud sinks and swells back for a second and a half, and a soft tape echo rises with it; Recovery sets how slowly.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Swells back', params: { output: 2 } },
      { deviceId: 'tape-echo', preset: 'Warm repeats', params: { mix: 0.22 } },
    ],
  },
  {
    id: 'valve-desk-found-reel',
    name: 'Reel from the attic',
    category: 'tape',
    description:
      'A mix with no bottom and no top, pressed into its middle by hot valves and played from worn tape; Low cut and Air open it again.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Old recording', params: { hiss: 0.2, output: 1.5 } },
      { deviceId: 'tape', preset: 'Worn thin', params: { hiss: 0, mix: 0.7 } },
    ],
  },
  {
    id: 'valve-desk-breathing-sum',
    name: 'Mix that leans back',
    category: 'master',
    description:
      'The whole mix on one supply that gives way when all of it is loud, and a ceiling after it; Sag sets how deep the mix breathes.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Leaning sum', params: { gain: 12, output: -1 } },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
  {
    id: 'valve-desk-silk-ceiling',
    name: 'Soft light on the mix',
    category: 'master',
    description:
      'A mix held gently at the sum with a little more floor and air, its sides opened over a firm bass; Soften holds it closer.',
    effects: [
      { deviceId: 'valve-desk', preset: 'Gentle master', params: { gain: 5, output: -1.5 } },
      { deviceId: 'spread', preset: 'Firm and airy' },
    ],
  },
]
