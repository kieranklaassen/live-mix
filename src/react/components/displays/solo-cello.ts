// The display of Solo Cello: the string under the bow, seen from close over
// the bridge, with the whole instrument running off to the nut at the left.
//
// A bowed string does not look as it sounds. It is two straight lines with one
// corner between them, and the corner runs round it once in every period: out
// to the finger, back to the bridge, and each time it passes the hair the
// string lets go and is caught again. Here it is a light that does so once in
// a second or so. The string's shape is the device's own, read off the string
// itself (`solo-cello-law.ts`), so a bow too light for its place shows two or
// three corners, one too heavy a ragged one, and a plucked string two that
// part and meet.
//
// The hair goes by just as fast as the picture has slowed the string
// (`solo-cello-hands.ts`). The finger lies where it stops the string, rolls
// and slides. The strings nobody plays swing in the partial they share with
// the note, and the grain of the wood lights up strip by strip with the
// resonances it answers with (`solo-cello-wood.ts`).

import { clamp, clipped, ground, handle, lerp, text } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare, pitchName } from './instrument-parts'
import { drawBow, drawDust, drawFinger } from './solo-cello-hands'
import { OPEN_HZ, bowStands, placeOf } from './solo-cello-law'
import { feelCello, celloAtRest, type CelloState } from './solo-cello-play'
import { drawBead, drawString, stringPlace } from './solo-cello-strings'
import {
  celloView,
  drawBoard,
  drawBridge,
  drawHoles,
  drawWood,
  muteAt,
  muteOfX,
  offOf,
} from './solo-cello-wood'

const PLUCKED = 4
const NAMES = ['C', 'G', 'D', 'A'] as const

const plucks = (view: DisplayView): boolean => Math.round(view.value('stroke')) === PLUCKED

function celloHandles(frame: DisplayView): [DisplayHandle, DisplayHandle] {
  const view = celloView(frame)
  const plucked = plucks(frame)
  const [muteX, muteY] = muteAt(view, frame.value('mute'))
  return [
    {
      key: 'bow',
      name: plucked ? 'Plucking place' : 'Bow place',
      x: view.x(bowStands(frame.value('place'), plucked)),
      y: view.field.y + 8,
      drag: (x) => ({
        place: placeOf(Math.max(1e-3, view.along(Math.min(x, view.x(0) - 1))), plucked),
      }),
      // Over the bow the wheel leans on it.
      wheel: (steps) => ({ press: clamp(frame.value('press') + 0.04 * steps, 0, 1) }),
      reset: () => ({ place: frame.spec('place')?.default ?? 0.4 }),
    },
    {
      key: 'mute',
      name: 'Mute',
      x: muteX,
      y: muteY,
      drag: (x) => ({ mute: muteOfX(view, x) }),
      reset: () => ({ mute: 0 }),
    },
  ]
}

/** The note that sounds and the string it is on; at rest, the string that is asked for. */
function drawWords(frame: DisplayFrame<CelloState>): void {
  const { state, colours } = frame
  const { field } = celloView(frame)
  const live = state.rest < 0.5
  const asked = Math.round(frame.value('string')) - 1
  const string = live ? state.newest : asked
  const style = { colour: colours.accent, alpha: 0.92 }
  if (live) {
    const { last } = state.strings[state.newest]
    text(frame, pitchName(OPEN_HZ[state.newest] / last), field.x + 4, field.y + 10, style)
  }
  const words = string >= 0 ? `${NAMES[string]} string` : 'Nearest string'
  text(frame, words, field.x + 4, field.y + field.h - 4, style)
}

const soloCello = plateDisplay<CelloState>({
  place: 'window',
  columns: 2,
  params: ['stroke', 'press', 'place', 'string', 'rosin', 'body', 'mute'],
  live: { meters: true, signal: true, notes: true, fps: 60 },
  info: 'The string under the bow, slowed until an eye can follow it: the light is the corner that runs round it as the hair grips and lets go. The grain lights up where the wood rings. Drag the point on the bow for its place and turn the wheel there for Press. The mute slides on to the bridge.',
  init: celloAtRest,
  draw(frame) {
    const { ctx, state } = frame
    ground(frame)
    const view = celloView(frame)
    const plucked = plucks(frame)
    feelCello(frame, view, plucked)
    const [bowHandle, muteHandle] = celloHandles(frame)
    clipped(ctx, view.field, () => {
      drawWood(frame, view, state.wood, state.sway)
      drawHoles(frame, view)
      drawBoard(frame, view)
      // The strings that only ring along first, and the one that is played last.
      const order = [0, 1, 2, 3].sort(
        (a, b) =>
          Number(state.strings[a].own) - Number(state.strings[b].own) ||
          Number(a === state.newest) - Number(b === state.newest),
      )
      for (const n of order) drawString(frame, view, state, n)
      for (const n of [0, 1, 2, 3]) {
        const one = state.strings[n]
        const along = one.lay
        drawFinger(
          frame,
          [view.x(along), view.y(along, offOf(n))],
          0.62 + 0.5 * view.size(along),
          one.roll,
          one.finger,
        )
      }
      drawBridge(frame, view, state.gives, frame.value('mute'))
      const newest = state.strings[state.newest]
      const lively = 1 - state.rest
      const stands = lerp(bowStands(frame.value('place'), plucked), state.stands, lively)
      const off = lerp(0, offOf(state.newest), lively)
      const at: [number, number] = [view.x(stands), view.y(stands, off)]
      if (plucked)
        drawFinger(
          frame,
          [at[0], at[1] + state.pluck * 7],
          0.95,
          state.pluck * 0.8 - 0.3,
          0.55 + 0.4 * state.pluck,
        )
      else
        drawBow(frame, view, {
          x: at[0],
          y: at[1],
          heavy: state.heavy,
          there: state.there,
          gone: state.gone,
          hair: state.hair,
          lean: 0.045 + 0.012 * (state.roll - 1.5),
          rosin: frame.value('rosin'),
        })
      if (!plucked && newest.wide > 0.3) stringPlace(frame, view, state)
      for (const n of order) drawBead(frame, view, state, n)
      drawDust(frame, state.dust)
      drawWords(frame)
    })
    for (const { key, x, y } of [bowHandle, muteHandle])
      handle(frame, x, y, { hot: frame.hot === key, radius: 3 })
    levelFoot(frame, view.foot, meanOutShare(state, frame, 1))
  },
  handles: celloHandles,
})

export const SOLO_CELLO_FACES: Readonly<Record<string, PlateFace>> = {
  'solo-cello': {
    display: soloCello,
    face: ['stroke', 'press', 'place', 'vibrato'],
    labels: {
      strokeRate: 'Rate',
      speed: 'Speed',
      place: 'Place',
      vibratoRate: 'Vib rate',
      vibratoDelay: 'Vib delay',
      sympathy: 'Open str',
      hand: 'Human',
    },
    sections: [
      ['stroke', 'press', 'speed', 'place', 'strokeRate', 'attack', 'release', 'swell'],
      ['leftHand', 'slide', 'string', 'hand', 'vibrato', 'vibratoRate', 'vibratoDelay'],
      ['rosin', 'touch', 'sympathy', 'wolf', 'body', 'mute', 'room', 'volume'],
    ],
  },
}
