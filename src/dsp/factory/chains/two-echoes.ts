// Two tape machines at once: chains in which Two Echoes is the main voice.

import { type FactoryChain } from '../types'

export const TWO_ECHOES_CHAINS: readonly FactoryChain[] = [
  {
    id: 'two-echoes-one-each-side',
    name: 'Old left, new right',
    category: 'echo',
    description:
      'A worn tape answers on the left and a clear one on the right, each in its own time, before a small plate.',
    effects: [
      {
        deviceId: 'two-echoes',
        preset: 'One on each side',
        params: { oldTime: 520, newTime: 390, oldRepeats: 0.5, mix: 0.42 },
      },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.12 } },
    ],
  },
  {
    id: 'two-echoes-singing-dub',
    name: 'Dub on two reels',
    category: 'echo',
    description:
      'The old machine sings on by itself while a slow low pass opens and shuts over both, held by a soft ceiling.',
    effects: [
      { deviceId: 'two-echoes', preset: 'Dub that sings', params: { oldRepeats: 0.94, mix: 0.4 } },
      {
        deviceId: 'auto-filter',
        preset: 'Init',
        params: { cutoffHz: 2600, resonance: 1.1, lfoAmount: 32, lfoRateHz: 0.07 },
      },
      { deviceId: 'ambient-limiter', preset: 'Master' },
    ],
  },
  {
    id: 'two-echoes-worn-lullaby',
    name: 'Lullaby on worn reels',
    category: 'tape',
    description:
      'Two tapes that have both seen better years, in the middle of the room, played by a small speaker close by.',
    effects: [
      { deviceId: 'two-echoes', preset: 'Worn lullaby', params: { mix: 0.5 } },
      {
        deviceId: 're-amp',
        preset: 'Combo in a room',
        params: { drive: 0.12, distance: 0.12, noise: 0, mix: 0.7 },
      },
    ],
  },
  {
    id: 'two-echoes-dotted-throw',
    name: 'Dotted from side to side',
    category: 'echo',
    description:
      'Clear dotted repeats thrown from side to side, and a tremolo that tilts them slowly from dark to light.',
    effects: [
      {
        deviceId: 'two-echoes',
        preset: 'Crisp dotted',
        params: { newTime: 640, newRepeats: 0.55, newThrow: 1, mix: 0.44 },
      },
      { deviceId: 'tremolo', preset: 'Harmonic shimmer', params: { rate: 1.4, depth: 0.4 } },
    ],
  },
  {
    id: 'two-echoes-woven-cloud',
    name: 'Two tapes woven',
    category: 'texture',
    description:
      'Each machine records the other until single repeats are lost in a cloud, turned slowly by a phaser.',
    effects: [
      { deviceId: 'two-echoes', preset: 'Crossed cloud', params: { mix: 0.56 } },
      {
        deviceId: 'phaser',
        preset: 'Deep eight-stage',
        params: { rate: 0.05, depth: 60, feedback: 25, mix: 0.3 },
      },
    ],
  },
  {
    id: 'two-echoes-amp-and-spring',
    name: 'Echo box with no tape',
    category: 'motion',
    description:
      'The old machine with its heads off: its amplifier, its moving chorus and its springs, then a warm tape curve.',
    effects: [
      {
        deviceId: 'two-echoes',
        preset: 'Chorus and spring',
        params: { oldInput: 0.6, chorus: 1, spring: 0.7 },
      },
      { deviceId: 'saturator', preset: 'Soft tape warmth' },
    ],
  },
]
