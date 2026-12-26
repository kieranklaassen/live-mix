// Chains in which the channel strip is the main voice: its filters, its
// compressor and its drive do the work, and one effect after it gives the
// sound a place.

import { type FactoryChain } from '../types'

export const CHANNEL_STRIP_CHAINS: readonly FactoryChain[] = [
  {
    id: 'channel-strip-whole-mix',
    name: 'Mix held by one hand',
    category: 'master',
    description:
      'A slow easy hold that leaves the lows alone, a touch of warmth and a little air, under a true-peak ceiling; Threshold sets the grip.',
    effects: [
      {
        deviceId: 'channel-strip',
        preset: 'Master glue',
        params: { threshold: -26, drive: 0.32, output: -1 },
      },
      { deviceId: 'ambient-limiter', preset: 'Margin' },
    ],
  },
  {
    id: 'channel-strip-voice-slap',
    name: 'Voice and one slap',
    category: 'echo',
    description:
      'A voice brought up to the ear, its boom cut and its breath lifted, with one short dull echo behind it; try Presence.',
    effects: [
      { deviceId: 'channel-strip', preset: 'Voice up front', params: { output: 1 } },
      { deviceId: 'tape-echo', preset: 'Single slap', params: { mix: 0.16 } },
    ],
  },
  {
    id: 'channel-strip-torn-cone',
    name: 'Torn cone in a box',
    category: 'texture',
    description:
      'A small speaker driven until its cone gives, both corners ringing, in the short dark spring of its own box; Drive sets the damage.',
    effects: [
      { deviceId: 'channel-strip', preset: 'Broken speaker', params: { output: 0 } },
      { deviceId: 'spring-reverb', preset: 'Dark amp spring', params: { mix: 0.18 } },
    ],
  },
  {
    id: 'channel-strip-singing-drift',
    name: 'Corner that sings',
    category: 'motion',
    description:
      'The low-pass stands close to singing and hums along with what is played, drifting slowly from side to side; sweep Low-pass by hand.',
    effects: [
      { deviceId: 'channel-strip', preset: 'Singing corner' },
      { deviceId: 'tremolo', preset: 'Slow pan', params: { depth: 0.5 } },
    ],
  },
  {
    id: 'channel-strip-swell-hall',
    name: 'Swells into springs',
    category: 'space',
    description:
      'Each hit ducks under itself and comes up again as it dies, into three long springs; Release sets how late the swell is.',
    effects: [
      {
        deviceId: 'channel-strip',
        preset: 'Swells after the hit',
        params: { output: -0.5, ceiling: -6 },
      },
      { deviceId: 'spring-reverb', preset: 'Long three spring', params: { mix: 0.3 } },
    ],
  },
  {
    id: 'channel-strip-dark-tape',
    name: 'Dark and held on tape',
    category: 'tape',
    description:
      'The top is closed, the body swelled and the whole held close, then laid on a slow warm tape; open Low-pass to let light in.',
    effects: [
      { deviceId: 'channel-strip', preset: 'Dark and close' },
      { deviceId: 'tape', preset: 'Warm thump', params: { hiss: 0 } },
    ],
  },
]
