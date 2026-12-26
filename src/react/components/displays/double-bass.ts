// The display of Double Bass: upright, looked up at from the floor, with its
// shoulders sloping away over the bow and its neck going up out of the light.

import { type PlateFace } from '../plate-display'
import { WOODED_KNOBS, bowedDisplay } from './bowed-display'
import { BASS } from './bowed-sizes'

const doubleBass = bowedDisplay(BASS, {
  reads: ['wood', 'leftHand'],
  info: 'The bass from the floor in front of it, its strings slowed until an eye can follow them: the light is the corner that runs round a string as the hair grips and lets go. The grain lights up where the wood rings. Drag the point on the bow for its place, and turn the wheel there for Press.',
})

export const DOUBLE_BASS_FACES: Readonly<Record<string, PlateFace>> = {
  'double-bass': { display: doubleBass, ...WOODED_KNOBS },
}
