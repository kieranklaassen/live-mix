// The display of Solo Violin: the whole of a small instrument, held on a
// shoulder and seen by who listens, its neck up to the right.

import { type PlateFace } from '../plate-display'
import { WOODED_KNOBS, bowedDisplay } from './bowed-display'
import { VIOLIN } from './bowed-sizes'

const soloViolin = bowedDisplay(VIOLIN, {
  reads: ['wood', 'leftHand'],
  info: 'The violin as a listener sees it, its strings slowed until an eye can follow them: the light is the corner that runs round a string as the hair grips and lets go. The grain lights up where the wood rings. Drag the point on the bow for its place, and turn the wheel there for Press.',
})

export const SOLO_VIOLIN_FACES: Readonly<Record<string, PlateFace>> = {
  'solo-violin': { display: soloViolin, ...WOODED_KNOBS },
}
