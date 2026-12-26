// Chains in which the cassette desk is the main voice: a small mixer with a
// tape in it that is never still, wears, breathes and is copied from.

import { type FactoryChain } from '../types'

export const CASSETTE_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'cassette-desk-bedroom-voice',
    name: 'Voice on the floor',
    category: 'space',
    description:
      'A voice on one of four tracks, thin below and near, its breath coming up between the words, in a small dark spring; Breathing sets how far.',
    effects: [
      {
        deviceId: 'cassette-desk',
        preset: 'Voice on track two',
        params: { low: -9, high: 3, breathing: 0.9, output: -1.5 },
      },
      { deviceId: 'spring-reverb', preset: 'Dark amp spring', params: { mix: 0.22 } },
    ],
  },
  {
    id: 'cassette-desk-copy-of-a-copy',
    name: 'Copy for a friend',
    category: 'tape',
    description:
      'A piece copied from tape to tape until its top is gone, and doubled faintly to the sides; turn Bounces down to hear an earlier copy.',
    effects: [
      {
        deviceId: 'cassette-desk',
        preset: 'Copied four times',
        params: { speed: 0, hiss: 0, low: 10, high: -9, wear: 0.6, output: 0 },
      },
      { deviceId: 'chorus', preset: 'Faint air' },
    ],
  },
  {
    id: 'cassette-desk-slow-belt',
    name: 'Keys on a tired belt',
    category: 'motion',
    description:
      'Keys from a player that needs a new belt, bending slowly while they cross from side to side; Wow sets how far they bend.',
    effects: [
      {
        deviceId: 'cassette-desk',
        preset: 'Seasick keys',
        params: { wow: 0.75, low: -7, high: 7, breathing: 0.6 },
      },
      { deviceId: 'tremolo', preset: 'Slow pan', params: { depth: 0.4 } },
    ],
  },
  {
    id: 'cassette-desk-garage-slap',
    name: 'Drums in the garage',
    category: 'echo',
    description:
      'Drums run hot into the small amplifiers, the room swelling up behind each stroke, with one dull repeat; Gain sets how hard they crunch.',
    effects: [
      { deviceId: 'cassette-desk', preset: 'Crunched drum room', params: { output: -4 } },
      { deviceId: 'tape-echo', preset: 'Single slap', params: { mix: 0.16 } },
    ],
  },
  {
    id: 'cassette-desk-swaying-pad',
    name: 'Pad behind the curtain',
    category: 'texture',
    description:
      'A pad on worn slow tape, full below and closed on top, that sways as it is held, with a plate behind it; try Wear and Wow together.',
    effects: [
      { deviceId: 'cassette-desk', preset: 'Pads that sway' },
      { deviceId: 'plate-reverb', preset: 'Medium plate', params: { mix: 0.16 } },
    ],
  },
  {
    id: 'cassette-desk-mix-to-tape',
    name: 'Mix down to cassette',
    category: 'master',
    description:
      'The whole mix put on one cassette, a little hot, round on top and gently held, under a true-peak ceiling; Gain sets how full the tape is.',
    effects: [
      {
        deviceId: 'cassette-desk',
        preset: 'A mix on cassette',
        params: { gain: 15, wow: 0.12, low: 7, high: -3, breathing: 0.4, output: -2.5 },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
]
