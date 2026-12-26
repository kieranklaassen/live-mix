// The display of Solo Viola: held on a shoulder and seen by who plays it, over
// the broad body and away along the neck to the upper left.

import { type PlateFace } from '../plate-display'
import { WOODED_KNOBS, bowedDisplay } from './bowed-display'
import { VIOLA } from './bowed-sizes'

const soloViola = bowedDisplay(VIOLA, {
  reads: ['wood', 'leftHand'],
  info: 'The viola as its player sees it, its strings slowed until an eye can follow them: the light is the corner that runs round a string as the hair grips and lets go. The grain lights up where the wood rings. Drag the point on the bow for its place, and turn the wheel there for Press.',
})

export const SOLO_VIOLA_FACES: Readonly<Record<string, PlateFace>> = {
  'solo-viola': { display: soloViola, ...WOODED_KNOBS },
}
