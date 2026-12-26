// Chains in which the iron desk is the main voice: transistors that hold,
// iron that swells under the lows, and an equaliser of coils.

import { type FactoryChain } from '../types'

export const IRON_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'iron-desk-bass-and-its-shadow',
    name: 'Bass and its shadow',
    category: 'texture',
    description:
      'A bass swells behind its stroke and stands, and a faint detuned copy lies over its top alone; Iron sets how long it holds.',
    effects: [
      {
        deviceId: 'iron-desk',
        preset: 'Bass that holds',
        params: { gain: 14, low: 14, middle: 5, high: -12, iron: 0.95, output: -3.5 },
      },
      { deviceId: 'stereo-detune', preset: 'Top only', params: { mix: 0.4 } },
    ],
  },
  {
    id: 'iron-desk-voice-in-the-stairwell',
    name: 'Voice by the stairwell',
    category: 'space',
    description:
      'A voice cleared of its chest and lifted where it speaks, with a plate far behind it; Middle brings the words nearer.',
    effects: [
      { deviceId: 'iron-desk', preset: 'Voice close by', params: { high: 7, output: 0.5 } },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.22 } },
    ],
  },
  {
    id: 'iron-desk-guitar-swings-round',
    name: 'Guitar swings round',
    category: 'motion',
    description:
      'A guitar pushed until its middle steps forward, through a cabinet that turns slowly in front of it; Gain sets how it leans in.',
    effects: [
      { deviceId: 'iron-desk', preset: 'Guitar up front', params: { gain: 14, output: -2.5 } },
      { deviceId: 'rotary', preset: 'Chorale', params: { mix: 0.45 } },
    ],
  },
  {
    id: 'iron-desk-kitchen-table',
    name: 'Kitchen table song',
    category: 'tape',
    description:
      'All middle and no floor, the coil giving way on each loud note, off a small worn tape; Middle sets how much of it sings.',
    effects: [
      { deviceId: 'iron-desk', preset: 'Small speaker', params: { output: -1 } },
      { deviceId: 'tape', preset: 'Cassette four-track', params: { hiss: 0 } },
    ],
  },
  {
    id: 'iron-desk-keys-in-warm-dark',
    name: 'Keys in the warm dark',
    category: 'echo',
    description:
      'Keys full below and soft on top, each phrase answered by a dark echo that wavers a little; High opens the curtain.',
    effects: [
      { deviceId: 'iron-desk', preset: 'Warm keys', params: { gain: 9, output: -2 } },
      { deviceId: 'analog-delay', preset: 'Dark echo', params: { mix: 0.24 } },
    ],
  },
  {
    id: 'iron-desk-mix-on-iron',
    name: 'Mix with a slow floor',
    category: 'master',
    description:
      'The whole mix on a sum with a small core: the lows bloom after the kick and the top turns soft, under a true-peak ceiling; try Iron.',
    effects: [
      {
        deviceId: 'iron-desk',
        preset: 'Thick sum',
        params: {
          gain: 13,
          amount: 1.5,
          low: 13,
          middle: -11,
          middleAt: 0,
          high: -9,
          iron: 0.9,
          output: 4,
        },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
]
