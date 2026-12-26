// The display of String Section: the forty players in their hall, seen from
// behind the conductor.
//
// Every bow on the picture is one of the device's own. The device says of each
// player which part of the hair is at the string and whether it is on it, so in
// a long joined line the bows turn at forty different moments, in short strokes
// they start together and in a tremolo each shakes for itself
// (`string-section-play.ts`). The light is the sound: each four are lit as loud as
// they are, the light stands where the hair is on the string, and the wall
// behind gives it back when there is room round them (`string-section-hall.ts`).

import { clamp, clipped, ground, handle, lerp, text, trace } from '../display-kit'
import {
  plateDisplay,
  type DisplayFrame,
  type DisplayHandle,
  type DisplayView,
  type PlateFace,
} from '../plate-display'
import { levelFoot, meanOutShare } from './instrument-parts'
import { drawHall, shade } from './string-section-hall'
import { feelSection, sectionAtRest, type SectionState } from './string-section-play'
import { drawBodies, drawPlayers } from './string-section-players'
import { GROUPS, WAYS, seatsOf, stageView, widthOfX } from './string-section-seats'

/** The conductor's hand, and the way of the baton's tip from the lowest swell to the highest. */
const SWELL_PX = [5, 25] as const

function handlesOf(frame: DisplayView): [DisplayHandle, DisplayHandle] {
  const view = stageView(frame)
  const tall = frame.height / 100
  const swellY = (swell: number) => view.floor + 1 - lerp(...SWELL_PX, swell) * tall
  return [
    {
      key: 'baton',
      name: 'Baton',
      x: view.middle + 13 * tall,
      y: swellY(clamp(frame.value('swell'), 0, 1)),
      drag: (_, y) => ({
        swell: clamp((swellY(0) - y) / (swellY(0) - swellY(1)), 0, 1),
      }),
      // Over the baton the wheel asks for more weight on the bows.
      wheel: (steps) => ({ press: clamp(frame.value('press') + 0.04 * steps, 0, 1) }),
      reset: () => ({ swell: frame.spec('swell')?.default ?? 0.65 }),
    },
    {
      key: 'width',
      name: 'Width',
      x: view.middle + view.half,
      y: view.floor - 1,
      drag: (x) => ({ width: widthOfX(frame, x) }),
      reset: () => ({ width: frame.spec('width')?.default ?? 0.7 }),
    },
  ]
}

/** Whoever leads them, from behind, with the baton as high as Swell. */
function drawConductor(frame: DisplayFrame<SectionState>, x: number, y: number): void {
  const { ctx, colours } = frame
  const view = stageView(frame)
  const s = frame.height / 100
  const foot = view.field.y + view.field.h + 3 * s
  const mid = view.middle
  shade(ctx, colours.plate, 4, () => {
    ctx.moveTo(mid - 6.4 * s, foot)
    ctx.quadraticCurveTo(mid - 6.6 * s, foot - 11 * s, mid - 1.6 * s, foot - 12.4 * s)
    ctx.lineTo(mid + 1.6 * s, foot - 12.4 * s)
    ctx.quadraticCurveTo(mid + 6.6 * s, foot - 11 * s, mid + 6.4 * s, foot)
    ctx.closePath()
    ctx.moveTo(mid + 3 * s, foot - 15.6 * s)
    ctx.arc(mid, foot - 15.6 * s, 3 * s, 0, 2 * Math.PI)
  })
  const hand: [number, number] = [mid + 8.6 * s, lerp(foot - 8 * s, y, 0.5)]
  ctx.save()
  ctx.lineCap = 'round'
  ctx.lineWidth = 2.6 * s
  shade(
    ctx,
    colours.plate,
    4,
    () => {
      ctx.moveTo(mid + 5 * s, foot - 9.4 * s)
      ctx.lineTo(...hand)
    },
    'stroke',
  )
  ctx.restore()
  trace(ctx, [hand, [x, y]], { colour: colours.ink, width: 1, alpha: 0.95 })
}

const stringSection = plateDisplay<SectionState>({
  place: 'window',
  columns: 2,
  params: [
    'part',
    'way',
    'fingers',
    'basses',
    'seats',
    'swell',
    'press',
    'place',
    'mute',
    'width',
    'room',
  ],
  live: { meters: true, signal: true, notes: true, fps: 60 },
  info: 'The section from behind the conductor, violins at the left and basses at the right. Each bow moves as that player draws it, and each four are lit as loud as they play. Drag the baton for Swell and turn the wheel there for Press. The point at the right edge spreads them out for Width.',
  init: sectionAtRest,
  draw(frame) {
    const { ctx, colours, state } = frame
    ground(frame)
    feelSection(frame)
    const view = stageView(frame)
    const seats = seatsOf(view)
    const [baton, width] = handlesOf(frame)
    clipped(ctx, view.field, () => {
      drawHall(frame, view)
      for (let desk = view.desks - 1; desk >= 0; desk--) {
        const row = seats.filter((seat) => seat.desk === desk)
        drawBodies(frame, row)
        for (let g = 0; g < GROUPS.length; g++) {
          const pair = row.filter((seat) => seat.group === g)
          if (pair.length > 0) drawPlayers(frame, pair)
        }
      }
      drawConductor(frame, baton.x, baton.y)
      const part = GROUPS.find((group) => group.part === Math.round(frame.value('part')))
      const style = { colour: colours.ink, size: 11, baseline: 'top' as const }
      const { x, y, w } = view.field
      text(frame, part?.name ?? 'Everybody', x + 3, y + 2, style)
      const way = WAYS[clamp(Math.round(frame.value('way')), 0, WAYS.length - 1)]
      text(frame, way, x + w - 3, y + 2, { ...style, align: 'right' })
    })
    for (const { key, x, y } of [baton, width])
      handle(frame, x, y, { hot: frame.hot === key, radius: 2.6 })
    levelFoot(frame, view.foot, meanOutShare(state, frame, 1))
  },
  handles: handlesOf,
})

export const STRING_SECTION_FACES: Readonly<Record<string, PlateFace>> = {
  'string-section': {
    display: stringSection,
    face: ['way', 'swell', 'vibrato', 'attack'],
    labels: {
      way: 'Way',
      place: 'Place',
      vibratoRate: 'Vib rate',
      tuning: 'Tuning',
      hand: 'Human',
      strokes: 'Strokes',
    },
    sections: [
      ['way', 'swell', 'breath', 'attack', 'release', 'press', 'place', 'strokes'],
      ['part', 'seats', 'basses', 'fingers', 'apart', 'tuning', 'hand', 'slide'],
      ['vibrato', 'vibratoRate', 'mute', 'touch', 'width', 'room', 'volume'],
    ],
  },
}
