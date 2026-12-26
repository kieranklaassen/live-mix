// Chains in which the glue desk is the main voice: a compressor that lets the
// fronts through and holds the rest together, and an equaliser that reaches
// everything.

import { type FactoryChain } from '../types'

export const GLUE_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'glue-desk-voice-across-the-table',
    name: 'Voice across the table',
    category: 'space',
    description:
      'A voice held close, its words forward and its breath open, with a small bright plate behind; Threshold sets how near it sits.',
    effects: [
      { deviceId: 'glue-desk', preset: 'Voice, held close', params: { output: -2 } },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.18 } },
    ],
  },
  {
    id: 'glue-desk-choir-in-one-breath',
    name: 'Choir in one breath',
    category: 'motion',
    description:
      'Voices or strings held as one body, cleared below and open on top, moving slowly in width; Release sets how long the breath is.',
    effects: [
      {
        deviceId: 'glue-desk',
        preset: 'Voices as one',
        params: { threshold: -18, ratio: 3, output: 1.5 },
      },
      { deviceId: 'chorus', preset: 'Slow drift', params: { mix: 0.4 } },
    ],
  },
  {
    id: 'glue-desk-bass-on-a-dark-string',
    name: 'Bass on a dark string',
    category: 'texture',
    description:
      'Every bass note as loud as the last, its wood lifted and its top shut, with a faint spring in the dark; Low Mid brings the fingers out.',
    effects: [
      {
        deviceId: 'glue-desk',
        preset: 'Bass, every note even',
        params: { lowMid: 10, highAt: 2200, threshold: -14, output: -7.5 },
      },
      { deviceId: 'spring-reverb', preset: 'Dark amp spring', params: { mix: 0.12 } },
    ],
  },
  {
    id: 'glue-desk-echo-between-the-strokes',
    name: 'Echo between the strokes',
    category: 'echo',
    description:
      'Strokes step out, what lies between them swells up, and a warm echo fills the same gaps; Attack lets more or less of a stroke through.',
    effects: [
      {
        deviceId: 'glue-desk',
        preset: 'Drum group, breathing',
        params: { threshold: -22, output: -3 },
      },
      { deviceId: 'tape-echo', preset: 'Warm repeats', params: { mix: 0.22 } },
    ],
  },
  {
    id: 'glue-desk-radio-down-the-corridor',
    name: 'Radio down the corridor',
    category: 'tape',
    description:
      'All middle, no floor and no air, pressed firm and played from a worn tape; Low Cut and High open the door again.',
    effects: [
      { deviceId: 'glue-desk', preset: 'Through a small speaker', params: { output: 4 } },
      { deviceId: 'tape', preset: 'Worn thin', params: { hiss: 0, mix: 0.6 } },
    ],
  },
  {
    id: 'glue-desk-one-hand-on-the-mix',
    name: 'One hand on the mix',
    category: 'master',
    description:
      'A whole mix drawn together by a slow hand, fuller below, cleared in the middle and open on top, under a ceiling; Gain leans it in further.',
    effects: [
      {
        deviceId: 'glue-desk',
        preset: 'Sum, held as one',
        params: {
          gain: 9,
          low: 5,
          lowAt: 70,
          lowMid: -5,
          lowMidAt: 330,
          lowMidWidth: 2,
          high: 5,
          highAt: 7000,
          threshold: -8,
          output: -2.5,
        },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
]
