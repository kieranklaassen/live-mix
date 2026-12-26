// Effect chains, one file per group. A browser lists the groups in this order;
// within a group the chains keep the order they have in their file.

import { type FactoryChain } from '../types'
import { SPACE_CHAINS } from './space'
import { ECHO_CHAINS } from './echo'
import { TAPE_CHAINS } from './tape'
import { MOTION_CHAINS } from './motion'
import { TEXTURE_CHAINS } from './texture'
import { PITCH_CHAINS } from './pitch'
import { MASTER_CHAINS } from './master'
import { TWO_ECHOES_CHAINS } from './two-echoes'
import { PUNCH_DESK_CHAINS } from './punch-desk'
import { BROADCAST_DESK_CHAINS } from './broadcast-desk'
import { CLUB_MIXER_CHAINS } from './club-mixer'
import { CHANNEL_STRIP_CHAINS } from './channel-strip'
import { VALVE_DESK_CHAINS } from './valve-desk'
import { IRON_DESK_CHAINS } from './iron-desk'
import { CASSETTE_DESK_CHAINS } from './cassette-desk'
import { GLUE_DESK_CHAINS } from './glue-desk'

export const FACTORY_CHAINS: readonly FactoryChain[] = /* @__PURE__ */ [
  SPACE_CHAINS,
  ECHO_CHAINS,
  TAPE_CHAINS,
  MOTION_CHAINS,
  TEXTURE_CHAINS,
  PITCH_CHAINS,
  MASTER_CHAINS,
  TWO_ECHOES_CHAINS,
  PUNCH_DESK_CHAINS,
  BROADCAST_DESK_CHAINS,
  CLUB_MIXER_CHAINS,
  CHANNEL_STRIP_CHAINS,
  VALVE_DESK_CHAINS,
  IRON_DESK_CHAINS,
  CASSETTE_DESK_CHAINS,
  GLUE_DESK_CHAINS,
].flat()
