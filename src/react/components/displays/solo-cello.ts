// The display of Solo Cello: the string under the bow, seen from close over
// the bridge, with the whole instrument running off to the nut at the left.
// How it is drawn is in `bowed-display.ts`, which its family shares.

import { type PlateFace } from '../plate-display'
import { BOWED_KNOBS, bowedDisplay } from './bowed-display'
import { CELLO } from './bowed-sizes'

const soloCello = bowedDisplay(CELLO, {
  info: 'The string under the bow, slowed until an eye can follow it: the light is the corner that runs round it as the hair grips and lets go. The grain lights up where the wood rings. Drag the point on the bow for its place and turn the wheel there for Press. The mute slides on to the bridge.',
})

export const SOLO_CELLO_FACES: Readonly<Record<string, PlateFace>> = {
  'solo-cello': { display: soloCello, ...BOWED_KNOBS },
}
