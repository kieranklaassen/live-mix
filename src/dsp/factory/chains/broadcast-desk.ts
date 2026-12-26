// Chains in which the broadcast desk is the main voice: iron under the lows, a
// broad equaliser, and a limiter that guards the line.

import { type FactoryChain } from '../types'

export const BROADCAST_DESK_CHAINS: readonly FactoryChain[] = [
  {
    id: 'broadcast-desk-voice-by-the-lamp',
    name: 'Voice by the lamp',
    category: 'space',
    description:
      'A voice with a full chest and clear words, held close and even, in a small dark spring; Limit sets how near it stays.',
    effects: [
      { deviceId: 'broadcast-desk', preset: 'Voice for the evening', params: { output: -2 } },
      { deviceId: 'spring-reverb', preset: 'Hint of spring', params: { mix: 0.1 } },
    ],
  },
  {
    id: 'broadcast-desk-guitar-down-the-line',
    name: 'Guitar down the line',
    category: 'echo',
    description:
      'A guitar pushed forward in its middle, with one short soft repeat behind it; turn Presence to move it nearer.',
    effects: [
      { deviceId: 'broadcast-desk', preset: 'Guitar in front', params: { gain: 6 } },
      { deviceId: 'tape-echo', preset: 'Short and soft', params: { mix: 0.18 } },
    ],
  },
  {
    id: 'broadcast-desk-song-through-a-wall',
    name: 'Song through a wall',
    category: 'tape',
    description:
      'A song heard from an old line in the next room, all middle and nearly mono, off a worn tape; try Presence at.',
    effects: [
      { deviceId: 'broadcast-desk', preset: 'Old line', params: { hiss: -100 } },
      { deviceId: 'tape', preset: 'Worn thin', params: { hiss: 0 } },
    ],
  },
  {
    id: 'broadcast-desk-keys-at-dusk',
    name: 'Keys at dusk',
    category: 'texture',
    description:
      'Electric keys with their edge put back and iron under the left hand, spread a little by a slow faint chorus; Iron sets the weight.',
    effects: [
      {
        deviceId: 'broadcast-desk',
        preset: 'Warmer keys',
        params: { bass: 11, presence: -9, presenceAt: 700, treble: 6, iron: 0.8, output: 5.5 },
      },
      { deviceId: 'chorus', preset: 'Faint air' },
    ],
  },
  {
    id: 'broadcast-desk-drums-on-the-iron',
    name: 'Drums on the iron',
    category: 'texture',
    description:
      'A group of drums thick below and clear of its boxy middle, breathing with each stroke, its bass drawn inward; Gain sets how thick.',
    effects: [
      { deviceId: 'broadcast-desk', preset: 'Drums with weight' },
      { deviceId: 'spread', preset: 'Firm bass' },
    ],
  },
  {
    id: 'broadcast-desk-evening-programme',
    name: 'Evening programme',
    category: 'master',
    description:
      'A whole mix through the sum of the desk: weight below, air on top, all of it leaning together, under a true-peak ceiling; try Lean.',
    effects: [
      {
        deviceId: 'broadcast-desk',
        preset: 'Soft master',
        params: { bass: 7, presence: -8, treble: 10, lean: 0.9, output: 5.5 },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
]
